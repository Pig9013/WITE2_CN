/* WitE2 中文化文本钩子：拦截引擎自身的本地化查表调用。
   定位方式为特征码扫描（函数头 + E8 调用点反查），不绑定任何固定 RVA，
   因此小版本补丁只要函数体没被重写就能继续工作。
   只改调用点的 rel32，不扫描字符串、不改游戏数据对象、不写磁盘；
   任何一步校验失败都直接放弃（游戏照常跑英文），本 DLL 只允许由配套启动器
   加载进私有 runtime。 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <tlhelp32.h>
#include <stdint.h>
#ifdef W2CN_TEST
#include <stdio.h>
#endif

typedef const WCHAR *(__attribute__((thiscall)) *Lookup)(void *, const WCHAR *, int);
typedef int (__cdecl *CrestLoad)(const WCHAR *, void *, unsigned, int, int, int);
typedef struct { const WCHAR *key, *value; uint32_t hash; } Entry;
static HMODULE own_module;
static Entry *table;
static uint32_t table_mask, entry_count;
static BYTE *pool;
/* 第二索引：只回答精确查表未命中的键。地图标签在 MapText.csv 里是字距拆开的
   （"M o s c o w"），引擎也可能按大小写/空白变体送来；精确表仍是权威，
   这里只把忽略空格与大小写后等价的键接回同一译文。 */
static Entry *norm_table;
static uint32_t norm_mask;
static BYTE *norm_pool;
static LONG norm_hits;
static LONG probe_mask;
/* 地址覆盖表：同一条英文字面量在引擎里可能承担两种角色（CITY 既是地形图块
   目录名、又是「分配支援单位」对话框的列头），词典只有一张，只能按源串地址
   区分。这类条目在 translations.bin 里的键写成 "@@RVA:54A40C"，加载时移入本
   表、不进文本哈希；查表先用源串指针算 RVA，命中即返回该地址的译文。
   RVA 一律相对主模块（引擎自身）镜像基址，与语言包无关。 */
typedef struct { uint32_t rva; const WCHAR *value; } AddrEntry;
static AddrEntry *addr_table;
static uint32_t addr_count, addr_cap;
static BYTE *image_base;
static DWORD image_size;
static LONG addr_logged, blocked_logged;
/* 地址跳过表：有些字面量是美术路径的片段（'red'/'white'/'-green' 拼进
   //Gui//AOG-%s flag.tga、//Gui//frame%s.tga），译成中文后文件名不存在，
   引擎静默丢图、连带整行都不画。这些地址登记为「原样返回」，不参与翻译。 */
static uint32_t *skip_table;
static uint32_t skip_count, skip_cap;
static unsigned long g_ret_into_formatter;
static unsigned long g_ret_formatter_caller;
static Lookup original_lookup;
static CrestLoad original_crest;
static Entry *crest_table;
static uint32_t crest_mask, crest_count;
static LONG crest_fixes;
static LONG initialized;
static LONG hits;
static WCHAR root[MAX_PATH];
static int map_error;
static int build_norm_index(void);
static char *append_uint(char *p,unsigned long v);
static int parse_addr_key(const WCHAR *key,uint32_t *rva);
static int addr_push(uint32_t rva,const WCHAR *value);
static int parse_skip_key(const WCHAR *key,uint32_t *rva);
static int skip_push(uint32_t rva);
static const WCHAR *addr_lookup(uint32_t rva);

/* 引擎本地化查表函数的函数头：mov edx,[esp+4]; sub esp,0xAFC。
   不依赖 RVA，靠这段特征码在 .text 里定位；改版后只要函数体还在就能找到。 */
static const BYTE lookup_sig[] = {0x8b,0x54,0x24,0x04,0x81,0xec,0xfc,0x0a,0x00,0x00};
#define SIG_TRIES 200        /* 200 x 100ms = 20s，覆盖启动早期的解密/重定位 */
static int sig_tries = SIG_TRIES;

static uint32_t u32(const BYTE *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1]<<8) | ((uint32_t)p[2]<<16) | ((uint32_t)p[3]<<24);
}
static uint32_t hash_string(const WCHAR *s) {
    uint32_t h=2166136261u;
    while (*s) { h ^= (uint16_t)*s++; h *= 16777619u; }
    return h;
}
static int equal_string(const WCHAR *a,const WCHAR *b) {
    while (*a && *a==*b) { ++a; ++b; }
    return *a==*b;
}
static void copy_bytes(void *dst,const void *src,SIZE_T n) {
    BYTE *d=(BYTE *)dst; const BYTE *s=(const BYTE *)src;
    while (n--) *d++=*s++;
}
static void path_for(WCHAR *dst, const WCHAR *suffix) {
    lstrcpyW(dst,root);lstrcatW(dst,suffix);
}
/* 日志轮转：单文件超过 8 MB 就改名为 native.prev.log（只保留一份旧档），
   避免长期开着 trace 时 mod\logs\native.log 无限增长。 */
#define LOG_ROTATE_BYTES (8u*1024u*1024u)
static LONG log_lines;
static void rotate_log(const WCHAR *path) {
    WIN32_FILE_ATTRIBUTE_DATA fa;
    if(!GetFileAttributesExW(path,GetFileExInfoStandard,&fa)) return;
    if(fa.nFileSizeHigh || fa.nFileSizeLow<LOG_ROTATE_BYTES) return;
    WCHAR prev[MAX_PATH];
    int n=lstrlenW(path);
    while(n>0 && path[n-1]!=L'\\') --n;
    const WCHAR *tail=L"native.prev.log";
    int i=0;
    while(tail[i] && n+i<MAX_PATH-1) { prev[n+i]=tail[i]; ++i; }
    prev[n+i]=0;
    DeleteFileW(prev);
    MoveFileW(path,prev);
}
static void log_line(const char *s) {
    WCHAR path[MAX_PATH];DWORD count;
#ifdef W2CN_TEST
    path_for(path,L"\\logs\\native.offline-test.log");
#else
    path_for(path,L"\\logs\\native.log");
    if((InterlockedIncrement(&log_lines)&255)==0) rotate_log(path);
#endif
    HANDLE h=CreateFileW(path,FILE_APPEND_DATA,FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
    if (h!=INVALID_HANDLE_VALUE) { WriteFile(h,s,(DWORD)lstrlenA(s),&count,NULL);CloseHandle(h); }
}
static int load_map(void) {
    WCHAR path[MAX_PATH];DWORD read;
    path_for(path,L"\\payload\\translations.bin");
    HANDLE file=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if (file==INVALID_HANDLE_VALUE) {map_error=1;return 0;}
    DWORD size=GetFileSize(file,NULL);
    if(size<12 || size>64u*1024u*1024u) {map_error=2;CloseHandle(file);return 0;}
    BYTE *data=HeapAlloc(GetProcessHeap(),0,size);
    if(!data) {map_error=3;CloseHandle(file);return 0;}
    int ok=ReadFile(file,data,size,&read,NULL)&&read==size;
    CloseHandle(file);
    map_error=4;
    if(!ok || data[0]!='W'||data[1]!='2'||data[2]!='C'||data[3]!='N'||data[4]!='M'||data[5]!='A'||data[6]!='P'||data[7]!='1') goto bad;
    entry_count=u32(data+8);
    map_error=5;if(!entry_count || entry_count>100000u) goto bad;
    uint32_t capacity=1;while(capacity<entry_count*2u) capacity<<=1;
    table_mask=capacity-1;
    table=HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,capacity*sizeof(Entry));
    pool=HeapAlloc(GetProcessHeap(),0,size+entry_count*4u);
    map_error=6;if(!table || !pool) goto bad;
    DWORD offset=12, used=0;
    for(uint32_t i=0;i<entry_count;++i) {
        map_error=7;if(offset>size-8) goto bad;
        uint32_t a=u32(data+offset),b=u32(data+offset+4);offset+=8;
        map_error=8;if(!a || !b || a>100000u || b>100000u || (a+b)*2u>size-offset) goto bad;
        WCHAR *src=(WCHAR *)(pool+used);copy_bytes(src,data+offset,a*2u);src[a]=0;used+=(a+1)*2u;offset+=a*2u;
        WCHAR *dst=(WCHAR *)(pool+used);copy_bytes(dst,data+offset,b*2u);dst[b]=0;used+=(b+1)*2u;offset+=b*2u;
        uint32_t rva;
        if(parse_skip_key(src,&rva)) {
            map_error=11;
            if(!skip_push(rva)) goto bad;
            continue;
        }
        if(parse_addr_key(src,&rva)) {
            map_error=10;
            if(!addr_push(rva,dst)) goto bad;
            continue;
        }
        uint32_t hash=hash_string(src),index=hash&table_mask;
        while(table[index].key) index=(index+1)&table_mask;
        table[index].key=src;table[index].value=dst;table[index].hash=hash;
    }
    map_error=9;
#ifdef W2CN_TEST
    {char msg[120];DWORD wrote;wsprintfA(msg,"offset=%lu size=%lu entries=%u\r\n",offset,size,entry_count);WriteFile(GetStdHandle(STD_OUTPUT_HANDLE),msg,lstrlenA(msg),&wrote,NULL);}
#endif
    if(offset!=size) {
        goto bad;
    }
    HeapFree(GetProcessHeap(),0,data);
    build_norm_index();
    if(addr_count) {
        char msg[64],*p=msg;
        const char *head="addr overrides: ";
        while(*head)*p++=*head++;
        p=append_uint(p,(unsigned long)addr_count);
        const char *tail="\r\n";
        while(*tail)*p++=*tail++;
        *p=0;
        log_line(msg);
    }
    if(skip_count) {
        char msg[64],*p=msg;
        const char *head="addr skips: ";
        while(*head)*p++=*head++;
        p=append_uint(p,(unsigned long)skip_count);
        const char *tail="\r\n";
        while(*tail)*p++=*tail++;
        *p=0;
        log_line(msg);
    }
    return 1;
bad:
    if(table) HeapFree(GetProcessHeap(),0,table);
    if(pool) HeapFree(GetProcessHeap(),0,pool);
    table=NULL;pool=NULL;HeapFree(GetProcessHeap(),0,data);return 0;
}
/* ---------- 地图标签键归一化（第二索引） ----------
   地图文字在 MapText.csv 里常按字距拆开（"M o s c o w"）；引擎送进查表的键
   还可能带大小写或首尾空白差异。精确表仍是唯一权威，第二索引只处理精确表
   未命中的键，且同一归一化键对应两种译文时整键停用，绝不猜。 */
static int normalize_key(const WCHAR *src,WCHAR *dst,int cap) {
    int n=0;
    for(;*src;++src) {
        WCHAR c=*src;
        if(c==0x20||c==0x09||c==0x0a||c==0x0d||c==0xa0||c==0x3000) continue;
        if(c>='A'&&c<='Z') c=(WCHAR)(c+32);
        if(n>=cap-1) return 0;
        dst[n++]=c;
    }
    dst[n]=0;
    return n>0;
}
static const WCHAR *norm_lookup(const WCHAR *norm) {
    if(!norm_table) return NULL;
    uint32_t hash=hash_string(norm),i=hash&norm_mask;
    while(norm_table[i].key) {
        if(norm_table[i].hash==hash && equal_string(norm_table[i].key,norm)) return norm_table[i].value;
        i=(i+1)&norm_mask;
    }
    return NULL;
}
/* 只读探针：地图标签到底有没有走这个查表入口、查到了什么、从哪调进来。
   每个城市只写一行；不改任何返回值。 */
static const WCHAR *probe_names[]={L"moscow",L"berlin",L"leningrad",L"stalingrad",L"kiev",L"kharkov",L"odessa",L"sevastopol",NULL};
static void append_hex(char **out,char *end,unsigned long v) {
    char tmp[12];int n=0;
    const char *hex="0123456789abcdef";
    if(!v){ if(*out<end)*(*out)++='0'; return; }
    while(v&&n<8){tmp[n++]=hex[v&15u];v>>=4;}
    while(n&&*out<end)*(*out)++=tmp[--n];
}
static void probe_map_label(const WCHAR *norm,const WCHAR *source,int exact,const WCHAR *value) {
    for(int i=0;probe_names[i];++i) {
        if(!equal_string(norm,probe_names[i])) continue;
        LONG bit=1L<<i,previous=InterlockedOr(&probe_mask,bit);
        if(previous&bit) return;
        char msg[320],*p=msg,*end=msg+sizeof(msg)-2;
        const char *head="PROBE map label: name=";
        while(*head&&p<end)*p++=*head++;
        for(const WCHAR *s=probe_names[i];*s&&p<end;++s)*p++=(char)*s;
        const char *src=" src=\"";
        while(*src&&p<end)*p++=*src++;
        for(const WCHAR *s=source;*s&&p<end;++s) {
            WCHAR c=*s;
            *p++=(c>=32&&c<127)?(char)c:'?';
        }
        *p++='"';
        const char *tail=" exact=";
        while(*tail&&p<end)*p++=*tail++;
        *p++=exact?'1':'0';
        const char *nt=" norm=";
        while(*nt&&p<end)*p++=*nt++;
        int norm_hit=0;
        if(!exact&&value) norm_hit=1;
        *p++=norm_hit?'1':'0';
        const char *ot=" out=";
        while(*ot&&p<end)*p++=*ot++;
        int zh=0;
        if(value) for(const WCHAR *s=value;*s;++s) if(*s>=0x2e80){zh=1;break;}
        *p++=zh?'z':'e';*p++=zh?'h':'n';
        const char *bp=" srcaddr=";
        while(*bp&&p<end)*p++=*bp++;
        append_hex(&p,end,(unsigned long)(ULONG_PTR)source);
        const char *pr=" prot=";
        while(*pr&&p<end)*p++=*pr++;
        MEMORY_BASIC_INFORMATION mbi;
        unsigned long protect=0;
        if(VirtualQuery((LPCVOID)source,&mbi,sizeof(mbi))==sizeof(mbi)) protect=(unsigned long)mbi.Protect;
        append_hex(&p,end,protect);
        const char *rt=" ret=";
        while(*rt&&p<end)*p++=*rt++;
        append_hex(&p,end,g_ret_into_formatter);
        const char *cl=" caller=";
        while(*cl&&p<end)*p++=*cl++;
        append_hex(&p,end,g_ret_formatter_caller);
        *p++='\r';*p++='\n';*p=0;
        log_line(msg);
        return;
    }
}
static int build_norm_index(void) {
    if(norm_table) { HeapFree(GetProcessHeap(),0,norm_table); norm_table=NULL; }
    if(norm_pool) { HeapFree(GetProcessHeap(),0,norm_pool); norm_pool=NULL; }
    if(!table) return 0;
    uint32_t capacity=table_mask+1u, used=0, need=0;
    WCHAR buf[256];
    for(uint32_t i=0;i<capacity;++i) {
        if(!table[i].key) continue;
        if(normalize_key(table[i].key,buf,256)) need+=(DWORD)(lstrlenW(buf)+1)*2u;
    }
    if(!need) return 0;
    norm_pool=HeapAlloc(GetProcessHeap(),0,need);
    norm_table=HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,capacity*sizeof(Entry));
    if(!norm_pool||!norm_table) {
        if(norm_pool) { HeapFree(GetProcessHeap(),0,norm_pool); norm_pool=NULL; }
        if(norm_table) { HeapFree(GetProcessHeap(),0,norm_table); norm_table=NULL; }
        return 0;
    }
    norm_mask=table_mask;
    for(uint32_t i=0;i<capacity;++i) {
        if(!table[i].key) continue;
        if(!normalize_key(table[i].key,buf,256)) continue;
        uint32_t hash=hash_string(buf),slot=hash&norm_mask;
        int duplicate=0;
        while(norm_table[slot].key) {
            if(norm_table[slot].hash==hash && equal_string(norm_table[slot].key,buf)) {
                if(!norm_table[slot].value || !equal_string(norm_table[slot].value,table[i].value))
                    norm_table[slot].value=NULL;
                duplicate=1;
                break;
            }
            slot=(slot+1)&norm_mask;
        }
        if(duplicate) continue;
        WCHAR *copy=(WCHAR *)(norm_pool+used);
        int n=lstrlenW(buf);
        for(int k=0;k<=n;++k) copy[k]=buf[k];
        used+=(DWORD)(n+1)*2u;
        norm_table[slot].key=copy;norm_table[slot].value=table[i].value;norm_table[slot].hash=hash;
    }
    return 1;
}
/* ---------- 源串地址（RVA）覆盖 ---------- */
static void resolve_image(void) {
    BYTE *base=(BYTE *)GetModuleHandleA(NULL);
    image_base=base; image_size=0;
    if(!base) return;
    IMAGE_DOS_HEADER *dos=(IMAGE_DOS_HEADER *)base;
    if(dos->e_magic!=IMAGE_DOS_SIGNATURE) return;
    IMAGE_NT_HEADERS *nt=(IMAGE_NT_HEADERS *)(base+dos->e_lfanew);
    if(nt->Signature!=IMAGE_NT_SIGNATURE) return;
    image_size=nt->OptionalHeader.SizeOfImage;
}
/* 主模块镜像解析失败时退回旧行为（一律当作镜像内），绝不因此停掉翻译。 */
static int in_image(const WCHAR *s) {
    if(!image_base || !image_size) return 1;
    ULONG_PTR off=(ULONG_PTR)s-(ULONG_PTR)image_base;
    return off<image_size;
}
/* 归一化索引只为地图标签这类「大小写/字距变体」而设：输入框里用户敲的
   "guard" 不属于这一类，把它翻成「近卫」会让部队一览的英文检索永远对不上。
   放行条件 = 源串在主模块镜像内（引擎自己的字面量）/ 含空白（字距拆开的地图
   标签）/ 全大写 ASCII（大写标签）。三条都不满足就不走归一化，原样返回。 */
static int norm_allowed(const WCHAR *s) {
    int has_space=0,letters=0,lower=0;
    for(const WCHAR *p=s;*p;++p) {
        WCHAR c=*p;
        if(c==0x20||c==0x09||c==0x0a||c==0x0d||c==0xa0||c==0x3000) { has_space=1; continue; }
        if(c>='A'&&c<='Z') { ++letters; continue; }
        if(c>='a'&&c<='z') { ++letters; ++lower; continue; }
    }
    if(has_space) return 1;
    if(letters && !lower) return 1;
    return in_image(s);
}
static int parse_addr_key(const WCHAR *key,uint32_t *rva) {
    if(key[0]!='@'||key[1]!='@'||key[2]!='R'||key[3]!='V'||key[4]!='A'||key[5]!=':') return 0;
    uint32_t v=0;int n=0;
    for(const WCHAR *p=key+6;*p;++p,++n) {
        WCHAR c=*p;uint32_t d;
        if(c>='0'&&c<='9') d=(uint32_t)(c-'0');
        else if(c>='A'&&c<='F') d=(uint32_t)(c-'A'+10);
        else if(c>='a'&&c<='f') d=(uint32_t)(c-'a'+10);
        else return 0;
        if(n>=8) return 0;
        v=(v<<4)|d;
    }
    if(!n) return 0;
    *rva=v;
    return 1;
}
static int addr_push(uint32_t rva,const WCHAR *value) {
    if(addr_count==addr_cap) {
        uint32_t cap=addr_cap?addr_cap*2u:32u;
        AddrEntry *grown=addr_table
            ? (AddrEntry *)HeapReAlloc(GetProcessHeap(),0,addr_table,(SIZE_T)cap*sizeof(AddrEntry))
            : (AddrEntry *)HeapAlloc(GetProcessHeap(),0,(SIZE_T)cap*sizeof(AddrEntry));
        if(!grown) return 0;
        addr_table=grown;addr_cap=cap;
    }
    uint32_t i=addr_count++;
    while(i>0&&addr_table[i-1].rva>rva) { addr_table[i]=addr_table[i-1]; --i; }
    addr_table[i].rva=rva;addr_table[i].value=value;
    return 1;
}
static const WCHAR *addr_lookup(uint32_t rva) {
    uint32_t lo=0,hi=addr_count;
    while(lo<hi) {
        uint32_t mid=lo+((hi-lo)>>1);
        if(addr_table[mid].rva==rva) return addr_table[mid].value;
        if(addr_table[mid].rva<rva) lo=mid+1u; else hi=mid;
    }
    return NULL;
}
static int parse_skip_key(const WCHAR *key,uint32_t *rva) {
    if(key[0]!='@'||key[1]!='@'||key[2]!='S'||key[3]!='K'||key[4]!='I'||key[5]!='P'||key[6]!=':') return 0;
    uint32_t v=0;int n=0;
    for(const WCHAR *p=key+7;*p;++p,++n) {
        WCHAR c=*p;uint32_t d;
        if(c>='0'&&c<='9') d=(uint32_t)(c-'0');
        else if(c>='A'&&c<='F') d=(uint32_t)(c-'A'+10);
        else if(c>='a'&&c<='f') d=(uint32_t)(c-'a'+10);
        else return 0;
        if(n>=8) return 0;
        v=(v<<4)|d;
    }
    if(!n) return 0;
    *rva=v;
    return 1;
}
static int skip_lookup(uint32_t rva) {
    uint32_t lo=0,hi=skip_count;
    while(lo<hi) {
        uint32_t mid=lo+((hi-lo)>>1);
        if(skip_table[mid]==rva) return 1;
        if(skip_table[mid]<rva) lo=mid+1u; else hi=mid;
    }
    return 0;
}
static int skip_push(uint32_t rva) {
    if(skip_lookup(rva)) return 1;
    if(skip_count==skip_cap) {
        uint32_t cap=skip_cap?skip_cap*2u:16u;
        uint32_t *grown=skip_table
            ? (uint32_t *)HeapReAlloc(GetProcessHeap(),0,skip_table,(SIZE_T)cap*sizeof(uint32_t))
            : (uint32_t *)HeapAlloc(GetProcessHeap(),0,(SIZE_T)cap*sizeof(uint32_t));
        if(!grown) return 0;
        skip_table=grown;skip_cap=cap;
    }
    uint32_t i=skip_count++;
    while(i>0&&skip_table[i-1]>rva) { skip_table[i]=skip_table[i-1]; --i; }
    skip_table[i]=rva;
    return 1;
}
static void log_addr_hit(uint32_t rva,const WCHAR *value) {
    if(InterlockedIncrement(&addr_logged)>40) return;
    char msg[96],*p=msg,*end=msg+sizeof(msg)-3;
    const char *head="ADDR override: rva=";
    while(*head&&p<end)*p++=*head++;
    append_hex(&p,end,(unsigned long)rva);
    const char *tail=" out=";
    while(*tail&&p<end)*p++=*tail++;
    int zh=0;
    if(value) for(const WCHAR *s=value;*s;++s) if(*s>=0x2e80){zh=1;break;}
    *p++=zh?'z':'e';*p++=zh?'h':'n';
    *p++='\r';*p++='\n';*p=0;
    log_line(msg);
}
static void log_norm_block(const WCHAR *source) {
    if(InterlockedIncrement(&blocked_logged)>120) return;
    char msg[160],*p=msg,*end=msg+sizeof(msg)-3;
    const char *head="NORM blocked (kept verbatim): src=\"";
    while(*head&&p<end)*p++=*head++;
    for(const WCHAR *s=source;*s&&p<end;++s) *p++=(*s>=32&&*s<127)?(char)*s:'?';
    *p++='"';*p++='\r';*p++='\n';*p=0;
    log_line(msg);
}
/* ---------- 诊断用 trace（默认关闭，只在 mod\\logs\\trace.on 存在时开启） ----------
   用途：判断某个窗口「根本没向引擎请求文本」（=列表数据为空，与汉化无关）还是
   「请求了却没画出来」（=绘制/字体层）。开启后记录去重后的源串：它在主模块镜像
   内就记 RVA（可直接对回字面量），堆上的运行期串记 heap；同时记命中方式与输出
   语言。上限 100000 条（去重后计数），避免日志失控；trace.on 不存在时一次文件探测即永久关闭。 */
static LONG trace_state=-1;         /* -1 未探测，0 关闭，1 开启 */
static LONG passthru_state=-1;      /* 同上：logs\passthru.on 存在时一律返回原文 */
static LONG trace_lines;
static uint32_t *trace_seen;
static void *g_call_site;   /* lookup_hook 的调用点返回地址：用来把 TRACE 行钉到引擎的具体代码位置 */
static BYTE *g_text_lo, *g_text_hi;     /* .text 区间：栈上回扫时用来判定「像返回地址」 */
static ULONG_PTR g_stk[3];              /* 调用栈上抓到的 3 个 .text 内地址（引擎侧调用者） */
static int g_stk_n;
static const uint32_t trace_seen_mask=262143u;   /* 2^18-1：容量必须远大于条数上限，否则线性探测会填满死循环 */
static int trace_enabled(void) {
    if(trace_state>=0) return (int)trace_state;
    WCHAR path[MAX_PATH];
    path_for(path,L"\\logs\\trace.on");
    HANDLE h=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    int on=0;
    if(h!=INVALID_HANDLE_VALUE) { CloseHandle(h); on=1; }
    if(on) {
        trace_seen=(uint32_t *)HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,(trace_seen_mask+1u)*sizeof(uint32_t));
        if(!trace_seen) on=0;
        else log_line("TRACE enabled: mod\\logs\\trace.on found; cap 100000 distinct lookups\r\n");
    }
    trace_state=on;
    return on;
}
/* 诊断开关：mod\logs\passthru.on 存在时 translate() 一律返回原文（界面等于英文版），
   用来 A/B 判断某个窗口的异常到底来自翻译本身，还是字体/布局/引擎。
   这里每 PASSTHRU_RECHECK_MS 重新探测一次文件，于是**游戏运行中**建/删 passthru.on
   就能切中英，不必重启进程：一次会话先跑中文（过回合、导出），再建 passthru.on、
   重新载入同一个存档、再跑一遍，即得同回合的英文原版日志与导出。
   注意：切换只影响之后的查表；已经缓存进对象的译文不会自己变回英文，
   所以要拿到纯英文对象，必须在切换之后重新载入存档/剧本。 */
#define PASSTHRU_RECHECK_MS 500u
static int passthru_on(void) {
    static DWORD checked_at=0;
    static LONG announced=-1;
    DWORD now=GetTickCount();
    if(passthru_state>=0&&(DWORD)(now-checked_at)<PASSTHRU_RECHECK_MS) return (int)passthru_state;
    checked_at=now;
    WCHAR path[MAX_PATH];
    path_for(path,L"\\logs\\passthru.on");
    HANDLE h=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    int on=0;
    if(h!=INVALID_HANDLE_VALUE) { CloseHandle(h); on=1; }
    if(on!=announced) {
        if(on) log_line("PASSTHRU enabled: mod\\logs\\passthru.on found; all lookups return the original text\r\n");
        else if(announced!=0) log_line("PASSTHRU disabled: mod\\logs\\passthru.on removed; translations active again\r\n");
        announced=on;
    }
    passthru_state=on;
    return on;
}
/* UTF-8 写日志：源串里的中文必须能读出来，否则只能看到一串 '?'。 */
static char *append_utf8(char *p,char *end,const WCHAR *s,int maxchars) {
    char tmp[256];
    int n=0;
    while(s[n]&&n<maxchars) ++n;
    int bytes=WideCharToMultiByte(CP_UTF8,0,s,n,tmp,(int)sizeof(tmp)-1,NULL,NULL);
    if(bytes<0) bytes=0;
    if(bytes>(int)sizeof(tmp)-1) bytes=(int)sizeof(tmp)-1;
    tmp[bytes]=0;   /* WideCharToMultiByte 传长度时不写结尾 NUL，漏掉这句会让回读 tmp[bytes] 得到栈上脏字节 */
    while(bytes>0 && ((unsigned char)tmp[bytes-1]&0xC0)==0xC0) --bytes;   /* 末尾若是多字节首字节，说明这个字被截断，退回 */
    for(int i=0;i<bytes&&p<end;++i) *p++=tmp[i];
    return p;
}
static int same_text(const WCHAR *a,const WCHAR *b) {
    if(a==b) return 1;
    if(!a||!b) return 0;
    while(*a&&*b) { if(*a!=*b) return 0; ++a;++b; }
    return *a==*b;
}
static void trace_lookup(const WCHAR *source,const WCHAR *out,const char *how) {
    if(!trace_enabled()) return;
    uint32_t h=hash_string(source)|1u;
    uint32_t slot=h&trace_seen_mask;
    while(trace_seen[slot] && trace_seen[slot]!=h) slot=(slot+1u)&trace_seen_mask;
    if(trace_seen[slot]==h) return;
    trace_seen[slot]=h;
    LONG tn=InterlockedIncrement(&trace_lines);
    if(tn==100001L) log_line("TRACE cap reached (100000 distinct lookups); further lookups are not logged\r\n");
    if(tn>100000L) return;
    char msg[640],*p=msg,*end=msg+sizeof(msg)-4;
    const char *head="TRACE ";
    while(*head&&p<end)*p++=*head++;
    ULONG_PTR off=(ULONG_PTR)(image_base?(ULONG_PTR)source-(ULONG_PTR)image_base:0);
    if(image_base&&image_size&&off<image_size) {
        const char *k="rva=";while(*k&&p<end)*p++=*k++;
        append_hex(&p,end,(unsigned long)off);
    } else {
        const char *k="heap";while(*k&&p<end)*p++=*k++;
    }
    if(image_base&&image_size) {
        ULONG_PTR site=(ULONG_PTR)g_call_site;
        ULONG_PTR sbase=(ULONG_PTR)image_base;
        if(site>sbase && site-sbase<image_size) {
            const char *k=" site=";while(*k&&p<end)*p++=*k++;
            append_hex(&p,end,(unsigned long)(site-sbase));
        }
    }
    if(g_stk_n) {
        const char *k=" stk=";while(*k&&p<end)*p++=*k++;
        for(int i=0;i<g_stk_n&&p<end;++i) {
            if(i) *p++=',';
            append_hex(&p,end,(unsigned long)(g_stk[i]-(ULONG_PTR)image_base));
        }
    }
    *p++=' ';
    while(*how&&p<end)*p++=*how++;
    *p++=' ';
    int zh=0;
    if(out) for(const WCHAR *s=out;*s;++s) if(*s>=0x2e80){zh=1;break;}
    *p++=zh?'z':'e';*p++=zh?'h':'n';
    const char *q=" \"";while(*q&&p<end)*p++=*q++;
    p=append_utf8(p,end-2,source,60);
    *p++='"';
    if(out && !same_text(out,source)) {
        const char *r=" -> \"";while(*r&&p<end)*p++=*r++;
        p=append_utf8(p,end-2,out,60);
        *p++='"';
    }
    *p++='\r';*p++='\n';*p=0;
    log_line(msg);
}
/* ---------- 组合行（引擎先把 %d 拼进串里，再来查表） ----------
   trace 里能直接看到运行期串 "Assigned Air Directives 31 (15) / MAX 32"、
   "Auto  ( mission 169 / escort 224 )"：数字已经格式化进字符串，整串再送进来，
   所以任何带 %d 的词典键都不可能精确命中。这里按模式取数、用中文模板重排。 */
typedef struct {const WCHAR *pat;const WCHAR *zh;} FmtRule;
static const FmtRule fmt_rules[]={
    {L"Assigned Air Directives %d (%d) / MAX %d",L"已分配空中指令 %d (%d) / 上限 %d"},
    {L"Auto ( mission %d / escort %d )",L"自动（任务 %d / 护航 %d）"},
};
static int fmt_match(const WCHAR *s,const WCHAR *p,int *vals,int maxv,int *nvals) {
    int n=0;
    while(*p) {
        if(p[0]=='%'&&p[1]=='d') {
            int v=0,neg=0,digits=0;
            p+=2;
            while(*s==' ') ++s;
            if(*s=='-') { neg=1;++s; } else if(*s=='+') ++s;
            while(*s>='0'&&*s<='9') { v=v*10+(*s-'0'); ++s; ++digits; }
            if(!digits||n>=maxv) return 0;
            vals[n++]=neg?-v:v;
            continue;
        }
        if(*p==' ') {                     /* 模板里一个空格 = 源串里一个或多个 */
            if(*s!=' ') return 0;
            while(*s==' ') ++s;
            while(*p==' ') ++p;
            continue;
        }
        if(*s!=*p) return 0;
        ++s;++p;
    }
    if(*s) return 0;
    *nvals=n;
    return 1;
}
static const WCHAR *fmt_apply(const WCHAR *zh,const int *vals,int nvals) {
    static WCHAR ring[4][160];
    static LONG slot;
    WCHAR *out=ring[(unsigned)InterlockedIncrement(&slot)&3u];
    WCHAR *o=out,*end=out+158;
    const WCHAR *p=zh;
    int i=0;
    while(*p&&o<end) {
        if(p[0]=='%'&&p[1]=='d') {
            WCHAR tmp[12]; int len=0;
            int v=(i<nvals)?vals[i++]:0;
            unsigned a;
            if(v<0) { *o++='-'; a=(unsigned)(-(v+1))+1u; } else a=(unsigned)v;
            do { tmp[len++]=(WCHAR)('0'+(a%10u)); a/=10u; } while(a&&len<11);
            while(len) *o++=tmp[--len];
            p+=2;
            continue;
        }
        *o++=*p++;
    }
    *o=0;
    return out;
}
/* ---------- 诊断：逐键旁路（mod\\logs\\bypass.txt，一行一个键，# 开头注释） ----------
   用来二分「到底哪条译文让引擎算空了列表」：列进文件的键在查表时原样返回，
   其余照常翻译。没有这个文件时零开销、零分配。 */
static Entry *bypass_table;
static uint32_t bypass_mask,bypass_count;
static WCHAR **bypass_prefixes;
static uint32_t bypass_prefix_count;
/* 前缀（bypass.txt 里以 * 结尾的行）——用于一次放行一整族键，例如 Luftflotte* */
static int prefix_match(const WCHAR *s,const WCHAR *p) {
    uint32_t i=0;
    for(;p[i];++i) if(s[i]!=p[i]) return 0;
    return 1;
}
/* ---------- 常驻守卫：航空队/航空军名称保持原文 ----------
   实测（native.log 2026-11-19）：引擎在载入场景时就把 Air HQ 的显示名查表缓存进
   对象，而「可用航空作战群」面板做筛选时另一侧用的是数据层原名；只要这一族名字
   被译成中文，两侧永不相等，列表在取文字之前就被判成 0 项（界面只剩标题）。
   把当时实测有效的 Luftflotte ／ Luftwaffe ／ Flieger 前缀从 logs\bypass.txt 固化
   到这里；带兵种后缀的词（Luftwaffe Field Division 等）仍照常翻译。 */
static int w_prefix(const WCHAR *s,const WCHAR *p) {
    uint32_t i=0;
    for(;p[i];++i) if(s[i]!=p[i]) return 0;
    return 1;
}
static int w_has(const WCHAR *s,const WCHAR *n) {
    for(;*s;++s) {
        const WCHAR *a=s,*b=n;
        while(*a&&*b&&*a==*b) { ++a;++b; }
        if(!*b) return 1;
    }
    return 0;
}
static int name_guard(const WCHAR *s) {
    static const WCHAR *pfx[]={L"Luftflotte",L"Luftwaffe",L"Flieger"};
    static const WCHAR *skip[]={L"Field",L"Flak",L"Jaeger",L"Fallschirm",
        L"Battalion",L"Regiment",L"Division",L"Company",L"Battery",L"Abteilung"};
    unsigned k; int hit=0;
    for(k=0;k<sizeof(pfx)/sizeof(pfx[0]);++k) if(w_prefix(s,pfx[k])) { hit=1; break; }
    if(!hit) return 0;
    for(k=0;k<sizeof(skip)/sizeof(skip[0]);++k) if(w_has(s,skip[k])) return 0;
    return 1;
}
/* ---------- 载入期名字窗口：场景数据载入时，名字一律交回源指针 ----------
   实测（native.log 2026-11-19，8 份日志全部一致）：每次载入剧本，紧跟
   GenData\w_weather.dat 的两条查表之后，就是连续 65 条 Air HQ / AOG 名字查表，
   直到界面串「5 LockIn gGameOption IN」为止。这些名字被引擎当成对象标识缓存进
   单位对象；只要查表返回的不是调用方自己的指针（词典值、词典里的英文副本都算
   另一个名字），「可用航空作战群」在取行文字之前就被筛成 0 项。
   v1.10.1 的 name_guard 只保住了 Luftflotte/Luftwaffe/Flieger 三族，其余名字
   （LW Kdo East、PVO、1st Air Army…）在别的剧本里仍然为空，就是这个窗口没盖住。
   窗口只在看到 w_weather.dat 之后打开，遇到 LockIn 或查满 200 次即关闭。 */
static int load_window=0;
/* 载入期「HQ 名合成」窗口（v1.10.9）。实测（native.log 2026-11-23，Drama 会话
   47764-47794）：引擎在载入末尾用格式串 "%s %s"（RVA 0x55d1b4）拼 Air HQ 显示名，
   拼装前逐个查表 Name（"Hungarian"/"5th"/"17th"）与兵种词（"Air Command"/"Air Army"）。
   这些分片一旦被译成中文，拼出来的名字就与数据层（.scn/CSV）里的英文字串不等，
   「可用航空作战群」面板在取行文字之前就被筛成 0 项——v1.10.7 的 200 次窗口在
   Drama 上被地图标签、工厂名等调用提前耗光（实测 47378 起 Leningrad 已译回中文），
   根本没盖到 47764 这一批。这里改成「看到拼装格式串才开窗、只认名字型串、窗口很窄」，
   地图标签在拼装之前就已查完（47377-47390），不受影响。 */
static int load_phase=0, hq_window=0;
static DWORD load_start=0;
static int name_like(const WCHAR *s) {
    int n=0;
    for(;*s;++s) {
        WCHAR c=*s;
        if(++n>72) return 0;
        if(c<32||c=='%'||c=='{'||c=='}'||c=='"'||c==':'||c=='\\'||c=='/'||c=='|'||c=='=') return 0;
    }
    return n>0;
}
/* 实验：把译文直接写回调用方的缓冲区（指针不变）。航队名被引擎当作名字对象，
   交回词典池里的副本会让「可用航空作战群」筛选对不上；原地改写既不换指针、
   又能显示中文。中文串比英文短（第4航空队 5 字 vs Luftflotte 4 12 字），
   写回不会越过原来的 NUL。开关 mod\logs\inplace.on，只探测一次。 */
static int inplace_state=-1;
static int inplace_on(void) {
    if(inplace_state>=0) return (int)inplace_state;
    WCHAR path[MAX_PATH];
    path_for(path,L"\\logs\\inplace.on");
    HANDLE h=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    int on=0;
    if(h!=INVALID_HANDLE_VALUE) { CloseHandle(h); on=1; }
    if(on) log_line("INPLACE enabled: mod\\logs\\inplace.on found; air fleet names are rewritten in the caller's buffer\r\n");
    inplace_state=on;
    return on;
}
static uint32_t w_len(const WCHAR *s) { uint32_t n=0; while(s[n]) ++n; return n; }
static int writable_buffer(const void *p) {
    MEMORY_BASIC_INFORMATION mbi;
    if(!VirtualQuery(p,&mbi,sizeof(mbi))) return 0;
    DWORD pr=mbi.Protect & 0xFFu;
    return pr==PAGE_READWRITE||pr==PAGE_WRITECOPY||pr==PAGE_EXECUTE_READWRITE||pr==PAGE_EXECUTE_WRITECOPY;
}
static const WCHAR *exact_value(const WCHAR *source) {
    if(!table) return NULL;
    uint32_t hash=hash_string(source),i=hash&table_mask;
    while(table[i].key) {
        if(table[i].hash==hash && equal_string(source,table[i].key)) return table[i].value;
        i=(i+1)&table_mask;
    }
    return NULL;
}
static int inplace_name(const WCHAR *source) {
    const WCHAR *v=exact_value(source);
    if(!v) return 0;
    uint32_t vs=w_len(v),ss=w_len(source);
    if(vs==0||vs>ss) return 0;
    if(equal_string(v,source)) return 0;   /* 词典里本来就是原文，不必改写 */
    if(in_image(source)||!writable_buffer(source)) return 0;
    WCHAR *dst=(WCHAR *)source;
    uint32_t k;
    for(k=0;k<=vs;++k) dst[k]=v[k];
    return 1;
}
static int bypass_lookup(const WCHAR *s) {
    if(bypass_table&&bypass_count) {
        uint32_t h=hash_string(s),i=h&bypass_mask;
        while(bypass_table[i].key) {
            if(bypass_table[i].hash==h && equal_string(bypass_table[i].key,s)) return 1;
            i=(i+1)&bypass_mask;
        }
    }
    if(bypass_prefixes) {
        for(uint32_t k=0;k<bypass_prefix_count;++k)
            if(prefix_match(s,bypass_prefixes[k])) return 1;
    }
    return 0;
}
/* 多段旁路：bypass.txt 里用单独一行 --- 分段；每次面板打开（引擎查
   'available air operational groups'）自动切到下一段，一次运行可试多组候选。
   段 0 恒为空段（=不作任何旁路）。 */
typedef struct { Entry *tab; uint32_t mask,count; WCHAR **pre; uint32_t pcount; } BypassSet;
static BypassSet bsets[16];
static uint32_t bset_count,bset_cur;
static DWORD bypass_last_switch;
static char *put_uint(char *p,unsigned long v) {
    char tmp[12];int len=0;
    do{tmp[len++]=(char)('0'+v%10u);v/=10u;}while(v&&len<11);
    while(len)*p++=tmp[--len];
    return p;
}
static void parse_bypass_section(const char *b,const char *e) {
    if(bset_count>=16) return;
    size_t size=(size_t)(e-b);
    if(size==0) return;
    uint32_t cap=8; while(cap<(size/2u)+8u) cap<<=1;
    Entry *tab=(Entry *)HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,cap*sizeof(Entry));
    WCHAR **pre=(WCHAR **)HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,cap*sizeof(WCHAR *));
    WCHAR *pool=(WCHAR *)HeapAlloc(GetProcessHeap(),0,(size+2u)*sizeof(WCHAR));
    if(!tab||!pre||!pool) { if(tab)HeapFree(GetProcessHeap(),0,tab); if(pre)HeapFree(GetProcessHeap(),0,pre); if(pool)HeapFree(GetProcessHeap(),0,pool); return; }
    uint32_t used=0,count=0,pcount=0;
    const char *line=b;
    while(line<e) {
        const char *end=line;
        while(end<e && *end!='\n') ++end;
        const char *stop=end;
        while(stop>line && (stop[-1]=='\r'||stop[-1]==' '||stop[-1]=='\t')) --stop;
        while(line<stop && (*line==' '||*line=='\t')) ++line;
        int is_sep=(stop-line>=3 && line[0]=='-'&&line[1]=='-'&&line[2]=='-');
        if(line<stop && *line!='#' && !is_sep) {
            uint32_t n=(uint32_t)(stop-line);
            int is_prefix=(n>0 && line[n-1]=='*');
            if(is_prefix) --n;
            WCHAR *key=pool+used;
            for(uint32_t k=0;k<n;++k) key[k]=(WCHAR)(unsigned char)line[k];   /* 只支持 ASCII 键，够诊断用 */
            key[n]=0; used+=n+1u;
            if(is_prefix) { if(n) pre[pcount++]=key; }
            else {
                uint32_t h=hash_string(key),slot=h&(cap-1u);
                while(tab[slot].key) slot=(slot+1u)&(cap-1u);
                tab[slot].key=key;tab[slot].value=key;tab[slot].hash=h;
                ++count;
            }
        }
        line=end+1;
    }
    if(!count && !pcount) { HeapFree(GetProcessHeap(),0,tab); HeapFree(GetProcessHeap(),0,pre); HeapFree(GetProcessHeap(),0,pool); return; }
    BypassSet *s=&bsets[bset_count++];
    s->tab=count?tab:NULL;s->mask=cap-1u;s->count=count;
    if(!count) HeapFree(GetProcessHeap(),0,tab);
    if(pcount) { s->pre=pre; s->pcount=pcount; } else { s->pre=NULL; s->pcount=0; HeapFree(GetProcessHeap(),0,pre); }
}
static void apply_bypass_set(uint32_t idx) {
    if(idx>=bset_count) idx=0;
    bset_cur=idx;
    bypass_table=bsets[idx].tab;bypass_mask=bsets[idx].mask;bypass_count=bsets[idx].count;
    bypass_prefixes=bsets[idx].pre;bypass_prefix_count=bsets[idx].pcount;
}
static void log_bypass_set(void) {
    char msg[96];char *p=msg,*e=msg+sizeof(msg)-3;
    const char *h="bypass set: "; while(*h&&p<e)*p++=*h++;
    p=put_uint(p,bset_cur);
    h=" (keys "; while(*h&&p<e)*p++=*h++;
    p=put_uint(p,bypass_count);
    h=", prefixes "; while(*h&&p<e)*p++=*h++;
    p=put_uint(p,bypass_prefix_count);
    *p++=')';*p++='\r';*p++='\n';*p=0;
    log_line(msg);
}
static void load_bypass(void) {
    WCHAR path[MAX_PATH];
    path_for(path,L"\\logs\\bypass.txt");
    HANDLE f=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if(f==INVALID_HANDLE_VALUE) return;
    DWORD size=GetFileSize(f,NULL);
    if(size==0||size>4u*1024u*1024u) { CloseHandle(f); return; }
    char *raw=(char *)HeapAlloc(GetProcessHeap(),0,size+1);
    DWORD got=0;
    int ok=raw && ReadFile(f,raw,size,&got,NULL) && got==size;
    CloseHandle(f);
    if(!ok) { if(raw) HeapFree(GetProcessHeap(),0,raw); return; }
    raw[size]=0;
    bset_count=0;
    parse_bypass_section(raw,raw+size);   /* 整个文件当一段：旁路在进程内固定，改配置必须重启游戏 */
    HeapFree(GetProcessHeap(),0,raw);
    apply_bypass_set(0);
    {
        char msg[48];char *q=msg,*e=msg+sizeof(msg)-3;
        const char *h="bypass sets: "; while(*h&&q<e)*q++=*h++;
        q=put_uint(q,bset_count);
        *q++='\r';*q++='\n';*q=0;log_line(msg);
    }
}
static const WCHAR *fmt_translate(const WCHAR *source) {
    for(unsigned r=0;r<sizeof(fmt_rules)/sizeof(fmt_rules[0]);++r) {
        int vals[4],n=0;
        if(fmt_match(source,fmt_rules[r].pat,vals,4,&n)) return fmt_apply(fmt_rules[r].zh,vals,n);
    }
    return NULL;
}
static const WCHAR *translate(const WCHAR *source) {
    if(!source || !table) return source;
    if(passthru_on()) return source;
    /* 载入期 HQ 名合成窗口（见 load_phase 注释）：拼装用的分片必须原样交回。 */
    if(load_phase) {
        if(w_has(source,L"LockIn")) { load_phase=0; hq_window=0; }
        else if(GetTickCount()-load_start<300000u) {
            if(w_has(source,L"%s %s")) hq_window=120;
            if(hq_window>0 && name_like(source)) {
                --hq_window; trace_lookup(source,source,"hq"); return source;
            }
        } else { load_phase=0; hq_window=0; }
    }
    /* 载入期名字窗口（见 load_window 注释）：名字必须原样交回，连中文译文也不行。 */
    if(load_window>0) {
        if(w_has(source,L"LockIn")) load_window=0;
        else if(--load_window>0 && name_like(source)) {
            trace_lookup(source,source,"load"); return source;
        }
    } else if(w_has(source,L"w_weather.dat")) { load_window=200; load_phase=1; load_start=GetTickCount(); }
    if(name_guard(source)) {
        if(inplace_on()) {
            WCHAR before[80];uint32_t k=0;
            while(source[k]&&k<79) { before[k]=source[k];++k; }
            before[k]=0;
            if(inplace_name(source)) { trace_lookup(before,source,"inplace"); return source; }
        }
        trace_lookup(source,source,"guard"); return source;
    }
    /* 旁路是「整个进程固定」的：实测引擎在载入场景时就把字符串缓存进对象了，
       面板打开时才放行已经来不及，所以这里不再按面板切换。 */
    if(skip_count && image_base && image_size) {
        ULONG_PTR soff=(ULONG_PTR)source-(ULONG_PTR)image_base;
        if(soff<image_size && skip_lookup((uint32_t)soff)) { trace_lookup(source,source,"skip"); return source; }
    }
    if((bypass_count||bypass_prefix_count) && bypass_lookup(source)) { trace_lookup(source,source,"bypass"); return source; }
    if(addr_count && image_base && image_size) {
        ULONG_PTR off=(ULONG_PTR)source-(ULONG_PTR)image_base;
        if(off<image_size) {
            const WCHAR *hit=addr_lookup((uint32_t)off);
            if(hit) { log_addr_hit((uint32_t)off,hit); trace_lookup(source,hit,"addr"); return hit; }
        }
    }
    WCHAR norm[256];
    int have_norm=normalize_key(source,norm,256);
    uint32_t hash=hash_string(source),i=hash&table_mask;
    const WCHAR *value=NULL;
    int exact_hit=0;
    while(table[i].key) {
        if(table[i].hash==hash && equal_string(source,table[i].key)) { value=table[i].value; exact_hit=1; break; }
        i=(i+1)&table_mask;
    }
    if(!value && norm_table && have_norm) {
        if(norm_allowed(source)) value=norm_lookup(norm);
        else {
            const WCHAR *would=norm_lookup(norm);
            if(would && !equal_string(would,source)) log_norm_block(source);
        }
    }
    /* 词典值就是原文（英文钉死条目，例如 AOG 名与 605 条航空队名）：交回调用方
       源指针，而不是词典池里的副本。两者文本相同、指针不同，引擎认后者是另一个
       名字——v1.9.21「恒等钉死」导致列表为空就是这个原因。显示文本一个字都不变。 */
    if(value && equal_string(value,source)) { trace_lookup(source,source,"id"); return source; }
    /* 组合行：数字已拼进串里，词典精确键命中不了，按模式重排。 */
    if(!value) {
        const WCHAR *built=fmt_translate(source);
        if(built) { trace_lookup(source,built,"fmt"); return built; }
    }
    /* 探针：命中与未命中都记录源串、命中方式与来源栈。 */
    if(have_norm) probe_map_label(norm,source,exact_hit,value);
    trace_lookup(source,value?value:source,value?(exact_hit?"exact":"norm"):"none");
    if(value) {
        if(InterlockedIncrement(&hits)==1)log_line("first translation lookup succeeded\r\n");
        return value;
    }
    return source;
}
static const WCHAR *__attribute__((thiscall)) lookup_hook(void *self,const WCHAR *source,int flag) {
    g_call_site=__builtin_return_address(0);
    /* 钩住的 2 个点只是「查表包装函数」的调用点，真正想知道的是面板代码。
       这里从参数地址往上扫 160 个字，挑出落在本模块 .text 里的返回地址，
       最多记 3 个，写进 TRACE 行（stk=a,b,c）。 */
    g_stk_n=0;
    if(g_text_lo&&g_text_hi&&trace_enabled()) {
        ULONG_PTR lo=(ULONG_PTR)g_text_lo, hi=(ULONG_PTR)g_text_hi;
        ULONG_PTR *sp=(ULONG_PTR *)((ULONG_PTR)&flag);
        for(int i=0;i<160 && g_stk_n<3;++i) {
            ULONG_PTR v=sp[i];
            if(v<=lo||v>=hi) continue;
            int dup=0;
            for(int k=0;k<g_stk_n;++k) if(g_stk[k]==v) dup=1;
            if(!dup) g_stk[g_stk_n++]=v;
        }
    }
    /* 记录「谁调用了格式化函数」：EBP 链只走一层，不依赖游戏镜像的 unwind 信息。 */
    void *ebp=__builtin_frame_address(0);
    if(ebp) {
        unsigned long *frame=(unsigned long *)ebp;
        if(!g_ret_into_formatter) g_ret_into_formatter=frame[1];
        void *caller=(void *)frame[0];
        if(!g_ret_formatter_caller && caller) g_ret_formatter_caller=((unsigned long *)caller)[1];
    }
    return translate(original_lookup(self,source,flag));
}
static int expected_call(BYTE *site,BYTE *target) {
    return site[0]==0xe8 && site+5+(int32_t)u32(site+1)==target;
}
static int text_section(BYTE *base,BYTE **text,DWORD *size);
static int patch_sites(BYTE **sites,int count,BYTE *target,BYTE *replacement);

/* The name table is generated offline from scenario Units/OBs and all four
   language dictionaries. A missing or invalid table only disables crests. */
static int load_crest_map(void) {
    WCHAR path[MAX_PATH]; DWORD read=0;
    path_for(path,L"\\payload\\crest_names.bin");
    HANDLE file=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if(file==INVALID_HANDLE_VALUE) { log_line("crest map: unavailable; crest hook disabled\r\n"); return 0; }
    DWORD size=GetFileSize(file,NULL);
    if(size<12 || size>16u*1024u*1024u) { CloseHandle(file); log_line("crest map: invalid size; crest hook disabled\r\n"); return 0; }
    BYTE *data=HeapAlloc(GetProcessHeap(),0,size);
    if(!data) { CloseHandle(file); return 0; }
    int ok=ReadFile(file,data,size,&read,NULL)&&read==size;
    CloseHandle(file);
    if(!ok || data[0]!='W'||data[1]!='2'||data[2]!='C'||data[3]!='N'||data[4]!='C'||data[5]!='R'||data[6]!='1'||data[7]!=0) goto bad;
    crest_count=u32(data+8);
    if(!crest_count || crest_count>50000u) goto bad;
    uint32_t capacity=1; while(capacity<crest_count*2u) capacity<<=1;
    crest_mask=capacity-1;
    crest_table=HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,capacity*sizeof(Entry));
    BYTE *pool2=HeapAlloc(GetProcessHeap(),0,size+crest_count*4u);
    if(!crest_table || !pool2) { if(pool2)HeapFree(GetProcessHeap(),0,pool2); goto bad; }
    DWORD offset=12,used=0;
    for(uint32_t i=0;i<crest_count;++i) {
        if(offset>size-8) { HeapFree(GetProcessHeap(),0,pool2); goto bad; }
        uint32_t a=u32(data+offset),b=u32(data+offset+4); offset+=8;
        if(!a||!b||a>512u||b>512u||(a+b)*2u>size-offset) { HeapFree(GetProcessHeap(),0,pool2); goto bad; }
        WCHAR *key=(WCHAR *)(pool2+used); copy_bytes(key,data+offset,a*2u); key[a]=0; used+=(a+1)*2u; offset+=a*2u;
        WCHAR *value=(WCHAR *)(pool2+used); copy_bytes(value,data+offset,b*2u); value[b]=0; used+=(b+1)*2u; offset+=b*2u;
        uint32_t hash=hash_string(key),index=hash&crest_mask;
        while(crest_table[index].key) index=(index+1)&crest_mask;
        crest_table[index].key=key; crest_table[index].value=value; crest_table[index].hash=hash;
    }
    if(offset!=size) { HeapFree(GetProcessHeap(),0,pool2); goto bad; }
    HeapFree(GetProcessHeap(),0,data);
    return 1;
bad:
    if(crest_table) { HeapFree(GetProcessHeap(),0,crest_table); crest_table=NULL; }
    crest_count=0; HeapFree(GetProcessHeap(),0,data);
    log_line("crest map: invalid; crest hook disabled\r\n");
    return 0;
}

static const WCHAR *crest_lookup(const WCHAR *stem) {
    if(!crest_table || !stem) return NULL;
    uint32_t hash=hash_string(stem),index=hash&crest_mask;
    while(crest_table[index].key) {
        if(crest_table[index].hash==hash && equal_string(crest_table[index].key,stem)) return crest_table[index].value;
        index=(index+1)&crest_mask;
    }
    return NULL;
}

/* Dat\Art\Sym 的 21 个国码目录。引擎把 //Sym//<国码>//<名>.tga 里的国码当普通
   字符串查表（native.log："SU" -> "苏联"、"IT" -> "意大利"），目录名一旦变中文，师徽
   与空军符号就必然打不开——苏军师徽只在 SU 目录下（17 个坦克军/机械化军），所以
   德军有徽、苏军没有。这里用词典本身把中文国名反推回国码，不写死任何中文。 */
static const WCHAR *nation_codes[]={L"GE",L"US",L"BR",L"IT",L"FF",L"CA",L"SU",L"IN",
    L"PO",L"SA",L"HU",L"NZ",L"SL",L"BZ",L"BE",L"AS",L"RU",L"CZ",L"GR",L"CN",L"NL",
    L"FI",L"NW"};
#define NATION_COUNT (int)(sizeof(nation_codes)/sizeof(nation_codes[0]))
static const WCHAR *nation_code_for(const WCHAR *seg,int n) {
    WCHAR tmp[16];
    if(n<=0||n>=16) return NULL;
    for(int i=0;i<n;++i) tmp[i]=seg[i];
    tmp[n]=0;
    for(int k=0;k<NATION_COUNT;++k) if(equal_string(tmp,nation_codes[k])) return nation_codes[k];
    for(int k=0;k<NATION_COUNT;++k) {
        const WCHAR *v=exact_value(nation_codes[k]);
        if(v && !equal_string(v,nation_codes[k]) && equal_string(v,tmp)) return nation_codes[k];
    }
    return NULL;
}
/* 词干里还带着被译过的国名（实测 //AirSym//苏联//苏联_air_default.tga），把
   中文国名换回国码。其余部分原样保留。 */
static int stem_with_code(WCHAR *out,int cap,const WCHAR *stem,const WCHAR *local,const WCHAR *code) {
    int o=0, n=lstrlenW(local);
    for(int i=0;stem[i];) {
        int hit=(code && n>0);
        if(hit) for(int k=0;k<n;++k) if(stem[i+k]!=local[k]) { hit=0; break; }
        if(hit) {
            for(int k=0;code[k];++k) { if(o>=cap-1) return 0; out[o++]=code[k]; }
            i+=n;
        } else {
            if(o>=cap-1) return 0;
            out[o++]=stem[i++];
        }
    }
    if(o>=cap) return 0;
    out[o]=0;
    return 1;
}

static const WCHAR *restore_crest(const WCHAR *path,WCHAR *buf,int cap) {
    static const WCHAR sym[]=L"//Sym//";
    static const WCHAR air[]=L"//AirSym//";
    if(!path) return path;
    int pre;
    if(w_prefix(path,sym)) pre=7;
    else if(w_prefix(path,air)) pre=11;
    else return path;
    int len=lstrlenW(path);
    if(len<pre+7 || len>=cap) return path;
    int nat_end=pre;
    while(nat_end<len && path[nat_end]!='/') ++nat_end;
    if(nat_end==pre || nat_end>=len-5) return path;
    int start=nat_end;
    while(start<len && path[start]=='/') ++start;
    int end=len-4;
    if(end<=start) return path;
    WCHAR stem[512]; int n=end-start;
    if(n<=0 || n>=512) return path;
    for(int i=0;i<n;++i) stem[i]=path[start+i];
    stem[n]=0;
    const WCHAR *code=nation_code_for(path+pre,nat_end-pre);
    const WCHAR *english=crest_table?crest_lookup(stem):NULL;
    WCHAR fixed[512];
    if(!english) {
        if(!code) return path;
        if(!stem_with_code(fixed,512,stem,path+pre,code)) return path;
        english=fixed;
    }
    int out=0;
    for(int i=0;i<pre;++i) buf[out++]=path[i];
    if(code) { for(int i=0;code[i];++i) buf[out++]=code[i]; }
    else { for(int i=pre;i<nat_end;++i) buf[out++]=path[i]; }
    for(int i=nat_end;i<start;++i) buf[out++]=path[i];
    if(out+lstrlenW(english)+5>=cap) return path;
    for(int i=0;english[i];++i) buf[out++]=english[i];
    for(int i=len-4;i<len;++i) buf[out++]=path[i];
    buf[out]=0;
    if(lstrcmpW(buf,path)!=0) InterlockedIncrement(&crest_fixes);
    return buf;
}

/* 诊断：师徽钩子实际看到的前缀。//AirSym// 是否走同一个调用点，只有运行期才知道，
   开 trace.on 时把不认识的前缀记一行（每种前缀一次，上限 24 种）。 */
static int seen_prefixes=0;
static WCHAR seen[24][16];
static void note_crest_path(const WCHAR *path) {
    if(!path || seen_prefixes>=24) return;
    WCHAR head[16]; int n=0;
    while(n<15 && path[n] && path[n]!=L'/' ) { head[n]=path[n]; ++n; }
    if(n<15 && path[n]==L'/') { head[n]=L'/'; head[n+1]=0; ++n; }
    head[n]=0;
    if(n<3) return;
    for(int i=0;i<seen_prefixes;++i) if(equal_string(seen[i],head)) return;
    { int k=0; while(k<15 && head[k]) { seen[seen_prefixes][k]=head[k]; ++k; } seen[seen_prefixes][k]=0; ++seen_prefixes; }
    char msg[160]; char *q=msg;
    const char *tag="CREST path prefix: "; while(*tag) *q++=*tag++;
    for(int i=0;head[i]&&i<14;++i) *q++=(head[i]<128)?(char)head[i]:'?';
    *q++='\r';*q++='\n';*q=0; log_line(msg);
}

static int __cdecl crest_thunk(const WCHAR *path,void *surface,unsigned color,int a,int b,int c) {
    WCHAR buf[512];
    if(trace_enabled()) note_crest_path(path);
    return original_crest(restore_crest(path,buf,512),surface,color,a,b,c);
}

/* This RVA is the uniquely verified caller of the loader for the two //Sym//
   format strings. Patch only after checking its call target and .text bounds. */
static int install_crest(BYTE *base) {
    BYTE *text=NULL; DWORD size=0;
    if(!text_section(base,&text,&size)) return 0;
    BYTE *site=base+0x3ef56e, *target=base+0x44dc30;
    if(site<text || site+5>text+size || !expected_call(site,target)) {
        log_line("crest hook: verified call site mismatch; hook disabled\r\n"); return 0;
    }
    BYTE *one[1]={site};
    original_crest=(CrestLoad)target;
    if(!patch_sites(one,1,target,(BYTE *)crest_thunk)) {
        log_line("crest hook: single-site patch rejected\r\n"); return 0;
    }
    log_line("READY: single crest call site hooked\r\n");
    return 1;
}

static DWORD WINAPI crest_worker(void *unused) {
    (void)unused;
    if(load_crest_map()) install_crest((BYTE *)GetModuleHandleW(NULL));
    return 0;
}

/* ---------- PE 段定位 ---------- */
static int text_section(BYTE *base,BYTE **text,DWORD *size) {
    IMAGE_DOS_HEADER *dos=(IMAGE_DOS_HEADER*)base;
    if(dos->e_magic!=IMAGE_DOS_SIGNATURE) return 0;
    IMAGE_NT_HEADERS *nt=(IMAGE_NT_HEADERS*)(base+dos->e_lfanew);
    if(nt->Signature!=IMAGE_NT_SIGNATURE) return 0;
    if(nt->FileHeader.Machine!=IMAGE_FILE_MACHINE_I386) return 0;
    IMAGE_SECTION_HEADER *sec=IMAGE_FIRST_SECTION(nt);
    for(int i=0;i<nt->FileHeader.NumberOfSections;++i) {
        if(sec[i].Name[0]=='.'&&sec[i].Name[1]=='t'&&sec[i].Name[2]=='e'&&sec[i].Name[3]=='x'&&sec[i].Name[4]=='t') {
            DWORD vs=sec[i].Misc.VirtualSize;
            if(sec[i].SizeOfRawData>vs) vs=sec[i].SizeOfRawData;
            if(vs<64) return 0;
            *text=base+sec[i].VirtualAddress;
            *size=vs;
            return 1;
        }
    }
    return 0;
}

/* ---------- 特征码扫描 ---------- */
static BYTE *find_signature(BYTE *text,DWORD size) {
    DWORD len=sizeof(lookup_sig);
    if(size<len) return NULL;
    DWORD last=size-len;
    for(DWORD i=0;i<=last;++i) {
        if(text[i]!=lookup_sig[0]) continue;
        DWORD j=1;
        while(j<len && text[i+j]==lookup_sig[j]) ++j;
        if(j==len) return text+i;
    }
    return NULL;
}

static int count_calls(BYTE *text,DWORD size,BYTE *target,BYTE **sites,int max) {
    int found=0;
    for(DWORD i=0;i+5<=size;++i) {
        if(text[i]!=0xe8) continue;
        int32_t rel=(int32_t)u32(text+i+1);
        if(text+i+5+rel!=target) continue;
        if(found<max) sites[found]=text+i;
        ++found;
    }
    return found;
}

static char *append_uint(char *p,unsigned long v) {
    char tmp[16];int n=0;
    if(!v) { *p++='0'; return p; }
    while(v && n<16) { tmp[n++]=(char)('0'+(v%10)); v/=10; }
    while(n) *p++=tmp[--n];
    return p;
}

/* ---------- 改写调用点（挂起其它线程；任一校验失败即整体放弃） ---------- */
static int patch_sites(BYTE **sites,int count,BYTE *target,BYTE *replacement) {
    for(int i=0;i<count;++i) if(!expected_call(sites[i],target)) return 0;
    HANDLE handles[256];DWORD held=0,suspended=0;
    HANDLE snap=CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD,0);
    if(snap==INVALID_HANDLE_VALUE) return 0;
    THREADENTRY32 te;te.dwSize=sizeof(te);
    int more=Thread32First(snap,&te);
    DWORD pid=GetCurrentProcessId(),tid=GetCurrentThreadId();
    while(more) {
        if(te.th32OwnerProcessID==pid && te.th32ThreadID!=tid) {
            if(held==256) {more=0;break;}
            HANDLE t=OpenThread(THREAD_SUSPEND_RESUME,FALSE,te.th32ThreadID);
            if(!t) {more=0;break;}
            handles[held++]=t;
        }
        more=Thread32Next(snap,&te);
    }
    CloseHandle(snap);
    for(;suspended<held;++suspended) if(SuspendThread(handles[suspended])==(DWORD)-1) break;
    int ok=(suspended==held);
    int done=0;
    if(ok) {
        for(int i=0;i<count;++i) {
            DWORD old;
            if(!VirtualProtect(sites[i],5,PAGE_EXECUTE_READWRITE,&old)) {ok=0;break;}
            if(!expected_call(sites[i],target)) {ok=0;DWORD ignored;VirtualProtect(sites[i],5,old,&ignored);break;}
            int32_t delta=(int32_t)(replacement-(sites[i]+5));
            copy_bytes(sites[i]+1,&delta,4);
            FlushInstructionCache(GetCurrentProcess(),sites[i],5);
            DWORD ignored2;VirtualProtect(sites[i],5,old,&ignored2);
            ++done;
        }
    }
    while(suspended) ResumeThread(handles[--suspended]);
    for(DWORD i=0;i<held;++i) CloseHandle(handles[i]);
    return ok && done==count;
}

/* 纯逻辑版本：可在离线测试里对合成 .text 直接调用 */
static int install_at(BYTE *text,DWORD size) {
    for(int attempt=0;attempt<=sig_tries;++attempt) {
        /* 同一段函数头可能在 .text 里出现多次（栈帧相同的其它函数）。
           取"被 E8 调用点引用最多"的候选，而不是盲取第一个命中。 */
        BYTE *target=NULL;
        BYTE *best_sites[16];
        int found=0;
        for(int k=0;k<16;++k) best_sites[k]=NULL;
        DWORD offset=0;
        while(offset+sizeof(lookup_sig)<=size) {
            BYTE *hit=find_signature(text+offset,size-offset);
            if(!hit) break;
            BYTE *sites[16];
            int n=count_calls(text,size,hit,sites,16);
            if(n>found) {
                found=n;
                target=hit;
                for(int k=0;k<16;++k) best_sites[k]=(k<n)?sites[k]:NULL;
            }
            offset=(DWORD)(hit-text)+1;
        }
        if(target&&found>0) {
            if(found>16) found=16;
            original_lookup=(Lookup)target;
            if(patch_sites(best_sites,found,target,(BYTE *)lookup_hook)) {
                char msg[128];char *p=msg;
                const char *head="READY: hooked ";
                while(*head) *p++=*head++;
                p=append_uint(p,(unsigned long)found);
                const char *mid=" call site(s); lookup at text+0x";
                while(*mid) *p++=*mid++;
                p=append_uint(p,(unsigned long)((DWORD)(target-text)));
                const char *end="\r\n";
                while(*end) *p++=*end++;
                *p=0;
                log_line(msg);
                return 1;
            }
            log_line("FAILED: call sites found but patch rejected\r\n");
            return 0;
        }
        if(attempt<sig_tries) Sleep(100);
    }
    log_line("FAILED: localization lookup not found in .text (build changed)\r\n");
    return 0;
}

static int install_calls(BYTE *base) {
    BYTE *text=NULL;DWORD size=0;
    if(!text_section(base,&text,&size)) {log_line("FAILED: PE .text not readable\r\n");return 0;}
    g_text_lo=text; g_text_hi=text+size;
    return install_at(text,size);
}


/* ---------- 诊断：字符串比较现场（IAT 钩子） ----------
   引擎筛选「可用航空作战群」时到底拿哪两个串在比，静态分析看不到（串都在堆上）。
   KERNEL32 的 CompareStringW / CompareStringEx 在导入表里各有一格，把格子换成
   转发函数：原样调用原函数，同时把两侧内容、调用点 RVA、比较结果写进日志。
   开关 mod\logs\cmp.on；不改任何游戏数据。 */
static int cmp_state=-1;
static LONG cmp_calls,cmp_lines;
typedef int (WINAPI *CmpW_t)(LCID,DWORD,PCNZWCH,int,PCNZWCH,int);
typedef int (WINAPI *CmpEx_t)(LPCWSTR,DWORD,PCNZWCH,int,PCNZWCH,int,void *,void *,LPARAM);
static CmpW_t cmpw_orig;
static CmpEx_t cmpex_orig;
static int cmp_on(void) {
    if(cmp_state>=0) return (int)cmp_state;
    WCHAR path[MAX_PATH];
    path_for(path,L"\\logs\\cmp.on");
    HANDLE h=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    int on=0;
    if(h!=INVALID_HANDLE_VALUE) { CloseHandle(h); on=1; }
    if(on) log_line("CMP enabled: mod\\logs\\cmp.on found; CompareStringW/Ex calls are logged\r\n");
    cmp_state=on;
    return on;
}
static int cmp_len(const WCHAR *s,int c) {
    if(!s) return 0;
    if(c>=0) return c;
    int n=0; while(s[n]&&n<400) ++n; return n;
}
static int cmp_has_wide(const WCHAR *s,int n) {
    for(int i=0;i<n&&i<200;++i) if(s[i]>0x7F) return 1;
    return 0;
}
static int cmp_has_word(const WCHAR *s,int n,const WCHAR *w) {
    int wl=0; while(w[wl]) ++wl;
    for(int i=0;i+wl<=n;++i) {
        int k=0;
        while(k<wl) {
            WCHAR a=s[i+k],b=w[k];
            if(a>='a'&&a<='z') a=(WCHAR)(a-32);
            if(b>='a'&&b<='z') b=(WCHAR)(b-32);
            if(a!=b) break;
            ++k;
        }
        if(k==wl) return 1;
    }
    return 0;
}
static uint32_t *cmp_seen;
static uint32_t cmp_seen_mask;
static int cmp_dup(const WCHAR *a,const WCHAR *b,ULONG_PTR caller,int r) {
    if(!cmp_seen) {
        cmp_seen_mask=0xFFFFu;
        cmp_seen=(uint32_t *)HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,((SIZE_T)cmp_seen_mask+1u)*sizeof(uint32_t));
        if(!cmp_seen) return 0;
    }
    uint32_t h=hash_string(a)*31u+hash_string(b);
    h=h*31u+(uint32_t)(caller&0xFFFFFu)*7u+(uint32_t)r;
    if(!h) h=1;
    uint32_t slot=h&cmp_seen_mask;
    while(cmp_seen[slot] && cmp_seen[slot]!=h) slot=(slot+1u)&cmp_seen_mask;
    if(cmp_seen[slot]==h) return 1;
    cmp_seen[slot]=h;
    return 0;
}
static void log_cmp(const char *fn,void *ret,const WCHAR *a,int ca,const WCHAR *b,int cb,int r) {
    if(!cmp_on()) return;
    LONG n=InterlockedIncrement(&cmp_calls);
    if((n%2000)==0) log_line("CMP heartbeat: 2000 more comparisons\r\n");
    int na=cmp_len(a,ca),nb=cmp_len(b,cb);
    if(na==0||nb==0) return;
    int interesting=cmp_has_wide(a,na)||cmp_has_wide(b,nb)
        ||cmp_has_word(a,na,L"Luftflotte")||cmp_has_word(b,nb,L"Luftflotte")
        ||cmp_has_word(a,na,L"Flieger")||cmp_has_word(b,nb,L"Flieger")
        ||cmp_has_word(a,na,L"Air Command")||cmp_has_word(b,nb,L"Air Command")
        ||cmp_has_word(a,na,L"AOG")||cmp_has_word(b,nb,L"AOG");
    int sample=((n%200)==0);
    if(!interesting && !sample) return;
    if(cmp_dup(a,b,(ULONG_PTR)ret,r)) return;
    if(InterlockedIncrement(&cmp_lines)>100000L) return;
    char msg[640],*p=msg,*end=msg+sizeof(msg)-4;
    const char *h="CMP ";
    while(*h&&p<end)*p++=*h++;
    while(*fn&&p<end)*p++=*fn++;
    const char *c=" caller=";while(*c&&p<end)*p++=*c++;
    ULONG_PTR off=(ULONG_PTR)(image_base?(ULONG_PTR)ret-(ULONG_PTR)image_base:0);
    append_hex(&p,end,(unsigned long)off);
    const char *rr=" r=";while(*rr&&p<end)*p++=*rr++;
    *p++=(char)('0'+((r<0?0:r)>9?9:r));
    const char *q1=" \"";while(*q1&&p<end)*p++=*q1++;
    p=append_utf8(p,end-2,a,60);
    const char *q2="\" | \"";while(*q2&&p<end)*p++=*q2++;
    end=msg+sizeof(msg)-6;
    p=append_utf8(p,end,b,60);
    *p++='"';*p++='\r';*p++='\n';*p=0;
    log_line(msg);
}
static int cmpfix_state=-1;
static int cmpfix_on(void) {
    if(cmpfix_state>=0) return (int)cmpfix_state;
    WCHAR path[MAX_PATH];
    path_for(path,L"\\logs\\cmpfix.on");
    HANDLE h=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    int on=0;
    if(h!=INVALID_HANDLE_VALUE) { CloseHandle(h); on=1; }
    if(on) log_line("CMPFIX enabled: mod\\logs\\cmpfix.on found; translation-aware equality is on\r\n");
    cmpfix_state=on;
    return on;
}
static int cmp_copy(const WCHAR *s,int n,WCHAR *dst,int cap) {
    if(!s) return 0;
    int i=0;
    while(i<n && i<cap-1 && s[i]) { dst[i]=s[i]; ++i; }
    dst[i]=0;
    return i;
}
static int cmp_tr_equal(const WCHAR *a,int ca,const WCHAR *b,int cb) {
    WCHAR ta[200],tb[200];
    int na=cmp_len(a,ca),nb=cmp_len(b,cb);
    if(na<=0||nb<=0) return 0;
    if(cmp_copy(a,na,ta,200)==0) return 0;
    if(cmp_copy(b,nb,tb,200)==0) return 0;
    const WCHAR *va=exact_value(ta);
    const WCHAR *vb=exact_value(tb);
    if(va && equal_string(va,tb)) return 1;
    if(vb && equal_string(vb,ta)) return 1;
    if(va && vb && equal_string(va,vb)) return 1;
    return 0;
}
static int WINAPI cmp_w(LCID lcid,DWORD flags,PCNZWCH a,int ca,PCNZWCH b,int cb) {
    int r=cmpw_orig?cmpw_orig(lcid,flags,a,ca,b,cb):0;
    int out=r;
    if((r==CSTR_LESS_THAN||r==CSTR_GREATER_THAN) && cmpfix_on() && cmp_tr_equal(a,ca,b,cb)) {
        out=CSTR_EQUAL;
        log_cmp("CompareStringW",__builtin_return_address(0),a,ca,b,cb,r);
        log_line("CMPFIX CompareStringW: forced equal (name pair)\r\n");
        return out;
    }
    log_cmp("CompareStringW",__builtin_return_address(0),a,ca,b,cb,r);
    return out;
}
static int WINAPI cmp_ex(LPCWSTR loc,DWORD flags,PCNZWCH a,int ca,PCNZWCH b,int cb,void *vi,void *res,LPARAM lp) {
    int r=cmpex_orig?cmpex_orig(loc,flags,a,ca,b,cb,vi,res,lp):0;
    int out=r;
    if((r==CSTR_LESS_THAN||r==CSTR_GREATER_THAN) && cmpfix_on() && cmp_tr_equal(a,ca,b,cb)) {
        out=CSTR_EQUAL;
        log_cmp("CompareStringEx",__builtin_return_address(0),a,ca,b,cb,r);
        log_line("CMPFIX CompareStringEx: forced equal (name pair)\r\n");
        return out;
    }
    log_cmp("CompareStringEx",__builtin_return_address(0),a,ca,b,cb,r);
    return out;
}
static int iat_patch(BYTE *base,const char *dll_name,const char *fn_name,void *repl,void **orig_out) {
    IMAGE_DOS_HEADER *dos=(IMAGE_DOS_HEADER *)base;
    if(dos->e_magic!=IMAGE_DOS_SIGNATURE) return 0;
    IMAGE_NT_HEADERS *nt=(IMAGE_NT_HEADERS *)(base+dos->e_lfanew);
    if(nt->Signature!=IMAGE_NT_SIGNATURE) return 0;
    IMAGE_DATA_DIRECTORY dd=nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if(!dd.VirtualAddress) return 0;
    IMAGE_IMPORT_DESCRIPTOR *imp=(IMAGE_IMPORT_DESCRIPTOR *)(base+dd.VirtualAddress);
    for(; imp->Name; ++imp) {
        const char *dll=(const char *)base+imp->Name;
        if(lstrcmpiA(dll,dll_name)!=0) continue;
        IMAGE_THUNK_DATA *th=(IMAGE_THUNK_DATA *)(base+(imp->OriginalFirstThunk?imp->OriginalFirstThunk:imp->FirstThunk));
        IMAGE_THUNK_DATA *ft=(IMAGE_THUNK_DATA *)(base+imp->FirstThunk);
        for(; th->u1.AddressOfData; ++th,++ft) {
            if(th->u1.Ordinal & IMAGE_ORDINAL_FLAG) continue;
            IMAGE_IMPORT_BY_NAME *ibn=(IMAGE_IMPORT_BY_NAME *)(base+th->u1.AddressOfData);
            if(lstrcmpA((const char *)ibn->Name,fn_name)!=0) continue;
            DWORD old;
            if(orig_out) *orig_out=(void *)ft->u1.Function;
            if(VirtualProtect(&ft->u1.Function,sizeof(void *),PAGE_READWRITE,&old)) {
                ft->u1.Function=(ULONG_PTR)repl;
                VirtualProtect(&ft->u1.Function,sizeof(void *),old,&old);
                return 1;
            }
        }
    }
    return 0;
}
/* ---------- IO 诊断（默认关闭；mod\logs\iomon.on 存在时开启） ----------
   取证用：只记录，不修复、不改任何返回值。
   记录三类：① 引擎打开文件时走的是 CreateFileW 还是 CreateFileA、路径字节、错误码；
   ② Unicode→ANSI 转换（日志/存档/CSV 名字与内容都经它）的码页、结果、
      是否被替换成默认字符、需要多少字节 vs 调用方给了多少；
   ③ 抛出的 Win32/Delphi 异常码。
   开关不存在时一律旁路；热路径只有一个已缓存的整数判断。 */
#define IO_LINE_CAP 600
#define WC_LINE_CAP 400
#define EXC_LINE_CAP 200
static LONG iomon_state=-1;
static LONG io_lines,wc_lines,exc_lines;
static __thread int io_in_hook;     /* 重入闸：日志自身也用 CreateFileW/WideCharToMultiByte */
static HANDLE (WINAPI *cfw_orig)(LPCWSTR,DWORD,DWORD,LPSECURITY_ATTRIBUTES,DWORD,DWORD,HANDLE);
static HANDLE (WINAPI *cfa_orig)(LPCSTR,DWORD,DWORD,LPSECURITY_ATTRIBUTES,DWORD,DWORD,HANDLE);
static int (WINAPI *wctmb_orig)(UINT,DWORD,LPCWCH,int,LPSTR,int,LPCCH,LPBOOL);
static void (WINAPI *raise_orig)(DWORD,DWORD,DWORD,const ULONG_PTR *);
static char *put_lit(char *p,char *end,const char *s) { while(*s&&p<end) *p++=*s++; return p; }
static char *put_hex_byte(char *p,char *end,unsigned v) {
    static const char hx[]="0123456789ABCDEF";
    if(p<end) *p++=hx[(v>>4)&15];
    if(p<end) *p++=hx[v&15];
    return p;
}
static int wide_has_ci(const WCHAR *s,const WCHAR *needle) {
    if(!s||!needle||!*needle) return 0;
    for(; *s; ++s) {
        const WCHAR *a=s,*b=needle;
        while(*a&&*b) {
            WCHAR x=*a,y=*b;
            if(x>='a'&&x<='z') x=(WCHAR)(x-32);
            if(y>='a'&&y<='z') y=(WCHAR)(y-32);
            if(x!=y) break;
            ++a;++b;
        }
        if(!*b) return 1;
    }
    return 0;
}
/* 只有和本项目有关的路径才记：日志/存档/CSV。其它一律放过，免得把加载期几万个
   纹理打开灌进日志。 */
static int io_relevant(const WCHAR *path) {
    if(!path) return 0;
    return wide_has_ci(path,L"logs")||wide_has_ci(path,L".csv")||wide_has_ci(path,L".sav")
        ||wide_has_ci(path,L"save turn")||wide_has_ci(path,L"commander")
        ||wide_has_ci(path,L".txt");
}
static void widen_ansi(const char *a,WCHAR *out,int cap) {
    out[0]=0;
    if(!a||cap<2) return;
    if(MultiByteToWideChar(CP_ACP,0,a,-1,out,cap)<=0) out[0]=0;
}
static int iomon_on(void) {
    if(iomon_state>=0) return (int)iomon_state;
    iomon_state=0;      /* 先落闸：钩子里再调本函数不会重入 */
    WCHAR path[MAX_PATH];
    path_for(path,L"\\logs\\iomon.on");
    HANDLE h=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if(h!=INVALID_HANDLE_VALUE) {
        CloseHandle(h);
        iomon_state=1;
        log_line("IOMON enabled: mod\\logs\\iomon.on found; file io + ansi conversions are logged\r\n");
    }
    return (int)iomon_state;
}
static void log_io(const char *api,int ok,DWORD err,const WCHAR *wpath,const char *apath) {
    if(InterlockedIncrement(&io_lines)>(LONG)IO_LINE_CAP) return;
    char msg[768],*p=msg,*end=msg+sizeof(msg)-8;
    p=put_lit(p,end,"IO ");p=put_lit(p,end,api);
    p=put_lit(p,end,ok?" ok=1":" ok=0");
    p=put_lit(p,end," err=0x");append_hex(&p,end,err);
    if(apath) {
        p=put_lit(p,end," ansi[\"");
        int i=0;
        for(; apath[i]&&i<60&&p<end; ++i) {
            unsigned char c=(unsigned char)apath[i];
            if(c>=0x20&&c<0x7F) { if(c=='"'||c=='\\') *p++='\\'; *p++=(char)c; }
            else { *p++='\\';*p++='x';p=put_hex_byte(p,end,c); }
        }
        p=put_lit(p,end,"\"] hex=");
        for(i=0; apath[i]&&i<16&&p<end; ++i) { p=put_hex_byte(p,end,(unsigned char)apath[i]); if(p<end)*p++=' '; }
    }
    p=put_lit(p,end," path=\"");
    p=append_utf8(p,end-2,wpath?wpath:L"?",170);
    p=put_lit(p,end,"\"\r\n");
    *p=0;
    log_line(msg);
}
/* ---------- 镜像转储（仅诊断）：mod\logs\imgdump.on 存在时，第一次写日志/导出
   CSV 时把**进程内已解密**的整个模块镜像写到 mod\logs\imagedump.bin。
   加壳 EXE 在磁盘上熵已接近 8，静态反汇编无从下手；运行期镜像才可反汇编。 ---------- */
static LONG dump_state=-1;
static void dump_image(void) {
    if(dump_state>=0) return;
    dump_state=0;
    WCHAR gate[MAX_PATH];
    path_for(gate,L"\\logs\\imgdump.on");
    HANDLE probe=CreateFileW(gate,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if(probe==INVALID_HANDLE_VALUE) return;
    CloseHandle(probe);
    BYTE *base=(BYTE *)GetModuleHandleW(NULL);
    if(!base) return;
    IMAGE_DOS_HEADER *dos=(IMAGE_DOS_HEADER *)base;
    if(dos->e_magic!=IMAGE_DOS_SIGNATURE) return;
    IMAGE_NT_HEADERS *nt=(IMAGE_NT_HEADERS *)(base+dos->e_lfanew);
    if(nt->Signature!=IMAGE_NT_SIGNATURE) return;
    DWORD size=nt->OptionalHeader.SizeOfImage;
    if(size<0x100000u||size>0x8000000u) return;
    WCHAR path[MAX_PATH];
    path_for(path,L"\\logs\\imagedump.bin");
    HANDLE f=CreateFileW(path,GENERIC_WRITE,0,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
    if(f==INVALID_HANDLE_VALUE) { log_line("IMAGEDUMP: cannot create file\r\n"); return; }
    DWORD wrote=0;
    BOOL ok=WriteFile(f,base,size,&wrote,NULL);
    CloseHandle(f);
    char msg[128],*p=msg,*e=msg+sizeof(msg)-8;
    p=put_lit(p,e,"IMAGEDUMP wrote=");p=append_uint(p,(unsigned long)wrote);
    p=put_lit(p,e," of=");p=append_uint(p,(unsigned long)size);
    p=put_lit(p,e,ok?"\r\n":" FAILED\r\n");
    *p=0;log_line(msg);
}
static int dump_trigger(const WCHAR *name) {
    if(!name) return 0;
    if(!wide_has_ci(name,L"\\logs\\")&&!wide_has_ci(name,L".csv")) return 0;
    dump_image();
    return 1;
}
static HANDLE WINAPI cfw_hook(LPCWSTR name,DWORD access,DWORD share,LPSECURITY_ATTRIBUTES sa,DWORD disp,DWORD flags,HANDLE tmpl) {
    if(io_in_hook) return cfw_orig(name,access,share,sa,disp,flags,tmpl);
    io_in_hook=1;
    HANDLE h=cfw_orig(name,access,share,sa,disp,flags,tmpl);
    DWORD err=GetLastError();
    if(iomon_on()&&name&&(h==INVALID_HANDLE_VALUE||io_relevant(name)))
        log_io("CreateFileW",h!=INVALID_HANDLE_VALUE,err,name,NULL);
    if(iomon_on()) dump_trigger(name);
    io_in_hook=0;
    SetLastError(err);
    return h;
}
static HANDLE WINAPI cfa_hook(LPCSTR name,DWORD access,DWORD share,LPSECURITY_ATTRIBUTES sa,DWORD disp,DWORD flags,HANDLE tmpl) {
    if(io_in_hook) return cfa_orig(name,access,share,sa,disp,flags,tmpl);
    io_in_hook=1;
    HANDLE h=cfa_orig(name,access,share,sa,disp,flags,tmpl);
    DWORD err=GetLastError();
    if(iomon_on()&&name) {
        WCHAR w[520];
        widen_ansi(name,w,520);
        if(h==INVALID_HANDLE_VALUE||io_relevant(w)) log_io("CreateFileA",h!=INVALID_HANDLE_VALUE,err,w,name);
        dump_trigger(w);
    }
    io_in_hook=0;
    SetLastError(err);
    return h;
}
/* 引擎把宽字符写成 ANSI（文件名/导出内容）都经这里。ret 为 0 或 lpUsedDefaultChar
   为真，说明这次转换没能无损完成——这正是「中文进文件名/进 CSV」的典型断点。 */
static int WINAPI wctmb_hook(UINT cp,DWORD flags,LPCWCH src,int cch,LPSTR dst,int cb,LPCCH defch,LPBOOL used) {
    if(io_in_hook||!wctmb_orig) return wctmb_orig?wctmb_orig(cp,flags,src,cch,dst,cb,defch,used):0;
    io_in_hook=1;
    /* 无条件记前 300 次调用：用来判定引擎到底有没有走 WideCharToMultiByte。 */
    { static LONG wc_all_lines;
      if(iomon_on()&&InterlockedIncrement(&wc_all_lines)<=300) {
          char m[96],*q=m,*qe=m+sizeof(m)-6;
          q=put_lit(q,qe,"WCTMBA cp=");q=append_uint(q,(unsigned long)cp);
          q=put_lit(q,qe," cch=");q=append_uint(q,(unsigned long)(cch<0?0:cch));
          q=put_lit(q,qe," cb=");q=append_uint(q,(unsigned long)(cb<0?0:cb));
          q=put_lit(q,qe,"\r\n");
          *q=0;log_line(m);
      }
    }
    BOOL local=FALSE;
    LPBOOL pu=used;
    if(dst&&cb>0&&!used) { local=FALSE; pu=&local; }
    int r=wctmb_orig(cp,flags,src,cch,dst,cb,defch,pu);
    DWORD err=GetLastError();
    int useddef=(pu?((int)*pu&0xFF):0);
    if(iomon_on()&&src&&InterlockedIncrement(&wc_lines)<=(LONG)WC_LINE_CAP) {
        int n=(cch<0)?(int)lstrlenW((LPCWSTR)src):cch;
        int has=0;
        for(int i=0;i<n&&i<200;++i) if((unsigned)src[i]>0x7F) { has=1;break; }
        int bad=(r==0)||useddef||(cp!=CP_ACP&&cp!=CP_UTF8);
        if(has&&(bad||cp==CP_ACP)) {
            int need=-1;
            if(r==0&&src) need=wctmb_orig(cp,flags,src,cch,NULL,0,defch,NULL);
            char msg[720],*p=msg,*end=msg+sizeof(msg)-8;
            p=put_lit(p,end,"WCTMB cp=");p=append_uint(p,(unsigned long)cp);
            p=put_lit(p,end," flags=0x");append_hex(&p,end,flags);
            p=put_lit(p,end," ret=");p=append_uint(p,(unsigned long)(r<0?0:r));
            p=put_lit(p,end," err=0x");append_hex(&p,end,err);
            p=put_lit(p,end," useddef=");*p++=(char)('0'+(useddef?1:0));
            p=put_lit(p,end," cch=");p=append_uint(p,(unsigned long)(cch<0?0:cch));
            p=put_lit(p,end," cb=");p=append_uint(p,(unsigned long)(cb<0?0:cb));
            if(need>=0) { p=put_lit(p,end," need=");p=append_uint(p,(unsigned long)need); }
            p=put_lit(p,end," in=\"");
            p=append_utf8(p,end-2,src,120);
            p=put_lit(p,end,"\"\r\n");
            *p=0;
            log_line(msg);
        }
    }
    io_in_hook=0;
    SetLastError(err);
    return r;
}
static void WINAPI raise_hook(DWORD code,DWORD flags,DWORD nargs,const ULONG_PTR *args) {
    if(!io_in_hook&&iomon_on()&&InterlockedIncrement(&exc_lines)<=(LONG)EXC_LINE_CAP) {
        io_in_hook=1;
        char msg[256],*p=msg,*end=msg+sizeof(msg)-8;
        p=put_lit(p,end,"EXC code=0x");append_hex(&p,end,code);
        p=put_lit(p,end," flags=0x");append_hex(&p,end,flags);
        p=put_lit(p,end," nargs=");p=append_uint(p,(unsigned long)nargs);
        if(args&&nargs>0) { p=put_lit(p,end," a0=0x");append_hex(&p,end,(unsigned long)args[0]); }
        p=put_lit(p,end,"\r\n");
        *p=0;
        log_line(msg);
        io_in_hook=0;
    }
    if(raise_orig) raise_orig(code,flags,nargs,args);
}
/* ---------- 接管引擎的 WCHAR→ANSI 转换（CSV 单元格 / 日志与存档文件名） ----------
   引擎自带的转换函数（RVA 0x117760）对每个 wchar 只取低字节：
   “轴心国”(U+8F74 U+5FC3 U+56FD) 变成 0x74 0xC3 0xFD，
   于是 CreateFileA 拿到非法文件名（ERROR_INVALID_NAME，日志建不出来），
   CSV 单元格里的中文也变成乱七八糟的字节、整张表写不完。
   这里把这个函数整体替换成按 GBK(936) 转换；纯 ASCII 的输出与原来逐字节相同。 */
#define RVA_CONV        0x117760u
#define RVA_CONV_ASSIGN 0x0F4990u
#define RVA_CONV_PUSH   0x004F730u
#define CONV_BUF        1024
static const BYTE conv_sig[]={0x53,0x56,0x57,0x8b,0xda,0x8b,0xf1,0x6a,0x00,0x68};
typedef void (__attribute__((thiscall)) *StrAssign)(void *,const char *,unsigned);
typedef void (__attribute__((thiscall)) *StrPush)(void *,char);
static LONG conv_lines;
static int conv_installed;
static StrAssign conv_assign;
static StrPush conv_push;
static int conv_off_requested(void) {
    WCHAR path[MAX_PATH];
    path_for(path,L"\\logs\\convoff.on");
    return GetFileAttributesW(path)!=INVALID_FILE_ATTRIBUTES;
}
static void log_conv(ULONG_PTR ret,const WCHAR *w,unsigned len,const char *out,int outlen) {
    if(InterlockedIncrement(&conv_lines)>(LONG)400) return;
    char msg[720],*p=msg,*end=msg+sizeof(msg)-8;
    p=put_lit(p,end,"CONV rva=");
    if(ret&&image_base) append_hex(&p,end,(unsigned long)(ret-(ULONG_PTR)image_base));
    else p=put_lit(p,end,"?");
    p=put_lit(p,end," len=");p=append_uint(p,(unsigned long)len);
    p=put_lit(p,end," out=");p=append_uint(p,(unsigned long)outlen);
    p=put_lit(p,end," hex=");
    for(int i=0;i<outlen&&i<24;++i) p=put_hex_byte(p,end,(unsigned char)out[i]);
    p=put_lit(p,end," \"");
    p=append_utf8(p,end,w,60);
    p=put_lit(p,end,"\"\r\n");
    *p=0;
    log_line(msg);
}
/* 把 wchar 串按 GBK 写进 out；返回字节数（含非 ASCII 时置 *nonascii=1），
   放不下返回 -1。纯 ASCII 与引擎原实现逐字节相同。 */
static int conv_to_gbk(const WCHAR *w,unsigned len,char *out,int cap,int *nonascii) {
    int n=0;
    for(unsigned i=0;i<len;++i) {
        WCHAR c=w[i];
        if((unsigned)c<0x80) {
            if(n>=cap) return -1;
            out[n++]=(char)c;
            continue;
        }
        if(nonascii) *nonascii=1;
        char buf[8];
        int k=(int)WideCharToMultiByte(936,0,&c,1,buf,sizeof(buf),NULL,NULL);
        if(k<=0) { buf[0]='?';k=1; }
        if(n+k>cap) return -1;
        for(int j=0;j<k;++j) out[n++]=buf[j];
    }
    return n;
}
/* __fastcall: ecx=源 std::wstring*, edx=目标 std::string*（与引擎原函数一致） */
static unsigned char __attribute__((fastcall)) conv_hook(const void *src,void *dst) {
    const WCHAR *w=(const WCHAR *)src;
    unsigned cap=*(const unsigned *)((const BYTE *)src+0x14);
    unsigned len=*(const unsigned *)((const BYTE *)src+0x10);
    if(cap>7) w=*(const WCHAR *const *)src;
    StrAssign asg=conv_assign?conv_assign:(StrAssign)(image_base+RVA_CONV_ASSIGN);
    StrPush pb=conv_push?conv_push:(StrPush)(image_base+RVA_CONV_PUSH);
    char buf[CONV_BUF];
    int nonascii=0;
    int n=conv_to_gbk(w,len,buf,CONV_BUF,&nonascii);
    if(n>=0) {
        asg(dst,buf,(unsigned)n);
    } else {
        asg(dst,"",0);
        for(unsigned i=0;i<len;++i) {
            WCHAR c=w[i];
            if((unsigned)c<0x80) { pb(dst,(char)c);continue; }
            nonascii=1;
            char t[8];
            int k=(int)WideCharToMultiByte(936,0,&c,1,t,sizeof(t),NULL,NULL);
            if(k<=0) { t[0]='?';k=1; }
            for(int j=0;j<k;++j) pb(dst,t[j]);
        }
    }
    if(nonascii) log_conv((ULONG_PTR)__builtin_return_address(0),w,len,buf,(n>=0&&n<32)?n:32);
    return 1;
}
static int install_conv(BYTE *base) {
    if(conv_off_requested()) { log_line("CONV patch: disabled by logs\\convoff.on\r\n"); return 0; }
    BYTE *target=base+RVA_CONV;
    for(unsigned i=0;i<sizeof(conv_sig);++i) {
        if(target[i]!=conv_sig[i]) { log_line("CONV patch: signature mismatch, skipped\r\n"); return 0; }
    }
    DWORD old;
    if(!VirtualProtect(target,8,PAGE_EXECUTE_READWRITE,&old)) {
        log_line("CONV patch: VirtualProtect failed\r\n"); return 0;
    }
    BYTE patch[5];patch[0]=0xE9;
    int32_t rel=(int32_t)((BYTE *)(UINT_PTR)conv_hook-(target+5));
    copy_bytes(patch+1,&rel,4);
    copy_bytes(target,patch,5);
    VirtualProtect(target,8,old,&old);
    FlushInstructionCache(GetCurrentProcess(),target,8);
    conv_assign=(StrAssign)(base+RVA_CONV_ASSIGN);
    conv_push=(StrPush)(base+RVA_CONV_PUSH);
    conv_installed=1;
    log_line("CONV patch: installed (wide->ansi now GBK/936)\r\n");
    return 1;
}
/* ---------- 接管 CRT 的 wcstombs（日志正文 / 日志与存档文件名） ----------
   日志正文不走 filebuf：引擎有 4 个“宽串→窄串”辅助函数（RVA 0x44AE30 起），
   它们先 malloc(宽字符数 + 8) 字节，再调 CRT 的 wcstombs（RVA 0x4C310A）把
   宽串写成窄串，最后在 buf[字符数] 处补 NUL。经典 "C" locale 下 wcstombs 遇到
   中文直接失败、一个字节都不写，于是日志里出现上一轮的旧堆内容
   （"Scenario: '1941 Campaig"、"//Tiles//RIVER//..."），整行丢失或错位。
   这里把 wcstombs 换成按 GBK(936) 的实现：纯 ASCII 的输出与返回值与原实现
   逐字节相同。注意容量按“字符数”算的问题——中文写 GBK 是 2 字节，所以同时把
   4 处 sub esi,ecx; sar esi,1 的 sar esi,1 改成两个 NOP，让容量翻倍。 */
#define RVA_WCSTOMBS 0x4C310Au
static const BYTE wcstombs_sig[]={0x8b,0xff,0x55,0x8b,0xec,0x83,0xec,0x28,0x8d,0x4d,0xd8};
static const BYTE w2n_sig[]={0x2b,0xf1,0xd1,0xfe,0x81,0xfe,0x00,0x04,0x00,0x00};
static const BYTE w2n_cmp[]={0x00,0x08,0x00,0x00};
static const DWORD w2n_sites[]={0x44AE51u,0x44B010u,0x44B10Eu,0x44B20Du};
static LONG wcs_lines;
static size_t wcstombs_gbk(char *dst,const WCHAR *src,size_t n);
static size_t __cdecl wcstombs_hook(char *dst,const WCHAR *src,size_t n);
static size_t wcstombs_gbk(char *dst,const WCHAR *src,size_t n) {
    char buf[4200];
    int need=0,i,bound=0;
    if(!src) return (size_t)-1;
    for(i=0;i<2048&&src[i];++i) {
        WCHAR c=src[i];
        if((unsigned)c<0x80) { if(need<(int)sizeof(buf)-4) buf[need++]=(char)c; continue; }
        {
            char t[8];
            int k=(int)WideCharToMultiByte(936,0,&c,1,t,(int)sizeof(t),NULL,NULL);
            if(k<=0) { t[0]='?';k=1; }
            for(int j=0;j<k&&need<(int)sizeof(buf)-4;++j) buf[need++]=t[j];
        }
    }
    buf[need]=0;
    if(!dst||n==0) return (size_t)need;
    {
        int cap=(int)n, take=need;
        if(take>cap) {
            int j=0;
            take=cap-1;                 /* 截断时必须给 NUL 留一格，绝不写到 dst[n] */
            if(take<0) take=0;
            while(j<need) {
                unsigned char c0=(unsigned char)buf[j];
                if(c0<0x81) ++j;
                else if(j+1<need) j+=2;
                else break;
                if(j<=take) bound=j; else break;
            }
            take=bound;
            for(int k=0;k<take;++k) dst[k]=buf[k];
            dst[take]=0;
            return (size_t)take;
        }
        for(int k=0;k<take;++k) dst[k]=buf[k];
        if(take<cap) dst[take]=0;
        return (size_t)take;
    }
}
/* 引擎的宽度上限是 1024 个字符；超过就按原样截断（与原实现一致：原实现直接返回 0）。 */
static size_t __cdecl wcstombs_hook(char *dst,const WCHAR *src,size_t n) {
    size_t r=wcstombs_gbk(dst,src,n);
    if(dst&&src&&InterlockedIncrement(&wcs_lines)<=(LONG)200) {
        int nonascii=0;
        for(int i=0;i<1024&&src[i];++i) if((unsigned)src[i]>=0x80) {nonascii=1;break;}
        if(nonascii) {
            char msg[400],*p=msg,*end=msg+sizeof(msg)-16;
            ULONG_PTR ra=(ULONG_PTR)__builtin_return_address(0);
            p=put_lit(p,end,"WCSTOMBS rva=");
            if(image_base&&ra>=(ULONG_PTR)image_base) {
                char *hp=p;append_hex(&hp,end,(unsigned long)(ra-(ULONG_PTR)image_base));p=hp;
            } else p=put_lit(p,end,"?");
            p=put_lit(p,end," n=");p=append_uint(p,(unsigned long)n);
            p=put_lit(p,end," out=");p=append_uint(p,(unsigned long)r);
            p=put_lit(p,end," src=");
            p=append_utf8(p,end,src,40);
            p=put_lit(p,end,"\r\n");*p=0;
            log_line(msg);
        }
    }
    return r;
}
static int install_wcstombs(BYTE *base) {
    if(conv_off_requested()) { log_line("WCSTOMBS patch: disabled by logs\\convoff.on\r\n"); return 0; }
    BYTE *target=base+RVA_WCSTOMBS;
    for(unsigned i=0;i<sizeof(wcstombs_sig);++i) {
        if(target[i]!=wcstombs_sig[i]) { log_line("WCSTOMBS patch: signature mismatch, skipped\r\n"); return 0; }
    }
    DWORD old;
    if(!VirtualProtect(target,8,PAGE_EXECUTE_READWRITE,&old)) {
        log_line("WCSTOMBS patch: VirtualProtect failed\r\n"); return 0;
    }
    BYTE patch[5];patch[0]=0xE9;
    int32_t rel=(int32_t)((BYTE *)(UINT_PTR)wcstombs_hook-(target+5));
    copy_bytes(patch+1,&rel,4);
    copy_bytes(target,patch,5);
    VirtualProtect(target,8,old,&old);
    FlushInstructionCache(GetCurrentProcess(),target,8);
    log_line("WCSTOMBS patch: installed (ansi now GBK/936)\r\n");
    return 1;
}
static int install_w2n(BYTE *base) {
    int done=0;
    if(conv_off_requested()) { log_line("W2N patch: disabled by logs\\convoff.on\r\n"); return 0; }
    for(unsigned i=0;i<sizeof(w2n_sites)/sizeof(w2n_sites[0]);++i) {
        BYTE *t=base+w2n_sites[i];
        int ok=1;
        for(unsigned j=0;j<sizeof(w2n_sig);++j) if(t[j]!=w2n_sig[j]) ok=0;
        if(!ok) { log_line("W2N site skipped: signature mismatch\r\n"); continue; }
        DWORD old;
        if(!VirtualProtect(t,16,PAGE_EXECUTE_READWRITE,&old)) { log_line("W2N site skipped: VirtualProtect failed\r\n"); continue; }
        t[2]=0x90;t[3]=0x90;
        copy_bytes(t+6,w2n_cmp,4);
        VirtualProtect(t,16,old,&old);
        FlushInstructionCache(GetCurrentProcess(),t,16);
        ++done;
        log_line("W2N site widened\r\n");
    }
    return done;
}
/* ---------- 接管 codecvt<wchar_t,char,mbstate_t>::do_out（CSV 单元格 / 日志正文） ----------
   CR 导出与日志正文走的是 std::basic_filebuf<wchar_t>：它按 locale 里的
   codecvt 逐字符调用 CRT 的 wcrtomb（RVA 0x49C997）。经典 "C" locale 下
   wcrtomb 遇到 >0x7F 的 wchar 直接失败，do_out 返回 error，filebuf 当场停止
   写出——于是 CSV 只留下表头前缀、日志正文里的中文被整段截掉。
   这里把 codecvt 虚表里的 do_out 与 do_max_length 换成按 GBK(936) 的实现；
   纯 ASCII 的输出与原来逐字节相同。 */
#define RVA_CODECVT_VT      0x50D70Cu
#define RVA_CODECVT_DO_OUT  0x0EC4B0u
#define RVA_CODECVT_MAXLEN  0x0EC6C0u
#define CODECVT_SLOT_DO_OUT 7
#define CODECVT_SLOT_MAXLEN 4
static LONG cvt_lines,cvt_calls;
static int cvt_installed;
/* thiscall：ecx=this，7 个栈参数，返回 result(ok=0/partial=1/error=2)。 */
static int __attribute__((thiscall)) codecvt_do_out(void *self,void *state,const WCHAR *from,const WCHAR *from_end,
                                                    const WCHAR **from_next,char *to,char *to_end,char **to_next) {
    (void)self;(void)state;
    const WCHAR *f=from;
    char *t=to;
    int nonascii=0;
    if(InterlockedIncrement(&cvt_calls)<=(LONG)30) {
        char msg[128],*p=msg,*end=msg+sizeof(msg)-8;
        p=put_lit(p,end,"CODECVT call rva=");
        unsigned long ra=(unsigned long)(ULONG_PTR)__builtin_return_address(0);
        if(image_base&&ra>=(unsigned long)(ULONG_PTR)image_base) append_hex(&p,end,ra-(unsigned long)(ULONG_PTR)image_base);
        else p=put_lit(p,end,"?");
        p=put_lit(p,end," chars=");p=append_uint(p,(unsigned long)(from_end-from));
        p=put_lit(p,end," cap=");p=append_uint(p,(unsigned long)(to_end-to));
        p=put_lit(p,end,"\r\n");*p=0;
        log_line(msg);
    }
    while(f<from_end) {
        WCHAR c=*f;
        char buf[8];
        int k;
        if((unsigned)c<0x80) { buf[0]=(char)c;k=1; }
        else {
            nonascii=1;
            k=(int)WideCharToMultiByte(936,0,&c,1,buf,sizeof(buf),NULL,NULL);
            if(k<=0) { buf[0]='?';k=1; }
        }
        if(t+k>to_end) break;
        for(int j=0;j<k;++j) t[j]=buf[j];
        t+=k;++f;
    }
    if(from_next) *from_next=f;
    if(to_next) *to_next=t;
    if(nonascii&&InterlockedIncrement(&cvt_lines)<=(LONG)200) {
        char msg[128],*p=msg,*end=msg+sizeof(msg)-8;
        p=put_lit(p,end,"CODECVT out=");p=append_uint(p,(unsigned long)(t-to));
        p=put_lit(p,end," chars=");p=append_uint(p,(unsigned long)(f-from));
        p=put_lit(p,end," rest=");p=append_uint(p,(unsigned long)(from_end-f));
        p=put_lit(p,end,"\r\n");*p=0;
        log_line(msg);
    }
    return (f==from_end)?0:1;
}
static int __attribute__((thiscall)) codecvt_maxlen(void *self) { (void)self; return 8; }
static int install_codecvt(BYTE *base) {
    if(conv_off_requested()) { log_line("CODECVT patch: disabled by logs\\convoff.on\r\n"); return 0; }
    DWORD *slot=(DWORD *)(base+RVA_CODECVT_VT);
    if(slot[CODECVT_SLOT_DO_OUT]!=(DWORD)(UINT_PTR)(base+RVA_CODECVT_DO_OUT) ||
       slot[CODECVT_SLOT_MAXLEN]!=(DWORD)(UINT_PTR)(base+RVA_CODECVT_MAXLEN)) {
        char msg[256],*p=msg,*end=msg+sizeof(msg)-8;
        p=put_lit(p,end,"CODECVT patch: vtable mismatch, skipped; slots=");
        for(int i=0;i<10;++i) {
            unsigned long v=(unsigned long)slot[i];
            if(v>=(unsigned long)(UINT_PTR)base) v-=(unsigned long)(UINT_PTR)base;
            else v=0xFFFFFFFFul;
            p=append_uint(p,(unsigned long)i);
            p=put_lit(p,end,"=");append_hex(&p,end,v);p=put_lit(p,end," ");
        }
        p=put_lit(p,end,"\r\n");*p=0;
        log_line(msg); return 0;
    }
    DWORD old;
    if(!VirtualProtect(&slot[CODECVT_SLOT_DO_OUT],4,PAGE_READWRITE,&old)) {
        log_line("CODECVT patch: VirtualProtect failed\r\n"); return 0;
    }
    slot[CODECVT_SLOT_DO_OUT]=(DWORD)(UINT_PTR)codecvt_do_out;
    VirtualProtect(&slot[CODECVT_SLOT_DO_OUT],4,old,&old);
    if(VirtualProtect(&slot[CODECVT_SLOT_MAXLEN],4,PAGE_READWRITE,&old)) {
        slot[CODECVT_SLOT_MAXLEN]=(DWORD)(UINT_PTR)codecvt_maxlen;
        VirtualProtect(&slot[CODECVT_SLOT_MAXLEN],4,old,&old);
    }
    cvt_installed=1;
    log_line("CODECVT patch: installed (wofilebuf wide->ansi now GBK/936)\r\n");
    return 1;
}
static void install_io(void) {
    char msg[96],*p=msg,*end=msg+sizeof(msg)-4;
    p=put_lit(p,end,"SYS acp=");p=append_uint(p,(unsigned long)GetACP());
    p=put_lit(p,end," oemcp=");p=append_uint(p,(unsigned long)GetOEMCP());
    p=put_lit(p,end,"\r\n");
    *p=0;
    log_line(msg);
    if(!iomon_on()) return;
    BYTE *base=(BYTE *)GetModuleHandleW(NULL);
    if(!base) return;
    int a=iat_patch(base,"KERNEL32.dll","CreateFileW",(void *)cfw_hook,(void **)&cfw_orig);
    int b=iat_patch(base,"KERNEL32.dll","CreateFileA",(void *)cfa_hook,(void **)&cfa_orig);
    int c=iat_patch(base,"KERNEL32.dll","WideCharToMultiByte",(void *)wctmb_hook,(void **)&wctmb_orig);
    int d=iat_patch(base,"KERNEL32.dll","RaiseException",(void *)raise_hook,(void **)&raise_orig);
    char m2[96],*q=m2,*e2=m2+sizeof(m2)-4;
    q=put_lit(q,e2,"io hooks: CreateFileW=");*q++=(char)('0'+(a?1:0));
    q=put_lit(q,e2," CreateFileA=");*q++=(char)('0'+(b?1:0));
    q=put_lit(q,e2," WideCharToMultiByte=");*q++=(char)('0'+(c?1:0));
    q=put_lit(q,e2," RaiseException=");*q++=(char)('0'+(d?1:0));
    q=put_lit(q,e2,"\r\n");
    *q=0;
    log_line(m2);
}
static void install_cmp(void) {
    if(!cmp_on()) return;
    BYTE *base=(BYTE *)GetModuleHandleW(NULL);
    if(!base) return;
    int a=iat_patch(base,"KERNEL32.dll","CompareStringW",(void *)cmp_w,(void **)&cmpw_orig);
    int b=iat_patch(base,"KERNEL32.dll","CompareStringEx",(void *)cmp_ex,(void **)&cmpex_orig);
    char msg[64],*p=msg,*end=msg+sizeof(msg)-3;
    const char *h="cmp hooks: CompareStringW=";
    while(*h&&p<end)*p++=*h++;
    *p++=a?'1':'0';
    const char *m=" CompareStringEx=";
    while(*m&&p<end)*p++=*m++;
    *p++=b?'1':'0';
    *p++='\r';*p++='\n';*p=0;
    log_line(msg);
}

__declspec(dllexport) DWORD WINAPI Wite2CN_Initialize(void *unused) {
    (void)unused;
    if(InterlockedCompareExchange(&initialized,1,0))return 2;
    DWORD n=GetModuleFileNameW(own_module,root,MAX_PATH);
    if(n==0 || n>=MAX_PATH-40)return 0;
    while(n && root[n-1]!=L'\\')--n;
    if(!n)return 0;root[n-1]=0;
    resolve_image();
    if(!load_map()) {log_line("FAILED: translation package invalid\r\n");return 0;}
    load_bypass();
    BYTE *base=(BYTE *)GetModuleHandleW(NULL);
    if(!base || !install_calls(base)) return 0;
    install_cmp();
    install_io();
    install_conv(base);
    install_wcstombs(base);
    install_w2n(base);
    install_codecvt(base);
    /* The optional crest hook runs off the launcher's initialization path. */
    CreateThread(NULL,0,crest_worker,NULL,0,NULL);
    return 1;
}
BOOL WINAPI DllMain(HINSTANCE instance,DWORD reason,LPVOID reserved) {
    (void)reserved;
    if(reason==DLL_PROCESS_ATTACH) {own_module=instance;DisableThreadLibraryCalls(instance);}
    return TRUE;
}

#ifdef W2CN_TEST
/* 离线测试：只操作合成的内存镜像，不加载、不启动任何游戏可执行文件。 */
static const WCHAR *__attribute__((thiscall)) fake_lookup(void *self,const WCHAR *s,int flag) {
    if(self!=(void *)(UINT_PTR)0x12345678 || flag!=7)ExitProcess(80);
    return s;
}
#ifdef W2CN_TEST
static void __attribute__((thiscall)) stub_assign(void *self,const char *s,unsigned n) {
    char *b=(char *)self;
    unsigned cap=*(unsigned *)((char *)self+0x14);
    char *dst=(cap>0x0fu)?*(char **)self:b;
    for(unsigned i=0;i<n;++i) dst[i]=s[i];
    dst[n]=0;
    *(unsigned *)((char *)self+0x10)=n;
}
static void __attribute__((thiscall)) stub_push(void *self,char c) {
    unsigned cap=*(unsigned *)((char *)self+0x14);
    char *dst=(cap>0x0fu)?*(char **)self:(char *)self;
    unsigned n=*(unsigned *)((char *)self+0x10);
    dst[n]=c;dst[n+1]=0;
    *(unsigned *)((char *)self+0x10)=n+1;
}
typedef unsigned char (__attribute__((fastcall)) *ConvFn)(const void *,void *);
#endif
static void report(HANDLE out,const char *m) { DWORD wrote; WriteFile(out,m,(DWORD)lstrlenA(m),&wrote,NULL); }
int main(void) {
    own_module=GetModuleHandleW(NULL);
    resolve_image();
    DWORD n=GetModuleFileNameW(own_module,root,MAX_PATH);
    while(n && root[n-1]!=L'\\')--n;
    if(!n)return 81;
    root[n-1]=0;
    sig_tries=0;
    HANDLE out=GetStdHandle(STD_OUTPUT_HANDLE);
    static const WCHAR sample[]=L"Game Options";
    DWORD image_size=0x100000;
    BYTE *image=(BYTE *)VirtualAlloc(NULL,image_size,MEM_RESERVE|MEM_COMMIT,PAGE_EXECUTE_READWRITE);
    if(!image)return 85;
    BYTE *target=image+0x80000;
    copy_bytes(target,lookup_sig,sizeof(lookup_sig));
    const BYTE body[]={0x81,0xc4,0xfc,0x0a,0,0,0x8b,0x44,0x24,0x04,0xc2,0x08,0x00};
    copy_bytes(target+sizeof(lookup_sig),body,sizeof(body));
    DWORD offsets[]={0x10000,0x20000};
    for(int i=0;i<2;++i) {
        BYTE *start=image+offsets[i];
        start[0]=0x6a;start[1]=0x07;                       /* push 7            */
        start[2]=0x68;                                      /* push L"Game..."   */
        uint32_t text=(uint32_t)(UINT_PTR)sample;copy_bytes(start+3,&text,4);
        start[7]=0xb9;                                      /* mov ecx,this      */
        uint32_t object=0x12345678;copy_bytes(start+8,&object,4);
        BYTE *site=start+12;                                /* call lookup; ret  */
        site[0]=0xe8;
        int32_t rel=(int32_t)(target-(site+5));
        copy_bytes(site+1,&rel,4);
        site[5]=0xc3;
    }
    /* 诱饵：在真函数之前放一份同样的函数头，但没有任何调用点指向它 */
    BYTE *decoy=image+0x1000;
    copy_bytes(decoy,lookup_sig,sizeof(lookup_sig));
    BYTE *copy2=(BYTE *)VirtualAlloc(NULL,image_size,MEM_RESERVE|MEM_COMMIT,PAGE_EXECUTE_READWRITE);
    if(!copy2)return 86;
    copy_bytes(copy2,image,image_size);
    copy2[0x80000]=0x90;
    if(install_at(copy2,image_size)) {report(out,"FAIL: accepted image without signature\r\n");return 87;}
    VirtualFree(copy2,0,MEM_RELEASE);
    if(!install_at(image,image_size)) {report(out,"FAIL: signature present but not hooked\r\n");return 88;}
    typedef const WCHAR *(*Thunk)(void);
    for(int round=0;round<5000;++round) for(int j=0;j<2;++j) {
        Thunk call=(Thunk)(image+offsets[j]);
        const WCHAR *value=call();
        if(!value||!value[0]) {report(out,"FAIL: trampoline returned null\r\n");return 89;}
        if(!equal_string(value,sample)) {report(out,"FAIL: trampoline changed text\r\n");return 91;}
    }
    static const WCHAR localized[]=L"1st 装甲师";
    static const WCHAR original[]=L"1st Panzer Division";
    static const WCHAR crest_path[]=L"//Sym//GE//1st 装甲师.tga";
    static const WCHAR non_crest[]=L"//Tiles//CLEAR//CLEAR_001.tga";
    static const WCHAR unknown_crest[]=L"//Sym//GE//unknown.tga";
    Entry test_entries[2]={{0}};
    uint32_t test_hash=hash_string(localized),test_slot=test_hash&1u;
    test_entries[test_slot].key=localized;test_entries[test_slot].value=original;test_entries[test_slot].hash=test_hash;
    crest_table=test_entries;crest_mask=1;
    WCHAR rewritten[512];
    const WCHAR *restored=restore_crest(crest_path,rewritten,512);
    if(!equal_string(restored,L"//Sym//GE//1st Panzer Division.tga")) {report(out,"FAIL: crest path was not restored\r\n");return 93;}
    if(restore_crest(non_crest,rewritten,512)!=non_crest) {report(out,"FAIL: non-crest path was changed\r\n");return 94;}
    restored=restore_crest(unknown_crest,rewritten,512);
    if(!equal_string(restored,unknown_crest)) {report(out,"FAIL: unknown crest path was changed\r\n");return 95;}
    /* 地图标签键归一化：精确表未命中时，大小写/空白变体必须接回同一译文；
       无关文本一个字都不能改。 */
    static const WCHAR spaced_city[]=L"M o s c o w";
    static const WCHAR upper_city[]=L"MOSCOW";
    static const WCHAR padded_city[]=L"  M O S C O W  ";
    static const WCHAR city_zh[]=L"莫斯科";
    static const WCHAR unrelated[]=L"Unrelated Label";
    Entry exact[4]={{0}};
    uint32_t exact_hash=hash_string(spaced_city),exact_slot=exact_hash&3u;
    exact[exact_slot].key=spaced_city;exact[exact_slot].value=city_zh;exact[exact_slot].hash=exact_hash;
    table=exact;table_mask=3;entry_count=1;
    if(!build_norm_index()) {report(out,"FAIL: normalized index was not built\r\n");return 96;}
    if(translate(upper_city)!=city_zh) {report(out,"FAIL: uppercase map label was not normalized\r\n");return 97;}
    if(translate(padded_city)!=city_zh) {report(out,"FAIL: padded map label was not normalized\r\n");return 98;}
    if(translate(unrelated)!=unrelated) {report(out,"FAIL: unrelated text was rewritten by the normalized index\r\n");return 99;}
    /* 地址覆盖：同一条字面量在引擎里可能有两种角色。用两个不同位置的同一个
       "CITY" 验证——登记过的地址返回该地址的译文，堆上的副本照旧走词典。 */
    static const WCHAR pin_city[]=L"CITY";
    static const WCHAR ui_city[]=L"城市";
    Entry pinned[4]={{0}};
    uint32_t pin_hash=hash_string(pin_city),pin_slot=pin_hash&3u;
    pinned[pin_slot].key=pin_city;pinned[pin_slot].value=pin_city;pinned[pin_slot].hash=pin_hash;
    table=pinned;table_mask=3;entry_count=1;
    uint32_t pin_rva=(uint32_t)((ULONG_PTR)pin_city-(ULONG_PTR)image_base);
    if(!addr_push(pin_rva,ui_city)) {report(out,"FAIL: address table allocation\r\n");return 100;}
    if(translate(pin_city)!=ui_city) {report(out,"FAIL: address override was not applied\r\n");return 101;}
    WCHAR *heap_city=(WCHAR *)HeapAlloc(GetProcessHeap(),0,8*sizeof(WCHAR));
    if(!heap_city)return 102;
    for(int k=0;k<5;++k) heap_city[k]=pin_city[k];
    /* 词典值就是原文，所以只比文本：指针身份在 v1.10.7 起按「交回源指针」处理。 */
    if(!equal_string(translate(heap_city),pin_city)) {report(out,"FAIL: heap copy of a pinned literal must use the dictionary\r\n");return 103;}
    HeapFree(GetProcessHeap(),0,heap_city);
    if(addr_table) HeapFree(GetProcessHeap(),0,addr_table);
    addr_table=NULL;addr_count=0;addr_cap=0;
    /* 地址跳过：美术路径片段（'-red' 拼进 //Gui//frame%s.tga）在登记地址必须原样
       返回；同一文本的堆副本仍按词典翻译（别处也许真是可译文字）。 */
    static const WCHAR art_frag[]=L"-red";
    static const WCHAR frag_zh[]=L"红";
    Entry frag_table[4]={{0}};
    uint32_t frag_hash=hash_string(art_frag),frag_slot=frag_hash&3u;
    frag_table[frag_slot].key=art_frag;frag_table[frag_slot].value=frag_zh;frag_table[frag_slot].hash=frag_hash;
    table=frag_table;table_mask=3;entry_count=1;
    uint32_t frag_rva=(uint32_t)((ULONG_PTR)art_frag-(ULONG_PTR)image_base);
    if(!skip_push(frag_rva)) {report(out,"FAIL: skip table allocation\r\n");return 108;}
    if(translate(art_frag)!=art_frag) {report(out,"FAIL: art path fragment was translated at its registered address\r\n");return 109;}
    WCHAR *heap_frag=(WCHAR *)HeapAlloc(GetProcessHeap(),0,8*sizeof(WCHAR));
    if(!heap_frag)return 110;
    for(int k=0;k<5;++k) heap_frag[k]=art_frag[k];
    if(translate(heap_frag)!=frag_zh) {report(out,"FAIL: heap copy of a skipped fragment must still be translated\r\n");return 111;}
    HeapFree(GetProcessHeap(),0,heap_frag);
    if(skip_count!=1) {report(out,"FAIL: skip table must hold exactly one entry\r\n");return 112;}
    if(skip_table) HeapFree(GetProcessHeap(),0,skip_table);
    skip_table=NULL;skip_count=0;skip_cap=0;
    /* 检索输入：小写、无空白、堆缓冲的英文必须原样返回，不能被归一化索引吃掉。 */
    static const WCHAR guard_key[]=L"Guard";
    static const WCHAR guard_zh[]=L"近卫";
    static const WCHAR typed_text[]=L"guard";
    Entry guard_table[4]={{0}};
    uint32_t guard_hash=hash_string(guard_key),guard_slot=guard_hash&3u;
    guard_table[guard_slot].key=guard_key;guard_table[guard_slot].value=guard_zh;guard_table[guard_slot].hash=guard_hash;
    table=guard_table;table_mask=3;entry_count=1;
    if(!build_norm_index()) {report(out,"FAIL: guard index was not built\r\n");return 104;}
    WCHAR *typed=(WCHAR *)HeapAlloc(GetProcessHeap(),0,8*sizeof(WCHAR));
    if(!typed)return 105;
    for(int k=0;k<6;++k) typed[k]=typed_text[k];
    if(translate(typed)!=typed) {report(out,"FAIL: typed lowercase text was translated by the normalized index\r\n");return 106;}
    if(translate(guard_key)!=guard_zh) {report(out,"FAIL: exact key stopped being translated\r\n");return 107;}
    HeapFree(GetProcessHeap(),0,typed);
    table=NULL;
    /* 组合行：数字先拼进串里，词典键永远命中不了，只能按模式重排。 */
    const WCHAR *fo=fmt_translate(L"Auto  ( mission 169 / escort 224 )");
    int got=0;
    if(fo) for(const WCHAR *s=fo;*s;++s) if(s[0]=='1'&&s[1]=='6'&&s[2]=='9') got=1;
    if(!fo||!got||fo[0]!=0x81EA) {report(out,"FAIL: combined Auto line was not rewritten with its numbers\r\n");return 113;}
    const WCHAR *fa=fmt_translate(L"Assigned Air Directives 31 (15) / MAX 32");
    got=0;
    if(fa) for(const WCHAR *s=fa;*s;++s) if(s[0]=='3'&&s[1]=='1') got=1;
    if(!fa||!got) {report(out,"FAIL: Assigned Air Directives line was not rewritten\r\n");return 114;}
    if(fmt_translate(L"Auto ( mission x / escort 1 )")) {report(out,"FAIL: malformed combined line matched\r\n");return 115;}
    /* 逐键旁路：只有列进表的键原样返回，其余照常翻译。 */
    static const WCHAR byp_key[]=L"TACB";
    Entry byp[4]={{0}};
    uint32_t bh=hash_string(byp_key),bs=bh&3u;
    byp[bs].key=byp_key;byp[bs].value=byp_key;byp[bs].hash=bh;
    bypass_table=byp;bypass_mask=3;bypass_count=1;
    if(!bypass_lookup(L"TACB")) {report(out,"FAIL: bypass table missed a listed key\r\n");return 116;}
    if(bypass_lookup(L"LB")) {report(out,"FAIL: bypass table matched an unlisted key\r\n");return 117;}
    bypass_table=NULL;bypass_count=0;
    static WCHAR *pfx[1]; pfx[0]=L"Luftflotte"; bypass_prefixes=pfx; bypass_prefix_count=1;
    if(!bypass_lookup(L"Luftflotte 4")) {report(out,"FAIL: bypass prefix missed a matching key\r\n");return 118;}
    if(bypass_lookup(L"Auto")) {report(out,"FAIL: bypass prefix matched an unrelated key\r\n");return 119;}
    bypass_prefixes=NULL;bypass_prefix_count=0;
    /* 名称守卫：航队名交回源指针；带兵种后缀的部队名仍照常翻译。 */
    static const WCHAR g_lf[]=L"Luftflotte 4";
    static const WCHAR g_fd[]=L"Luftwaffe Field Division";
    static const WCHAR g_fk[]=L"Flieger Fuehrer Ostsee";
    if(!name_guard(g_lf)) {report(out,"FAIL: air fleet name was not guarded\r\n");return 120;}
    if(!name_guard(g_fk)) {report(out,"FAIL: fliegerkorps name was not guarded\r\n");return 121;}
    if(name_guard(g_fd)) {report(out,"FAIL: Luftwaffe field unit was guarded as an air fleet name\r\n");return 122;}
    if(translate(g_lf)!=g_lf) {report(out,"FAIL: guarded name was not returned as the source pointer\r\n");return 123;}
    /* 恒等钉死：词典值与原文字面相同也必须交回源指针（显示不变、对象身份不变）。 */
    static const WCHAR id_key[]=L"LW Kdo East";
    Entry idt[4]={{0}};
    WCHAR *id_val=(WCHAR *)HeapAlloc(GetProcessHeap(),0,16*sizeof(WCHAR));
    if(!id_val)return 131;
    { int k=0; for(;id_key[k];++k) id_val[k]=id_key[k]; id_val[k]=0; }
    uint32_t idh=hash_string(id_key),ids=idh&3u;
    idt[ids].key=id_key;idt[ids].value=id_val;idt[ids].hash=idh;
    table=idt;table_mask=3;entry_count=1;
    if(translate(id_key)!=id_key) {report(out,"FAIL: identity entry did not return the source pointer\r\n");return 132;}
    HeapFree(GetProcessHeap(),0,id_val);
    /* 载入期名字窗口：w_weather.dat 之后的 HQ 名原样返回，LockIn 之后恢复翻译。 */
    static const WCHAR lw_key[]=L"PVO";
    static const WCHAR lw_zh[]=L"防空部队";
    static const WCHAR lw_anchor[]=L"GenData\\w_weather.dat";
    static const WCHAR lw_stop[]=L"5 LockIn gGameOption IN";
    Entry lwt[8]={{0}};
    uint32_t lwh=hash_string(lw_key),lws=lwh&7u;
    lwt[lws].key=lw_key;lwt[lws].value=lw_zh;lwt[lws].hash=lwh;
    table=lwt;table_mask=7;entry_count=1;
    load_window=0;
    translate(lw_anchor);
    if(load_window!=200) {report(out,"FAIL: weather anchor did not open the load window\r\n");return 133;}
    if(translate(lw_key)!=lw_key) {report(out,"FAIL: name inside the load window was translated\r\n");return 134;}
    translate(lw_stop);
    if(load_window!=0) {report(out,"FAIL: LockIn did not close the load window\r\n");return 135;}
    if(translate(lw_key)!=lw_zh) {report(out,"FAIL: name after the load window was not translated\r\n");return 136;}
    load_window=0;
    /* HQ 名合成窗口（v1.10.9）：载入期引擎用 "%s %s" 拼 HQ 显示名，
       其后的一批名字分片必须原样交回源指针，LockIn 之后恢复查表。 */
    load_phase=0; hq_window=0;
    translate(lw_anchor);
    translate(L"%s %s");
    if(hq_window<=0) {report(out,"FAIL: HQ compose anchor did not open the name window\r\n");return 137;}
    if(translate(lw_key)!=lw_key) {report(out,"FAIL: HQ name part was translated inside the compose window\r\n");return 138;}
    translate(lw_stop);
    if(translate(lw_key)!=lw_zh) {report(out,"FAIL: HQ name part still bypassed after LockIn\r\n");return 139;}
    table=NULL;
    /* 原地改写：译文写回调用方缓冲区，指针不变；译文装不下时必须放弃。 */
    static WCHAR ipbuf[64],iplong[64];
    static const WCHAR ip_key[]=L"Luftflotte 7";
    static const WCHAR ip_zh[]=L"第7航空队";
    static const WCHAR ip_long[]=L"Luftflotte 7 with a suffix that will never fit";
    Entry ipt[8]={{0}};
    uint32_t iph=hash_string(ip_key),ips=iph&7u,ii;
    ipt[ips].key=ip_key;ipt[ips].value=ip_zh;ipt[ips].hash=iph;
    table=ipt;table_mask=7;entry_count=1;
    image_base=(BYTE *)0x10000000; image_size=0x1000;
    for(ii=0;ii<ip_key[ii];++ii) ipbuf[ii]=ip_key[ii]; ipbuf[ii]=0;
    if(!inplace_name(ipbuf)) {report(out,"FAIL: in-place rewrite refused a short translation\r\n");return 124;}
    if(!equal_string(ipbuf,ip_zh)) {report(out,"FAIL: in-place rewrite produced the wrong text\r\n");return 125;}
    for(ii=0;ii<ip_key[ii];++ii) iplong[ii]=ip_key[ii]; iplong[ii]=0;
    ipt[ips].value=ip_long;
    if(inplace_name(iplong)) {report(out,"FAIL: in-place rewrite accepted a translation that does not fit\r\n");return 126;}
    ipt[ips].value=ip_zh;
    /* 翻译感知比较：中文名与英文原名必须判等（引擎筛选航空队时就是这样比的），
       无关串与空串必须判不等。 */
    if(!cmp_tr_equal(L"第7航空队",-1,L"Luftflotte 7",-1)) {report(out,"FAIL: translated name did not compare equal\r\n");return 127;}
    if(!cmp_tr_equal(L"Luftflotte 7",-1,L"第7航空队",-1)) {report(out,"FAIL: original name did not compare equal\r\n");return 128;}
    if(cmp_tr_equal(L"第7航空队",-1,L"Luftflotte 8",-1)) {report(out,"FAIL: different names compared equal\r\n");return 129;}
    if(cmp_tr_equal(L"",0,L"Luftflotte 7",7)) {report(out,"FAIL: empty string compared equal\r\n");return 130;}
    image_base=NULL; image_size=0;
    /* 宽→ANSI 接管：中文必须转成 GBK 字节（引擎原函数只取低字节，
       文件名与 CSV 单元格因此全废）。顺带验证补丁只写在签名匹配处。 */
    {
        char gb[64];int na=0;
        if(conv_to_gbk(L"Axis",4,gb,(int)sizeof(gb),&na)!=4||na||gb[0]!='A'||gb[3]!='s') {
            report(out,"FAIL: ASCII passthrough in conv_to_gbk\r\n");return 140;
        }
        static const WCHAR cn[]=L"轴心国";
        na=0;
        if(conv_to_gbk(cn,3,gb,(int)sizeof(gb),&na)!=6||!na) {
            report(out,"FAIL: Chinese was not converted by conv_to_gbk\r\n");return 141;
        }
        const unsigned char *u=(const unsigned char *)gb;
        if(u[0]!=0xD6||u[1]!=0xE1||u[2]!=0xD0||u[3]!=0xC4||u[4]!=0xB9||u[5]!=0xFA) {
            report(out,"FAIL: GBK bytes of the sample string are wrong\r\n");return 142;
        }
        na=0;
        if(conv_to_gbk(cn,3,gb,4,&na)!=-1) {report(out,"FAIL: conv_to_gbk ignored the buffer limit\r\n");return 143;}
        const DWORD cimg=0x120000;
        BYTE *fake=(BYTE *)VirtualAlloc(NULL,cimg,MEM_RESERVE|MEM_COMMIT,PAGE_EXECUTE_READWRITE);
        if(!fake)return 144;
        copy_bytes(fake+RVA_CONV,conv_sig,sizeof(conv_sig));
        if(!install_conv(fake)) {report(out,"FAIL: conv patch was not installed\r\n");return 145;}
        if(fake[RVA_CONV]!=0xE9) {report(out,"FAIL: conv patch opcode missing\r\n");return 146;}
        int32_t crel=0;copy_bytes(&crel,fake+RVA_CONV+1,4);
        if((BYTE *)(UINT_PTR)(fake+RVA_CONV+5+crel)!=(BYTE *)(UINT_PTR)conv_hook) {
            report(out,"FAIL: conv patch jumps to the wrong address\r\n");return 147;
        }
        copy_bytes(fake+RVA_CONV,conv_sig,sizeof(conv_sig));
        fake[RVA_CONV+9]^=0x01;                    /* 破坏签名第 10 字节 */
        if(install_conv(fake)) {report(out,"FAIL: conv patch accepted a mismatched signature\r\n");return 148;}
        if(fake[RVA_CONV]!=0x53||fake[RVA_CONV+9]!=(BYTE)(conv_sig[9]^0x01)) {
            report(out,"FAIL: conv patch wrote over a mismatched site\r\n");return 149;
        }
        VirtualFree(fake,0,MEM_RELEASE);
    }
    /* 端到端：按引擎约定（ecx=源 std::wstring，edx=目标 std::string）直接调用被换上的
       hook，确认中文变 GBK、ASCII 不变、超长串走回退、空串安全。 */
    {
        conv_assign=stub_assign;conv_push=stub_push;
        ConvFn conv=(ConvFn)(UINT_PTR)conv_hook;
        struct { WCHAR buf[8];unsigned size,cap; } ws;
        struct { char buf[16];unsigned size,cap; } ss;
        for(int i=0;i<8;++i) ws.buf[i]=0;
        for(int i=0;i<16;++i) ss.buf[i]=0;
        ss.size=0;ss.cap=0x0f;
        ws.buf[0]=0x8F74;ws.buf[1]=0x5FC3;ws.buf[2]=0x56FD;ws.size=3;ws.cap=7;
        conv(&ws,&ss);
        if(ss.size!=6||ss.buf[6]!=0) {report(out,"FAIL: hook did not emit six GBK bytes\r\n");return 150;}
        if((unsigned char)ss.buf[0]!=0xD6||(unsigned char)ss.buf[1]!=0xE1||(unsigned char)ss.buf[5]!=0xFA) {
            report(out,"FAIL: hook emitted wrong GBK bytes\r\n");return 151;
        }
        ws.buf[0]='A';ws.buf[1]='x';ws.buf[2]='i';ws.buf[3]='s';ws.buf[4]=0;ws.size=4;
        conv(&ws,&ss);
        if(ss.size!=4||ss.buf[0]!='A'||ss.buf[3]!='s'||ss.buf[4]!=0) {
            report(out,"FAIL: hook changed ASCII text\r\n");return 152;
        }
        ws.size=0;
        conv(&ws,&ss);
        if(ss.size!=0||ss.buf[0]!=0) {report(out,"FAIL: hook mishandled an empty string\r\n");return 153;}
        const unsigned blen=1503;
        WCHAR *big=(WCHAR *)VirtualAlloc(NULL,(blen+8)*sizeof(WCHAR),MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);
        char *ob=(char *)VirtualAlloc(NULL,8192,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);
        if(!big||!ob)return 154;
        for(unsigned i=0;i<1500;++i) big[i]=L'a';
        big[1500]=0x8F74;big[1501]=0x5FC3;big[1502]=0x56FD;
        struct { WCHAR *ptr;WCHAR fill[6];unsigned size,cap; } wl;   /* 16 字节缓冲 + size@0x10 + cap@0x14 */
        struct { char *ptr;char fill[12];unsigned size,cap; } sl;
        wl.ptr=big;wl.size=blen;wl.cap=0x800;
        sl.ptr=ob;sl.size=0;sl.cap=0x1000;
        conv(&wl,&sl);
        if(sl.size!=1506) {report(out,"FAIL: long string was not converted completely\r\n");return 155;}
        if(ob[1499]!='a'||(unsigned char)ob[1500]!=0xD6||(unsigned char)ob[1505]!=0xFA) {
            report(out,"FAIL: long string conversion landed on wrong bytes\r\n");return 156;
        }
        VirtualFree(big,0,MEM_RELEASE);VirtualFree(ob,0,MEM_RELEASE);
    }
    /* wcstombs 接管：日志正文与日志/存档文件名走 CRT wcstombs（C locale 遇中文
       整串失败，调用者仍按字符数补 NUL → 日志正文出现上一轮的旧堆内容）。 */
    {
        char gb[64];
        size_t g1=wcstombs_gbk(gb,L"Axis",sizeof(gb));
        if(g1!=4||gb[0]!='A'||gb[3]!='s'||gb[4]!=0) {report(out,"FAIL: wcstombs_gbk changed ASCII\r\n");return 167;}
        static const WCHAR cn2[]=L"轴心国";
        size_t g2=wcstombs_gbk(gb,cn2,sizeof(gb));
        const unsigned char *u2=(const unsigned char *)gb;
        if(g2!=6||u2[0]!=0xD6||u2[1]!=0xE1||u2[2]!=0xD0||u2[3]!=0xC4||u2[4]!=0xB9||u2[5]!=0xFA||gb[6]!=0) {
            report(out,"FAIL: wcstombs_gbk did not emit GBK bytes\r\n");return 168;
        }
        if(wcstombs_gbk(NULL,cn2,0)!=6) {report(out,"FAIL: wcstombs_gbk returned wrong size\r\n");return 169;}
        size_t g3=wcstombs_gbk(gb,cn2,4);
        if(g3!=2||(unsigned char)gb[0]!=0xD6||(unsigned char)gb[1]!=0xE1||gb[2]!=0) {
            report(out,"FAIL: wcstombs_gbk truncated at a wrong boundary\r\n");return 170;
        }
        size_t g6=wcstombs_gbk(gb,cn2,5);
        if(g6!=4||(unsigned char)gb[2]!=0xD0||(unsigned char)gb[3]!=0xC4||gb[4]!=0) {
            report(out,"FAIL: wcstombs_gbk kept too few characters\r\n");return 184;
        }
        size_t g4=wcstombs_gbk(gb,cn2,3);
        if(g4!=2||(unsigned char)gb[0]!=0xD6||(unsigned char)gb[1]!=0xE1||gb[2]!=0) {
            report(out,"FAIL: wcstombs_gbk split a double byte character\r\n");return 181;
        }
        /* 完整放下时必须全部转换（n == 需要的字节数），且不越界写。 */
        char tight[8];
        for(int ti=0;ti<8;++ti) tight[ti]=0x55;
        size_t g5=wcstombs_gbk(tight,cn2,6);
        if(g5!=6||(unsigned char)tight[0]!=0xD6||(unsigned char)tight[5]!=0xFA) {
            report(out,"FAIL: wcstombs_gbk dropped bytes that fit exactly\r\n");return 182;
        }
        if((unsigned char)tight[6]!=0x55) {report(out,"FAIL: wcstombs_gbk wrote past the buffer\r\n");return 183;}
        const DWORD wimg=0x4E0000;
        BYTE *wf=(BYTE *)VirtualAlloc(NULL,wimg,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);
        if(!wf)return 171;
        copy_bytes(wf+RVA_WCSTOMBS,wcstombs_sig,sizeof(wcstombs_sig));
        if(!install_wcstombs(wf)) {report(out,"FAIL: wcstombs patch was not installed\r\n");return 172;}
        if(wf[RVA_WCSTOMBS]!=0xE9) {report(out,"FAIL: wcstombs patch opcode missing\r\n");return 173;}
        int32_t wrel=0;copy_bytes(&wrel,wf+RVA_WCSTOMBS+1,4);
        if((BYTE *)(UINT_PTR)(wf+RVA_WCSTOMBS+5+wrel)!=(BYTE *)(UINT_PTR)wcstombs_hook) {
            report(out,"FAIL: wcstombs patch jumps to the wrong address\r\n");return 174;
        }
        copy_bytes(wf+RVA_WCSTOMBS,wcstombs_sig,sizeof(wcstombs_sig));
        wf[RVA_WCSTOMBS+10]^=0x01;
        if(install_wcstombs(wf)) {report(out,"FAIL: wcstombs patch accepted a mismatched signature\r\n");return 175;}
        if(wf[RVA_WCSTOMBS]!=wcstombs_sig[0]) {report(out,"FAIL: wcstombs patch wrote over a mismatched site\r\n");return 176;}
        /* 容量翻倍：4 处签名都在时必须全打；有一处签名不符时必须跳过那一处。 */
        for(unsigned i=0;i<sizeof(w2n_sites)/sizeof(w2n_sites[0]);++i) copy_bytes(wf+w2n_sites[i],w2n_sig,sizeof(w2n_sig));
        if(install_w2n(wf)!=4) {report(out,"FAIL: w2n patch missed a helper site\r\n");return 177;}
        for(unsigned i=0;i<sizeof(w2n_sites)/sizeof(w2n_sites[0]);++i) {
            BYTE *t=wf+w2n_sites[i];
            if(t[0]!=0x2b||t[1]!=0xf1||t[2]!=0x90||t[3]!=0x90) {report(out,"FAIL: w2n patch wrote the wrong bytes\r\n");return 178;}
            if(t[6]!=0x00||t[7]!=0x08||t[8]!=0x00||t[9]!=0x00) {report(out,"FAIL: w2n patch did not raise the 1024 character limit\r\n");return 185;}
        }
        for(unsigned i=0;i<sizeof(w2n_sites)/sizeof(w2n_sites[0]);++i) copy_bytes(wf+w2n_sites[i],w2n_sig,sizeof(w2n_sig));
        wf[w2n_sites[1]+1]^=0x01;
        if(install_w2n(wf)!=3) {report(out,"FAIL: w2n patch did not skip a mismatched site\r\n");return 179;}
        if(wf[w2n_sites[1]+1]==0x90) {report(out,"FAIL: w2n patch wrote over a mismatched site\r\n");return 180;}
        if(wf[w2n_sites[1]+7]!=0x04) {report(out,"FAIL: w2n patch touched the limit of a mismatched site\r\n");return 186;}
        VirtualFree(wf,0,MEM_RELEASE);
    }
    /* codecvt 接管：CSV 单元格与日志正文走 std::basic_filebuf<wchar_t>，其 do_out
       用的是 CRT wcrtomb（C locale），遇中文即 error、filebuf 当场停止写出。
       补丁必须换掉虚表的 do_out / do_max_length 两槽，且输出必须是 GBK。 */
    {
        const DWORD cimg2=0x520000;
        BYTE *fake2=(BYTE *)VirtualAlloc(NULL,cimg2,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);
        if(!fake2)return 157;
        DWORD *vt=(DWORD *)(fake2+RVA_CODECVT_VT);
        vt[CODECVT_SLOT_DO_OUT]=(DWORD)(UINT_PTR)(fake2+RVA_CODECVT_DO_OUT);
        vt[CODECVT_SLOT_MAXLEN]=(DWORD)(UINT_PTR)(fake2+RVA_CODECVT_MAXLEN);
        if(!install_codecvt(fake2)) {report(out,"FAIL: codecvt patch was not installed\r\n");return 158;}
        if(vt[CODECVT_SLOT_DO_OUT]!=(DWORD)(UINT_PTR)codecvt_do_out) {
            report(out,"FAIL: codecvt do_out slot was not replaced\r\n");return 159;
        }
        if(vt[CODECVT_SLOT_MAXLEN]!=(DWORD)(UINT_PTR)codecvt_maxlen) {
            report(out,"FAIL: codecvt max_length slot was not replaced\r\n");return 160;
        }
        typedef int (__attribute__((thiscall)) *DoOut)(void *,void *,const WCHAR *,const WCHAR *,const WCHAR **,char *,char *,char **);
        DoOut fn=(DoOut)(UINT_PTR)vt[CODECVT_SLOT_DO_OUT];
        static const WCHAR csrc[]=L"AB轴心国CD";
        char cdst[64];const WCHAR *cnext=NULL;char *ctnext=NULL;
        int rc=fn(fake2,NULL,csrc,csrc+7,&cnext,cdst,cdst+sizeof(cdst),&ctnext);
        if(rc!=0||cnext!=csrc+7||(ctnext-cdst)!=10) {
            report(out,"FAIL: codecvt do_out did not convert the sample text\r\n");return 161;
        }
        const unsigned char *g=(const unsigned char *)cdst;
        if(g[0]!='A'||g[1]!='B'||g[2]!=0xD6||g[3]!=0xE1||g[7]!=0xFA||g[8]!='C'||g[9]!='D') {
            report(out,"FAIL: codecvt do_out emitted wrong GBK bytes\r\n");return 162;
        }
        /* 目标缓冲区不足：必须返回 partial(1) 且停在中文字符之前，不许吞字符。 */
        for(int i=0;i<64;++i) cdst[i]=0;
        const WCHAR *cnext2=NULL;char *ctnext2=NULL;
        rc=fn(fake2,NULL,csrc,csrc+7,&cnext2,cdst,cdst+3,&ctnext2);
        if(rc!=1||cnext2!=csrc+2||(ctnext2-cdst)!=2||cdst[0]!='A'||cdst[1]!='B') {
            report(out,"FAIL: codecvt do_out mishandled a short buffer\r\n");return 163;
        }
        if(codecvt_maxlen(fake2)!=8) {report(out,"FAIL: codecvt max_length is not 8\r\n");return 164;}
        /* 槽位对不上时必须拒绝打补丁，一个字节都不许写。 */
        vt[CODECVT_SLOT_DO_OUT]=(DWORD)(UINT_PTR)(fake2+RVA_CODECVT_DO_OUT);
        vt[CODECVT_SLOT_MAXLEN]=0;
        if(install_codecvt(fake2)) {report(out,"FAIL: codecvt patch accepted a mismatched vtable\r\n");return 165;}
        if(vt[CODECVT_SLOT_DO_OUT]!=(DWORD)(UINT_PTR)(fake2+RVA_CODECVT_DO_OUT)) {
            report(out,"FAIL: codecvt patch wrote over a mismatched vtable\r\n");return 166;
        }
        VirtualFree(fake2,0,MEM_RELEASE);
    }
    if(install_at(image,image_size)) {report(out,"FAIL: double hook accepted\r\n");return 90;}
    if(decoy[0]!=lookup_sig[0]||decoy[9]!=lookup_sig[9]) {report(out,"FAIL: decoy signature was modified\r\n");return 92;}
    VirtualFree(image,0,MEM_RELEASE);
    report(out,"PASS: decoy skipped; 2 text call sites; 10000 thiscall round-trips; crest path restored; map-label variants normalized; unrelated paths unchanged\r\n");
    return 0;
}
#endif
