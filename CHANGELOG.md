# 更新日志

从 **v1.1.0** 起采用语义化版本（主.次.修订）。更早的日期标签 v2026.10.25 对应 v1.0.1。

| 版本 | 日期 | 一句话 |
|:--|:--|:--|
| v1.10.10 | 2026-12-05 | **游戏日志与指挥官报告导出修好**：玩家报「存档 logs 不生成四类 txt」「指挥官报告导出 16 张 CSV 只有表头」，根因是引擎**不用 WideCharToMultiByte**、自写宽→窄转换只取每个 wchar 的低字节：日志行经 `_wcstombs_l`（RVA `0x4C310A`）遇中文返回 `(size_t)-1` 一字节不写、容量还按**字符数**算；CR 导出经 `codecvt` 虚表 (vtable RVA `0x50D70C`) 的 `do_out`(slot 7) 同样断流。现接管四条路径改 CP936：`0x117760`（std::string 赋值）、`0x4C310A`（日志行 wcstombs）、`0x44AE51/0x44B010/0x44B10E/0x44B20D` 四个 helper 的容量改字节口径（`sar esi,1`→`nop`、上限 `0x400`→`0x800`）、`codecvt` slot 7/4。实测：日志 `EventLog(Turn 001 7-3-1943 苏联).txt` 56,010 B / 1,217 行、`DebugLog` 27,018 B / 384 行、`AirExecLog(Turn 001 7-3-1943 轴心).txt` 4,934 B，侧别词与正文全为正常 GBK 中文、无 `.tga` 泄漏；存档名 `Save turn 001 7-3-1943 苏联.sav`；CR 导出 16/16 完整（`Unit-Main` 490,910 B / 2,440 行、`Unit-Supply` 450,720 B、`Location-Industry` 207,047 B，中文单元格 48,980 处）。skip 层补 DebugLog 第二行模板 `0x58029C`（共 71 条），标题行与文件名保持原版 ASCII；保险丝 `logs\convoff.on` 可一键退回原行为 |
| v1.10.9 | 2026-11-23 | **师徽映射重建 + 可用航空作战群再加固 + 全剧本复查**：师徽映射表 `crest_names.bin` 由 3,257 条重建为 **5,464 条**（`mod/build_crest_map.py` 三条通道：剧本派生 3,255 / 整串反向查找 1,718 / 切分兜底 491），补上旧表算不到的**苏军 17 个坦克军/机械化军**逐军徽；覆盖 2,668/3,244 个实在词干（`Sym` 2,056/2,076、`Airsym` 613/1,169），其余 572 个多为下划线缩写，显示名保持英文、路径本来就对。`Air Army` / `Air Command` 两段从词典移入 `glossary/master_drops.json`（449→451 条），让查表直接交回调用方源指针，与 605 条 AOG 钉死一起保住「可用航空作战群」列表；`WitE2CN_Text.dll` 74,752 字节（新增合成 HQ 名自检、国码补 `FI`/`NW`）。全剧本复查：23 个剧本逐一核对（12 个有 `Dat/CSV`、11 个 DLC 只有加密 `.scn`），有符号的 13,388 个师级单位 **13,304 = 99.37%** 命中，未命中的 84 处全是未翻译的 `Fliegerkorps`（显示名即英文原名，无需还原），折算 100%；词典 74,511 条（文本 74,499 + 12 条地址键），四语言包缺字 0、24 道守卫全过 |
| v1.10.8 | 2026-11-22 | **部队详情 / 补给详情表头与缩写全面复查**：玩家报的 `FrRec`「自由日计数」→**实收货运**、`FrLost`「损失俘虏」→**损失货运**（手册 37.12.2：*freight received, in one ton increments* / *freight lost in transit*），`RGE`/`vMAN`/`vARM` 补**射程 / 软攻 / 硬攻**——三条从未进词典，因为 `integration/build_ui_missing.py:38-52` 只收「含空格 / 标点或首字母大写且含小写」的串，全大写与小写首字母缩写是收词盲区。同窗历史误译一并订正：`Front Armor`=装甲方面军→正面装甲、`Top Armor`=顶级装甲→顶部装甲、`First/Last Year·Month`=第一年/去年/上月→起始年·月/终止年·月、`Size:`=(大小→规模:、`Load Cost`=载入费用→装载成本、`Elements`=单位元素→分队、`Organic Support`=内置支援→建制支援、`Ammo/Need` 等五条「弹药需求」→「弹药/需求」、`4 - V.High Priority` 与 3 号撞名→极高优先级。共 **97 条词典键 + 1 条地址特化**（`0x5C18A0` 只把补给站表的 `Range` 改「距离」，武器射程不动）；词典 74,513 条（文本 74,501 + 12 条地址键）、24 道守卫全过、四语言包缺字 0；另收录两份工程评估（代码风险清单、显示层可行性） |
| v1.10.7 | 2026-11-20 | **「可用航空作战群」在小剧本空列表修好**：引擎在载入剧本时把航空队/航空军名当**名字对象**缓存，面板按指针身份筛选，凡查表交回的不是调用方源指针（英文钉死交回词典池副本、有中文译名的交回中文——`LW Kdo East`、`1st Air Army`、`PVO`、`Hungarian`、`Leningrad`…）的 HQ 行全被筛掉。1941 Campaign 主要显示 `Luftflotte 1/2/4`，被 v1.10.1 的三前缀守卫盖住，所以一直正常；AG A（DLC，无 `Dat/CSV`，605 条钉死表覆盖不到）、Intro1、Red God of War 就全空。现加「载入期名字窗口」（`w_weather.dat` → `5 LockIn gGameOption IN`，名字一律交回源指针）与「恒等条目回源指针」两条规则；顺手修好 trace 写 UTF-8 吞掉末字符的日志 bug（`Kharko`/`Kie`/`Wester` 一类截字）。词典与数据未动，仍 74,501 条；全剧本覆盖审计：23 个剧本逐一核对指挥部名归属（12 个有 CSV 的无一例外，11 个 DLC 走同一载入窗口），`audit_air_hq.py --check` 已接入 finalize |
| v1.10.6 | 2026-11-19 | **「兵器生产」改「武器生产」+ 大小写变体一刀切复查 + 语境术语守卫**：生产表行名按玩家口径统一为「武器生产」（13 个剧本的 `Ground.csv` 装备类别 ID 1489 / Type 107 与 `Armaments Production`、EXE `Armamanents production` 同步）；复查又抓出同一批「按大小写复用旧译」留下的错位——`AP HITS`=行政点伤害、`HE HITS`=穿甲弹命中（两行串位）、`AIR SUPER`=空优报警、`AMPHIB SUPPORT NORTH/SOUTH`=北支援/南支援、`STRATEGIC AIR DAY/NIGHT`=战略空袭日/夜、`GROUND ATTACK NORTH/SOUTH`=地面攻击北方/南方，以及 v1.10.4 只改到混合大小写键、`CAPACITY`/`BUILT`/`built` 仍是旧译的问题，全部对齐；`VVS KBF`/`VVS ChF` 两条机翻（苏空军高射炮部队）改为波罗的海舰队空军/黑海舰队空军（显示层仍按 AOG 恒等钉死保留英文）。新增 `glossary/context_terms.json` + `integration/check_context_terms.py` 守卫（48 条术语、13 行剧本 CSV、7 个禁用旧值），已接入 `finalize.py`；词典仍 74,501 条 |
| v1.10.5 | 2026-11-19 | **生产表 Port 等 12 处界面英文补上 + Major=少校 误译订正**：`Port`、`Rail`、`Victory`、`Frozen`、`Resource`、`Depot:`、`Snow:`、`(AA:` 等被「永不翻译」名单挡住的显示串改走 `@@RVA` 地址特化层（12 条，按 EXE 偏移定点放行，不动同名的图块/数据键）；顺带订正 `AXIS MAJOR`=轴心国少校、`ALLIED MINOR`=盟军次要单位、`Soviet Major Victory`=苏联少校胜利、`Major River:`=少校河流: 等 17 键。词典文本仍 74,489 条，另加 12 条地址键（合计 74,501） |
| v1.10.4 | 2026-11-19 | **三处界面误译订正**：飞行最低天气档 `Fair` 被复用成「非俄罗斯部队」，现按同块的 `Poor`=差、`Good`=良好、`Excellent`=优秀 对齐改「一般」（`> Fair` 同步）；生产表表头 `Capacity`「容量」→「产能」、`Built`「建造」→「已建成」；生产分区标题 `____ SPECIAL ____`「特殊技能」→「特别工业（其他工业）」。词典仍 74,489 条，四语言包 100% 命中、缺字 0 |
| v1.10.3 | 2026-11-19 | **「目录含有文件链接」误报修好**：Steam 库被「电脑管家」一类搬家工具改成目录联接（junction）后，启动器把游戏路径的祖先联接当成错误拒绝启动，报错还指向汉化包。现改用系统接口把游戏目录还原成真实路径（日志写「游戏目录经链接解析：… → …」），只有游戏目录**内部**真有链接才拦，提示也改准；启动器之外的文件一律未动 |
| v1.10.2 | 2026-11-19 | **航空队名中文显示定案 + 缩写同串异义二期 + 启动器竞态修复**：确认引擎按名字对象比对、整局不调用系统字符串比较函数，原地改写会污染引擎共用缓冲——航空队/航空军 HQ 名保持英文换取「可用航空作战群」列表正常；`NF` 按地址拆成「夜战」与「北方方面军」，补 `FE`/`SG`/`TC` 方面军码与 `AG` 国码，`BA`/`GD`/`NA` 三处跳过；启动器模块基址读取加重试与 psapi 兜底；trace 增加 `site=`/`stk=` 与 8 MB 日志轮转 |
| v1.10.1 | 2026-11-19 | **可用航空作战群列表二次修复**：v1.9.21 的「名字恒等钉死」仍不够——钉死交回的是词典池里的英文副本，引擎比的是名字对象，文本相同也算两个名字。改为常驻名称守卫：以 Luftflotte／Luftwaffe／Flieger 开头的名字直接返回调用方自己的源串指针（带兵种后缀的部队名仍翻译）；trace 日志改 UTF-8 输出，中文不再写成 ? |
| v1.9.21 | 2026-11-19 | **可用航空作战群列表修好**：根因是 AOG 名字被翻译后与引擎内部的航空队英文名对不上（字符串比对），新增 AOG 名字恒等钉死层（13 剧本 612 名）+ 第 22 道守卫；trace 计数改为按源串去重、上限 10 万、rva 修正、日志 8 MB 轮转；新增组合行格式化层（已分配空中指令 / 自动（任务 N / 护航 M））与 @@SKIP 地址跳过层（GUI 旗标与边框路径） |
| v1.9.20 | 2026-11-18 | **地面分队名「1/56th」重算**：940 个分队名按编制类型改写为「第56师第1团」或「第1/8」，带附属词的（I/3rd Lehr、I/999th Afrika、(158th Res)）一并处理；清掉 unit_name_canon 里 7 条把英军坦克旅定成党卫军营的条目；新增第 21 道守卫 |
| v1.9.19 | 2026-11-18 | **航空部队番号补译 1,914 条 + 苏军两级番号截断修复**：自有规则引擎 glossary/air_designations.py 补齐 AirGroups 1,682、AOGs 232（缩写先还原全称，未用第三方资源）；场景表 242 格「第2/第15」重算并加两级番号守卫；词典 72,566→74,473 |
| v1.9.18 | 2026-11-18 | **航空作战群窗口诊断**：`rdy`/`Rdy`/`Req`/`damaged`/`AOG:` 等 8 条词条订正（键里没有 `%` 却带百分号、`AOG:` 丢冒号）；`WitE2CN_Text.dll` 加入**按需诊断 trace**（`mod\logs\trace.on` 存在才开，记录每次查表的源串 RVA 与命中方式），用于判定「可用航空作战群」列表为空是数据空还是绘制问题；DLL 100,864 B
| v1.9.17 | 2026-11-18 | **支援单位窗口与部队检索修好 + 同串异义按地址拆分 + 百科表恢复原版**：新增地址特化层（8 处 `@@RVA`，`CITY`/`CUSTOM`/`DIS`/`TR` 各处各译）+ 归一化索引收窄（`guard` 不再被译成「近卫」）+ 支援单位对话框 8 条补译；`deviceInfo`/`groundInfo`/`leaderInfo` 三张百科表恢复游戏原版字节，publish 增加变体镜像删除；`WitE2CN_Text.dll` 重编（99,840 B） |
| v1.9.16 | 2026-11-17 | **指挥官报告全面修订 + 道路显示修好 + 战斗详情表补齐**：军衔 154 条（修好 `MAR`→「3月」）、国家码 49、战区码 6、武器类型 31、栏名与错译 83；AI 空中辅助 1,293 键；道路开关根因是美术令牌经归一化索引变成中文路径（钉死 10 条 + 第 19 道守卫）；战斗后详情表 34 键、航空队类型列 9 条 |
| v1.9.15 | 2026-11-17 | **地图主要城市恢复中文**：数据层 69,481 条 / 四语言包 100% 命中、缺字 0；师徽钩子与文本查表无交集（非误伤）；第二索引 + 地图标签覆盖守卫（18 道）+ 只读探针；玩家实机确认主要城市中文；小镇名仍英文（下一批） |
| v1.9.12 | 2026-11-16 | **陆军师徽修好**：根因是师徽路径走 1024 字节 ANSI 缓冲 + 静态 CRT 的 `wcstombs`（C locale），任何中文文件名必然打不开；改为在唯一调用点 RVA `0x3ef56e` 把本地化单位名还原成英文原名（3,277 条映射表，249 KiB），不动任何贴图；17 道守卫、checksums 134 条；用户实机确认第 1 装甲师师徽显示 |
| v1.9.11 | 2026-11-14 | **DLC 剧本适配 + 师徽整片消失 + 百科正文全表同一句**：11 份 DLC 剧本简介全部汉化（23/23 覆盖，DLC 数据表不可抽取）；师徽整片消失（当轮「复制译名贴图」方案已证伪并回滚，见文末排查记录）+ Army Group F/G/H 丢字母；`unitInfo.csv` 整表 1,168 行正文恢复游戏原版英文（引擎单字节代码页显示不了中文正文） |
| v1.9.10 | 2026-11-07 | **同词多译七批 + 扫尾 + 主菜单黑屏**：Staffel/Gruppe 撞名 299 格、Ground 型号截断 8 键、单位概念词 560 格、译名脏值 150 格、SS 番号整族 775 格、semantic 定点 248 格、地名 262 键 / 8,194 格、部队名 100 键 / 429 格；扫尾清场景表脏单元格 522 格、回滚 SS 值替换误伤 13 格；启动器改为按内容签名同步私有副本，补齐 Steam 新 DLC 资源 171 文件；十三道守卫入链 |
| v1.9.9 | 2026-11-07 | **维基校准与分族收口**：120 条译名订正、飞机 98、装备 163、Ground 13 组、Devices 137、表头 585 格；分层统一与 8 道守卫 |
| v1.9.8 | 2026-11-06 | **枪炮译名重定**：544 条火炮条目全部带炮种词；13 条口径量级错误订正；覆盖层死键守卫 |
| v1.9.7 | 2026-11-06 | **修复小河全部消失**：美术路径令牌（MINOR// 等 10 键）移出词典 |
| v1.9.6 | 2026-11-04 | 指挥官报告列名补齐（MaxC/DisC/Mrl/DtHQ 等 18 项）、限制值汉化、Depot=补给站 |
| v1.9.5 | 2026-11-04 | 字典清理：语言代码与占位符残留 172 键移出词典 |
| v1.9.4 | 2026-11-04 | 增援与撤离界面「类型/调动」两列术语订正（Sec=治安，原「秒」） |
| v1.9.3 | 2026-11-04 | 繁体版启动提示调整（可跳过、不阻断启动） |
| v1.9.2 | 2026-11-04 | 繁体版启动提示（可跳过、不阻断启动） |
| v1.9.1 | 2026-11-03 | 繁体版启动器界面调整（简体版不变） |
| v1.9.0 | 2026-11-03 | 繁体语言包（台/港/澳）；四套语言包 + 启动器选择 |
| v1.8.0 | 2026-11-03 | 有文献对照的火炮 62 条；装备命名阶段收官 |
| v1.7.5 | 2026-11-03 | 术语裁决：Panzerjagd=坦克猎歼、Panzer-Zerstörer=反坦克；修罗/德人名硬伤 88 条 |
| v1.7.4 | 2026-11-01 | 术语统一 Scenario=「剧本」（793 条）；清理安装目录实验残留 |
| v1.7.3 | 2026-11-01 | 全面核验：Clear 动词义、大小写变体、术语硬伤，共订正 150 键 |
| v1.7.2 | 2026-11-01 | 构建守卫：无国籍的兵种后缀键不得译出国籍（防"全是某国步兵师"） |
| v1.7.1 | 2026-11-01 | 版本戳统一：以当前内容为基线，VERSION / package.json / CHANGELOG / tag 对齐 1.7.1 |
| v1.6.5 | 2026-11-01 | **修复地图黑格**：地形/美术枚举词禁止翻译（回滚 82 条） |
| v1.6.4 | 2026-11-01 | EXE 界面字符串全量补齐（1,587 条） |
| v1.6.3 | 2026-11-01 | EXE 字符串第二轮（复用 318 + 格式串 118） |
| v1.6.2 | 2026-11-01 | 补齐 EXE 界面字符串 859 条（首轮） |
| v1.6.1 | 2026-11-01 | 发布脚本 publish.py + 版本戳；界面术语纠正 |
| v1.6.0 | 2026-11-01 | 全量清查收官：90 条被截断的单位战史全部重译；28 类缺陷归零或定性 |
| v1.5.5 | 2026-11-01 | 全文截断排查（再补 52 条）+ 番号一致性分析 |
| v1.5.4 | 2026-11-01 | 保真度探针：正文丢失只剩出处 38 条重译 |
| v1.5.3 | 2026-11-01 | 第二批探针：单位未汉化、大小写变体、句内重复 |
| v1.5.2 | 2026-11-01 | 全量问题清查：统一覆盖层，终结「反复改同一个词」 |
| v1.5.1 | 2026-11-01 | 标点、残缺括号、装备名收尾 |
| v1.5.0 | 2026-11-01 | 语料词频反查地名：常用词误作地名、大城零命中 |
| v1.4.9 | 2026-11-01 | 收尾：Zhdanov 残留自述清除 |
| v1.4.8 | 2026-11-01 | 单位名称与编制类型对齐（硬伤清零） |
| v1.4.7 | 2026-11-01 | 长描述硬伤清理——营/团错位、数字残渣、未翻译事件 |
| v1.4.6 | 2026-11-01 | 长描述地名与地图标签对齐；修正 9 条维基误配 |
| v1.4.5 | 2026-11-01 | 地名引入 GeoNames 与维基百科交叉核对，订正 599 条 |
| v1.4.4 | 2026-11-01 | 清掉译文里的模型自述、内部占位符与叠字 |
| v1.4.3 | 2026-11-01 | 专名不再逐字直译：意大利师名保留原文、Sep.=独立、地名按音译 |
| v1.4.2 | 2026-11-01 | 仆从国文献层：芬兰/匈牙利/意大利/斯洛伐克文献入库并校准 |
| v1.4.1 | 2026-11-01 | 仆从国番号语序与专名订正；术语表加编号/来源/验证列 |
| v1.4.0 | 2026-11-01 | 文献语料工具链；按出版译本附录核对番号；地名订正 |
| v1.3.0 | 2026-10-31 | 番号缩写按俄/德原语重译；编制表全表重校；片段键从源头堵死 |
| v1.2.2 | 2026-10-28 | 修正 deviceInfo 打包错误；新增游戏外百科中文版 |
| v1.2.1 | 2026-10-28 | 修回「第n / 第第」：清除 1,624 个数字/序数/罗马片段键 |
| v1.2.0 | 2026-10-28 | 清理机翻垃圾：人名、地名、正文、链接 |
| v1.1.0 | 2026-10-25 | 游戏更新不再让汉化失效；手册中译版发布 |
| v1.0.1 | 2026-10-25 | 修复 payload 换行导致的校验失败；启动器查找路径 |
| v1.0.0 | 2026-10-25 | 首个可运行版本 |

> **排查记录**：2026-11-14 ~ 11-16 修陆军师徽，四轮命名假设（1,352 / 7,272 / 9,760 个中文名贴图副本）全部证伪；中途一次 IAT 钩 D3DX 导致闪退、256 个调用点全挂造成启动超时，均已回滚。最终由 **v1.9.12** 的「单点名字还原」修好。经过、失败原因与黑名单见 [docs/师徽排查记录与结论_2026-11-16.md](docs/师徽排查记录与结论_2026-11-16.md)。

---

## v1.10.10 — 2026-12-05

玩家反馈两条（2026-11 中）：①存档目录 `Dat\Save\<存档>\logs` 不生成游戏自带的四类日志（`AirExecLog` / `DebugLog` / `EventLog` / `CombatMessages.csv`），原版过回合会生成；②指挥官报告「导出所有表格为CSV文件」后，`Dat\CSV\Commander's Report` 里 16 张 CSV 只有表头。玩家要求先查清原因再决定动作，本轮做到「根因定位 → 补丁 → 实机验证」全程。

### 一、根因：引擎自己写的宽→窄转换只取低字节

引擎**不调用 `WideCharToMultiByte`**（整轮实测 0 次），写文件时走三条自写路径，全都假设「一个 wchar = 一个 char」：

1. **日志正文行**：`0x2B9820` 一带 `swprintf` 出整行 → `RVA 0x44B1F0`（thiscall，ret 4）→ 内部按字符数算容量（`cmp esi,0x400`，最多 1024 字）→ `malloc(字符数+8)` → `RVA 0x4C310A`（MSVC 静态 CRT 的 `_wcstombs_l` 包装）→ `buf[字符数]=0`。中文在 `_wcstombs_l` 里返回 `(size_t)-1`，**一个字节都不写**，旧缓冲原样留在堆上——这就是日志里出现 `Scenario: '1941 Campaig`、`53rd \xF1\x16G`、`//Tiles//RIVER//MINOR//R1_009.tga` 的原因；容量按字符数算，中文按 GBK 两字节写必然越界。
2. **文件名**：同一条 `_wcstombs_l` 用于拼 `EventLog(Turn 002 … Ax).txt` 与 `Save turn 002 … Ax`，于是文件名退化成陈旧缓冲（实测 `…蟃.txt`、`2_005`、`o`），`AirExecLog` 甚至因非法路径直接 `ERROR_INVALID_NAME (0x7b)` 建不出来。
3. **指挥官报告导出**：`basic_filebuf` 经 `codecvt<wchar_t,char,mbstate_t>` 虚表（RVA `0x50D70C`）的 `do_out`（**slot 7**，`0xEC4B0`）转码，遇中文返回错误 → 整张表在**第一个中文单元格**处中止。表头是 ASCII 列键，所以永远完整；16 张里唯一完整的 `Equipment-Weapons.csv` 第 2 列是 `Type` 不是国名，正好没有中文。

### 二、四个补丁（`mod/src/text_hook.c`）

| 补丁 | 目标 | 做法 |
|:--|:--|:--|
| CONV | `RVA 0x117760`（`std::string` 赋值用） | 改 `E9` 跳到自写 `conv_to_gbk`，逐字 `WideCharToMultiByte(936)` |
| WCSTOMBS | `RVA 0x4C310A`（`_wcstombs_l` 包装） | 改 `E9` 跳到 `wcstombs_gbk`；`n` 按**字节**语义处理，放不下时按 GBK 双字节边界回退 |
| W2N | `0x44AE51` / `0x44B010` / `0x44B10E` / `0x44B20D` | `sub esi,ecx; sar esi,1` 的 `sar` 改 `nop`（容量从字符数变字节数）、上限 `0x400`→`0x800`；四个 `0x6b2d10/0x6b2d14` 全局只被 `mov [abs],…` 写、无人读，口径改动不外溢 |
| CODECVT | 虚表 `0x50D70C` slot 7 / 4 | 换 `do_out` 与 `do_max_length`；槽位不符则拒绝并打印全部 10 槽 RVA |

四个补丁逐条做 10 字节签名回读校验，任何一条对不上只写日志不落盘；统一保险丝 `mod\logs\convoff.on`。关闭翻译的 `passthru.on` 也已改成**运行期可切换**（每 500ms 重探），一次启动即可跑中英两遍。

### 三、实机验证（1943 Campaign，Turn 1）

- 日志（`Dat\Save\logs`）：`EventLog(Turn 001 7-3-1943 苏联).txt` 56,010 B / 1,217 行、`DebugLog(Turn 001 7-3-1943 苏联).txt` 27,018 B / 384 行、`AirExecLog(Turn 001 7-3-1943 轴心).txt` 4,934 B / 120 行；正文全为正常 GBK 中文（`第 1 夜`、`部队：用 0 吨补给修建 1 级工事`、`集团军运输数据`），**无 `.tga` 泄漏、无 `?`、无截断**。
- 存档名：`Save turn 001 7-3-1943 苏联.sav` 2,218,913 B（此前是 `2_003` / `2_005` 一类坏名）。
- 指挥官报告：16/16 张完整，`Unit-Main.csv` 490,910 B / 2,440 行、`Unit-Supply.csv` 450,720 B、`Location-Industry.csv` 207,047 B、`Air-Air Groups.csv` 122,841 B；中文单元格 48,980 处，字段数与表头一致。
- `native.log`：`CONV patch: installed`、`WCSTOMBS patch: installed`、`W2N site widened` ×4、`CODECVT patch: installed`，`FAILED` 0；唯一 `CreateFileA ok=0 err=0x2` 是 `dat\save\crConfig.dat` 不存在（首次运行正常缺省）。

### 四、兼容性与已知限制

- 日志/存档**文件名沿用原版 ASCII 基名**，侧别词按译文取前两字（`轴心` / `苏联`）；标题行 `Scenario:`、`Turn` 由 `@@SKIP` 地址层钉死为原文（本轮补 `0x58029C`，共 **71** 条），便于与英文资料对照。
- 写盘一律 CP936（GBK）：中文 Windows 下文件名与正文正确；非 936 区域系统的命令行工具直接读会显示乱码，游戏内不受影响。
- CSV 无 BOM、纯 ANSI，Excel 中文环境直接打开正常；若用「数据→从文本导入」需选 GBK/936。
- 词典 74,572 条、四语言包缺字 0、24 道守卫全过。

---
## v1.10.9 — 2026-11-23

玩家反馈（1.10.8）：①「可用航空作战群」在部分剧本仍是空列表（Drama 空，1941 Campaign / The Destruction of Southwestern Front 正常）；②苏军师徽（单位符号）缺失，德军正常；③修 bug 要覆盖全部剧本，不能只看一个；④修完必须再全面复查。本轮四条全做，另把同类隐患一并加固。

### 一、师徽：引擎找的是文件名，不是单位

引擎绘制单位符号时拼 `Dat/Art/Sym/<国家码>/<显示名>.tga`（空军符号走 `Airsym`）。显示名汉化后中文文件名不存在，所以 v1.9.12 起在唯一调用点（`RVA 0x3ef56e`）把本地化名还原成英文词干再交给引擎，靠 `mod/payload/crest_names.bin`（magic `W2CNCR1\0`，UTF-16LE 键值对，整串精确匹配）反查。**符号出不出来只看这张表有没有该键**，与贴图、字体、国码路径无关。

旧表 3,257 条全部由剧本表 `Units.csv` 的 `Name` + `OBs.csv` 的 `Suffix` 组合派生，只能覆盖「名字被拆成两段、且两段各自是词典键」的单位。苏军坦克军/机械化军走的是另一条路：词典里是**整串键**（`1st Guards Tank Corps` → 第1近卫坦克军），剧本表里 `Name` 只有 `1st`、`Suffix` 是 `Guards Tank Corps`——派生通道算出「1st 近卫坦克军」，引擎实际显示「第1近卫坦克军」，键对不上。`Dat/Art/Sym/SU` 一共只有 18 个文件，17 个正是这些军，于是表现为「苏军几乎全无、德军正常」的高对比缺失。

### 二、映射表重建：三条通道

`mod/build_crest_map.py` 重写为三条通道、按优先级叠加：

1. **剧本派生**（3,255 条，最高优先）：`Name + " " + Suffix` 命中真实词干时，把该剧本的中文显示名登记给该词干。
2. **整串反向查找**（1,718 条）：词典键本身就是一个词干（`1st Guards Tank Corps`），把它的译文登记为键。苏军 17 个军全部由此补上（12 条整串 + 5 条兜底）。
3. **切分兜底**（491 条）：既不是整串键、剧本表也没覆盖的词干，按词典自身找最长后缀再拼（`1-19th US Combat Engineer Battalion` → `1-19th 美国步兵工兵营`）。

冲突 16 次 / 14 个不同中文键（`盟军最高司令部` 同时指 AFHQ 与 SHAEF 之类），按优先级让位：整串让位剧本派生 10 次、兜底让位 4 次，歧义 2 次直接剔除——DLL 是整串精确匹配，一个键只能指一个词干，宁可留英文也不能指错图。

规模 **5,464 条 / 423,934 字节**（旧 3,257 条 / 253,810 字节），覆盖 2,668/3,244 个实在词干（`Sym` 2,056/2,076、`Airsym` 613/1,169）。剩 572 个无解词干多在 `Airsym`，形如 `1.(F)_AufklarGr 100` 的下划线缩写，显示名保持英文即可，路径本来就对。`--check` 已由 `finalize.py` 调用，表过期即拒包。

### 三、可用航空作战群：合成名的最后一段

v1.10.7 的结论是引擎按名字对象（指针）筛行，查表交回的不是调用方源指针的行会被筛掉。本批把 `Air Army` / `Air Command` 两个后缀从 `glossary/reference_overrides.json` 的 ui 组移除、追加进 `glossary/master_drops.json`（449 → 451 条）：钉死条目交回的是词典池副本（文本相同、指针不同），drops 让 `translate()` 直接返回调用方源指针。这两个词只出现在「番号 + 后缀」的合成名里，番号照常翻译。

同一批把 DLL 自检补齐（`mod/src/text_hook.c` selftest 137–139）：合成 HQ 名在窗口内原样返回、`LockIn` 之后恢复翻译；`nation_codes[]` 补 `FI` / `NW`（`Dat/Art/Airsym` 有这两个国码目录）。重编后 `WitE2CN_Text.dll` 74,752 字节（旧 71,168），导出仍只有 `Wite2CN_Initialize`，启动器只校验 `payload/checksums.json`，换 DLL 不影响校验。

### 四、全剧本复查（23 个剧本）

12 个剧本带 `Dat/CSV`（含 `Generic` 公共表），可逐条静态核算；11 个 DLC 剧本只有加密 `.scn`，由载入期名字窗口与 605 条钉死表兜底。`finalize.py` 的 `Air HQ guard` 对 23 个剧本、28 个窗口名、4,010 条 AOG 引用（612 个不同名）逐条核对，未钉死 0 条。

只统计英文名确实是 `Sym` / `Airsym` 里 `.tga` 词干、即真有符号可查的单位（`D:\Tool\WITE2\_work\audit_crest_compose.py`）：

| 剧本 | 有符号单位 | 命中（四语言包相同） |
|:--|--:|--:|
| 1941 Campaign | 1,255 | 1,247 |
| 1941 Campaign - No Early End | 1,255 | 1,247 |
| Generic | 226 | 215 |
| Introductory Scenario 1 - Velikie Luki | 1,278 | 1,271 |
| Introductory Scenario 2 - Road to Minsk | 84 | 84 |
| Operation Typhoon 41 | 1,272 | 1,264 |
| Red Army Resurgent 42-43 | 1,274 | 1,268 |
| Red God of War | 110 | 110 |
| Road To Leningrad | 1,279 | 1,271 |
| Stalingrad to Berlin Campaign | 1,357 | 1,351 |
| Stalingrad to BerlinCampaign-NoEarlyEnd | 1,357 | 1,351 |
| The Destruction of Southwestern Front | 1,281 | 1,273 |
| Vistula to Berlin Campaign | 1,360 | 1,352 |
| **合计** | **13,388** | **13,304** |

未命中的 84 处**全部**是 `I/II/IV/V/VIII/IX/XII Fliegerkorps` 一类未翻译单位：显示名就等于英文原名，引擎请求 `I Fliegerkorps.tga` 时路径本来就对，不需要还原。逐条分类后「显示名含中文但表里没有」的条目为 **0**，折算 100%；四个语言包数字完全一致（繁体在表里是另一条等价条目）。

### 五、验证与发布

- `integration/build_master_overrides.py`：覆盖层 6,221 条，与 `master_drops.json`（451 条）无冲突。
- `mod/build_maps.py`：词典 **74,511** 条（文本 74,499 + 12 条地址键；比 v1.10.8 少 2 条＝`Air Army` / `Air Command` 移入 drops）；AOG 钉死 605/605；地址源回读 28 / 10 条相符。
- `mod/complete_font.py`：2,448 字形；`integration/build_variants.py`：四语言包各 74,511 条、键集合与简体逐条一致、缺字 0。
- `mod/build_crest_map.py`：**5,464** 条 / 423,934 字节，`--check` 通过。
- `mod/finalize.py`：24 道守卫全 OK（含 `Layer guard: OK`、0 条覆盖冲突），每包 `strings: 69481 exact: 69481 missing: 0 glyphs: missing 0`，`Integrity metadata: 125 files`。
- `mod/publish.py`：目标版本 1.10.9、条目 74,511，13 个文件 sha256 校验通过。
- 复查脚本 `audit_crest_compose.py`（合成名 → 映射表，逐剧本 × 四语言包）与 `audit23.py`（23 剧本数据可得性、航空队名混排、`Sym/SU` 词干清单）可复跑。

### 六、本版不含 / 已知限制

- **混排**：15 处（12 个可核算剧本）合成名是「中文番号 + 英文后缀」，如 `第1/55 Air Command`、`第600党卫军 Air Command`。这是换取列表不空的取舍；若实机仍觉得难看，下一步可改为整串钉死，但回归面更大。
- **11 个 DLC 剧本无 CSV**：师徽覆盖率无法静态核算，只能依赖载入期窗口与 605 条钉死表。
- **苏军没有逐师徽素材**：`Dat/Art/Sym/SU` 只有 18 个文件（17 个坦克军/机械化军 + `SU_Gds_default` 兜底），步兵师在美术里本来就没有逐师徽；本轮补的是这 17 个军的映射。若实机仍见苏军无徽，需要开 `mod/logs/trace.on` 抓 `CREST path prefix:` 行，确认引擎请求的实际词干。
- **未启动游戏**（工程纪律），实际画面需玩家实机确认。
- 游戏目录 `MapText.csv` 仍是 2026-10 地图实验残留（`finalize.py` 会提示 Steam 校验还原），属环境输入，不在汉化包内。

## v1.10.8 — 2026-11-22

玩家反馈两处：部队详情 → 补给详情里 `FrRec`「自由日计数」、`FrLost`「损失俘虏」两个列头看不懂；师详情 → 武器装备里 `RGE`、`vMAN`、`vARM` 三条全是英文；并要求「部队详情尤其是补给详情这类 UI 信息、表头、缩写必须有针对性地全面复查」。本版按 EXE 原始字面量（`.rdata` UTF-16 全表 18,897 条）与手册 37.6 / 37.12 的定义逐条对证，共 **97 条词典键 + 1 条地址特化**；完整对照表见 [docs/部队详情表头复查_v1.10.8.md](docs/部队详情表头复查_v1.10.8.md)。

### 一、玩家点名的五条

| 位置 | 原串 | 旧译 | 新译 |
|:--|:--|:--|:--|
| 补给详情 | `FrRec` | 自由日计数 | **实收货运** |
| 补给详情 | `FrLost` | 损失俘虏 | **损失货运** |
| 武器装备 | `RGE` | （无条目，显示英文） | **射程** |
| 武器装备 | `vMAN` | （无条目，显示英文） | **软攻** |
| 武器装备 | `vARM` | （无条目，显示英文） | **硬攻** |

手册 37.12.2 原文：`FrRec` = *freight received, in one ton increments*（按整吨计的实收货运）、`FrLost` = *freight lost in transit*（运输途中损失的货运）。37.6：`RGE` = *max range at which it can be used*、`vMAN` / `vARM` = *combat effectiveness against manpower / armour*。旧译的「自由」「俘虏」与原文无关。

### 二、RGE / vMAN / vARM 为什么一直是英文

不是漏翻，是**从未进入候选**：`integration/build_ui_missing.py:38-52` 的收词条件只收「3–80 字符，且含空格 / 冒号 / 问号 / 撇号，或首字母大写且含小写」的串。`RGE` 全大写无空格、`vMAN` / `vARM` 首字母小写，三条全被过滤。`ACC` / `AMMO` / `MP` 能显示中文，只是因为别处（`ui_extra` 等）碰巧收过。本轮把三块窗口的全部缩写对了一遍（ACC、AMMO、AMM、ROF、MP、RGE、vMAN、vARM、EXP、RDY、DAM、FAT、TOE、HHQ、OHQ），除上述三条外其余已有译文且正确。

### 三、补给详情窗（17 条）

`UNIT SUPPLY DETAIL`→部队补给详情、`In Unit`=编队内→**部队现有**、`Attrition`=消耗→**损耗**、`Required`=所需→**需求**、`Used`=使用中→**已用**、`Received`=收到→**实收**、`VehRec`=车辆接收数→**实收车辆**、`vehicles from pool`=车辆池中选取车辆→**车辆池拨给**、`no freight`=无货物运输→**无货运**、`no manpower`=无人手可用→**无人力**、`replacements`=补充单位→**补充兵员**、`supplies consumed`=消耗的补给→**已消耗补给**、`tons`=吨数→**吨**（原来会显示「123 吨数」）、`lbs`（缺条）→**磅**、`admin failures`=行政失败→**行政检定失败**。

`Range` 在本窗是**到补给站的六角格距离**（手册 37.12.2），但它同时是全局键（另 9 处是武器射程），所以只在 `0x5C06A0` 这一个字面量上走地址特化层（`glossary/addr_overrides.json` 新增 `0x5C18A0` → 距离，共 28 条）；其余 `Range` 仍是「射程」。

### 四、装备 / 装备详情窗（33 条）

同一批历史误译，成组修：`Front Armor`=装甲方面军→**正面装甲**、`Top Armor`=顶级装甲→**顶部装甲**、`Side Armor:   %d`=侧装甲→**侧面装甲**、`First/Last Year·Month`=第一年 / 去年 / 上月→**起始年·月 / 终止年·月**（含 `:  %d` 双空格变体）、`Size:`=(大小→**规模:**、`Load Cost`=载入费用→**装载成本**、`Build Cost: %d`=建造花费→**建造成本**、`Ammo Use:`=弹药使用→**弹药消耗:**、`Men`=人员→**人数**。冒号与空格数一律按原串保留（`First Year:  %d` 仍是两个空格），否则标签列会错位。

### 五、部队详情主窗（44 条）

`Elements`=单位元素→**分队**、`Organic Support`=内置支援→**建制支援**、`Construction Value`=建造价值→**构筑值**、`Ammo/Need` 等五条「弹药需求」→**弹药/需求**（手册原文是「现有量 对照 需求」，旧译会让人以为右边是需求数）、`In Supply`=有补给→**补给正常**、`Beach/Air Supply`=海滩/空中补给→**滩头/空运补给**、`Go to HHQ`=前往总部司令部→**前往上级司令部**、`DEMOTORIZE UNIT`=单位→**取消摩托化**、`CONVERT UNIT (/3)`=转换部队（/3）→**拆分部队 (/3)**、`Set formation counter color.`=设置队形计数器颜色。→**设置编队算子颜色。**、`4 - V.High Priority`=4 - 高优先级（与 `3 - High Priority` 撞名）→**4 - 极高优先级**；指挥官技能 tooltip（169 字符）此前整条缺译，补齐并保留 `~` 换行标记。

### 六、连带订正

`SU LOST (%d)`=支援单位损失→**苏军损失**（与同块 `AX LOST (%d)`=轴心损失配对，SU = Soviet）、`AXIS POINTS`=轴心国点数→**轴心得分**（与 `SOVIET POINTS`=苏联得分 对齐）。

### 七、验证与发布

- `integration/build_master_overrides.py`：覆盖层 6,221 条，与 `master_drops.json` 无冲突（97 条无一被丢弃）。
- `mod/build_maps.py`：词典 **74,513** 条（文本 74,501 + 12 条地址特化键；本批 +12 条真新增键）；地址源回读 28 / 10 条全部相符。
- `mod/complete_font.py`：字形覆盖 2,448 字；`integration/build_variants.py`：四语言包各 74,513 条、键集合与简体逐条一致。
- `mod/finalize.py`：24 道守卫全 OK，四语言包 `strings: 69481 exact: 69481 missing: 0 glyphs: missing 0`，`Integrity metadata: 125 files`。
- `mod/publish.py`：目标版本 1.10.8、条目 74,513，安装目录 sha256 校验通过。
- 回读审计（读安装目录 `payload/translations.json`）：97 条逐条命中，mismatch 0；`@@RVA:5C18A0` → 距离 已落地。`WitE2CN_Text.dll` 与游戏数据本轮未动。

### 八、本版不含 / 已知限制

- 补给站表三列（实收货运 / 损失货运 / 实收车辆）是 4 个汉字，原英文 5–7 个半角字符；列宽按英文排，若挤压可退为实收 / 损失 / 车辆。需玩家实机确认，工程侧未启动游戏。
- **显示层**仍未解决：地图与详情页的航空指挥部名、百科正文、事件正文、单位悬浮。路线与判定写进 [docs/显示层汉化可行性_v1.10.8.md](docs/显示层汉化可行性_v1.10.8.md)（结论：先做只读显示链诊断，不宜直接改词典或放宽名称守卫）。
- **工程风险**清单见 [docs/工程复核_v1.10.8.md](docs/工程复核_v1.10.8.md)：MapText 基线污染、runtime 只增不删、`master_overrides.json` 解析失败被静默忽略、守卫在缺 `settings.local.json` 时静默跳过、hook 调用点上限 16、活动词典非原子替换、启动器不在 checksums 内。**本轮只记录、未改代码。**

## v1.10.7 — 2026-11-20

玩家反馈（1.10.6）：同一台机器上，「可用航空作战群」在 AG A、Introductory Scenario 1、Red God of War 三个剧本里是空列表，只有 1941 Campaign 正常，要求严肃排查。

### 一、根因：引擎比的是名字对象，不是文字

引擎在**载入剧本时**就把航空队/航空军名交给本地化查表并缓存进单位对象；打开「可用航空作战群」面板时，它拿数据层（`Dat/CSV/<剧本>/AOGs.csv` 的 `AirHq` 列，指向 `Units.csv` 的单位）里的**名字对象**逐行比对，**比的是指针，不是文本**（v1.9.21～v1.10.2 三轮排查的结论，见 [docs/AOG名字对象比对_v1.10.1.md](docs/AOG名字对象比对_v1.10.1.md)、[docs/AOG原地改写_v1.10.2.md](docs/AOG原地改写_v1.10.2.md)）。所以载入时只要交回的不是**调用方自己的源串指针**，这个 HQ 的行就被筛掉——面板连取行文字都走不到，日志里标题之后一条数据都没有。

三类名字能活下来：**原样直通**（`1st`、`15th` 这类词典里没有的）、**三族前缀**（`Luftflotte`/`Luftwaffe`/`Flieger`，v1.10.1 的名称守卫）、以及本版新补的两条规则；其余全断：英文钉死条目交回词典池里的副本（文本相同、指针不同），有中文译名的直接交回中文。

对照玩家报的剧本：

- 1941 Campaign 的可用列表里主要是 `Luftflotte 1/2/4`（守卫覆盖），所以正常；
- Intro1 有 `LW Kdo East`（钉死，交回副本指针）；
- Red God of War 有 `1st/3rd/6th Air Army`（钉死），`Luftflotte 1/6` 本身是好的；
- AG A 是 DLC，`Dat/CSV` 下没有目录，`glossary/aog_identity.json` 的 605 条钉死表根本覆盖不到它的航空军名；
- 顺带解释了 [docs/Release_v1.10.2.md](docs/Release_v1.10.2.md) 记的遗留现象「匈牙利/罗马尼亚空军司令部的可用列表为空」：`Hungarian`→匈牙利、`Rumanian`→罗马尼亚 交回的是中文，同一个根因，当时归到数据层没查透。

### 二、修法（`mod/src/text_hook.c`）

1. **载入期名字窗口**：`translate()` 查到 `w_weather.dat` 就打开窗口（上限 200 次查表），窗口内**名字形态**的串（长度 ≤72、不含 `% { } " : \ / | =` 与控制字符）一律 `return source`；遇到界面串 `5 LockIn gGameOption IN` 或查满即关闭。日志证据：7 份 `native.log` 共 11 次剧本载入，结构完全一致——`w_weather.dat` 两条查表之后紧跟 65~66 条名字查表（`Luftflotte 1` 起、`XII Troop Carrier Command` 止），下一行就是 `5 LockIn gGameOption IN`。
2. **恒等条目回源指针**：词典值与源文字节相同时 `return source`，不再返回词典池副本。显示文本一个字都不变；605 条 AOG 名、`LW Kdo East` 一类钉死条目以及以后新加的英文钉死条目一并生效。
3. **日志截字修好**：`append_utf8()` 调 `WideCharToMultiByte` 传的是显式长度，不写结尾 NUL，旧代码紧接着回读 `tmp[bytes]` 判断 UTF-8 边界，读到的是栈上脏字节，约 1/4 概率把最后一个字节当多字节尾字节吃掉。排查时看到的 `Kharko`/`Kie`/`Bryans`/`Wester`/`Air Arm`/`15t` 全是这个 bug，不是游戏数据缺字。

### 三、为什么地图城市名不受影响

城市标签是**载入段之后**另查的，不在窗口里：1941 Campaign 那次运行里 `Warsaw`（日志第 23326 行）、`Rostov`（第 23348 行）的查表都在 `5 LockIn gGameOption IN`（第 23107 行）之后约 200 行。窗口在 `LockIn` 就关，地图标签照常翻译。（`docs/Release_v1.10.6.md` 记的「小剧本城市名仍待取证」是另一件事，本版未动。）

### 四、验证与发布

- `-DW2CN_TEST` 自测 PASS：新增 131~136 号用例——恒等条目必须回源指针；`w_weather.dat` 打开窗口、窗口内名字回源指针、`LockIn` 关窗、关窗后恢复翻译。
- `WitE2CN_Text.dll` 按 `zig cc -target x86-windows-gnu -shared -O2 -s` 重建（71,168 字节），导出名与旧版一致（`Wite2CN_Initialize@4`，启动器 `mod/src/Launcher.cs:719-721` 按此名查找）。
- `publish.py` 目标版本 1.10.7、条目 74,501、校验通过；安装目录 `--verify` → `OFFLINE VERIFY PASS`。
- 词典、剧本 CSV、覆盖层**一个字未动**，仍是 74,501 条（文本 74,489 + 12 条地址键）。
- 本机未启动游戏（工程纪律）。实机生效判据：进 Intro1 / Red God of War / AG A 打开「可用航空作战群」，列表里应逐条出现航空队与飞行团；`logs/native.log` 里这些名字的查表行会带 `load`（窗口内）或 `id`（恒等条目）。

---

## v1.10.6 — 2026-11-19

玩家反馈三件事：生产表那一行「兵器生产」应改「武器生产」；1.10.5 之后小剧本的大地图城市名大多仍是英文；另外要求复查还有没有新缺陷，并给「一刀切」翻译加守卫。

### 一、「兵器生产」→「武器生产」

- 这一行不是 EXE 的 `Armamanents production`（`0x531470`，词典里一直译「装备生产」）单独画出来的，而是**装备/地面元素表**里的一条生产类别：`build/scenario_csv_zh/<剧本>/Ground.zh.csv` 的 `ID=1489`、`Type=107`、`Name=兵器生产`，13 个剧本各一行。
- 这条 `Name` 进词典后就是 `Armaments Production`（`data/scenario_csv/translations/equipment.zh.jsonl` 第 610 行，`context: Ground.csv / 1941 Campaign / Name`）。生产面板按装备类别名显示，所以玩家看到的是它。
- 处置：13 个剧本的 `Ground.zh.csv` 与 `equipment.zh.jsonl`(+qa) 统一改「武器生产」，并在 `glossary/reference_overrides.json` 增加 `Armaments Production`、`Armamanents production` 两条覆盖（避免同名两译）。
- 保留不动：`Armaments Pool`=兵器库、`Armaments factories damage…`=兵器厂…、`Armaments Prod Mod`=兵器产量模组（这些是「兵器」作名词的既有口径，不是本次那一行）。

### 二、一刀切的真身：只改了大写键，小写变体还是旧译

v1.6.3 用「大小写/标点归一」批量复用旧译，给同一句英文的大写、小写各建了一条键。后来人工修译名时只覆盖了**大写或混合大小写那一条**，另一条仍是旧值；界面一旦查另一条，玩家看到的就是垃圾译文。v1.10.4 的 `Capacity`/`Built` 就只修到混合大小写键，`CAPACITY`=容量、`BUILT`=建造、`built`=建造 原样留着——本轮一并订正。

| 键 | 旧译 | 现译 | 依据 |
|:--|:--|:--|:--|
| `AP HITS` / `ap hits` | 行政点伤害 | 穿甲弹命中 | EXE `0x52bde8`，同块 `GROUND ELEMENT`、`HE HITS` |
| `HE HITS` / `he hits` | 穿甲弹命中 | 高爆弹命中 | 同上（原两行串位，AP 与 HE 对调） |
| `AIR SUPER` / `air super` | 空优报警 | 空优 | EXE `0x52c01c`，同块 `NAVAL PATROL`、`AIR INTRUDER` |
| `GROUND ATTACK NORTH` / `ground attack north` | 地面攻击北方 | 北部对地攻击 | EXE `0x5c4bc8`，与 `AMPHIB SUPPORT NORTH` 同组 |
| `GROUND ATTACK SOUTH` / `ground attack south` | 地面攻击南方 | 南部对地攻击 | EXE `0x5c4c54` |
| `GROUND ATTACK TYPES:` / 小写 | 地面攻击类型 | 对地攻击类型 | 与上两行同组 |
| `AMPHIB SUPPORT NORTH` / 小写 | 北支援 | 北部两栖支援 | EXE `0x5c4c98` |
| `AMPHIB SUPPORT SOUTH` / 小写 | 南支援 | 南部两栖支援 | EXE `0x5c5188` |
| `STRATEGIC AIR DAY` / 小写 | 战略空袭日 | 战略轰炸（昼间） | EXE `0x5c4d90`；同块开关文案 `ON - turn off air orders for STRATEGIC AIR DAY` |
| `STRATEGIC AIR NIGHT` / 小写 | 战略空袭夜 | 战略轰炸（夜间） | EXE `0x5c4b84` |
| `CAPACITY` | 容量 | 产能 | 与 v1.10.4 的 `Capacity` 对齐 |
| `BUILT` / `built` | 建造 | 已建成 | 与 v1.10.4 的 `Built` 对齐 |
| `VVS KBF` / `VVS ChF`（底层行） | 苏空军高射炮部队 / 苏空军司令部 | 波罗的海舰队空军 / 黑海舰队空军 | EXE `0x572cc8`/`0x572cd8`，同块 `ShAD - ChF`、`IABR - KBF` 等舰队航空兵番号；显示层仍按 AOG 恒等钉死返回英文 |

另：`POOR`=POOR、`GOOD`=GOOD、`FACTORY`=FACTORY 是美术令牌钉死（键必须保持英文，否则地图黑格/美术路径失效），`DAMAGED`=受损: 是尾部冒号清理保留，均已登记为「允许的大小写差异」，不算缺陷。

### 三、新增守卫：语境术语表

- 新文件 `glossary/context_terms.json`：按用途分组锁定 48 条定译——天气档、胜利级别、生产表列名、生产分区标题、生产行名、空中指令名、空军编制恒等钉死；另列 7 个「禁用旧译」（非俄罗斯部队、行政点伤害、空优报警、北支援、南支援、战略空袭日、战略空袭夜）和 29 对已复核的大小写差异。
- 新脚本 `integration/check_context_terms.py`：读 `mod/payload/translations.json`，逐条比对；同一术语的大小写变体必须一致（白名单除外）；禁用旧译只要出现一次就失败；并检查 13 个剧本 `Ground.zh.csv` 的 `ID=1489` 行是不是「武器生产」。
- 已接入 `mod/finalize.py`（`MapText coverage guard` 之后），构建期输出 `Context-term guard: 48 条术语、13 行剧本 CSV / 全部一致`，不一致直接 `refuse`。

### 四、小剧本城市名：数据层没有缺口，需要实机 trace

- 12 个有 `MapText.csv` 的剧本共 69,481 条英文标签，四套词典精确命中 69,481、缺 0（`MapText coverage guard` 一直是通过的）；`Generic/MapText.csv` 5,568 个唯一标签覆盖全欧，DLC 常见大城市（Rostov、Krasnodar、Voronezh、Kursk、Belgorod、Lvov、Brest、Koenigsberg、Berlin、Vienna、Budapest、Bucharest、Belgrade、Athens、Rome…）在词典里全都有值。
- 11 个 DLC 剧本在 `Dat/CSV` 下没有目录，`.scn` 与 `Dat/GenData/*.dat` 全部加密（头 10 字节恒为 `10 95 ff f9 e0 33 b4 f1 9e 79`，搜不到 ASCII/UTF-16 城市名），无法静态读到它们的标签串。
- 因此需要玩家侧一次运行证据：在 `mod/logs/` 新建空文件 `trace.on` → 启动游戏 → 进那个小剧本看地图 → 退出 → 把 `mod/logs/native.log` 发回。日志里未命中的标签会写成 `... none en "..."`，据此就能补词条。

### 验证

- 词典 74,501 条（+12 条 `@@RVA` 地址键），四语言包缺字 0；`Context-term guard`、`MapText coverage guard`、`Art-path guard`、`AOG identity guard`、`Semantic guard` 等全部 OK。
- `integration/audit_layers.py`：override-vs-lower 0；`finalize.py` 输出 `Integrity metadata: 125 files`。
- 未启动游戏，只做静态核对。

## v1.10.5 — 2026-11-19

玩家反馈生产界面 `Port` 行仍是英文，并要求顺带复查还有哪些没翻译。

### 根因

- 词典里没有独立的 `Port` 键。EXE 唯一的 `Port` 在 `0x5314a0`，同块依次是 `AFV production`（`0x5312e8`）、`Heavy Industry production`、`Manpower production`、`Fuel production`、`Oil production`、`Resource production`、`Synthetic Fuel production`、`Vehicle production`、`Armamanents production`、`Port`、`Rail`（`0x5314b8`）、`Railyard` … `Freight Lost`（`0x531618`）——这就是生产表的行名块。同块其余行（`Railyard`=铁路场站、`Synthetic Fuel production`=合成燃料生产 等）都在词典里，只有被剔除的几个漏成英文。
- 剔除来自 `glossary/master_drops.json`（449 条「永不翻译」）：v1.6.5 修地图黑格、v1.9.7 修小河消失两次事故后，把美术/地形/数据枚举词整体拉黑，`Port`、`Rail`、`Victory`、`Resource`、`Frozen` 等界面串被一并误伤。

### 处置：地址特化层放行 12 处

- `glossary/addr_overrides.json` 新增 12 条 `entries`，键为 RVA（= 文件偏移 + `0x1200`）：`0x5326A0` Port→港口、`0x5326B8` Rail→铁路、`0x52E294` Resource→资源、`0x59CC70` Resource:→资源:、`0x58F3EC` Port:→港口:、`0x533788` Frozen→冻结、`0x5619B4` Victory→胜利、`0x562368` Depot:→补给站:、`0x562574` Snow:→积雪:、`0x562134` Rail:→铁路:、`0x562118` (AA:→(防空:、`0x52AD90` 空运报错→「空军基地已超过其容量的 300%。」（原文含 `it's` 笔误）。
- 不走词典的原因：`Port`/`Rail` 这类词同时是港口图块、铁路美术与数据键，词典级翻译会波及全游戏同名串（v1.6.5 黑格、v1.9.7 小河消失都是这条路踩出来的）。地址层由 `WitE2CN_Text.dll` 在查表前按源串指针比对 RVA，只改这一份字面量；未命中时行为与从前一致。
- 字面量首尾空格按 EXE 原样保留（`  (AA:`、`Rail: `、`  Snow: ` 等），构建期 `verify_addr_sources` 逐条回读 EXE 校验，原文不符直接失败（首轮构建就因此在四条上停了一次，补齐空格后 `Address sources verified: 27`）。

### 顺手订正：Major 被当成军衔

- v1.6.3 批量复用旧译时把 `Major` 接到「少校」，波及胜利等级与河流：`AXIS MAJOR`=轴心国少校、`AXIS MINOR`=轴心小国、`ALLIED MAJOR`=盟军少校、`ALLIED MINOR`=盟军次要单位、`Soviet Major Victory`=苏联少校胜利、`Major River:`=少校河流:。
- 证据：胜利画面图例同块 `0x5bf35c` AXIS MAJOR、`0x5bf374` AXIS MINOR、`0x5bf390` AXIS DECISIVE、`0x5bf3ac` ALLIED MAJOR、`0x5bf3c8` ALLIED DECISIVE、`0x5bf3e8` D R A W（原译「平局」，正确）、`0x5bf3f8` ALLIED MINOR；六角格信息 `0x5616a0` Major River:、`0x5616bc` Minor River:（原译「小河」）。
- 现改为 轴心国重大胜利 / 轴心国小胜 / 盟军重大胜利 / 盟军小胜 / 苏联重大胜利 / 大河（与 `Minor River:`=小河 成对，沿用「尾部标点清理」口径不带冒号）。单键 `Major`=少校 保留，军衔语境不受影响。

### 全量复查结论

- `data/extracted/exe.jsonl` 6,034 条 EXE 界面串：词典命中 5,474、译文含中文 5,458、无中文 576。去掉语言代码（约 250 条）、热键（约 90 条）、`api-ms-*`/`oauth_*`、CSV 表头、文件名与编辑器字段码后，真正显示给玩家而仍英文的就是上面 12 处。
- 按既有铁律保留英文：编辑器/美术索引（`Hex Art`、`TOWN ART`、`RAIL ART`、`Terrain`、`Border`）、数据字段（`SupL`、`FuelN`、`MaxCmd`、`Hexes`、`Color`）、天气地形枚举（`Clear`、`Snow`、`Urban`、`Town`、`Factory`）、空军编制名（v1.10.2 既定）、`1 of 1`（战斗界面页码）、`Draw`（`0x5d18c4` 语境未定，胜利屏用的是已译的 `D R A W`）。

### 验证

- `build_maps.py`：`Address sources verified: 27`、`Address overrides: 27`、`Packaged 74,501`；`finalize.py` 22 道守卫全过、`Integrity metadata: 125 files`。
- `publish.py`：目标版本 1.10.5、条目 74,501、校验通过；安装目录 `--verify` 记 `OFFLINE VERIFY PASS`；活动槽 `payload/translations.bin` 物化为 zh-CN 变体（9,584,242 字节，sha256 `9AFA5302288C…`）。
- 未启动游戏（工程纪律），语境全部由 EXE 字符串表同块邻串与构建守卫静态复核。

## v1.10.4 — 2026-11-19

玩家反馈三处界面文字（截图）：空军面板「天气」行显示「非俄罗斯部队」；生产表表头「容量」「建造」；生产分区标题「特殊技能」。

### 根因

- `Fair` 在 EXE 里只有一条（`0x52a2c0`），同块依次是 `Night`、`Poor`、`Fair`、`Good`、`Excellent`、`Medium`、`High`、`Ignore`，附近还有 `Minimum Weather`（`0x52a0b8`）——这是飞行最低天气档，与民族/部队无关。v1.6.3「EXE 界面字符串第二轮」用「大小写/标点归一匹配」批量复用旧译，把 `Fair` 接到了别处的「非俄罗斯部队」；同批的 `> Fair` 一起中招。
- `Capacity`（`0x53f28c`）与 `Built`（`0x5c2ad4`）原译「容量」「建造」字面不算错，但落在生产表里分别是产能与建成数两列，与列内数值（311 / 569 / 610、0）语义对不上。
- `____ SPECIAL ____`（`0x5c3904`）同块是 `____ MANPOWER ____`、`____ GROUND ____`、`____  AIR   ____`、`____ CAPTURED ____`，其后紧接 `Production Charts`——生产界面的五个分区标题；旧译「特殊技能」把「工业」读成了「技能」。

### 处置

- `glossary/reference_overrides.json` 的 ui 组：`Fair`、`> Fair` → 一般；新增 `Capacity` → 产能、`Built` → 已建成、`____ SPECIAL ____` 及大小写变体 → 特别工业（其他工业），每条都带 EXE 偏移作注。
- 源行同步（保持源文与覆盖层一致）：`data/translations/ui_ops.zh.jsonl`（Capacity）、`ui_extra.zh.jsonl`（Built、____ SPECIAL ____）、`ui_14b.zh.jsonl` 及三份 `.qa` 副本、`build/translation.csv`、`mod/assets/translation.csv`。
- 未动 `SPECIAL` / `Special` / `special` 三个裸键：它们在 EXE 里紧挨 `AvailMonth`/`MaxCmd`/`airDivLink` 一类字段名，是数据字段而不是界面标题（生产表标题是带下划线的那条），显示场景未证实，不顺手改。
- 词典仍 **74,489** 条；四语言包各 74,489 条、缺字 0；22 道守卫全过；checksums 125 条随发布重新生成。

### 复查

- 地址特化层核对：`glossary/addr_overrides.json` 里没有这几条（`0x52a2c0`/`0x53f28c`/`0x5c2ad4`/`0x5c3904`），不会被按地址层改回去。
- 重建后回读词典：`Fair`=一般、`> Fair`=一般、`Capacity`=产能、`Built`=已建成、`____ SPECIAL ____`=`____ special ____`=特别工业（其他工业）；全表已无「非俄罗斯部队」值，只有 `SPECIAL`/`Special`/`special` 仍为「特殊技能」（字段名，未显示证实）。
- 本机未启动游戏（工程纪律）；语境由 EXE 字符串表同块邻串定，改后由构建守卫与词典回读复核。

## v1.10.3 — 2026-11-19

**主题：修好「目录含有文件链接」误报——被搬家软件改成目录联接的 Steam 库现在直接可用。**

玩家（1.9.15）反馈：`c:\program files (x86)\steam` 被「电脑管家」迁移过，启动器自动找到游戏后立刻报「目录含有文件链接，请将汉化包放到普通文件夹：c:\program files (x86)\steam」，把 `game_path` 手写成真实路径 `D:\电脑管家迁移文件\steam\steamapps\common\Gary Grigsby's War in the East 2` 才正常。玩家日志与复现记录见 [docs/链接目录误报_v1.10.3.md](docs/链接目录误报_v1.10.3.md)。

### 一、根因

旧 `NoLinks(string path)`（`mod\src\Launcher.cs`）从游戏目录逐级向上走到盘根，任何一级带 `FileAttributes.ReparsePoint` 就抛错。搬家软件的做法是把 `C:\Program Files (x86)\Steam` 变成一个**指向 D 盘的目录联接**（junction），游戏文件本身仍是普通文件；Steam 注册表里的 `SteamPath` 仍是 C: 路径，于是自动查找拿到 C: 路径、祖先命中联接、直接拒绝启动。报错文案说「请将汉化包放到普通文件夹」，其实汉化包没问题，错在游戏路径——玩家几乎不可能自己看懂。

### 二、处置（只动启动器）

- 新增 `CreateFileW` / `GetFinalPathNameByHandleW` 声明，用 `RealPath()` 取代 `NoLinks()`：以只读、允许读写删共享的方式打开目录句柄，由系统解析全部联接（含嵌套联接与卷挂载点），去掉 `\\?\` 前缀，UNC 还原成 `\\server\share`；任何一步失败都退回原路径，绝不因此拒绝启动。
- `Prepare()` 开头先解析：路径变了就把 `游戏目录经链接解析：<原> → <真实>` 写进日志，`source` 换成真实路径，后续复制、同盘判定、runtime 来源记录都用它。
- 只有**游戏目录内部**（`Files()` 遍历时）出现链接才拦——那会重复复制或递归；提示改为「游戏目录内部含有文件链接，无法安全复制：<路径>」，并说明删除链接的办法。
- `--where` 多输出一行 `GAME 真实路径 <解析后>`，方便远程排查。
- 卷没有盘符时 Windows 只给 `\\?\Volume{...}`，这种结果直接放弃解析、保留原路径。

### 三、验证

- 本机复现：`D:\Tool\_tmp\linktest\SteamJunction` → `D:\Tool\_tmp\linktest\real\steam` 的目录联接 + 假 `WarInTheEast2.exe`。v1.10.2 启动器 `--prepare` 报的正是玩家那句 `IOException: 目录含有文件链接…`（栈 `Launcher.NoLinks` → `Prepare` → `Run`，退出码 1）。
- v1.10.3 同一路径：日志出现 `游戏目录经链接解析：… → …`，随后正常走到正版清单判定（假目录因此停在「检测到未经官方渠道安装的游戏」），不再报链接。
- 不带联接的真实路径：日志没有「经链接解析」行，行为与 v1.10.2 完全一致（同一句正版判定、同一退出码）。
- `--where` 通过联接路径时输出 `GAME <联接路径>` 与 `GAME 真实路径 <真实路径>` 两行。
- 只有启动器换了：词典 74,489 条、四语言包、字体、场景 CSV、`WitE2CN_Text.dll` 一律未动，checksums 不变。

### 四、给玩家的旧版应急

v1.10.2 及更早版本遇到此报错，把真实路径写进 `mod\settings.json` 的 `game_path`，或带参数 `WitE2CN.exe --game "<真实路径>"` 启动即可；不需要重装、不需要移动汉化包。

## v1.10.2 — 2026-11-19

**主题：航空队名的中文显示定案、缩写同串异义（二期）与启动器接入竞态修复。**

玩家实机确认「可用航空作战群」列表在 v1.10.1 的常驻名称守卫下稳定可用。本版把这个结论固化，并把「为什么航空队名保持英文」写成可复查的理由，避免下一轮再从文本层绕回同一个坑。

### 一、这一版把「名单显示中文」这件事查到了底

- 引擎比的是**名字对象**：同一份英文文本，v1.9.21（返回词典池里的英文副本）列表为空，v1.10.1（返回调用方自己的指针）列表正常。
- 引擎**从不调用** KERNEL32 的 `CompareStringW` / `CompareStringEx`：本轮把这两个导入格换成转发函数实测，日志头部写着 `cmp hooks: CompareStringW=1 CompareStringEx=1`，整局 23,623 行日志里 `CMP` 0 条、`CMP heartbeat` 0 条。比较是内联的，IAT 钩子这条路到此为止。
- 原地改写调用方缓冲区（`inplace.on` 实验）会污染引擎复用的字符串缓冲：日志里同一个键 `"Luftflotte "` 得到两个不同译文、`"Luftflotte 3"` 被截成「第3航空」。这条实验失败不算有效证据，但足以说明「写回缓冲区」不可行。
- 结论：航空队/航空军 HQ 名**保持英文原文**（`name_guard()` 返回调用方指针），换取列表与筛选正常；约 24 个 HQ 名在其余界面也显示原文，与 v1.10.1 一致。

### 二、缩写同串异义（二期）

见下节「缩写核查与地址特化（二期）」：`NF` 拆成两处、补三支方面军码与 `AG` 国码、三处按地址跳过；词典 74,478 → **74,489**。

### 三、启动器接入竞态

见下节「启动器接入竞态修复」：`ModuleBaseOf()` 重试 + `psapi!EnumProcessModules` 兜底，玩家日志 16:26 那次已恢复「中文已接入」。

### 四、诊断设施（默认关闭，不影响游玩）

- trace 行新增 `site=` 与 `stk=`：把每次查表钉到引擎代码位置（本轮靠它确认「面板静态标签走了查表、列表行根本没被请求」）。
- 日志满 8 MB 自动轮转为 `native.prev.log`（原先无限增长）。
- `mod\logs\inplace.on`、`mod\logs\cmp.on` 两个实验开关保留在 DLL 里，只有手工建同名文件才生效；默认关闭。

### 五、验证

- 诊断性质的 `stk=` 栈扫描改为只在 `trace.on` 存在时执行，平时零开销（否则每次查表都要扫 160 个栈字）。
- `WitE2CN_Text.dll` 116,224 B、SHA-256 `5BAA58338E63D34141E43E3A0668ED5069F95411C1D67DF7E67714BB8C0345DE`；离线自测 `PASS: decoy skipped; 2 text call sites; 10000 thiscall round-trips; crest path restored; map-label variants normalized; unrelated paths unchanged`。
- `mod\finalize.py` EXIT=0：22 道守卫全过，四语言包 MapText 69,481 条全命中、缺字 0，Integrity 125 files。
- `mod\publish.py`「复制文件： 2 / 目标版本： 1.10.2 / 条目： 74489 / 校验： 通过」；安装目录 `WitE2CN_Text.dll` 与仓库字节一致。
### 航空队名原地改写（实验，结论：不采用）

**现象**：v1.10.1 的常驻名称守卫把航空队名交回英文，地图与详情页又显示「Luftflotte 4」；同时「可用航空作战群」列表在匈牙利/罗马尼亚空军司令部为空。

**定性**：同一份英文文本，v1.9.21（返回词典池副本）列表空、v1.10.1（返回调用方指针）列表正常 → 引擎比的是**名字对象身份**，不是文本内容。据此做单变量实验：名字仍返回调用方指针，但把中文**原地写进调用方缓冲区**。

- `glossary/aog_identity.json` 612 → 605：7 个航空队名（Luftflotte 1–6、Luftflotte Reich）移出「不译」清单；`integration/gen_aog_identity.py` 增加 `EXCLUDE_PREFIXES` 并写明理由。其余 605 条 AOG 名字仍恒等钉死。
- `mod/src/text_hook.c`：`name_guard()` 命中且 `mod\logs\inplace.on` 存在时，若词典里有放得下的译文，就把译文写回调用方缓冲（不换指针）并返回同一指针；译文更长、缓冲只读、或值等于原文时退回原行为。日志 `TRACE heap inplace zh "Luftflotte 4" -> "第4航空队"`。
- 回退：删除 `mod\logs\inplace.on` 并重启，即回到 v1.10.1（英文名、列表正常），无需重编。
- 自测 `-DW2CN_TEST` PASS；词典与 v1.10.1 逐键比对新增 0、删除 0、变化 7；finalize 22 道守卫全 OK，publish 校验通过（1.10.1 / 74,489）。DLL 108,544 B。
- 顺带核实：`Dat/CSV/<剧本>/AOGs.csv` 的 `AirHq` 列存的是单位 **ID**，不是名字——所以「可用列表为空」若只发生在特定司令部，与译名无关，要看该司令部的分配数据。

### 缩写核查与地址特化（二期）

**主题：同一个短串在两张表里是两个意思——按地址拆开，并且不再让一个全局键包打天下。**

- 玩家报「苏军转场北方方面军的简写变成夜战」。EXE 里独立 UTF-16 字面量 `NF` 只有 3 处：0x528D20（飞机类型筛选下拉）、0x5A48D4（飞机类型码表）、0x5CFBD8（苏军方面军代码表，紧跟 Northern Front）。词典里一条 `NF → 夜战` 把第三处也译错。
- 处置：删除全局 `NF`，改用地址特化层——0x529F20 → 夜战、0x5A5AD4 → 夜战、0x5D0DD8 → 北方方面军；顺带补齐同表方面军代码 FE → 远东、SG → 苏联守备、TC → 外高加索。
- 同一轮核查又拆开 4 处同类冲突：`BA`（空战任务枚举 vs 巴尔干，0x52D120 跳过）、`NA`（N/A vs 北非，0x52F30C/0x52F314/0x5C6748 跳过）、`AG`（Axis Generic 国别码 0x5C44D4 → 轴心国通用，全局键仍供最大指挥值「集团军群」）、`GD`（空中单位代码块 0x550CA8 跳过）。
- 方法：400 条 1–5 位全大写短键逐条在 EXE 里找独立 UTF-16 字面量，按地址归类到飞机类型表 / 类型筛选表 / 方面军表 / 战区盒表 / 国别码数组，再挑出跨语义表的键人工判读。取证与判据见 [docs/缩写核查_v1.10.1.md](docs/缩写核查_v1.10.1.md)。
- 已知无解：`Pol`（政治表头）与波兰国别码、`Mor`（士气表头）与摩洛哥国别码——国别码是 ASCII 表、运行期转宽字符副本，地址层抓不到；`DIS`/`TR` 已按地址拆分；`DET`/`DF`/`BOMB_TO` 语义未确证，保持英文。
- 词典 74,478 → 74,489 条；地址特化 15 条、跳过层 10 条；finalize 22 道守卫全过，四语言包 MapText 69,481 条全命中，publish 校验通过（1.10.1）。版本号不变，仍是同版本批次。

### 启动器接入竞态修复

**现象**：玩家启动中文版时报「中文界面未能接入：未将对象引用设置到对象的实例」，游戏退成英文。

- 日志定位：`launcher.log` 里 `HOOK FAILED System.NullReferenceException`，栈顶是 `System.Diagnostics.ProcessModule.get_BaseAddress()` ← `Launcher.Connect`。同一形态在 2026-11-04 也出现过一次，属 .NET 读取刚启动进程的模块表时的竞态，**不是汉化包损坏，也不影响存档**。
- 修法（`mod/src/Launcher.cs`）：新增 `ModuleBaseOf(Process)`——先重试 `Process.MainModule.BaseAddress`，失败就走 `psapi!EnumProcessModules` 兜底取首个模块基址，每次间隔 100ms、最多 40 次（约 4 秒）；进程提前退出才报明确的 IOException。原 `Connect` 里那一行直读改成调用它，并记一行「游戏模块基址 0x…」。
- 实测：csc 重新编译 41,984 字节，`--verify` 输出 `OFFLINE VERIFY PASS`；publish 后安装目录与仓库 `WitE2CN.exe` SHA-256 一致（`94488C1F…`），安装包 74,489 条校验通过。
- 若四秒内仍拿不到模块基址，启动器会给出可读的错误并继续以英文运行，不再抛空引用。

## v1.10.1 — 2026-11-19

**主题：AOG 名字钉死还不够——必须把调用方自己那一个字符串原样交回去。**

### 一、现象

v1.9.21 把 13 个剧本里 612 个 AOG 名字做成恒等钉死（键与值都是英文原名），玩家复测：「可用航空作战群」仍然为空。

### 二、日志给出的关键差别

失败会话（`native.log` 第 71,848 行起，v1.9.21 钉死版）：

- 载入阶段钉死确实生效，返回的全是英文：`TRACE heap exact en "Luftflotte 1..5"`、`"Flieger Fuehrer Ostsee"`、`"IV Fliegerkorps"`。
- 但面板标题却是中文：`TRACE heap none zh "GND ATTACK : ??? ?????"`（第 95,401 行）。
- `available air operational groups`（第 95,366 行）之后，行文本一次都没有被请求，直接跳到 `Show Air Groups`——行循环 0 次。

成功会话（同一份日志的 bypass 段，第 47,717 行起）：标题是英文 `GND ATTACK : Luftflotte 4`，随后逐行请求 `%d %s`、`169 `、`(E)`、`224 (E)`、`(-)`、`353 (-)`、`12 Bf 109E-7`、`++`、`Assign AOG to air directive` …

同一份词典、同一批名字，差别只在「返回的是原文副本，还是调用方传进来那个指针」：钉死把词典池里的一份英文副本交回去，文本虽同、指针不同，引擎这一处仍认作两个名字；名称守卫把 `source` 原样返回，两边就是同一个对象。v1.9.21 记的「引擎按字符串比对」在这一点上不准确——指针层面的细节没有逐条反汇编确证，但「钉死失败 / 守卫成功」的复现是稳定的。

### 三、改动

- `mod/src/text_hook.c` 新增 `name_guard()`（配 `w_prefix()` / `w_has()`）：以 `Luftflotte`、`Luftwaffe`、`Flieger` 开头的名字一律不查表，`translate()` 直接 `return source`（记 `TRACE … "guard"`）。位置在 passthru 之后、`@@SKIP` 之前。
  为避免把 `Luftwaffe Field Division`、`Luftwaffe Flak Abteilung` 这类部队名整条留英文，`Lw_skip` 表列出 Field / Flak / Jaeger / Fallschirm / Battalion / Regiment / Division / Company / Battery / Abteilung，命中这些词仍照常翻译。
- trace 日志改为 UTF-8：新增 `append_utf8()`（`WideCharToMultiByte`，最多 60 字符，截断回退到多字节边界），格式 `TRACE … "源串" -> "译文"`，缓冲区 200→640。**上一轮之所以定不了凶手串，就是被「非 ASCII 一律写成 ?」卡住**；现在日志里能直接看到中文。
- 自测新增 4 个用例（返回码 120–123）：`Luftflotte 4`、`Flieger Fuehrer Ostsee` 必须被守卫；`Luftwaffe Field Division` 必须不被守卫；守卫命中时 `translate()` 必须返回源指针本身。
- `WitE2CN_Text.dll` 107,008 B，SHA-256 `850ADA6EBBC717224B721193D87A36BE91A0EDDF72676DFA5D087FF7EF9494DE`。

### 四、验证

- 玩家复测日志（新 `native.log`，1,291,493 B / 23,976 行）：`guard` 命中 6 条——`Luftflotte 1`、`2`、`3`、`4`、`5`、`Flieger Fuehrer Ostsee`；第 23,508 行 `TRACE heap none en "GND ATTACK : Luftflotte 4"`（标题恢复英文）；面板 23,542 起逐行 `%d %s` → `169 ` → `(E)` → `224 (E)` → `(-)` → `353 (-)` → `12 Bf 109E-7` → `++` → `Assign AOG to air directive`，随后 `104 `、`108 (E)`、`8 Blenheim I Rcn (RU)`、`40 IAR 38` … → 列表恢复。玩家确认「现在恢复了」。
- 离线自测：`zig cc -target x86-windows-gnu -O1 -DW2CN_TEST` → `PASS: decoy skipped; 2 text call sites; 10000 thiscall round-trips; crest path restored; map-label variants normalized; unrelated paths unchanged`，退出码 0。
- 构建：词典 74,478 条不变（本版只改 DLL）；finalize EXIT 0（22 道守卫、MapText 69,481 四包全中、Integrity 125 files）；publish 复制 2 文件、校验通过。

### 五、已知限制

- 守卫按前缀放行：凡以这三个词开头的串都不再翻译。目前只有 `LW Kdo Center` 这类不在这三前缀内的 HQ 名仍显示译文（「中央总部司令部」）。
- v1.9.21 的 612 条恒等钉死层保留，作为第二道保险；守卫在前，这些名字实际不再走到钉死层。
- `trace.on` / `passthru.on` / `bypass.txt` 仍只用于诊断，不随包发布。

## v1.9.21 — 2026-11-19

**主题：可用航空作战群列表为空——AOG 名字是引擎内部标识符，只能保持原文。**

### 一、根因

引擎载入剧本时把 `Dat\CSV\<剧本>\AOGs.csv` 的 `Name` 交给本地化查表函数，命中的译文被缓存进 AOG 对象；而「空中指令设置」面板筛选可用航空作战群时，比对的是**航空队（Unit）的原始英文名**（`Units.csv` 的 `Name`，从不经过查表）。名字一旦译成「第4航空队」，与引擎手里的「Luftflotte 4」永不相等，每一行都被滤掉——取文字之前就已经是 0 行，所以既不是数据缺失，也不是字体或绘制问题。

### 二、证据

- **A/B**：`mod\logs\passthru.on` 存在时钩子一律返回原文（界面全英文），列表**出现**；删掉后恢复中文，列表**为空**。
- **逐族放行**：把 `Luftflotte*`、`Luftwaffe*`、`Flieger*` 在进程启动时放行（不翻译），列表恢复，玩家实机确认可用。
- **时机**：面板打开时才放行无效——日志显示载入阶段就已 `TRACE heap exact zh "Luftflotte 1..5"`，对象里存的是中文。
- **对照**：同一次运行里面板拼出的行首是 `TRACE heap none en "GND ATTACK : Luftflotte 4"`，航空队一侧始终英文，正好是一边中文、一边英文。

### 三、改动

- 新增 `integration/gen_aog_identity.py`：扫 `Dat\CSV\*\AOGs.csv` 的 `Name` 列（排除 `**** 德国 ****` 分组表头行），生成 `glossary/aog_identity.json`（13 个剧本、612 个名字）。
- `mod\build_maps.py` 新增 **AOG 名字钉死层**：清单键改写成恒等条目（值=原文），与美术令牌钉死层同一思路；输出 `AOG identity pins: 612/612`。
- `mod\finalize.py` 新增第 22 道守卫 **AOG identity guard**：清单里任何名字在词典里仍有非恒等译文就拒绝发布。
- `WitE2CN_Text.dll`（106,496 B）：
  - trace 计数由「调用次数」改为「不同源串数」，上限 100,000，去重表扩到 2^18 槽（旧实现被地图标签每帧刷爆，面板期什么都不记）；
  - trace 的 `rva=` 之前按 `WCHAR*` 相减（为真实 RVA 的一半），改为字节偏移；
  - `native.log` 到 8 MB 自动轮转为 `native.prev.log`；
  - 新增**组合行格式化层**：`Assigned Air Directives %d (%d) / MAX %d`、`Auto ( mission %d / escort %d )` 这类现场拼接串按模板翻译；
  - 新增 **`@@SKIP` 地址跳过层**：`-red`/`-white`/`-green`/`red`/`white` 被拼进 `//Gui//frame%s.tga`、`//Gui//AOG-%s flag.tga`，翻译后文件名变中文、引擎静默丢图，现按源串地址原样返回；
  - 新增诊断开关 `mod\logs\passthru.on`（全界面回退英文）与 `mod\logs\bypass.txt`（逐族放行，`*` 结尾为前缀）。

### 四、构建与验证

- 词典 74,478 条 / 9,583,406 B（键数不变，612 个 AOG 名字改为恒等）；字体 2,448 字形；四语言包各 74,478 条、缺字 0；finalize EXIT 0（22 道守卫、MapText 69,481 四包全中、百科四表与游戏原版逐字节一致、Integrity 125 files）；publish 目标版本 1.9.21、校验通过。
- 与上一版词典逐键比对：**只有这 612 个键的值变化，无新增、无删除、无其它改动**。
- 安装包抽验：`Luftflotte 4`→`Luftflotte 4`、`1 BAK`→`1 BAK`、`1st Air Army`→`1st Air Army`；分组表头 `****  Germany *****`→`**** 德国 ****` 仍为中文；回归 `Mar`→3月、`GENM`→少将、`DIS`→解散、`Load`→载重、`Pen`→穿甲。
- 日志审计：全量 trace 里没有任何「中文被拼进图片路径」的残留（`@@SKIP` 与美术令牌钉死生效）。

### 五、已知限制

- AOG 名字与航空队/航空军 HQ 的单位名是同一个键，钉死后每个剧本约 **24 个** HQ 单位（`Luftflotte 1/2/4`、`I Fliegerkorps`、`1st Royal HAF Field Bde` 等）在其余界面也显示原文。
- DLC 剧本的 `AOGs.csv` 在加密 `.scn` 里，生成器扫不到；装新 DLC 后要重跑生成器，若某剧本仍为空，可从存档或 trace 日志取名字补进 `glossary/aog_identity.json`。
- `trace.on` / `passthru.on` / `bypass.txt` 只用于诊断，**不随包发布**。

## v1.9.20 — 2026-11-18

**主题：地面分队名「1/56th」重算（940 条）+ 党卫军串味清理。**

### 一、分队名为什么只能译成「片段」

引擎把单位名拼成「译(Units.csv 的 Name) + 空格 + 译(OBs.csv 的 Suffix)」——师徽文件名 //Sym//GE//1st 装甲师.tga 与 mod/build_crest_map.py 的拼法都是硬证据，所以 Name 只能译成片段，兵种词由后缀补。旧翻译把 1/56th 逐字拼成「第1/第56」，两个「第」叠在一起，游戏里显示成「第1/第56 步兵师」。

### 二、新规则（按该键在全部剧本里实际配过的 OB 后缀判定）

| 情形 | 判定 | 例子 |
|:--|:--|:--|
| 分队号 1–3，且全部后缀都含 Division | 师属团 | 1/56th → 第56师第1团（显示「第56师第1团 步兵师」） |
| 同一键跨师/旅/团/营/连（1/8th 配过 6 种后缀） | 只写编号，不揣测级别 | 1/8th → 第1/8 |
| 带附属词 | 附属词译出后接在编号后 | I/3rd Lehr → 第1/3 教导；I/999th Afrika → 第1/999 非洲；(158th Res) → 第1/16（158预备） |
| 党卫军各师、空军番号、装备名 | 整条跳过，保持原译 | 1/13th SS → 第13党卫军第1营；2/15 IAP → 第15歼击航空团第2大队 |

### 三、改动范围

- 新脚本 integration/fix_unit_slash.py（--check 有待改返回 2），覆盖 940 键：师级 321、编号 619；同时改 data/scenario_csv/translations/unit.zh.jsonl 与 unit.zh.qa.jsonl、13 个 build/scenario_csv_zh/*/Units.zh.csv。
- 清掉 glossary/unit_name_canon.csv 里 7 条 csv-majority 误判（1/33rd、2/33rd、3/33rd、I/13th、I/20th、I/33rd、II/33rd 被定成「第N党卫军…营」），并删除 glossary/reference_overrides.json 的 terms 组 5 条陈旧斜杠覆盖（CCXIV/44th 等，值还写着「第114/第44」「162/6师」）。
- mod/finalize.py 新增第 21 道守卫「Unit-slice name guard」：分队名再被逐字译回「第N/第M」就拒绝发布。

### 四、构建与验证

- master overrides 6,140；词典 74,473 条 / 9,580,150 B；字体 2,448 字形；四语言包各 74,473 条、缺字 0；finalize EXIT 0（21 道守卫、MapText 69,481 四包全中、百科四表与游戏原版逐字节一致、Integrity 125 files）；publish 目标版本 1.9.20、校验通过。
- 安装包抽验：1/56th→第56师第1团、I/13th→第1/13、1/8th→第1/8、I/3rd Lehr→第1/3 教导、1/16th (158th Res)→第1/16（158预备）、1/182nd Reserve→第182预备师第1团、II/3rd Sturm (II/22nd)→第2/3 突击（2/22）、CCXXXII/12th→第232/12；保留项 1/13th SS→第13党卫军第1营、2/15 IAP→第15歼击航空团第2大队。回归 Mar→3月、GENM→少将、DIS→解散、CITY→CITY、Load→载重、Pen→穿甲。

### 五、已知限制

- 跨级别键（1/8th 同时配师/旅/团/营/连）只显示编号，级别由后缀补；这是「引擎按名查表 + 单键多义」的固有限制。
- 14/20th KH 的 KH、I/41st FR 的 FR 语义未定，按原文保留。

## v1.9.19 — 2026-11-18

**主题：航空部队番号补译（1,914 条）+ 苏军两级番号截断修复。**

### 一、番号补译

- 新增 `glossary/air_designations.py`（入口 `translate_airgroup` / `translate_aog`）：按国家分派（德/苏/英联邦/美/意/罗/匈/芬/斯洛伐克/保/法/巴西/盟军意大利），缩写先还原全称再拼中文，罗马数字转阿拉伯数字，苏军近卫固定「近卫第N」。
- 覆盖：AirGroups 缺的 1,682 个全部译出；AOGs 缺的 233 个中 232 个译出（仅 `****   *****` 装饰串不译）。
- 写 `data/scenario_csv/translations/airgroup.zh.jsonl`（1,431→3,113 行）、`aog.zh.jsonl`（261→493 行）；新增行带 `"source": "glossary/air_designations.py"`，可逐条复核、可再生成。
- 体例与既有 1,431 条一致：`II./JG 1`→第1战斗机联队第2大队、`Stab/FAGr 1`→第1远程侦察大队指挥部、`No.1 RAF FB Sqn`→皇家空军第1战斗轰炸机中队、`1 GBAP`→近卫第1轰炸航空团、`2nd RHAF Brigade`→匈牙利皇家空军第2旅。
- 构成：皇家空军 284、南非 195、意大利 243、匈牙利 84、罗马尼亚 51、芬兰 32、加拿大 41、澳大利亚 16、新西兰 6、美国陆军航空队约 150、德国 266，其余为苏军各团与零散单位；保留拉丁专名 14 条（Sonderkommando Goetz/Welter、Gruppe Buschmann、Buscaglia-Faggioni、Kdo Nowotny 等）。

### 二、苏军两级番号截断修复

- `build/scenario_csv_zh/*/AirGroups.zh.csv` 12 个文件共 242 格把 `2/15 IAP` 写成「第2/第15」（兵种词丢失，jsonl 无这些键，重建修不回）。新增 `integration/fix_airgroup_slash.py`：按英文源单元格重算，保留 BOM/行尾，写后核对行数，`--check` 有待改则 exit 2；已执行「已改 242 格 / 12 文件」。
- `mod/finalize.py` 新增**两级番号守卫**（调用上面的 `--check`），再有截断即拒绝发布。
- `integration/fix_cell_dirt.py` 撤掉 `2/13 IAP-KBF`、`2/20 IAP` 两条英文恒等映射（「IAP 一律保留英文」时代的遗留，会把新译名顶回英文）。
- 国籍守卫识别 `RHAF`（匈牙利皇家空军缩写），`2nd RHAF Brigade` 不再被误判成「共用后缀带国籍」。

### 三、构建与验证

- 词典 72,566 → **74,473 条** / 9,579,920 B（新增 1,914 条，7 条与既有键合并）；字体 2,448 字形；四语言包各 74,473 条、缺字 0。
- `mod/finalize.py` EXIT 0：20 道守卫全通过、MapText 69,481 条四包全中、百科四表与游戏原版逐字节一致、Integrity 125 files；`mod/publish.py` 校验通过。
- 抽验：`2/124 IAP PVO`→防空第124歼击航空团第2大队、`2/15 IAP`→第15歼击航空团第2大队、`KGr zbV 102`→第102特种任务轰炸机大队、`No.404 RCAF TB Sqn`→加拿大皇家空军第404鱼雷轰炸机中队；回归 `Mar`→3月、`GENM`→少将、`DIS`→解散、`CITY`→CITY 均未变。

### 四、已知限制

- `1/56th` 型单位名（英文本身只有两个数字）仍按字面译作「第1/第56」，全库约 1,121 条，需按编制类型另批处理。
- 「可用航空作战群」列表为空仍未定性（v1.9.18 的 trace 开关可用）。
- 百科正文与事件正文在游戏内仍英文：前者受引擎单字节渲染限制，后者在加密容器里。

## v1.9.18 — 2026-11-18

**主题：航空作战群（AOG）窗口词条订正 + 按需诊断 trace。**

玩家反馈：自动 AI 空军分配窗口里，英文版「available air operational groups」下方会列出
`Luftflotte 4   263 64 (E) 497 (-)` 这样的行，中文版标题「可用航空作战群」在、标题下整块空白。

**一、词条订正（8 条，`glossary/reference_overrides.json` 的 ui 组，4,667 → 4,668）**

| 键 | 原值 | 现值 | 依据 |
|:--|:--|:--|:--|
| `rdy` / `Rdy` | 就绪 % | 就绪 | 键里没有 `%`，百分号是另一条 `Rdy %` 的 |
| `Rdy:` | 就绪 % | 就绪： | 同上，且原值丢了冒号 |
| `Req` / `REQ` | 需求（带 %） | 需求 | 同上 |
| `damaged` | 受损: | 受损 | 键里没有冒号 |
| `AOG:` | 航空作战群 | 航空作战群： | 原值吞掉了键尾冒号 |
| `Set formation counter color` | 设置队形计数器颜色 | 设置部队棋子颜色 | `formation counter` = 地图上的部队棋子，不是队形 |

**二、按需诊断 trace（默认关闭）**

`mod/src/text_hook.c` 新增 `trace_enabled()` / `trace_lookup()`：只有在 `mod\logs\trace.on`
文件存在时才开启（首次查表探测一次并缓存，普通玩家不受影响）。开启后对**去重后的**每次查表
往 `mod\logs\native.log` 追加一行：

```
TRACE rva=12A5E8 exact zh "available air operational groups"
TRACE rva=12B4C0 none en "Luftflotte 1"
```

- `rva=`：源串落在主模块镜像内时的相对虚拟地址（可直接对回 EXE 字面量）；运行期堆上的串记 `heap`。
- `exact` / `norm` / `addr` / `none`：精确键命中 / 归一化第二索引命中 / 地址特化命中 / 未命中。
- `zh` / `en`：返回串里有没有中文。
- 上限 20,000 条（约 1 MB），超过即停止记录，不会失控。

这样能一刀切开两种可能：**窗口请求了行文本却没画出来**（绘制/字体层问题）与
**窗口根本没请求行文本**（列表数据为空，与汉化无关）。`WitE2CN_Text.dll` 重编为 100,864 B，
sha256 `B5FC1995FCB46D33036E23508CE0DCAF4DEB49D8928761E3614ED1310BF22F02`，导出
`Wite2CN_Initialize@4` 不变，`-DW2CN_TEST` 自测 PASS。

**三、当前诊断结论**

玩家给的两张截图**不是同一状态**：中文版 `Auto ( mission 193 / escort 0 )`、英文版
`Auto ( mission 263 / escort 64 )`，空中指令也不同，不能据此定罪。同一窗口**上方的**空中指令
列表在中文版里画得很好（「地面支援 (10)」「地面攻击 (15) 171, 138 ( 半径 5 )」），说明该窗口的
行绘制与中文字体正常，嫌疑更偏向「下面的 AOG 列表本身没有条目」。按手册 37.16.6，自动模式下
「all the available AOGs that could contribute are shown」，潜在最大 193 架却没有一行，逻辑上
是矛盾的；需要同存档同 AD 的中英对照，或上面那份 trace 日志才能定性。

**构建与验证**：6,145 覆盖 → **72,566 条 / 9,454,496 B** → 2,447 字形 → 四语言包缺字 0 →
finalize 19 道守卫全 OK（Info 四表与游戏原版逐字节一致）→ publish 校验通过，目标版本 1.9.18。

**已知限制**：`DIS` 仍作「解散」（单位状态义），战斗表里的「紊乱」由地址特化按 RVA 单独处理；
`TR`、`FF`、`F` 等与任务设置短码冲突的仍留英文。

## v1.9.17 — 2026-11-18

**主题：支援单位窗口与部队检索修好、同串异义按地址拆分、百科表恢复原版。**

这一版把 v1.9.16 之后的三批工作收拢发布：同串异义改成「按字符串地址特化」（v1.9.16 已知限制的第一条）、支援单位窗口与部队一览检索恢复、玩家反馈包核查与百科表恢复原版。

**一、同串异义地址特化 + 支援单位一览补译（2026-11-17）**

**玩家反馈**：①「分配支援单位」窗口列头 `RG`/`CITY` 仍是英文；②部队一览检索框输入 `guard`
被翻成「近卫」，搜不到近卫部队。

**根因**：两条都不是漏译，而是同一个字符串在不同位置角色不同。`CITY` 既是支援单位对话框
列头，也是 `//Tiles//` 地形图块目录名，v1.9.15 的美术令牌钉死层把它一并钉成英文；检索框的
问题是归一化第二索引把 `guard` 接到词典键 `Guard`→近卫，而列表数据仍是英文，两边永不相交。

**改动**

1. **地址特化层**（`mod/src/text_hook.c` 新增，数据在 `glossary/addr_overrides.json`）：
   `translate()` 先比对源串指针（`source − image_base`），命中 `@@RVA:XXXXXX` 条目就直接返回
   该处译法；同文本在其他地址的出现不受影响。本轮 8 条：`CITY`×2→城市、`CUSTOM`→自定义、
   `DIS`×4→紊乱（地面损失/地面战斗/空战/要素表）、`TR`→运输（飞机类型码）。
2. **归一化放行条件**：仅「含空白 / 全大写 / 源串落在主模块镜像内」才走第二索引；堆缓冲里的
   小写 `guard` 原样返回，检索恢复。精确键不受影响（词典里 246 条全小写键行为不变）。
3. **补译 8 条**：`RG`→距离、`OHQ`→作战司令部、`Ammo/Need`/`Supply/Need`/`Fuel/Need`、
   `Assign AA/CONST Unit to '%s'`→分配防空/工程单位到 '%s'、分配高炮时两条未译提示
   （`requires 1 admin point to move flak to/from a city` 等，手册 21.5 Anti-Aircraft Units）。
4. **构建期校验**：`build_maps.py` 按 RVA 回读游戏 EXE 的字面量，与登记的原文不符即
   `SystemExit`（防游戏更新后地址漂移错译）。本轮输出 `Address sources verified: 8`。

**构建与验证**：6,144 覆盖 → **72,566 条 / 9,454,438 B** → 2,447 字形 → 四语言包缺字 0 →
finalize 19 道守卫 → publish 校验通过。`WitE2CN_Text.dll` 重编（209,408 → 99,840 B，
sha256 `0038EA911D3FDFFAF61EC169458D924BE45E03797A935D978870B45315FE4AC7`），`W2CN_TEST`
与冒烟测试（载入真实词典，`addr overrides: 8`）均通过。

**待实机确认**：对话框列头是否变中文、`logs\native.log` 是否出现 `ADDR override` 行。
机制、地址表与限制见 [docs/同串异义与地址特化.md](docs/同串异义与地址特化.md)。

**二、玩家反馈包核查 + 百科表恢复原版（2026-11-18）**

玩家整机 mod 目录（`D:\Tool\WITE2\userfeedback\1`）核查结论与处置，详见 `docs\玩家反馈包核查_v1.9.16.md`。

- **玩家跑的是旧包**：`build_maps.py` 13,624 B vs 19,056 B、`WitE2CN_Text.dll` 209,408 B vs 99,840 B、`native.log` 无 `ADDR override`／`NORM blocked` 行 → v1.9.16 各批次均未到达玩家，需换新包再验。
- **日志无错误**：`launcher.log` 只有「检测到游戏资源有变化，正在补齐私有副本」；`engine.log` 无 error／texture missing；存档为加密格式，包内读不出回合数。
- **「按 8」补给网不显示，不是汉化造成**：全 EXE 无 Supply Net／Path／lines 串，无 `{8}` 标签，热键池无该条目；线贴图 `hor_red_line.bmp`／`vert_red_line.bmp` 为硬编码字面量（`0x5C5E40`／`0x5C5E46`）、不经过本地化，玩家 runtime 里两名文件都在。按 8 画的是**上一次后勤阶段**「运货最多」的来源（手册 6.9.2／25.13／37.12.2），第 1 回合或未跑后勤则无线可画。已请玩家提供截图、回合数、原版对照。
- **百科表正文塌行修复**：`Dat\Info` 的 `deviceInfo`／`groundInfo`／`leaderInfo` 三张表 id 列全为 0，被按 id 索引覆盖成同一句（4／2／2 行各 1 种正文）。沿用 `unitInfo.csv` 先例：`build_maps.py` verbatim 集合扩到四张表并**复制原版字节**进 overlay；`restore_unit_info.py` 改为多文件 restore／check；`build_variants.py` 的 `VERBATIM_NAMES` 加入四表（否则繁简转换会按 UTF-8 解 cp1252 崩溃）；`finalize.py` 百科守卫输出 `Info guard: OK`。
- **publish 增加变体镜像删除**：overlay 只写不删，安装目录里 `payload\variants\{zh-TW,zh-HK,zh-MO}\overlay\Dat\Info\*.csv` 的坏副本会一直留着；publish 现在会删掉仓库里已不存在的变体文件（本轮删 9 个）。
- 构建：72,550 → **72,566** 条（9,454,438 B）、四语言包缺字 0、Integrity 125 files、publish 校验通过。

**验证**：6,144 覆盖 → **72,566 条 / 9,454,438 B** → 2,447 字形 → 四语言包（zh-CN / zh-TW / zh-HK / zh-MO）各 72,566 条、缺字 0 → finalize 19 道守卫全 OK（MapText coverage 69,481 四包全中、Integrity 125 files）→ publish 复制 8 / 删 9、校验通过。安装目录四张 Info 表与游戏原版逐字节一致。

**已知限制**

- 地址特化只在引擎把字面量原地传进本地化函数时生效；若某处引擎先复制到缓冲区再调用，该处退回普通词条（显示英文，不会误译），以 `logs\native.log` 是否出现 `ADDR override` 行判定。
- `DET` / `DF` / `BOMB_TO` 仍未译：手册 37.1.6 的空战列里没有这三个名字，语义无法确证。
- 战斗表 `X` / `Y` 是数值坐标列，不需要译；地图小镇名仍为英文。
- 单字母与歧义军衔码（`E` / `C` / `K` / `P` / `AM` / `MA` / `GE` / `GC` / `GI`）仍显示字母，避免误伤热键与设置项。
- `.scn` 剧本文件不改写，剧本内硬编码文本仍为原版。

---

## 附：陆军师徽排查与回滚（2026-11-14 ~ 11-16，已被 v1.9.12 取代）

**当时的结论：四轮命名假设全部证伪，已全部回滚。** 最终由 v1.9.12 的单点名字还原修好（见上节）；本节保留失败经过，供以后避坑。 完整记录见 [docs/师徽排查记录与结论_2026-11-16.md](docs/师徽排查记录与结论_2026-11-16.md)。

**机制（已查清）**

- 师徽是 `Dat\Art\Sym\<国码>\<显示名>.tga`；引擎用格式串 `//Sym//%s//%s.tga` / `//Sym//%s//%s %s.tga` 拼路径，唯一调用点 RVA `0x3ef56e` → 加载器 RVA `0x44dc30`。
- 加载器用 1024 字节 **ANSI** 缓冲，宽转窄走静态 CRT 的 `wcstombs`（C locale，导入表无 `setlocale`）→ **任何非 ASCII 文件名必然失败**。空军机徽是 ASCII 名，所以一直正常。

**四轮尝试（全部失败）**

1. 整名译名副本 1,352 个（v1.9.11 已发布）→ 引擎实际请求两段拼装名 `1st 装甲师`，整名副本从不被查询。
2. 两段拼装名副本 7,272 个、兜底扩到 9,760 个 → 名字对了，但非 ASCII 文件名在 `wcstombs` 处失败。
3. 彩块诱饵 / `atime` 探针 → 在「引擎静默 + 启动器全量同步」下全是噪声，无法判定。
4. DLL 钩子：先只挂 8 个通用调用点（师徽点排第 246，从未命中）→ 再全挂 256 个点（启动超时、详情页卡顿，中文界面接不进）→ 最后按格式串定位唯一调用点并放独立线程，**未及实机验证即叫停**。

**代价（本轮造成的问题）**

- 一次 IAT 钩 `D3DXCreateTextureFromFileExA` 导致游戏闪退（`0xc0000005` in `d3dx9_43.dll`，三次）。
- 塞进 runtime 的 2,443 个多余贴图引发「指挥官报告 → 点部队」方格盖住地图的渲染异常，已随回滚消失（用户复核确认）。
- 覆盖过游戏原版 `V Panzer Corps.tga`（靠 Steam 完整性校验恢复）。
- 256 点全挂 + 每条路径写日志，造成启动卡顿与「中文接入超时」。

**回滚后状态**

- `WitE2CN_Text.dll` 回到 v1.9.11 发布版（201,216 字节，sha256 `a30a8fa2…`）；`payload` 133 个文件、checksums 全通过。
- `runtime\Dat\Art\Sym` 与游戏原版逐字节一致（2,078 个），无中文名副本、无诱饵；版本号退回 **1.9.11**。
- 保留两处与师徽无关的文本修正：Army Group F/G/H 名称（`F集团军群`）、185th Folgore 全角引号。

**如果将来还要做**

- 唯一值得验证的一步：在 `0x3ef56e` 处把中文名换回英文原名（映射表 1,563 条已做过），看返回码是否变 1、徽记是否出现。其余方向已被证伪，见 doc 的黑名单。

## v1.9.16 — 2026-11-17

**主题：指挥官报告全面修订、道路显示开关修好、战斗后详情表短码补齐。**

**背景**

- 玩家三组反馈（2026-11-17）：①指挥官报告里军衔列出现「3月」、国家与最大指挥是英文、装备页「武器类型」整列英文，还有「读取 / 效率 / 钢笔」这种看不懂的译法；②按 `ctrl-r` 切换道路系统，地图毫无变化（原版会把道路标红）；③战斗后详情表里 `RTR / FPE / HPE / DES / A2A / OPS` 仍是英文，指挥官报告-航空队页的「类型」列与 `FB` 列未汉化。

**一、指挥官报告（覆盖层新增 487 条、改写 29 条）**

- **军衔**：军衔名不在 EXE 既有抽取范围内（在 UTF-16 界面区之外）。定位到两张大表——短代码表 `0x64c5b8`（stride 8，125 项）、全称表 `0x64e1dc`（stride 30，125 项），两表严格同序，按德陆 / 德空 / SS / 德海 / 意陆 / 意海 / 美陆 / 美海 / 英陆 / RAF / RN / 苏陆 / 苏海 / 法 / 波 / 意空 / 苏空 / 芬 / 罗 / 匈 / 斯洛伐克 / 捷克分组。补 **154 条**（61 个短代码 + 93 个全称），按各国军制分别译（Generalmajor=少将、Generaloberst=大将、Field Marshal=元帅、Marshal Sovetskogo Soyuza=苏联元帅……）。
- **「3月」的根因**：文本钩子的第二索引会去掉空白并把大写折成小写，军衔短码 `MAR` 因此折叠成 `mar`，撞上月份键 `Mar→3月`。军衔定译入典后 `MAR` 走精确表直接命中，月份键保留（日历里的 `Mar` 仍是 3 月）。
- **国家**：三字母国码 **49 条**（EXE `0x64d47c` 起的连续串：Ger / Fin / Ita / Rum / …）。刻意跳过 `Pol`（同时是「政治」列名）、`Mor`（「士气」）、`Ira`（伊拉克 / 伊朗同码）、`NO`（同时是对话框的「否」）、`AG`（最大指挥值）、`MAP`——这些留英文，不做一刀切。
- **撤离目的地**：战区盒两字母码 **6 条**（`WE / NA / IT / BA / AR / FI`），全名原本已有译。手册 35.5 说明该列是「撤往哪个战区盒」，不是城市。
- **最大指挥**：`C/A`→军/集团军、`AG`→集团军群、`HC`→最高统帅部（手册 35.5 的取值定义）。
- **武器类型**：EXE `0x64d708` 的指针表（31 项）整列无译文——机炮、单兵武器、班组武器、重班组武器、防空武器、轻 / 中 / 重型火炮、火焰喷射器、防空火箭、舰炮、空空火箭、燃烧弹、通用炸弹 / 火箭、工厂、副油箱、雷达探测 / 干扰、空中导航、机载雷达、地面雷达、电子侦察、气球、高射炮、鱼雷、两用炮、反潜、水雷、照相枪、舰载雷达、装甲。
- **栏名与错译 83 条**：战斗表的 `A Men / D Men`（原「陆军单位 / 步兵单位」）、`A Gun / D Gun`（原「榴弹炮 / D型火炮」）、装甲与损失系列；装备页 `Load`→载重（原「读取」）、`Pen`→穿甲（原「钢笔」）、`Eff`→效能（原「效率」）、`HEAT rating` / `HVAP rating`、`Anti-Soft`、`Load Cost`；`DISRUPTED`→混乱（原「中断」）、`NONE / none`→无（原值里被塞了星号）；顺带订正地图表头 42 条的星号格式与 `Czech`→捷克（原「捷克语」）、`Yug`→南斯拉夫（原「犹大」）。

**二、AI 空中辅助术语（1,293 键）**

- 45 组标签统一：`Assist`=辅助、`AOG`=航空作战群、`TB`=战区盒、「AI 补给站管理」、状态前缀前置，并清掉机翻脏值。
- 排查结论（[docs/空军AI自动分配_排查_v1.9.15.md](docs/空军AI自动分配_排查_v1.9.15.md)）：自动分配是开局勾选「Automate AI Air Assist」后的正常行为，不是汉化引入；本版只修标签，不动行为。

**三、道路显示开关修好**

- **根因**：引擎把路面质量令牌 `POOR / AVERAGE / GOOD` 送进本地化查表，钩子的归一化索引把它们接成 `Poor→差`、`Average→平均`、`Good→良好`，图块路径变成 `//Tiles//ROAD//平均//AVERAGE_001.tga` 这类中文目录；文件不存在，引擎静默跳过，于是「按钮没反应」。
- **修法**：`mod/build_maps.py` 新增「美术令牌钉死层」——读 `glossary/art_tokens.json`，对「全大写、无精确键、却存在归一化等价键」的令牌写恒等条目，本版钉死 **10 条**（AVERAGE、CITY、CUSTOM、FACTORY、GOOD、IMPASS、IMPASSABLE、PO、POOR、SAND）；界面词 `Poor / Average / Good / City / Sand` 仍正常翻译。
- **第 19 道守卫**：`mod/finalize.py` 新增归一化碰撞守卫——全大写美术令牌若既无精确条目、词典里又有归一化等价键，直接拒绝出包。不重编 DLL，可回滚。

**四、战斗后详情表与航空队页（34 键）**

- 地面损失 `RTR`→撤退；地面战斗 `HPE`→单位命中、`FPE`→单位射击、`RNG`→射程、`DES`→摧毁、`DAM`→受损（原「损坏」）、`RDY`→就绪（原「就绪 %」）、`TOT`→合计（原「(合计)」）；空中损失 `A2A`→空战、`OPS`→事故；空战表 `NUM x`→数量 x（原「数字键」）、`MISSION`→任务（原缺右括号）、`GROUP`→航空队（原「群组」）、`DAMD`→致伤。
- 顺带修两处语义错位：`AP HITS` 原「行政点伤害」→穿甲弹命中，`HE HITS` 原「穿甲弹命中」→高爆弹命中。
- 航空队页：`FB`→战轰、`Bmr / Bmr*`→轰炸机 / 轰炸机*、`Mis`→任务（原「失误」）、`Air Drective`→空中指令（原「空降指令」）、`AD`→指令、`Rpl`→补充。
- 类型列补 **9 条**（按 `Aircraft.csv` 的 Type 枚举）：FB 战轰、TACB 战术轰、LB 重轰、REC 侦察（原「接收」）、EW 电子战、PA 巡逻、TB 鱼雷、AF 机体、NF 夜战。

**验证**

- 构建链全绿：覆盖层 6,136 条 → 词典 **72,550 条 / 9,453,580 字节**（v1.9.15 为 72,251）→ 字体 2,447 字形 → 四套语言包缺字 0 → finalize **19 道守卫** 全过 → publish 校验通过。
- 安装目录逐条核对：`MAR`→元帅、`Mar`→3月、`GENM`→少将、`Load`→载重、`Pen`→穿甲、`RTR`→撤退、`HPE`→单位命中、`FB`→战轰、`TACB`→战术轰、`AP HITS`→穿甲弹命中、`POOR / AVERAGE / GOOD` 返回原文。
- 回归未受影响：`DIS`→解散（见已知限制）、`Type`→类型、`Ftr`→战斗机、`Transfer`→转隶。

**已知限制（本版未解决，如实说明）**

- **同串异义只能二选一**：`DIS` 在战斗详情表里是「紊乱」、在单位状态与撤编筛选里是「解散」，本版保持「解散」；`TR` 在机型表是运输机、在任务设置短码里是训练，本版不译。彻底解决要给文本钩子加「按字符串地址特化」（同一英文串在不同窗口给不同译文），需重编 DLL，等确认后再做。
- 空战表的 `DET / DF / BOMB_TO` 在手册 37.1.6 里没有定义，保留英文，不猜；航空队页 `X / Y` 是坐标列，不译。
- 小城镇名仍英文（v1.9.15 起的已知限制）；`.scn` 未重建；百科正文在游戏内仍英文。

## v1.9.15 — 2026-11-17

**主题：地图主要城市恢复中文——先证明数据层与师徽钩子无罪，再修键形、加守卫、留探针。**

**背景**

- 用户报告：v1.9.12 修好师徽后，地图主要城市名变成英文；怀疑是师徽修复的误伤。

**排查（详见 docs/地图主要城市英文排查_v1.9.13.md）**

- **数据层完整**：新工具逐剧本读 MapText.csv，12 个原版剧本 **69,481** 条英文标签，四套语言包精确命中 **69,481 / 69,481**，字体缺字 **0**；词典与 v1.9.11 相比只改 4 个值，键集合未动。
- **师徽不是原因**：文本查表 RVA 0x456ef0 全镜像只有 **2 个 E8 调用点**（0xeda36f / 0xeda861，都在格式化函数 0xeda270 内）；师徽钩子是 0x3ef56e → 0x44dc30 的**单点**（cdecl 6 参，调用点 add esp,0x18），两者无交集；全镜像 .data/.rdata 里没有指向查表函数的函数指针；两组哈希表与堆块互不相干。
- **实机探针**：v1.9.13 抓到 8 个主要城市全部经过查表；v1.9.14 显示源串是精确英文（src="Moscow" exact=1 out=zh），即查表已返回中文。v1.9.15 后玩家确认主要城市恢复中文。

**做了什么**

- text_hook.c 新增**第二索引**：72,251 个键按「去空格/制表/NBSP/全角空格 + ASCII 小写」折叠；精确表仍是权威，只有精确未命中时才查第二索引；同一折叠键两种译文时整键停用（不猜）。
- 新增**只读探针**：8 个主要城市（moscow/berlin/leningrad/stalingrad/kiev/kharkov/odessa/sevastopol）各写一行 PROBE 到 logs/native.log；不改变返回值。
- 新增 integration/check_maptext_coverage.py，接入 finalize.py 作为第 18 道守卫；四语言包任一缺键或缺字即拒绝出包。
- 顺带查明：游戏目录 Dat\CSV\1941 Campaign - No Early End\MapText.csv 是 2026-10-24 编辑器导入实验留下的中文旧版（5,714/5,782 格，含旧脏值），不是原版；工具标 WARN，建议 Steam 校验还原。
- WitE2CN_Text.dll：**209,408 字节**，x86，导出 Wite2CN_Initialize@4；师徽逻辑一字未改。

**验证**

- DLL 离线自测：PASS（2 个文本调用点、10,000 次 thiscall 往返、师徽路径还原、MOSCOW / 带空白变体归一化、无关文本不变）。
- 地图标签守卫：四语言包 69,481/69,481，缺字 0；finalize 18 道守卫与 checksums 全通过；发布后安装目录校验通过；玩家实机确认主要城市中文。
- **已知限制**：小城镇名仍是英文（主要城市与小镇走不同绘制/数据路径；Locations 4,417 条数据层同样 100% 命中，下一步按 native.log 探针继续定位）；.scn 未重建；百科正文仍英文。

## v1.9.12 — 2026-11-16

**主题：陆军师徽修好——不改任何贴图、不改单位名，只在唯一调用点把本地化单位名还原成英文原名。**

**背景**

- v1.9.11 曾用「按译名复制贴图副本」修师徽，用户实机反馈：**空军正常、陆军仍空白**（1,352 个副本全部无效，后续又试到 9,760 个，同样无效）。
- 2026-11-14 ~ 11-16 的排查走了四轮命名假设（整名 → 两段拼装 → OBs 词表兜底 → 全部中文名副本），并试过彩块诱饵、atime 探针、静态反汇编（`.text` 被加密）、IAT 钩 `D3DXCreateTextureFromFileExA`（`0xc0000005` 闪退）、给 256 个贴图调用点全打补丁（启动 30 s 超时、详情页卡顿）。全部回滚，版本号退回 1.9.11。经过、失败原因与黑名单见 [docs/师徽排查记录与结论_2026-11-16.md](docs/师徽排查记录与结论_2026-11-16.md)。

**根因（已定死）**

- 师徽路径格式串 `//Sym//%s//%s.tga`（RVA `0x5cf38c`）与 `//Sym//%s//%s %s.tga`（RVA `0x5cf3b8`），唯一调用点 RVA `0x3ef56e`，加载器 RVA `0x44dc30`。
- 加载器用 **1024 字节 ANSI 缓冲**，宽转窄走 RVA `0x44b1f0` → `0x4c310a` = 静态 CRT 的 `wcstombs`（C locale，导入表里没有 `setlocale`）→ **任何中文文件名必然打不开**。所以复制多少中文名贴图都没用；空军机徽文件名本来就是 ASCII，所以一直正常。
- 路径本身拼得完全正确（诊断钩子记录到 `//Sym//GE//1st 装甲师.tga`，返回码 0、文件不存在），问题只发生在宽 → 窄这一步。

**做了什么**

- 新增 `mod/build_crest_map.py`：从 14 个原版剧本的 `Units.csv` + `OBs.csv`、四套语言词典、原版 `Dat\Art\Sym` 生成 `payload/crest_names.bin`（**3,277 条 / 254,758 字节**）；多对一译名（两个）整键跳过，避免张冠李戴；`--check` 比对映射是否过期。
- `mod/src/text_hook.c`：独立线程读映射表；只改 `0x3ef56e` 这一处 `E8`（先校验目标确为 `0x44dc30`）；命中 `//Sym//…` 时把路径里的中文单位名换回英文原名再交给原加载器。映射缺失或校验失败只停用师徽修复，文本钩子照常；热路径不写日志、不扫进程、不碰 D3DX。
- `mod/finalize.py`：新增第 17 道守卫（映射新鲜度，不一致即拒绝构建）。
- `WitE2CN_Text.dll`：**205,312 字节**，sha256 `364a7195cbd7492d…`，x86，导出 `Wite2CN_Initialize@4`。

**验证**

- 离线：单点补丁的目标校验、师徽路径还原 / 非师徽路径不变 / 未知名不变三条断言、finalize 十七道守卫、checksums 134 条全通过。
- 实机（用户确认，2026-11-16，版本 1.9.12）：第 1 装甲师详情页师徽正常显示；中文界面正常接入，启动与详情页无卡顿。

**说明**

- 不动游戏文件、不动 `.scn`、不改任何贴图；映射表与四套语言包同源，繁简各自生成。
- 原版就没有师徽的单位（如 `2nd 芬兰猎兵旅`、`89th 空军高射炮团`）仍然空白，属正常。

## v1.9.11 — 2026-11-14

**主题：DLC 剧本适配——11 份 DLC 剧本简介全部汉化，并明确「哪些 DLC 内容能译、哪些拿不到」；同时保证没有 DLC 的玩家不受任何影响。**

**背景**

- 用户指令（2026-11-07）：「先把已有的上传GitHub，然后再继续进行DLC的匹配。要注意的是，我们的受众不仅有DLC的人，也有没有DLC的人，都要适配」。v1.9.10 已于同日发布，本条是紧接着的下一周期。
- v1.9.10 修好主菜单黑屏时顺带发现：Steam 装 DLC 后，游戏 `Dat\Scen` 多出 11 个剧本，而汉化只覆盖了 12 个基础剧本的简介。

**做了什么**

- 新增 11 份 DLC 剧本简介译文到 `build/scen_zh/`，合计 14,538 字节：`1943 Campaign`、`1944 Campaign (May Start)`、`AG A - Part I - Race for the Caucasus`、`AG A - Part II - Kuban Bridgehead`、`AG C - Kutuzov to Bagration 43-44`、`Case Blue Phase II 42-43`、`Case Blue Phase II 42-43 - Alternate`、`Drama on the Danube 44 - AI`、`Drama on the Danube 44 - H2H`、`Road to Karelia`、`Western Ukraine 43-44`。
- 体例与基础剧本一致：删 `Author:` 行、`历史概述`/`战役概述` 跟 33 个减号、`- 行政点/回合：N`、`***` 建议规则段与 `**可能的…触发提前结束` 保留星号并译出。`Drama on the Danube 44 - H2H` 的 8 条自约规则逐条译出。
- 覆盖度：`Dat\Scen` 23 个剧本的简介现在 **23/23** 有中文；overlay 实测 23 个 `.txt`。

**为什么 DLC 的数据表做不了**

- DLC 剧本没有外部 CSV：`Dat\CSV` 只有 14 个目录（12 个基础剧本 + `Commander's Report` + `Generic`），11 个 DLC 剧本一个都没有。
- `.scn` 是加密/压缩二进制（`10 95 ff f9 e0 33 b4 f1…`），全文搜 `Units.csv`、`GameEvents`、`PK\x03\x04`、`CSV` 全为 -1。键拿不到，就无法进词典；硬改会破坏存档与完整性校验。
- 因此 DLC 剧本内的单位番号、地名、事件文本**只能沿用既有字典与运行时钩子**（凡是与基础游戏同键的照样翻译）。此结论写入 `docs/DLC适配_v1.9.11.md` §2。

**无 DLC 玩家怎么办**

- overlay 只新增 `.txt`，不含 `.scn`；启动器把 overlay 逐文件复制到 `mod\runtime`，目标目录现场 `Directory.CreateDirectory`，源文件随包提供，不读游戏目录里对应文件（`mod/src/Launcher.cs:542-558`）。
- 剧本列表按 `.scn` 与内置清单生成：EXE 自带 `* Scenario requires 'Steel Inferno' DLC`（`0x52c5f0`）、`* Scenario requires DLC`（`0x52c640`）、`SCENARIO REQUIRES 'STEEL INFERNO' EXPANSION (DLC)`（`0x545a00`），说明 `.txt` 只是被选中后读的说明。
- 私有副本同步方向是「游戏 → runtime」，无 DLC 的机器只是少拷 31 个 DLC 文件，逻辑不变。
- 观察项：静态无法 100% 排除「引擎对 `Dat\Scen` 全目录枚举 `.txt` 建幽灵行」，需无 DLC 玩家目视确认（选择剧本页仍是基础剧本数量）。

**重建与验证**

- `build_maps.py` 72,251 条 / 9,438,280 字节（条目不变，只有 overlay 变化）；`complete_font.py` 补 6 个字形 → **2,439**；`build_variants.py` 四套各 72,251、缺字 0（繁体字体 2,274 / 2,276 / 2,276）；`finalize.py` 十三道守卫全 OK、`Integrity metadata: 136 files`（92 → 136，四个语言包各多 11 个简介）；`publish.py` 复制 50 个文件、校验通过；活动槽 sha256 未变（词典未动）；`--selftest` `SELFTEST PASS`。
- `VERSION` 与 `mod/payload/package.json` 升到 1.9.11（本周期号，发布时才打 tag）。


### 批二：师徽整片消失（2026-11-14，真缺陷，方案已证伪并回滚）

> **2026-11-16 更正**：本节的「复制译名贴图」方案**无效**——引擎请求的是两段拼装名，且非 ASCII 文件名在 CRT 转换处必然失败。1,352 个副本已全部删除，详见 [docs/师徽排查记录与结论_2026-11-16.md](docs/师徽排查记录与结论_2026-11-16.md)。本节其余内容（根因、军群名修正）仍然成立。

**主题：修复单位详情页师徽（部队徽标）整片消失——中文单位名把引擎拼贴图路径拼成了不存在的文件名。**

**背景**

- 用户反馈（2026-11-14）：英文版单位详情页有师徽，中文版师徽全部不显示。
- 这与 v1.9.7「小河消失」同源：凡是**进词典的路径令牌**都会被拼成中文路径；这次中招的是单位名本身。

**根因**

- 师徽是 `Dat\Art\Sym\<国籍码>\<单位名>.tga`（机徽在 `Dat\Art\AirSym`），文件名就是单位英文名；EXE 里的格式串是 `//Sym//%s//%s.tga`、`//Sym//%s//%s %s.tga`、`//AirSym//%s//%s.tga`、`//AirSym//%s//%s_air_default.tga`，没有硬编码单位表，全靠文件名拼接。
- 词典把 2,077 个贴图基名中的 333 个译成中文（四语言包合计 338 个译名）；1941 Campaign 里**有师徽文件的 79 个单位名全部被译成中文**，于是整片查不到图。
- 引擎对缺图完全静默：`runtime\engine.log` 无任何美术/贴图报错，所以此前十三道守卫全绿也发现不了。
- 反证美术没丢：`runtime\Dat\Art\Sym` 与游戏原目录逐国文件数完全一致（2,078 个 / 32.7 MB）。

**做了什么**

- 新增 `mod/build_symbol_names.py`：按每个语言包的译名，把英文名贴图复制成译名贴图（`payload\overlay\Dat\Art\...` 与 `payload\variants\<code>\overlay\Dat\Art\...`），产出清单 `audit/symbol-art.json`。每语言包 338 个 / 3.1 MB，四套 1,352 个 / 12.49 MB，跳过 0。只新增文件，不改原图、不改 EXE、不改 `.scn`、不改单位名。
- 后缀 ` (-)`/` (+)`/`_Alt` 先拆后接；非法文件名字符、目标名占用、译名互撞都有跳过规则并记入清单；简体不重复生成 `variants/zh-CN/overlay`（启动器对 zh-CN 不读该分支）。
- 顺带修译名缺陷：`Army Group F/G/H` 三个键此前都是「集团军群」（字母被吃掉），现在按 `glossary/unit_name_canon.csv` 的 `A/B/C/E集团军群` 口径改成「F/G/H集团军群」；`integration/fix_army_group_names.py` 一次改齐四层（jsonl 3 行、11 个剧本 33 格、词典 3 键、4 个语言包 12 键），改完三张师徽各归其位（此前只能共用一张）。
- `integration/build_variants.py` 的 `convert_overlay()` 增加二进制后缀跳过（.tga/.bmp/.jpg/.png/.ttf/.otf/.ttc/.wav/.ogg），否则 overlay 里的 .tga 会被当文本读而崩。

**守卫与验证**

- `mod/finalize.py` 新增两道守卫：**Symbol-art guard**（`build_symbol_names.py --check`，1,352 个副本缺一即拒绝出包）与 **Army-group name guard**（`integration/fix_army_group_names.py --check`，F/G/H 丢字母即拒绝出包）；守卫数由十三道变十五道。
- `finalize.py` 全绿：分层 / 脏名 / SS / 单元格 / semantic / 地名 / 部队名 / 表头 / 国籍 / 语言包 / 师徽 / 军群名各守卫 OK；`Integrity metadata: 1488 files`（136 → 1,488）。
- `publish.py` 到安装目录 `D:\Tool\WITE2\WITE2_CN\mod`：`目标版本 1.9.11 / 条目 72251 / 校验通过`；安装目录 checksums 1,488 条，四套 `translations.bin` 与仓库逐字节一致（9,438,286 字节）。
- 实装复核：base overlay 师徽 335 + 机徽 3，zh-TW/zh-HK/zh-MO 各 338，`variants/zh-CN` 无 Art 副本；`第1装甲师.tga` 等抽查在位。
- 词典条目数不变（72,251），仅 3 个值变化；语言包键集合逐条一致。

### 批三：unitInfo.csv 百科正文整表被覆盖成同一句（2026-11-14，真缺陷，已修）

**主题：单位百科正文 1,168 行全被写成「约翰·汤姆林森提供」；恢复为游戏原版英文正文，并把生成链堵死。**

**背景**

- 用户反馈（2026-11-14）：`unitInfo.csv`（单位百科正文）整表 1,168 行被覆盖成同一句。用户同日反馈师徽已恢复（2026-11-16 复核：实际是空军机徽正常，陆军始终空白）。

**根因**

- `build_maps.py` 生成 overlay 的 `Dat\Info\*.csv` 时，按 `(文件名, id 列)` 索引 `data/translations/info_descriptions.zh.jsonl` 的正文译文；而 `unitInfo.csv` 的 `id` 列只有 `0`（1,156 行）与 `12`（12 行）两个值，不是唯一键 —— 1,168 行正文共用同一个键，最后写入的那句覆盖全表（93,403 字节）。
- 源侧另有一层错位：提取时 `row_id` 按行号取，正文含换行导致几乎全部记为 `0`；`text` 又被剥掉 HTML 标记与非 ASCII 字符（`Frühlingserwachen` → `Frhlingserwachen`），所以「按原文精确匹配」只能对上 72/1,168。
- 历史：该文件在 v1.2.0 曾是游戏原版字节（2,126,770 B），v1.4.0 退回机翻版（767,735 B），v1.4.4 起成为现在的单句版。

**为什么不译成中文，而是恢复英文原版**

- 百科正文由引擎直接读 CSV，不走文本钩子；单字节代码页下中文显示不出来（v1.2.2 实机验证 UTF-8 / GBK 两方案均失败，见 `docs/交接_v1.9.9.md:58`）。中文正文的交付物是 `docs/百科中文版_v1.6.0.md`。
- 所以「修好」= 游戏内恢复英文原版正文。先例：v1.2.2 的 `deviceInfo.csv` 被写成 unitInfo 副本后，处置就是换回游戏原版字节。

**做了什么**

- 新增 `mod/restore_unit_info.py`：把游戏 `Dat\Info\unitInfo.csv` **逐字节**放回 `payload/overlay/Dat/Info/unitInfo.csv`（cp1252 / 2,126,770 B / 1,168 行 / 1,168 种正文，无 BOM），并删除三个语言包里同名的坏副本。
- 为什么必须在 overlay 里留一份：启动器的 overlay 覆盖只写不删（`mod/src/Launcher.cs:542-548`），删文件不会撤销 `runtime\Dat\Info\unitInfo.csv` 里的坏副本；只有提供同名的正确文件，下次启动才会修回来。
- `mod/build_maps.py`：正文表跳过 `unitInfo.csv`，不再按 `id` 列改写；取字集时容忍 cp1252 文件（原先会 `UnicodeDecodeError`）。
- `integration/build_variants.py`：`unitInfo.csv` 按字节复制（`VERBATIM_NAMES`），繁简转换会把它当 UTF-8 读而崩；其字符并入繁体字体子集。
- `mod/finalize.py` 新增**百科正文守卫**（`restore_unit_info.py --check`）：正文列少于 1,000 种、与游戏原版字节不一致、或语言包里还有同名副本，即拒绝出包。守卫数十五 → 十六。

**验证**

- `finalize.py` 全绿（十六道），`Integrity metadata: 1485 files`（1,488 → 1,485：删掉三个语言包的坏副本）。
- `publish.py`：`目标版本 1.9.11 / 条目 72251 / 校验通过`；安装目录 `payload\overlay\Dat\Info\unitInfo.csv` 2,126,770 B、sha256 `6c3ab5085b16…`，与游戏原版一致；三个语言包的同名坏副本已从安装目录删除。
- 未启动游戏：游戏内百科正文是否恢复英文，需用户实机确认（工程侧不启动游戏）。

**登记不修**

- `data/translations/info_descriptions.zh.jsonl` 的 `row_id` 错位与 `text` 丢非 ASCII 字符仍在，但已不影响出包（该表不再进 overlay）。将来若引擎能显示中文正文，需先重做提取（按原表正文精确匹配、保留 HTML 标记）。

### 本版重建与验证（全量）

- 词典 **72,251** 条（与 v1.9.10 相同；本周期只改 3 个值，另新增 1,352 个贴图副本与 23 篇剧本简介）。
- 四语言包各 72,251 条、键集合逐条一致；`translations.bin` 9,438,286 字节（v1.9.10 为 9,438,280，差 3 键 × 1 字 × 2 字节）。
- `finalize.py` 十六道守卫全 OK；`Integrity metadata: 1,485 files`；安装目录 checksums 1,485 条全通过，`package.json` mod_version 1.9.11。
- 用户实机确认（2026-11-14）：单位详情页师徽恢复显示。**（2026-11-16 更正：空军机徽本来就正常，陆军始终没有——整名副本从未被查询，见文末「未发布：陆军师徽排查」。）**

## v1.9.10 — 2026-11-07

**主题：交接件 P1「同词多译」七批——德国空军中队/大队撞名、八条地面装备型号被截断、十二个概念族译法统一、七类译名脏值（LLM 元话语/转义残片/缩写误读）清零、SS 番号整族定口径、17 键 semantic 定点裁决、262 条地名与 100 条部队名建立可复核的正译表；随后做了一轮全面扫尾（场景表显示层 522 个脏单元格、SS 值替换误伤回滚、13 道守卫入链），并修复 Steam 新增 DLC 导致的主菜单黑屏（私有副本按内容签名同步，补齐 171 个文件）。**

**Staffel 与 Gruppe 撞名（真缺陷，已修）**

- 症状：中文化后 `1./JG 51` 与 `I./JG 51` 都显示「第51战斗机联队第1大队」。阿拉伯数字是不对的：德国空军（Luftwaffe）番号里 `N./` 是 Staffel（中队），`I./` 是 Gruppe（大队），两条是不同层级的建制。
- 根因：语料层 `data/scenario_csv/translations/airgroup.zh.jsonl` 本来就对（第1中队 / 第I大队），但场景表由已失传的生成器写出，把阿拉伯数字 Staffel 也写成「大队」。旧生成器 `integration/apply_scenario_translations.py` 依赖不存在的 `name_rules` 模块，不能重生成，只能就地改成品。
- 处置：新增 `integration/fix_airgroup_staffel.py`（`--check` 出口 2）。只命中「源单元格 `^(\d+)\./` + 译单元格以同数字的『第N大队』结尾」，**299 格 / 21 文件 / 12 个剧本**（AirGroups 264 + AirGroupRenames 35）。复跑 `--check` = 0 格。
  - 按剧本：Generic 33、Vistula to Berlin 24、1941 Campaign 19+7、1941 No Early End 19+7、Intro Velikie Luki 26+3、Operation Typhoon 41 21+3、Red Army Resurgent 21+3、Road to Leningrad 21+3、Stalingrad to Berlin 21+3、Stalingrad NoEarlyEnd 21+3、Destruction of Southwestern Front 21+3、Red God of War 17。
- 写文件时保留原始字节形态：`AirGroups.zh.csv` 是 CRLF + 双 BOM（UTF-8 BOM 之后正文还以字符 `ï»¿` 开头），`AirGroupRenames.zh.csv` 是 LF + 单 BOM。第一版脚本把 `ï»¿` 当 BOM 文本剥掉，21 个文件的双 BOM 变单 BOM，已回滚重写；现版写前用同一序列化器还原基线、字节不一致即拒写。
- 新守卫：`integration/audit_layers.py` 内嵌调用该修复脚本的 `--check`，`mod/finalize.py` 转成硬失败，构建日志出现 `Staffel guard: OK` / `Staffel guard: FAIL`。

**Ground 装备型号截断（真缺陷，已修）**

- `Crusader` 被当成战役名译成「十字军行动」，两个不同坦克因此同名；`Grant CDL`/`Tetrarch CS`/`Rev.28May13` 的型号后缀被吃掉。8 条已统一写进 `glossary/layer_unify.json`（23 条 entries），经 `integration/unify_layers.py` 同时落到 jsonl、12 个剧本的 `Ground.zh.csv`（96 格）与覆盖层：

| 原文 | 旧译 | 现译 |
|---|---|---|
| `Crusader I` | 十字军行动 | 十字军I |
| `Crusader II` | 十字军 II | 十字军II |
| `Crusader III` | 十字军 | 十字军III |
| `Crusader I-CS` | 十字军 | 十字军I-CS |
| `Crusader II-CS` | 十字军 II-CS | 十字军II-CS |
| `Grant CDL` | 格兰特 | 格兰特CDL |
| `Tetrarch CS` | 特特拉奇 | 特特拉奇CS |
| `Rev.28May13` | 修订版 | 修订版 28 May 13 |

**分层漂移（顺带修掉）**

- `unify_layers.py` 抓到 3 格历史漂移（jsonl 2 格 + CSV 1 格），其中 `Z.501 (RU)` 的译文曾写作「Z.501 (罗)」——`RU` 是罗马尼亚国别码，不是「罗」字。按「译文＝原文即不进词典」的规则，该键退出字典（72,254 → 72,253），游戏里显示英文 `Z.501 (RU)`。
- 复跑 `unify_layers.py --check`：jsonl 0、csv 0、ref 0、manual 0。
**单位名概念词统一（批次二，已修）**

- 判据定在 `glossary/unit_tokens_en_zh.csv`（199 行，en,zh,type）：coastal=滨海、fallschirm=伞兵、feldherrnhalle=统帅堂、grossdeutschland=大德意志、light=轻装、north=北方、replacement=补充、sturm=突击、russian=俄罗斯、croat.=克罗地亚、guard(s)=近卫、fortress=要塞、mot.=摩托化、ss=党卫军、airborne=空降。场景表本来就按这张表翻译，**漂移的是 jsonl 语料层**，所以本轮以 token 表为唯一判据改 jsonl，CSV 只顺手修 130 格。
- 新工具 `integration/fix_unit_terms.py`（`--check` 出口 2）：只处理 `kind == "unit"` 且 `column` 属于 {Name,newName,ShortName} 的记录，再加 `is_name()` 过滤（≤48 字、不含句子标点、空格 ≤6）。第一版没有这层过滤，把战史正文里的 North Caucasus / Russian 当单位名改，产出「北北方高加索」「第341俄罗斯师」等污染，已加过滤后重跑。
- 落地 **430 jsonl 格 + 130 CSV 格 / 32 文件**，复跑 `--check` = 0。典型：`第22后备师`→`第22补充师`、`第110斐迪南大厅师`→`第110统帅堂师`、`第1摩托化步兵师`→`第1突击摩托化师`、`第599步兵师`→`第599俄罗斯师`。
- 另修 12 条硬伤：`502nd Fortress` 的译文里留着「fortress 在这里应视为一种单位类型而非直译…」的翻译过程注释、`41/42 Naval`=「41年海军」（Seabees 番号被读成年份）、`156th Reserve`=「156th预备」、`27th 'Sekler'`=「27th '塞克勒'」、`627th/826th Volga`=「627th 伏尔加河」、`1st Light`=「轻装师1号」、`533rd Coastal`。
- 注意：`build_maps.py` 是「先 jsonl、后场景 CSV 覆盖」，所以这批 jsonl 修改里只有该键不出现在任何剧本 CSV 时才影响游戏显示。实测新旧词典只有 **9 条**真的变了（`HG Fallschirm`→HG 伞兵部队、`XI Fallschirm Flieger`→第十一伞兵飞行师、`156th Reserve`→第156预备部队、`533rd Coastal`→第533滨海部队、`41/42 Naval`→第41/42海军部队、`44 Mot.`→第44摩托化旅、`42 Fallschirmjaeger Afrika`→42 伞兵师 非洲、`XIII Fallschirm Flieger`→第13伞兵飞行师）。其余改的是语料层一致性：下次重建若 CSV 缺行，不会再回落到旧译法。

**译名脏值清理（批次三，已修）**

三类脏值同时存在于 jsonl 语料层与场景 CSV 显示层，玩家直接在编成/地图上看到：

| 键 / 单元格 | 旧值（脏） | 现译 | 病因 |
|---|---|---|---|
| `Debden` | 德宾dden（地名保留英文，避免不准确的音译） | 德布登 | 译文里混进原文残片与译注 |
| `Harrowbeer` | 哈罗贝尔回答问题时，请注意提供的信息表明没有现成的 / 哈罗贝尔回车符 | 哈罗比尔 | 元话语泄漏；转义符被读成「回车符」 |
| `Lyzha` | 利扎hya 说明 | 利扎 | 原文残片 + 「说明」 |
| `Fin. Air Base` | 结束。机场 | 芬兰空军基地 | `Fin.`=芬兰被当成 finish |
| `HQ Hun.` | 司令部霍恩。 | 匈军司令部 | `Hun.`=匈牙利被当成 Horn |
| `Fin. Machine Gun Battalion` | .机枪营 | 芬兰机枪营 | 句点开头 |
| `5th Rail.` | 5号铁路部队。 | 第5铁路部队 | 结尾多句号 |

- 新工具 `integration/fix_name_artifacts.py`（`--check` 出口 2）：按**精确值**替换两层，不做模糊匹配。落地 **16 jsonl 格 / 4 文件 + 134 CSV 格 / 49 文件**（Locations 13、MapText 24、OBs 26、Units 22 等），复跑 `--check` = 0。CSV 侧保留 BOM 与行尾，写前先做「读入→序列化→字节比较」，188 个文件全部往返一致才动手。
- 新守卫两道：`finalize.py` 的 **Name-artifact guard**（`最终译文|不在翻译范围|请注意|回答问题时|保留英文|避免不准确|回车符|换行符|hya ` 与「中文句读开头」判脏，命中即 build 失败），以及把 `fix_name_artifacts.py --check` 挂进 `finalize.py`（两层任一残留都失败）。
- 口径细节：首版「句点开头即脏」把口径写法 `.50英寸防空机枪` 误杀 40 条，已改为「只认中文句读开头，或半角句点后紧跟汉字」。


**P1 剩余 1,396 组的分层审计口径**

`audit/layer-conflicts.json` 从 1,801 降到 **1,310**（第一批 −90：Ground 6、AirGroups 17、AirGroupRenames 3、合并类 4；第二批概念词 −57；第三批脏值 −3；第四批 SS 番号 −64；第五批 semantic −17；第六批地名 −257；第七批部队名 −86）。下表四类口径是**第一批结束时**的分布；第五批按归一规则重算为 fragment-vs-full 968、cosmetic 26、roman-arabic 277、**semantic 399**，只有 semantic 需要裁决：

| 类别 | 条数 | 判定 |
|---|---:|---|
| cosmetic（空格、星号、`<cr>` 与真实换行） | 28 | 非缺陷，同一句的两种排版 |
| roman-arabic（第I大队 vs 第1大队） | 264 | 非缺陷，同一番号两种写法；显示值以场景表为准 |
| fragment-vs-full（CSV 是片段、jsonl 补了「师/团」） | 897 | 结构性：`Units.csv` 的 `Name` 列本就是片段（配 `Type` 号），jsonl 补名词属过度补全 |
| semantic（同一英文两种不同译法） | 582 | **需裁决**：第五批重算为 399 条（place 262 / unit 103 / prose 34） |

- 来源对分布（前 5）：703 `Units.zh.csv`+jsonl、304 `Leaders.zh.csv`+jsonl、265 五件套（Locations/MapText/Units/place/unit）、140 AirGroups、73 GameEvents；Ground 已归零。
- 已定位的错误族（下一轮处置）：`106th Feldherrnhalle`→「第106猎兵师」、`110th Feldherrnhalle`→「第110斐迪南大厅师」（Feldherrnhalle 是慕尼黑统帅堂，场景表的「第106/110统帅堂」才对）；`Coastal Fortress` 35 条 jsonl 写「海岸要塞」、场景表 417 格写「滨海要塞」，二者必居其一；`Nth Fallschirm` jsonl 补「空降师」、CSV 只写「第N伞兵」。
- SS 番号两库原先都乱（见下「批次四」）：jsonl 里 `X SS`→X 党卫军、`XI SS`→第十一党卫军、`II SS`→第二装甲师（党卫军）、`1st SS`→第1党卫军装甲师四种写法并存；CSV 一律写「第N党卫军」，师/军不分。本轮已按统一口径整族修完。Units 同名碰撞 281 组（其中罗马数字 14 组），与 SS 无关的部分留待按 `Type` 码逐族裁决。

**SS 番号整族（批次四，已修）**

同一条 `XX SS` 部队此前最多有四种写法并存（`X 党卫军` / `第10党卫军` / `第十一党卫军` / `第四党卫军装甲师`），最硬的两类是斜杠分队名与国籍缩写：

| 类 | 旧值 | 现译 |
|---|---|---|
| 斜杠分队名丢 SS（13 键） | `1/13th SS`=第1/第13、`1/33rd SS Fr.`=第1/第33、`1/Nord SS`=1北党卫军、`3/Wiking SS`=3／维京党卫军 | 第13党卫军第1营、第33党卫军（法国）第1营、北方党卫军第1营、维京党卫军第3营 |
| 国籍缩写乱序 | `第15拉脱维亚运兵党卫军步兵师`、`爱沙尼亚党卫军第20` | 第15党卫军（拉脱维亚）、第20党卫军（爱沙尼亚） |
| 脏值 | `第28党卫军师墙单位`（Wall.→墙）、`第34党卫军师（净选）`、`党卫军兰斯多姆荷兰队`、`荷兰陆战师党卫军` | 第28党卫军（瓦隆）、第34党卫军（荷兰）、荷兰国土风暴党卫军 |
| 数字体例 | `I 党卫军`、`第四党卫军装甲师`、`第二装甲师（党卫军）` | 第1党卫军、第4党卫军、第2党卫军 |
| 裸番号被补编制 | `13th SS`=第13党卫军装甲师（实为山地师）、`101st SS`=第101党卫军师 | 第13党卫军、第101党卫军（不补兵种） |

- 口径 5 条：数字一律阿拉伯；`SS`=党卫军、`Waffen SS`=武装党卫军；番号在前兵种在后「第N党卫军（国籍）<兵种><编制>」；**兵种只在英文原文写明时才补**；军级写「党卫军第N山地军」避开「第N党卫军军」叠字。
- 新工具 `integration/fix_ss_names.py`（`--check` 出口 2，三层同时写）：词典 60 条、jsonl 240 格 / 4 文件、场景表 527 格 / 46 文件、词表 8 格 / 2 文件。
- **血案**：第一次重建条数与字节数都没变，四键仍是旧值——`mod/build_maps.py` 第 97–99 行还读 `build/translation.csv`、`data/translations/unit_names_en_zh.csv`、`mod/assets/translation.csv` 三张词表，其值压过 jsonl 与场景 CSV。补第三层 `fix_vocab()` 后生效。覆盖层另有 3 键在 `reference_overrides.json` 里是旧值，已从源头改正并重跑 `build_master_overrides.py`（5,649 条）。
- 编制层级**无法从数据反推**：`Men` 列全 0、多数剧本 CSV 无 `ID` 列、`Type` 是编制模板号、`Dat\Scen\*.scn` 是压缩二进制——所以裸番号一律不补「师/军/旅」。
- 新守卫 `SS-name guard`（`finalize.py` 调用 `fix_ss_names.py --check`，残留即构建失败）。审计细节见 `docs/SS番号审计_v1.9.10.md`。

**semantic 定点裁决（批次五，已修）**

分层冲突里 399 条 semantic 不是格式差异，是同一英文两种真译名（地名被意译、军语被降级）。**不能按「统一到词典值」批改——词典自己就错**：

| 键 | 旧译（词典值） | 现译 | 病因 |
|---|---|---|---|
| `Rosiorii` | 摩托化步兵 | 罗希奥里 | 罗马尼亚地名被当成兵种 |
| `Transcaucasus` | 高加索地区 | 外高加索 | 丢「外」 |
| `I/II/X Fliegerkorps` | 第1/2/10航空队 | 第1/2/10航空军 | Fliegerkorps 是军，航空队是 Luftflotte |
| `Frontier` | 边防 | 边境 | 名词/动词混用 |
| `L.A.H. SS` | 阿道夫·希特勒警卫旗队党卫军 | 党卫军阿道夫·希特勒警卫旗队 | 语序 |
| `I/Chemnitz Heimat` 等 5 条 | 地方部队 / 故乡 / 家乡 / 故土 / 步兵师本土部队 | …第N本土部队 | 同一建制五种写法，且残留拉丁前缀 |
| `Hauck`/`Neame`/`Leeming`/`Bowmore`/`OKL` | 霍克/尼米/莱明格/博摩/总参 | 豪克/尼姆/利明/波摩/空军总司令部 | 人名地名的通行译法、军语缩写误读 |

- 新工具 `integration/fix_semantic_names.py`（`--check` 出口 2，17 键）：jsonl 按 `text` 精确匹配（10 文件 / 41 格）；场景表按**英文源表同一行列**定位（`<game>/Dat/CSV/<scenario>/<name>`），不按中文值猜（60 文件 / 207 格），写回做字节往返校验。
- **血案**：第一版按全表匹配，改到 `GameEvents.zh.csv` 40 格——那是 500+ 列的宽参数表，同名的英文格是事件脚本参数而不是文本，会把脚本翻译坏。已按文件名白名单（Units/Locations/Leaders/AOGs/MapText）与列名（Name/newName/mtText）双重限定。
- 剩余 382 条 semantic 已导出 `audit/semantic-unresolved.csv`（key,family,dict_value,variants）：place 262 需权威地名表、unit 103 需按 `Type` 族逐条、prose 34 是事件正文截断（不处理）。

**地名同词多译（批次六，已修）**

262 条 place 冲突的真实性质不是「两种音译」，而是**LLM 把地名当成普通英文词意译**——玩家在地图标签上直接看到，比语料层脏值更刺眼：

| 键 | 旧值（上屏） | 现译 | 病因 |
|---|---|---|---|
| `Zwischenahn` | 杂种 | 巴特茨维申安 | 被读成 zwischen（之间）/Zucht（杂交） |
| `Immola` | 焚烧 | 伊莫拉 | 按 immolate 意译 |
| `Guestrow` | 来宾行 / 访客行 | 居斯特罗 | guest + row 逐词直译 |
| `Charmy Down` | 夏缅陷落 / 查尔姆之败 | 查米当 | down 读成「陷落」 |
| `Erbenschwang` | 继承权纷争 | 埃尔本施旺 | Erben（继承）+ Schwang 拆词 |
| `Stoermede` | 风暴部队 / 突击了 | 施特尔梅德 | Sturm 误读 |
| `Drope` | 滴落 | 德罗佩 | drop 意译 |
| `Kuusiku` | 四月 | 库西库 | 爱沙尼亚语 kuu=月 |
| `Metato` | 元太 | 梅塔托 | meta 音译成日式人名 |
| `Torn` | 榴弹炮 / 撕裂 | 托恩 | torN / tear 误读 |
| `Salsola` | 盐肤木 | 萨尔索拉 | 拉丁属名（猪毛菜属） |
| `Valuets` | 估值单位 | 瓦卢耶茨 | value 误读 |
| `Bougie` | 灯芯绒 | 贝贾亚 | 法语 bougie=蜡烛 |
| `Burg` / `Newchurch` / `Southend` / `High Ercall` | 堡城 / 新教堂 / 南端郡 / 埃尔卡尔高地 | 布尔格 / 纽彻奇 / 绍森德 / 海厄卡尔 | 地名拆成普通词直译 |

- 另有 7 条是**拉丁残片**：`Oppeln`→奥波莱ń、`Kromy`→克罗马Y、`Kamenets-Podolsky`→喀缅etz-波德戈里亚、`Konstantinovka`→科 Constantinovka 城、`Brest Litovsk`→布列斯特L、`Romilly-sur-Seine`→罗米里-sur-塞纳、`Grafton Underwood`→格拉夫顿-under伍德；3 条是**错地**：`Grudziadz`→格丁尼亚/格但斯克、`Budweis`→布尔诺、`Kramatorskaya`→克拉斯诺达尔。
- 新数据文件 `glossary/place_name_canon.csv`（262 行，列 `en,zh,source,note`）：source 分布 **wiki 98 / rule 122 / fix 32 / consensus 10**。相对旧词典值共改 **206 条**（含 32 条语义纠正、110 条音译规范化、其余为跨层分歧归一）。
- **权威来源的实测结论**（写入 `docs/地名译名裁决_v1.9.10.md`）：①《世界地名翻译大辞典》OCR PDF 在公共库只有 400 KB 版权页样张，**不可作词库**；②中文维基同名条目 122/262 可查，但标题多为**现行官方名**，与 1941 年语境冲突（`Chuguev`→丘胡伊夫 vs 丘古耶夫、`Dnepropetrovsk`→第聂伯罗 vs 第聂伯罗彼得罗夫斯克、`Allenstein`→奥尔什丁 vs 阿伦施泰因、`Tarnopol`→捷尔诺波尔 vs 塔尔诺波尔、`Ungvar`→乌日霍罗德 vs 温格瓦尔），故**逐条按语种与时代裁定，不整表照搬**；③其余按新华社式译音规则人工裁定。
- 新工具 `integration/fix_place_names.py`（`--check` 出口 2）：jsonl 按 `text` 精确匹配（**888 格 / 6 文件**）；场景表按英文源表同列定位（**7,306 格 / 38 文件**：Locations 13、Units 13、MapText 12），写回做字节往返校验。合计 **8,194 格**。
- 新守卫两道入 `finalize.py`：`Place-name guard`（`fix_place_names.py --check`）与 `Semantic guard`（`fix_semantic_names.py --check`，批次五此前没有守卫）。

**部队名同词多译（批次七，已修）**

100 条 unit 冲突的性质与前两批不同：**不是「两种译名之争」，而是层间漂移 + 同键多值**——jsonl 语料层写全名、带英文残渣、罗马数字算错，场景表写短名，两层各自成立却互不相认。

| 形态 | 例 | 说明 |
|---|---|---|
| jsonl 带英文残渣 | `156th维琴察师`、`41st 爱沙尼亚步兵师`、`27th '塞克勒'`、`Kuliev骑兵` | 数字/名字没译干净 |
| 罗马数字算错 | `DXXXV`→第335师（应 535）、`DV`→特遣队（应 505）、`LI Mountain`→LI山地（应 51）、`I Airborne`→空降师 I（应第1） | 与场景表冲突的主因，场景表的阿拉伯数字反而对 |
| 语义误译 | `IV Feldherrnhalle`→第四帝国大厅、`I/S. Berlin Heimat`→I/S. 柏林家乡、`Luftflotte Reich`→Luft舰队 | 德文词被当英文 |
| 丢编制级 | `1st Baltic`→波罗的海第1军（方面军写成军）、`2nd Baltic`→波罗的海第二集团军群 | 级次乱 |
| 场景表过短 | `West`→西方（应西线）、`Western`→西方（西方面军）、`Southern`→南方（南方面军） | 短名把专名削成方位词 |
| 同键多值 | `310th RVGK` 同表两行：加农炮团 / 榴弹炮团 | 字典按字符串全局映射，只能取一值 |

- 新数据文件 `glossary/unit_name_canon.csv`（100 行，列 `en,zh,source,note`）：source **csv-majority 73 / fix 27**。口径沿用场景表已有的**短名制「第N+名称」**，不补英文里没有的编制词；**方面军/集团军群是专名组成部分，写全**（白俄罗斯第1方面军、波罗的海沿岸第1/2/3方面军、西方面军、南方面军、A/B/C/E集团军群）。
- 27 条人工裁决里最关键的是**改掉场景表本身的错**：`West`→西线（OB West，Type 293 集团军群级，旧「西方」是方位词）、`Western`→西方面军、`Southern`→南方面军、`3rd Baltic`→波罗的海沿岸第3方面军、`Panzer Group West`→西线装甲集群。其余：`Luftflotte Reich`→帝国航空队、`I/S. Berlin Heimat`→柏林第1本土部队、`North Caucasus`→北高加索、`Southern Urals`→南乌拉尔、`Fallschirm Nr.1 Panzer Division`→伞兵第1装甲师、`Rum. Frontier Guard Division`→罗马尼亚边防警备师、`310th RVGK`→最高统帅部预备队第310榴弹炮团。
- `RVGK`（最高统帅部预备队）旧译「集团军属炮兵团」是错译；同键在表内对应两行不同兵种，只能取多数（310/330/331/544/590 取榴弹炮团、594 取加农炮团）。
- 3 条是**同串不同实体**的假阳性，整体跳过：`Ferdinand`（装备「斐迪南」vs 人名「费迪南德」）、`Rifle Squad`（装备「步枪小队」vs 兵种「步兵班」）、`Neame`（将领姓，unit 层无值）。
- 新工具 `integration/fix_unit_names.py`（`--check` 出口 2）：jsonl 按 `text` 精确匹配（**165 格 / 5 文件**）；场景表按英文源表同一行列定位（**264 格 / 24 文件**），写回做字节往返校验。canon 100 键中实际改写 **87 键**。
- **血案**：OBs 的番号在 **`Suffix`** 列而不是 `Name`（实测 Units 只有 Name 4226 格；UnitRenames 只有 newName 186 格；OBs 是 Suffix 2287 + Name 1242）。首版列白名单只写 `Name/newName/ShortName`，漏掉 13 个文件里的 `Rum. Frontier Guard Division`，重建后仍是旧值「罗马尼亚边防近卫师」；加入 `Suffix` 后补改 13 格，`--check` 归零。
- 新守卫 `Unit-name guard` 入 `finalize.py`，与 `Semantic guard`/`Place-name guard` 同段逻辑。审计细节见 `docs/部队译名裁决_v1.9.10.md`。

**扫尾（查漏补缺，七批之后）**

七批交付完后做了一次全量复查（细节见 `docs/扫尾审计_v1.9.10.md`）。复查本身就抓到七批留下的新问题：

- **批次四的值替换误伤苏军航空团**：`fix_ss_names.py` 原来把「旧中文值→新值」的映射套到 188 个场景 CSV 的**每个单元格**上，与英文键无关。「第2/第13」「第2/第20」这两个旧值同时属于苏军歼击航空团，于是 `2/13 IAP-KBF`、`2/20 IAP` 被改成「第13党卫军第2营」「第20党卫军（爱沙尼亚）第2营」，共 13 格（`Generic/AirGroups.zh.csv` r681 与 12 个剧本）。已回滚为英文番号，字典两条错键删除（72,253→72,251）。`fix_csv()` 现在只扫 `Units/UnitRenames/OBs` 三张表，且**英文源单元格必须命中 `BY_EN`** 才替换；另加 `check_ss_scope()` 反向守卫。教训：**中文值不是键**。
- **场景表显示层脏单元格 522 格**（去重后；三轮累计写入 CSV 548 格 / 100+ 文件、jsonl 69 格）：LLM 元话语残片（`巴尼奥奇czy 不在翻译范围内，因此最终译文为：巴尼奥奇`、`马科奇zych保持不变…`）、拉丁残片（`库罗奇chi`、`莱瓦adows基尔肯斯部队`、`二旅/切赫owitz本土部队`、`第二Zwickau本土团`、`克ron王子要塞`、`第10'皮AVE'师`、散文 `红oub`）、缩写误读（`AAMG`→「AA卡车」，AAMG=高射机枪）、半译（`corps 部队`→军级支队；`Bul. Mot. Anti-Tank Battalion` 等 5 条保加利亚单位；`第1营步兵 Regiment BR`→英国第1营；`AGRA 旅`→加拿大AGRA旅）、国别码误读（`AI Motorized Group`→意大利摩托化集群）、地名/编号错位（`第3莱eds军区`→第3利兹师、`60th萨布拉塔部队`→第60萨布拉塔师、`Feld元帅厅第1/2号`→统帅堂第1/2号、`炮兵师division在`→炮兵师）。
- **这些脏值此前的守卫看不见**：Name-artifact guard 只查字典值，而这些键的字典值早被 `master_overrides.json` 压成干净值，脏值只活在场景 CSV。新工具 `integration/fix_cell_dirt.py` 按英文源行对齐改写两层（含 `.qa`、字节往返校验），并带通用规则：中文紧贴小写拉丁 `[a-z]{3,}` 即失败，白名单只有 `van`。
- **credits 392 条**：热键后缀表把 `credits` 原样留在中文里（「显示游戏 credits (Ctrl+A)」），改为「显示游戏制作人员名单」。
- **AI 是国别码不是人工智能**：`AI Motorized Group` 的 AI = Allied Italy（Nation 24，Cremona/Folgore/Friuli/Legnano/Mantova，1943 年后），旧译「AI机械化集团」把国家码当缩略语；改「意大利摩托化集群」并把 `AI` 加进 `finalize.py` 的 `NAT_CODE`。
- 新增守卫四条：`Cell-dirt guard`（内嵌 `fix_cell_dirt.py --check`）、通用残片规则、`SS-scope guard`、AI 国家码。构建链现为 **13 道守卫**。
- **登记不修**（见审计报告 §6）：OBs 国别前缀 240 个不同值（`BR Air Base`→布列斯特机场、`BR AGRA`→布罗阿格拉、`BR Corps MG Battalion`→德意志国防军步兵师机枪营、`BR Anti-tank Regiment`→第XX反坦克团、`CW Rail Group`→铁路集团军群）、英国地方师 Type 2820、意大利命名师 Type 1711、semantic prose 34、AirGroups 1941 未译 1,257 行、`March FF DMC/DMA` 26 格、`III/FAS` 3 格。

**主菜单黑屏（Steam 新增 DLC 后私有副本过期，已修）**

- 现象：实机启动后**主菜单整页黑、背景图消失**，按钮与文字正常；进游戏后地图正常。
- 先排除汉化：overlay 里没有任何 `.bmp/.tga/.jpg`；EXE 的主菜单美术是**完整字面路径**（`gui/MainMenuSteelInferno.bmp` 0x5b95d8、`gui/mainmenu.bmp` 0x5b96e0、`gui/mainmenu_but.bmp` 0x5b9778），没有 `%s`，不存在「键被翻译后拼路径」（对比 v1.9.7 小河）。
- 根因：私有副本 `mod\runtime` 比游戏目录**少 150 个文件 / 36,431,825 字节**——`Dat\Art` 117（`Dat\Art\Gui\MainMenuSteelInferno.bmp` 2,949,176 字节 + 116 张 `Dat\Art\events\*.jpg`）、`Dat\Scen` 31、`Manuals` 2。这批文件在游戏侧的时间戳全是 **2026-11-05 01:20:53/54**，由 Steam **DLC depot 1975590**（41,832,846 字节）写入；`Dat\Art\Gui` 游戏侧 338 / 副本 337，唯一缺口正是主菜单图。旧 `Launcher.cs` 的 `Prepare()` 只在 `game_sha256` 变化时调 `SyncRuntime`，而这次更新**没动 EXE**（仍 `b1a81ff9…`）→ 同步永不触发。引擎找不到图就静默跳过，画成黑底。
- 修法（`mod/src/Launcher.cs`）：新增 `TreeSignature()`（`相对路径|大小|mtime ticks` 全树签名，排除 `Dat\Save`、`engine.log`、`engine-prev.log`）、`TreeDigest()`、`MissingFromRuntime()`（存在性探针，防玩家手删文件后签名不变）；`Prepare()` 改为「EXE 哈希不变时也比对签名与缺失数」，marker 增 `tree` 字段（`11337:1997460422:a0d1a310…`；签名排除 `Dat\Save` 的 148 个存档与两份日志），日志新增「检测到游戏资源有变化（Steam 更新或新增 DLC），正在补齐私有副本……」与「私有副本缺少 N 个文件」。启动器已用 `csc /platform:x86` 重编。
- 验证：`--prepare` 补齐 **171 个文件**，副本 **11,490** = 游戏 11,487 + 3 自产文件，**缺失 0**，`Dat\Art\Gui` **338/338**；二次 `--prepare` 1,011 ms 无同步（幂等）；删除主菜单图后 `--prepare` 能恢复（日志「缺少 1 个文件」→「更新 20 个文件」）。`finalize.py` 13 道守卫全 OK / 92 文件，`publish.py` 复制 1 文件、1.9.10、校验通过，`--selftest` PASS（全程未启动游戏）。
- 未处理：11 个 DLC 剧本简介 `.txt` 仍是英文（overlay 只有 12 份，游戏侧 23 份），7 个 DLC 剧本的数据表未提取翻译。细节见 `docs/主菜单黑屏排查_v1.9.10.md`。

**重建与发布**

- `build_maps.py` 72,251 条 / 9,438,280 字节 → `complete_font.py` 2,433 字形 → `build_variants.py` 四套各 72,251、缺字 0（改动 0 / 64,870 / 64,854 / 64,854；修正层 148）→ `finalize.py`（Fragment / Art-path / Name-artifact / Pending-source / Layer / Staffel / SS-name / Cell-dirt / Semantic / Place-name / Unit-name / Section-header / Nationality **13 道全 OK**，92 文件；分层冲突 1,801→**1,308**）→ `publish.py` 复制 11 文件、校验通过。
- 活动槽 `payload/translations.bin` 按 `Launcher.cs` 的 `EnsureDictionary()` 逻辑手工物化为 zh-CN 变体（sha256 `7B2283A0…`），`--selftest` 四语言包 9 MB OK、`SELFTEST PASS`（未启动游戏）。
- 主菜单黑屏修复后重编 `WitE2CN.exe` 并重跑 `publish.py`（复制 1 文件、1.9.10、校验通过）与 `--selftest`（PASS）。`payload/checksums.json` 只覆盖 `payload\*` 与 `WitE2CN_Text.dll`，**不含启动器**。

**已知限制**

- `fix_airgroup_staffel.py` 只处理 AirGroups / AirGroupRenames 两张表；`OBs.csv` 里若也出现 Staffel 番号（本轮扫描为 0 格），需要扩展判据。
- 399 条 semantic 是批次五结束时的存量；批次六（place 262）、批次七（unit 100 键）已逐条裁决，只剩 **prose 34** 条（事件正文截断）不处理——每条的「哪个对」都要读原文，不能靠规则批量改。
- 部队名短名制会丢编制词：`LI Mountain`→第51山地（未补「军」）、`I Airborne`→第1空降，与场景表既有风格一致；若要补须按 `Type` 族批量补。
- `RVGK` 族同键多值只能取多数，被牺牲的那一行在 UI 上会显示成另一种兵种。

## v1.9.9 — 2026-11-07

**主题：用中文维基《火炮列表》校准译名；缺出处的条目可搁置（保留英文原文），不再「猜一个炮种」；GitHub 上传改为按指示集中做。**

- **搁置层 `glossary/pending_sources.json`**：键写进这个清单就**不进词典**，游戏里显示英文原文；查到出处后把键移出清单重跑构建即可回中文，不需要改代码。与 `master_drops.json`（永不翻译：技术串、美术路径令牌）分工不同。
  - `mod/build_maps.py` 在丢弃层之后新增搁置层（`entries.pop` + `provenance.pop`，打印 `Shelved (kept in English): n/N`）。
  - `mod/finalize.py` 新增守卫：清单里的键若仍在词典里 → `refuse: N shelved key(s) still translated`。
- **复核两条原判「缺权威出处」的英寸炮，均找到出处，不搁置**：
  - `4.5in/45 QF Gun` → QF 4.5-inch Mk I–V **naval** gun（45 倍径、113mm），维基有独立条目；游戏 `Devices.csv` 的 Type=25（舰用高射炮）与之一致，现译 `4.5英寸/45倍径QF高射炮`。
  - `6.1in/55 M1920 Gun` → 6.1in = 155mm；游戏 Type=10（舰炮），外部枪炮清单记作 `Fr 155mm Nvl Gun M1920`（法国 155mm 舰炮），现译 `6.1英寸/55倍径M1920舰炮`。
  - 结论：搁置清单当前为空；机制保留，供后续真正缺出处的条目使用。
- **发布纪律**（文档层，见 RELEASING.md §6 与 SKILL.md §四）：本机 publish 每次重建后照做；**GitHub 上传只在用户明确指示时集中做一次**，同批完成 VERSION/package.json、CHANGELOG、README 版本行与规模与「最近更新」、Release 说明、tag 与 Wiki。
- README 已按 v1.9.8 现状刷新（版本行、规模 72,227 条、最近更新小节）；四个语言版 README 的版本行待上传那批统一同步。

**维基百科校准（docs/wiki校准_v1.9.9.md）**

- 用中文维基《[火炮列表](https://zh.wikipedia.org/wiki/火炮列表)》的 697 条记录（口径 + 中文名 + 分类）与英文维基 langlinks 两条路线做对照：严格匹配（型号记号 + 口径同时吻合）得 21 组，**炮种词与口径 21/21 与维基一致**，v1.9.8 定的炮种体系无需改动。
- 真正的缺陷在「de / da」这一族：`de` 是法语/比利时语命名法的介词（`Canon de …`），机翻把它当成「德国」——而这些装备在 `Vistula to Berlin Campaign/Ground.csv` 里 `Nation=9`，`Nations.csv` 中 `9=Belgium`，兄弟条目 `76mm de FRC L/9.2 Gun` 的 FRC 也正是比利时皇家铸炮厂。于是出现「比利时 155 炮被译成德制 155 炮」的事实性错误。
- 处置规则：**不猜国别、不补年份**，型号段保留拉丁原文，只译口径与炮种（与 v1.9.8 的搁置思路一致）。
- 13 条已修订（全部落在 `glossary/equipment_name_fixes.json`）：105/150/152/155/220 的 `de` 族 9 条、意大利 `Semovente` 2 条（`M41M da 90` 原译「圣切奇利亚M41型…」、`L40 da 47` 原译「自行研发的 L40 轮式突击炮 47/3」）、`Devices.csv` 2 条（`GP III` 原被当作「穿甲弹三级」，`TR` 原被当作「拖曳式」）。其中 `75mm de 75 TR L/30 Gun`、`76mm de FRC L/9.2 Gun` 两条的旧值正是 v1.9.8 自己写进去的，本轮回头改错。
- 覆盖率说明：908 条炮类条目里只有 21 条能与中文维基严格对上（2.3%），其余多为德军型号，中文维基无条目、英文维基条目名又与游戏内部名不同，故不做「无源改名」。
- 重建：字典 72,227 条（键数不变，值变更 13 条），四语言包缺字 0，`Art-path guard` / `Pending-source guard` / `Nationality guard` 全部 OK，publish 校验通过，`--selftest` 四语言包 9 MB OK。

**飞机/车辆族与 `Type` 系列（同日第二轮）**

- **飞机编制表分组表头 10 条修好**：`*** SLOVAKIA (6)***` 原译「捷克斯洛伐克」（Slovakia 与 Czech 是两个国家）、`*** WA ITALY (24)***` 原译「威亚意大利」（`WA` = Western Allies）、`*** UK/CW (15/26) ***` 原译「协约国」（`CW` = Commonwealth，应为英联邦）；`*** France (27)***` 的译文被机翻塞进换行、`*** BELGIUM (9)***` 星号全丢且字间插空格，均已恢复为 `*** 名称 (n) ***`。
- **荷兰 `Van` 族 8 条**：`Van` 是荷兰装备型号前缀，被当成实词后出现「81毫米**VAN** 8迫击炮」（型号大写）、「40毫米**四联**高射炮」（`TL 4` 被当成四联、型号消失）、「120毫米**M12牵引**榴弹炮」「150毫米**M1935**榴弹炮」「152毫米**M1937**榴弹炮」（编造型号与年份）。统一为「型号段保留拉丁原文，只译口径与类别」。
- **日制 `Type NN` 13 条统一**：同一批装备原有 9 种写法（`Type97`／`Type 95`／`型2`／`九一型`／`92式21英寸`／`24英寸九三式`）。统一为「口径 + 汉字数字 + 式 + 类别」：`21英寸九五式鱼雷`、`九一式深水炸弹`、`二式深水炸弹`、`八八式水雷`（原「地雷」，Devices Type=27 实为水雷）；英制雷达保留拉丁（`Type 271 雷达`），日制雷达 `Type 13/21/22` 暂保留拉丁（旧日本海军电探用「号」不用「式」）。
- **新增 Section-header guard**（`mod/finalize.py`）：键以星号开头时，译文含换行 → 构建失败；开头或（原文有尾部星号时）结尾缺 3 个以上星号 → 也判定失败。
- 修订表 `glossary/equipment_name_fixes.json` 1,207 → **1,235** 条。

**分组表头星号收尾（同日第三轮）**

- 首次启用守卫时列出 34 条「星号标记丢失」告警。逐条查完，问题比告警更广：`OBs.csv`/`Locations.csv` 的分组行在 14 个剧本里重复出现，共 **585 个单元格**被机翻吃掉了星号（`****** 步兵 ******` → `步兵`），另有重复片段（`轻步兵师团   ****** 轻步兵师团 *****`）与尾随注记（`****** 边境/治安 ******  【注】`）。
- 新增 `integration/fix_section_headers.py`：以**原文单元格的星号形状**为准，把译文重建为 `星号 + 空格 + 正文 + 空格 + 星号`（原文没有尾部星号就不加），顺带清掉重复片段与尾随注记，并同步 `unit.zh.jsonl` / `place.zh.jsonl`，避免下次重跑被写回。首轮 585 格、26 个 CSV、36 条 jsonl。
- 守卫随之收紧为**硬失败**（不再告警）：`Section-header guard: OK`。`***** Scenario Check *****` 这类非表格标题也按原串恢复星号。
- 重建：字典 72,227 条，四语言包缺字 0，五道守卫全 OK，publish 校验通过，`--selftest` PASS。

**按 `Type` 分族核对（同日第四轮）**

- 前三轮按「名字里的外语词」找族（`Van`、`de`、`da`、`Type`），这一轮改按数据表分族：`Ground.csv` 的 `Type` 列里 22 = 自行高射炮、23 = 半履带。名字是翻译对象，`Type` 是硬分类。
- **自行高射炮族 17 条**：`M15 MGMC` 原译「坦克歼击车」（Type 22，37mm+双联 12.7mm 组合炮座，**事实错误**）；`SdKfz-7/2 Flak43` 原译「迫击炮车」；`Moebelwagen` 原译「梅花车」（`Möbelwagen`=家具搬运车，zh.wikipedia「家具車式防空坦克」）；`SdKfz-7/1 Flak38` 原译「38毫米防空炮车」（`Flak 38` 是型号，不是 38mm 口径）；`SdKfz-9 Flak18` 原本**没有译文**。`M13/M14/M16/M17 MGMC` 四条的「机枪载具车 / 带机枪的装甲车 / 机枪载具」统一为「多管自行高射机枪」，`M19 GMC` 改「双联装自行高射炮」，`SdKfz-251/21 AAMG` 改「高射机枪车」，四条 `SdKfz-x/y FlakNN` 的音译「弗拉克」统一为「Flak NN高射炮」。
- **匈牙利族 4 条**：`Turan` 错音译「土尔干」→「图兰」（zh.wikipedia「图兰坦克」），`Zrinyi II` 的「二式」→「II型」（罗马数字被当成日制年式）。
- **一处截断**：`SdKfz-8 Flak18` 的译文在「F」处断掉（`SdKfz-8 8.8 厘米 F`），补为 `SdKfz-8 8.8厘米Flak 18自行火炮`。
- **「意大利语族」待办关闭**：13 个 jsonl 全量搜索 `Carro Armato`、`Autoblindo`、`Chi-Ha`、`Char` 等词头 **0 命中**——本库没有这类条目，不是漏做；`Semovente` 仅 5 条已在第一轮处理。
- 修订表 `glossary/equipment_name_fixes.json` 1,235 → **1,257** 条；字典 72,228 条；五道守卫全 OK；publish 校验通过；`--selftest` PASS。细节见 `docs/wiki校准_v1.9.9.md` §9。

**坦克与装甲车辆族（同日第五轮）**

- 判据继续用 `Type`：12 轻型坦克、13 中型坦克、14 重型坦克、15 巡洋/支援坦克，连带 11 装甲车、18/66 突击炮、60/61/67 坦克歼击车、21/90 自行火炮、30 高射机枪。
- **54 条改值**（键集不变：新增 0、删除 0）。其中 5 条的值来自覆盖层（`Panzer IVg`、`Jagdpanzer 38`、`Jagdpanzer 38 Hetzer`、`Jagdpanzer IV`、`Jagdpanzer IV/70(V)`），必须改 `glossary/reference_overrides.json` 源头再重跑 `integration/build_master_overrides.py`，否则 jsonl 的改动会被覆盖层压掉。
- **事实错误**：`White Scout Car` 原译「白色侦察车」（White 是厂商 White Motor Company）；`Staghound` 原译「野猪猎人」（把一个词拆成 Stag+Hound 直译，zh.wikipedia「T17獵鹿犬」）；`TACAM T-60` 原译「自行火炮 T-60轻型坦克」；`Chaffee` 原译「夏菲」→「霞飞」；`M26 Pershing` 原译「M26 派许」→「M26潘兴」；`Humber` 原译「胡默尔」→「亨伯」；`Sturmmoerser` 原译「突击迫击炮」→「突击臼炮」（Mörser=臼炮）；`StuH42` 语序错（「三号42型突击榴弹炮」→「三号突击榴弹炮42型」）；`Sturmpanzer IV`「四号突击坦克」→「灰熊式突击炮」；`ISU-152` 补「重型突击炮」；`M10/M18/M3/M36 GMC` 四条「自行火炮」→「坦克歼击车」（GMC=Gun Motor Carriage，数据表里就是 Type 60/67）。
- **机翻残渣**：`Mk VIB` 的译文只有「马克」；`M5A1 Stuart` 作「武士坦克」；`M4A3(75)W/76W Sherman` 作「詹姆斯顿」、`M4(105) Sherman` 作「詹姆斯」、`M4A3(105) Sherman` 作「莫尔斯顿」；`Sherman IIA/IIIAY/IVB 105` 三条型号后缀整段丢失。
- **族内一致**：Stuart 一族统一「斯图亚特」并补车种；Sherman 一族统一「谢尔曼」（原「雪曼/谢尔曼」并存）；Lee 一族统一「李坦克」，`(late model)` 由「晚期型号」改「后期型」；英制巡洋坦克去引号补车种；`主教/牧师/赛克森` → `主教式/牧师式/司事式自行火炮`（zh.wikipedia「塞克斯頓式自行火炮」，Sexton 本义即教堂司事）。
- 修订表 `glossary/equipment_name_fixes.json` 1,257 → **1,298** 条；字典 72,228 条（改值 54）；字体 2,431 字形；五道守卫全 OK；publish 校验通过；`--selftest` PASS。细节见 `docs/wiki校准_v1.9.9.md` §10。

**飞机族与分层统一（同日第六轮）**

- **飞机名型号被吃掉 23 条**：`IL-2M`/`IL-2M3`/`IL-2T`/`IL-2KR`→「伊尔」、`Yak-1B/7A/7B/9D/9DD/9M/9T/9U`→「雅克」、`I-153BS`→「伊」、`La-5F/FN`→「拉」、`Pe-2R`→「佩」、`Tu-2S`→「图」等。判据：键尾含型号记号而译文里没有，且译文长度不到键的 75%。
- **型号后缀丢失 7 条**：`Blenheim IVF`→「布伦海姆」、`Mosquito B.XVI/NF.XIX/NF.30`→「蚊式」、`Lancaster B.III`、`Liberator B.III/B.VI`；同型病灶另修 10 条他族（`Somua S-35`、`Hedgehog Mk 10/11`、`Mousetrap Mk 20/22`、`USS Roper and U-85`、`8th AF Raids late 1943/1944`、`Lorraine (SdKfz-135/1、/2)`）。
- **Airframe 统一 58 条**：原 9 种写法并存（英文原样 / 半译 / `X机体` / `*** 飞机型号 ***`），统一为「<机名>机体」，机名未译则保留拉丁型号；40 条原本连词条都没有，用修订表的 `add: true` 补进 jsonl。
- **覆盖层错值 11 条裁决**（先 9 条，修完又暴露 2 条）：`F-6B Mustang` 被覆盖层改写成「P-51“野马”战斗机」（侦察型被改名，事实错误）、`Mustang I (PR)` 同型、`Timofei` 非通行译法——三条删覆盖层、保 jsonl；`B-26B/C Marauder`、`Jagdpanzer 38`、`Jagdpanzer 38 Hetzer`、`Jagdpanzer IV/70(V)`、`SS`、`4.2in M2 Mortar`、`VL Myrsky Airframe` 统一到裁定值；`Hedgehog` 战史长文把覆盖层的完整文本写回 jsonl。
- **分层统一工具**：`integration/fix_equipment_names.py` 改为**只按英文原文匹配**（此前按 `(source, old)`，同一装备在 Devices/Ground 两张表时只改一张，Jagdpanzer 家族因此「改过但没生效」）；新增 `glossary/layer_unify.json` + `integration/unify_layers.py`，四种动作 `set / revert / drop_override / adopt_override`，一条规则同时写 jsonl（含 .qa）、场景 CSV、`reference_overrides.json`、`manual_translations.json`。
- **泄漏文本**：热键提示 395 条（`toggle temporary port in hex (Ctrl+A)` 全变体）原译「切换临时港口hex标记保留原意」——QA 备注被写进译文，现统一「切换六角格临时港口 (Ctrl+A)」；21 条 Windows API set 名回退英文（`api-ms-win-core-string-l1-1-0` 曾译「东线战争2」）；3 条 AI 士气提示原译只剩「我们」；`Z.501 (RU)` 的「(罗)」回退原文。
- **守卫**：`integration/audit_layers.py --check`（覆盖层 ≠ 下层即失败）接进 `mod/finalize.py`，构建日志新增 `Layer guard: OK (0 override conflicts, 0 allowlisted)`。
- 修订表 1,298 → **1,339** 条；字典 72,228 → **72,254** 条（+39 新译、−13 API 名回退）；字体 2,431 字形；四语言包 72,254 条、缺字 0；publish 校验通过；`--selftest` PASS。细节见 `docs/飞机族与分层统一_v1.9.9.md`。
**整族推进（同日第七轮）**

- 口径：`Devices.csv` 28 族 / 1,066 名称，完全干净 14 族；`Ground.csv` 116 类 / 935 名称，干净 69 类；`Aircraft.csv` 11 类已在第六轮清完。
- 副油箱族 80 条：`Drop/Auxiliary/Ferry/Drum Tank` 的 Tank 被机翻成「坦克」，统一为「数量+单位+副油箱」（英制加仑/美制加仑/升/转场/桶形）。
- 炸弹 12 条（`GPHE/MC/HC`、`12000lb DP Bomb`）、鱼雷 4 条（一条曾误作「水雷」）、零散 3 条（`Rifle-Grenade`、`Maxim AAMG`、`FuG SN-2`）。
- 机枪族 60 条：`BMG/CMG/TMG` 分车体/同轴/炮塔机枪，消掉 10 组同译碰撞；`AAMG` 统一「高射机枪」，`.50英寸`/`1.1英寸`/`3英寸` 写法归一。
- 分层两坑：覆盖层 `900 L Auxiliary Tank`（places）、`.50in M2 Quad AAMG`（terms）同步；`equipment_name_fixes.json` 里 v1.9.8 的 Jagdpanzer 两条旧值会覆盖 `unify_layers.py` 的裁决，已改成同一值。教训：一个键只能有一个权威来源。
- 结果：字典 72,263 条；字体 2,432 字形；四套缺字 0；八道守卫全 OK；publish 11 文件校验通过；`--selftest` PASS。

**装备族收口（同日第八轮）**

- `Ground.csv` 同族同译碰撞 13 组 → **0**：Squad=小队 / Section=分队；Pioneer=工兵、Combat Engineer=战斗工兵、Sapper=爆破工兵、Assault=突击。型号补全 9 条（Churchill I/AVRE/V-CS/VIII-CS、Cromwell I/VI-CS/VIII-CS、Crusader II/II-CS）。
- 事实错误 2 条：`CV-33` 原译「战斗值33」（CV 当 combat value）→ CV-33 轻型坦克；`A13 Mk II` 原译「玛蒂尔达II型坦克」（A13 是巡洋坦克 Mk IV）→ A13 Mk II 巡洋坦克。
- `Devices.csv` 三族 51 条：深水炸弹 11 条（WBD/WBF/WBG 是发射装置不是炸弹本体、Sound Detector 补 (A)/(J)、`MK`→`Mk`）；水面搜索雷达 11 条（`Mammut` 曾译「猛犸坦克」、`Freya` 只音译、`FuMO` 不再音译「富莫」）；水雷 29 条（`RMB` 曾译「人民币地雷」、`IN` 曾译「在地雷场内」、`LMB` 乱码、`LMA` 实为 Luftmine 航空水雷，全族统一「水雷」）。
- 修订表 1,493 → 1,571；字典 72,264 条；字体 2,432 字形；四套缺字 0；八道守卫全 OK；publish 10 文件校验通过；`--selftest` PASS。

**剩余装备族收口（同日第九轮）**

- `Devices.csv` 剩余 10 族 727 个名称逐族过完：NavalGun 98 / NavalAA 43 复核后维持（v1.9.8 已按口径+炮种重排），其余 8 族实修 **86 条**。
- 主要错误类型：空格被吃掉（`75mm 75 GP III`、`MAS 36`、`MG 81Z`）、型号/代号当实词（`84mm 8 Staal`→「8斯塔尔」、`Boozer`→「醉鬼」、`Oboe`→「奥博乐队」、`Gee`→「吉」）、枪名乱认（`vz.24/vz.37 HMG` 曾译「勃朗宁机枪」、`.30in M1918 BAR` 曾译「巴伦上尉机枪」、`PIAT` 曾译「皮亚特炮」）、燃烧弹族把 Incendiary 译成「纵火弹」、`132mm M-13` 火箭弹误作火箭炮。
- 电子设备代号 10 条改回拉丁（Boozer、Spanner、Oboe、Perfectos、Serrate IV、Postklystron、Mandrel、Gee、X-Geraet、Y-Geraet），`FuG 200/218/240`、`AI Mk`、`ASV Mk` 补「雷达」；通行音译（莫妮卡/弗伦斯堡/海因里希）保留。
- **字典 72,264 → 72,254（−10）**：这 10 条译文与原文相同，`build_maps.py` 会丢弃恒等键——这是「保留英文」的正确做法，不是丢词。
- 修订表 1,571 → **1,614** 条；字体 2,433 字形；四套缺字 0；八道守卫全 OK（Layer audit lower-multi 1,801）；publish 12 文件校验通过；活动槽 sha `2D10540C…`；`--selftest` PASS。
- 验证：86 条 `bad: 0`；空格丢失检测器 0；`Devices.csv` 未译键恰为那 10 个代号；同族碰撞真实 6 组（同义/大小写），其余为源表重复行。细则见 `docs/wiki校准_v1.9.9.md` §13。

**已知局限（如实写明）**

- **维基覆盖率低是硬约束**：908 条炮类条目只有 21 条能与中文维基《火炮列表》严格对上（2.3%）；英文维基按条目名查中文链接命中 29/1,078（2.7%）。没查到的不是没查，是缺资料——所以不做「无源改名」。
- **国籍判定依赖数据表，不依赖名字**：本轮发现的「比利时装备被译成德制」「Slovakia 被译成捷克斯洛伐克」都证明：只看名字猜国别一定会错；判据是 `Nations.csv` 的国别码与剧本 CSV 的 `Nation` 列。
- **维基不等于军事史**：校准只能证明「与维基一致/不一致」，不能证明「符合史实」；分类与年代在维基上也存在混用，故 21 组只用来验证炮种与口径，不用来改写型号。
- **机械扫描查不出「意思对但风格差」**：本轮修的是可判定的错误（国别、年份、型号消失、星号/换行破坏），不是文风。
- **未进游戏核对**：按铁律不启动游戏，全部为文件层验证；玩家侧需进游戏目视（小河、编制表分组行）。
- **尚余**：`Mk II AA`（英军，Type 22）保留原译「二号高射炮系统」待考（`Mk II` 可能指 Crusader AA Mk II，也可能是博福斯炮座）；`T-35`、`KV-85`、`LT-38`、`L3/35` 等代号在 jsonl 里 `qa_status=kept/blocked`，属**主动保留英文**，本轮未补译；单词级「重型→重」这类语义压缩无自动判据。

---

## v1.9.8 — 2026-11-06

**主题：枪炮译名比对落地——544 条火炮类装备全部按「引擎分类 + 文献」定炮种，13 条口径量级错误订正，并堵住覆盖层复活死键的路。**
完整判据、口径勘误表与残余风险见 [docs/枪炮译名比对_v1.9.8.md](docs/枪炮译名比对_v1.9.8.md)。

### 根因与背景

v1.8.0 收官时留下 374 条泛称 `Gun`（Flak/Pak/KwK/StuK 混杂）与 166 条 `MG/Cannon` 未定炮种；其中大量条目只写一个「炮」字，另有一批口径完全对不上型号（`18.1in/45 T94 Gun` 译作「18.1厘米」，实为 460mm；`15in` 译作「150毫米」，实为 381mm）。

口径错误的制度性来源是 `glossary/reference_overrides.json` 的批量规则「口径单位统一为毫米（cm/in/mm → 毫米）」：把 `in` 当 `cm` 换算，19 条同批条目全部中招。该文件又是 `master_overrides.json` 的输入，而覆盖层在 `build_maps.py` 里最后套用、优先级最高——设备表的正确译名会被它压回旧值。

### 处置

1. **定炮种**：以 `Ground.csv` 单元名（`... AT Gun`/`... AA Gun`/`... Field Gun`）与 `Devices.csv` 的 `Type` 码为第一判据，按德/苏/英/日原语定名（KwK/StuK=坦克炮、Pak=反坦克炮、Flak=高射炮、Kanone=加农炮、Haubitze=榴弹炮、Mörser=臼炮）。
2. **Cannon 分级**：20mm 级自动武器（MG 151、BK 7.5、TNSh）改「机炮」（与中文维基「机关炮→机炮」重定向一致），舰用/要塞大口径保留加农炮、岸防炮。
3. **舰炮命名**：`Naval Gun` 一律「舰炮」，英制保留英寸（`15英寸/45倍径Mk I舰炮`），日制按日方习惯写厘米（`46厘米/45倍径九四式舰炮`）；`3YT/10YT/T94/Type 88/Type 98` 译三年式/十年式/九四式/八八式/九八式。
4. **口径勘误 13 条**：逐条按 `1in = 25.4mm` 重算；`reference_overrides.json` 19 条同批注记全部改写，并在 `_meta` 记下该批量规则的失效。
5. **覆盖层同步 12 条**：`master_overrides.json` 里与 `Devices.csv` 同名的 17 条中 12 条值为旧译，已从 `reference_overrides.json` 源头改正（不是只改生成物），否则重跑 `build_master_overrides.py` 会被覆盖回去。
6. **新增守卫**：`integration/build_master_overrides.py` 生成覆盖层前与 `master_drops.json` 交叉核对，发现「已声明丢弃的键又出现在覆盖层」直接 `SystemExit` 并列出键名。
7. **`Art` / `City` 从丢弃层撤下**：v1.9.7 让 drop 优先后，这两条 2026-11-04 有意恢复的 UI 定译（炮兵 / 城市）会被一并吞掉；已从 `master_drops.json` 移除（451 → 449），保留其 `ui` 覆盖条目。

### 结果

* `equipment_name_fixes.json` 960 → **1,196 条**；设备 jsonl 与 `build/scenario_csv_zh/*` 同步落地。
* 544 条枪炮类条目的炮种分布：高射炮 116、坦克炮 94、舰炮 92、加农炮 68、榴弹炮 60、迫击炮 32、机炮 25、火箭弹 17、火箭炮 1、野战炮 8、步兵炮 8、岸防炮 8、山炮 5、突击炮 4、臼炮 3、要塞炮 3；**裸「炮」0 条**。
* 字典 72,225 → **72,227 条**（Art、City 回归）；四语言包各 72,227 条，缺字 0；`Art-path guard: OK`、`Nationality guard: OK`。
* 发布到安装目录并物化活动槽：`目标版本 1.9.8`、`校验：通过`，安装目录字典 `6.1in/60 3YT Gun => 15.5厘米/60倍径三年式高射炮`、`MINOR//` 仍缺省。

### 兼容性

旧存档不受影响（只改显示文本）。语言包键集合未变（仍 72,227），升级后启动器会按语言重新物化 `translations.bin`。

### 已知限制

* 覆盖层仍是「最后一道」：设备名若被手工加进 `master_overrides.json`，设备表修订会被压掉；本次只加了「丢弃层复活」守卫，未做「覆盖层写旧值」检测。
* 少数英寸口径条目（`6.1in/55 M1920 Gun`、`4.5in/45 QF Gun`）缺权威型号出处，炮种按 `Type` 码推定。
* 未启动游戏，界面实际显示需玩家侧目视确认。

---

## v1.9.7 — 2026-11-06

**主题：修复「地图上小河全部消失」——美术路径令牌被误译；词典构建顺序与守卫补强。**
完整取证与判定矩阵见 [docs/美术汉化审计_v1.9.7.md](docs/美术汉化审计_v1.9.7.md)。

### 根因

小河图块路径是 `//Tiles//RIVER//%sR%d_%3.3d.tga`，`%s` 取 `MINOR//`（EXE 字符串池 file offset `0x56200c`；`MAJOR//M`=0x56201c、`IMPASS//I`=0x562030）。`MINOR//` 在 v1.6.x 补译 EXE 界面串时被当成界面词塞进覆盖层，译作「次要」→ 路径变成 `//Tiles//RIVER//次要R0_001.tga` → 文件不存在 → 引擎静默跳过绘制。

大河令牌 `MAJOR//M`、不可通行河令牌 `IMPASS//I` 从未进词典，所以只有小河消失。河名标签来自地图数据，不查图块，因此「名字还在、河床没了」。

### 处置

- 移出词典 10 键：`MINOR//`、`//units//`、`AVERAGE`、`CUSTOM`、`FERRY`、`GOOD`、`HVY_URBAN`、`IMPASSABLE`、`POOR`、`SAND`（后 8 个是「自名型」图块目录名：`//Tiles//%s//%s_%3.3d.tga` 会把它同时当目录名与文件名前缀）。10 键此前只存在于 `glossary/master_overrides.json`。
- 修正构建顺序：`build_maps.py` 的丢弃层移到覆盖层之后，drop 永远生效；连带清掉 6 个被覆盖层复活的陈旧键（Art、City、UTF-8、_is_double、1 of 1、american-english）。
- 词条订正：`Min River` 明河→**小河**、`Maj River` 马吉河→**大河**（源在 `data/translations/ui_14b.zh.jsonl`，不是 translation.csv）。
- 新增 `mod/scan_art_tokens.py`：扫描 `Dat\Art` 判定自名型目录，产出 `glossary/art_tokens.json`；`finalize.py` 据此拒绝任何等于自名目录名或路径令牌的键。
- 发布链路补一步 `python mod\complete_font.py`：`build_maps.py` 会用 `build/WitE2CN.ttf`（旧子集，2,354 字形）覆盖 payload 字体，不补字则繁体构建因缺 74 字失败。

### 结果

- 词典 72,241 → **72,225** 条；四套语言包各 72,225 条，缺字 0；字体 2,428 字形。
- `finalize.py` 三道守卫全绿：`Art-path guard: OK (20 self-named dirs, 4 path tokens)`。
- 本机安装目录已同步（publish 校验通过）。

### 兼容性

纯修 bug，无行为变化。玩家侧可见差异：那 10 个词条原本在界面上显示「平均/良好/自定义/渡运/沙地/无法通行/重型城市防御/次要」等中文，现恢复英文原值（它们本来就是资源名，不是界面文字）。

### 已知限制

未在游戏内验证（本轮遵守「绝不启动游戏」纪律）。判据：进入含小河的剧本后河床恢复即确认根因，见审计文档 §8–§9。

---

## v1.9.6 — 2026-11-04

**主题：指挥官报告（附录F 35.5）列名与「限制」取值汉化；Depot 恢复翻译。**

列名依据《东线战争2 规则手册（中文全本）》附录F 35.5「将领标签」逐条对表，长名与 EXE 的短/长对（0x530d00–0x532180）互证。

| 短名 | 英文长名 | 原译 | 现译 |
|---|---|---|---|
| MaxC | Max command | 缺译 | 最大指挥 |
| DisC | Dismiss cost | 缺译 | 免职花费 |
| Mrl | Morale | 缺译 | 士气 |
| DtHQ | Distance to HQ | 缺译 | 距司令部 |
| HQC | HQ Chain | 缺译 | 指挥链 |
| ThBox | Theater Box | 缺译 | 战区框 |
| City | City | 缺译 | 城市 |
| AC | Aircraft in unit | 缺译 | 飞机 |
| SPri | Supply Priority | 缺译 | 补给优先 |
| MP | Movement Points | 缺译 | 移动力 |
| WSta / WDest / WTurn | Withdraw Status/Destination/Turn | 缺译 | 撤离状态 / 撤离目的地 / 撤离回合 |
| TtOB | Turns to OB change | 缺译 | 换编回合 |
| Size | Size | 「(大小」残缺 | 规模 |
| %Toe | TOE percentage | 编制表 | 编制% |
| Def | Defeats | 防御（误） | 败 |
| Fate | Leader's fate | 结局 | 命运 |
| Leaders | Leaders | 指挥官 | 将领 |
| Leader Name | Leader Name | 领袖名称 | 将领姓名 |
| HQ Chain | HQ Chain | 司令部链式指挥 | 指挥链 |
| Air / Air rating | Air rating | 空中 / 空优评级 | 航空 / 航空评级 |
| Dismiss cost VP | Dismiss cost | 放弃花费VP | 免职花费 |

「限制」列取值（EXE 0x5d6258–0x5d62d0，短/长两套）：GO→仅地面、AO→仅航空、SS→仅党卫军（手册 35.5 原文：仅地面 GO、仅航空 AO、地面与航空 –、仅党卫军 SS）。

Depot 从丢弃层恢复，译「补给站」（术语表 T-210，手册口径）。

## v1.9.5 — 2026-11-04

**主题：把语言代码与占位符从词典里清出去；两处人名自述残留订正。**

这些键不是显示文本，却被送进了模型翻译，产出「en-US→缺少」「kk-KZ→集中营」「ar-LB→装甲师-轻型步兵师」这类垃圾值。
按项目既有规则（技术性字符串进丢弃层、不进词典），统一移入 `glossary/master_drops.json`，游戏里回落为原始串。

| 类别 | 键数 | 举例 | 处理 |
|---|---|---|---|
| 语言代码（大小写两套） | 164 | `en-US`→缺少、`hr-HR`→空行或无效信息、`ml-IN`→整段模型自述 | 丢弃 |
| 占位/技术串 | 8 | `null`、`(null)`、`text`、`TEXT`、`w+bx` | 丢弃 |
| 人名自述残留 | 2 | `Bajnoczy`→「巴尼奥奇czy 不在翻译范围内…」 | 订正为「巴尼奥奇」；`Markoczy`→「马科奇」 |

词典条目 72,396 → 72,224（移除 172、新增 0）；四套语言包同步重建，缺字 0。

## v1.9.4 — 2026-11-04

**主题：增援与撤离界面（36.7）单位「类型」「调动」两列术语订正。**

根因：这两列的取值是 EXE 里**按枚举排列的短标签**（Sec/Eng/Arm/Art/AT/Crps…、Arriv/Reinf/In Trans/Trans/Disb/Rem），
此前被当成普通英文单词机翻，于是 Sec(=Security) 成了「秒」、Trans(=Transfer) 成了「翻译转换」、Rem(=Remove) 成了「备注」。

取证：EXE 0x5d6f04 起两张 25 项指针数组按同一枚举止对齐（Short/Long），第 18 项为 `Sec` ↔ `Security`；
0x5dd920 起第三张同名数组同序（第 18 项 `Security`）。规则手册中文全本 34.2「单位类型与符号」作「治安（Security）」，
36.7.1 明确调动列的六个取值为「已抵达/增援/转运中/调动/解散/移除」。

| 键 | 原译 | 新译 | 依据 |
|---|---|---|---|
| Sec / SEC | 秒 | 治安 | Security（0x531878 / 0x54d90c）；手册 34.2 |
| Eng | 发动机 | 工兵 | Engineer（0x53184c） |
| Arm | 兵种 | 装甲 | Armored（0x531788） |
| Trans | 翻译转换 | 调动 | Transfer；手册 36.7.1 |
| In Trans / in trans / IN TRANS | 正在翻译中 | 转运中 | In Transfer；手册 36.7.1 |
| Rem / REM | 备注 | 移除 | Remove；手册 36.7.1 |
| Arriv | 到达 | 已抵达 | Arrived；手册 36.7.1 |
| Fort | 工事 | 筑垒地域 | Fortified Zone；手册 20.5.1 / 34.2 |
| Fortified | 加固防御 | 筑垒 | 同上 |
| Prtsn | 游击 | 游击队 | Partisan（对齐既有译名） |
| Art / AT / AA / MG / MtInf / AirLnd | 缺译（显示英文） | 炮兵 / 反坦克 / 防空 / 机枪 / 山地步兵 / 机降 | 兵种枚举 0x5317ec–0x531890 |
| Crps / AG/Front / HC/Front | 缺译 | 军 / 集团军群·方面军 / 最高统帅部·方面军 | 上级司令部枚举 0x5317d8–0x531814 |
| Construction / Construct | 建造 | 建筑 | 对齐「建筑营」 |
| Mechanized | 机械化部队 | 机械化 | 对齐 Mech=机械化 |
| TRANS / trans | 翻译助手 | 运输 | 机种代码表（0x59a818 / 0x5352d4） |

已知取舍：`Arm` 同时是军备生产列的缩写（Armamanents production），一处键值无法按上下文分译，取更常见的「装甲」；
`TRANS`/`trans` 与 `Trans` 是不同字符串（机种代码 vs 调动状态），故分译。

## v1.9.3 — 2026-11-04

**主题：繁体版启动提示改为每次启动显示（可跳过、不阻断启动）。**

| 项 | 内容 |
|---|---|
| 触发 | 每次启动，语言为 zh-TW / zh-HK / zh-MO |
| 位置 | 取单实例锁之后：连点两次启动器也只会弹一次 |
| 关闭方式 | 按钮 / Esc / 右上角关闭，三种都是继续启动 |
| 一次性标记 | 已移除 |
| 简体版 | 不显示 |

## v1.9.2 — 2026-11-04

**主题：繁体版启动提示（当时为只显示一次，已由 v1.9.3 取代）。**

| 项 | 内容 |
|---|---|
| 触发条件 | 语言为 zh-TW / zh-HK / zh-MO，且未记录看过 |
| 是否阻断 | 不阻断：点按钮、按 Esc、点右上角关闭都继续启动 |
| 简体版 | 不显示 |

## v1.9.1 — 2026-11-03

**主题：繁体版启动器界面调整；简体版不变。**

| 项 | 内容 |
|---|---|
| 显示位置 | 启动器进度窗口署名区下方 |
| 触发条件 | Variant ≠ zh-CN |
| 布局 | 繁体版窗口 230→268px；简体版保持 230px |
| 影响面 | 仅启动器 UI；四套语言包译文不变 |

## v1.9.0 — 2026-11-03

**主题：繁体中文语言包（台湾 / 香港 / 澳门）。简体底本一字未改，繁体按地区标准转换生成。**

四套语言包并存，键集合完全一致（72,386 条），切换语言只换词典与字体，不动任何译文源。

| 语言包 | 转换 | 条目 | 与简体不同 | 字形 | 体积 |
|---|---|---|---|---|---|
| zh-CN 简体中文（中国大陆） | — | 72,386 | 0 | 2,428 | 9.0 MB |
| zh-TW 繁體中文（台灣） | s2tw | 72,386 | 64,860 | 2,271 | 9.7 MB |
| zh-HK 繁體中文（香港） | s2hk | 72,386 | 64,846 | 2,273 | 9.7 MB |
| zh-MO 繁體中文（澳門） | s2hk | 72,386 | 64,846 | 2,273 | 9.7 MB |

### 做了什么

| 层 | 内容 |
|---|---|
| 转换 | 台湾 s2tw、香港/澳门 s2hk（HKVariants 地区用字）；**不用 s2twp**——实测 4,000 条抽样 35 条被污染（比特費爾德→位元費爾德、布爾加斯→布林加斯） |
| 修正 | 149 条高置信度修正：佈→布（音译保留「布」）73、併→並 52、瞭→了 22、周→週 18、占→佔 1，均带白名单 |
| 字体 | 每套独立子集（msyh / msjh，2048 upem），表集与简体版一致，缺字 0 |
| 启动器 | 首次启动选语言（简体/台灣/香港/澳門），记住到 settings.local.json；`--variant tw` 可覆盖；标题带语言名 |
| 载荷 | `payload/variants/<code>/` 四套；活动槽 `payload/translations.bin` 改为启动器物化 |
| 自检 | 新增 `--selftest`：逐套语言包物化 + 哈希比对，不启动游戏 |

### 兼容性

- 旧的 `settings.local.json`（只有 game_path）自动兼容：升级后第一次启动会问一次语言。
- `payload/translations.bin` 由发布物改为运行时生成（不进 Git、不进 checksums）；checksums 覆盖 92 个文件。
- 简体用户行为不变：不选即默认 zh-CN。

### 审计

| 项 | 结果 |
|---|---|
| 键集合（四套一致） | 72,386 ×4 |
| 骨架 / 长度 / 括号 / 占位符 / 替换字符守卫 | 0 失败 |
| 字形覆盖 | 缺字 0（四套） |
| overlay 结构 | Info 6 表 + Scen 12 篇，行列一一对应 |
| checksums | 92 文件全通过 |
| `--selftest` | 四套语言包物化通过 |

### 已知限制

- 词汇层未做地区化：坦克/戰車、文件/檔案、意大利/義大利 仍随简体底本；差异候选与覆盖层写法见 [繁体版说明](docs/繁体版说明.md)。
- 音译沿用简体版译名（斯大林，而非史達林）。
- 香港/澳门用字按 HKVariants（衞/羣/裏/着/麪/説），字形轮廓仍用微软正黑体（本机无港版字体）。
- 繁体尚未实机验证（工程侧不启动游戏）。

## v1.8.0 — 2026-11-03

**主题：有文献对照的火炮收尾（62 条），装备命名阶段收官。**

本轮只做能判定炮种的型号：美制 M 系列、捷克 vz. 系列、法国 Mle 系列、日/法/意高射炮。判定不了的（Skoda、Mle 1917 等只有口径/倍径的）按规则保留原名。

| 系列 | 例 | 炮种 |
|---|---|---|
| 美制 M | 57mm M1→57毫米M1 L/50反坦克炮；75mm M3→75毫米M3 L/40坦克炮；90mm M1A1→90毫米M1A1 L/55高射炮 | 反坦克/坦克/高射/榴弹 |
| 捷克 vz. | vz.37→37毫米vz.37反坦克炮；vz.36→20毫米vz.36高射炮；vz.35→105毫米vz.35榴弹炮 | 反坦克/高射/榴弹 |
| 法国 Mle | Mle1897→75毫米Mle1897野战炮；Mle1931→47毫米Mle1931反坦克炮；Mle1917→155毫米Mle1917榴弹炮 | 野战/反坦克/榴弹 |
| 其他 | 25mm Type96→25毫米Type96高射炮；45mm M42→45毫米M42反坦克炮 | 高射/反坦克 |

### 阶段合计

| 项 | 结果 |
|---|---|
| 装备修订 | 960 条（飞机 509 / 地面 177 / 枪炮 274） |
| 词典 | 72,386 条 |
| 场景 CSV | 188 文件 / 398,480 行，0 失败 |

## v1.7.9 — 2026-11-03

**主题：火炮型号前缀定炮种（93 条）。**

按 TM 30-506 的德军炮种词（Flak/Pak/KwK/StuK/StuH/leIG/sIG/leFK/sK）与苏/美/英型号表，逐条定炮种：

| 型号前缀 | 炮种 | 例 |
|---|---|---|
| Flak / Bofors / Oerlikon / 61-K / 52-K / 3-K / ItK | 高射炮 | 20mm Flak38→20毫米Flak38 L/65高射炮 |
| Pak | 反坦克炮 | 75mm Pak40→75毫米Pak40 L/46反坦克炮 |
| KwK | 坦克炮 | 75mm KwK40→75毫米KwK40 L/48坦克炮 |
| StuK / StuH | 突击炮 / 突击榴弹炮 | 75mm StuK40→75毫米StuK40 L/48突击炮 |
| leIG / sIG | 步兵炮 | 150mm sIG33→150毫米sIG33 L/11步兵炮 |
| leFK | 野战炮 | 75mm leFK18→75毫米leFK18 L/26野战炮 |
| ZiS-3 / A-19 / Br-2 | 加农炮 | 76.2mm ZiS-3→76.2毫米ZiS-3 L/43加农炮 |
| F-34 / L-11 / ZiS-5 / D-5 / D-10S / D-25 | 坦克炮 | 76.2mm F-34→76.2毫米F-34 L/41.5坦克炮 |

**未定项的处置**：型号无法判定炮种的（Skoda、Mle、vz. 等），按“文献未提及则保留原名”原则不动，不用“加农炮”硬套。

### 验证

| 项 | 结果 |
|---|---|
| 装备修订 | 898 条（飞机 509 / 地面 177 / 枪炮 212） |
| 场景 CSV | 188 文件 / 398,480 行，0 失败 |

## v1.7.8 — 2026-11-03

**主题：单兵武器/迫击炮/榴弹炮 77 条、反坦克/高射/野战炮 11 条、俘获装备核对表。**

### 枪炮与单兵武器（Devices.csv 共 119 条）

| 类别 | 条数 | 典型 |
|---|---:|---|
| 步枪/冲锋枪/反坦克枪 | 35 | Kar98k步兵武器→Kar98k步枪；StG44步兵→StG44步枪；.303英寸李-恩菲尔德→7.7毫米李-恩菲尔德步枪 |
| 迫击炮/榴弹炮 | 42 | 3英寸Mk II→76.2毫米Mk II；8英寸→203.2毫米；2in→50.8毫米 |
| 反坦克/高射/野战炮 | 11 | 3in/20cwt→76.2毫米20英担高射炮；128mm KM40；Bofors 40mm |
| 早期口径/类型词 | 31 | .303→7.7毫米；.50→12.7毫米；5in→127毫米；Cannon→机关炮 |

### 俘获装备

新增 [俘获装备核对表](docs/俘获装备核对表.md)：35 条装甲车辆/自行炮/俘获火炮逐条列出原厂型号与德军编号。
订正 GW 39H(f)/GW FCM(f)：旧译把 GW 当 Ground War（「地面战胜利条件」），实为 Geschützwagen，现为「39H(f)/FCM(f)自行榴弹炮」。

### 验证

| 项 | 结果 |
|---|---|
| 装备修订 | 805 条（飞机 509 / 地面 177 / 枪炮 119） |
| 场景 CSV | 188 文件 / 398,480 行，0 失败 |

### 未完成

Devices.csv 仍有 374 条泛称 Gun（Flak/Pak/KwK/StuK/野战炮混杂）与 166 条 MG/Cannon 未逐条定炮种，留待下一批。

## v1.7.7 — 2026-11-03

**主题：飞机长尾、俘获/租借装备、枪炮口径与类型词。**

### 飞机（509 条）

按「德国保留拉丁型号码；苏军主要机型用中文；西方只保留主要机型中文名；其余一律拉丁」重排：

| 旧 | 新 |
|---|---|
| 阿AFF234B-2型 | Ar 234B-2 |
| 道215B-4 | Do 215B-4 |
| 指挥官报告 CR.42 阿芙柯42型 | CR.42 Falco |
| 气象F.I | 流星 F.I |
| P-51 必须型三式 | P-51B-1 “野马” |
| 台风行动IB | 台风 IB |
| 伊-16战斗机型18战斗机 | 伊-16 18型 |
| 雅克-1战斗机 | 雅克-1 |

### 俘获/租借装备（27 条）

| 旧 | 新 | 说明 |
|---|---|---|
| GW FCM(f) → 地面战胜利条件(进攻方) | FCM(f)自行步兵炮 | GW=Geschützwagen，旧译把 GW 当 Ground War |
| GW 39H(f) → 地面战 39H(f) | 39H(f)自行步兵炮 | 同上 |
| 88毫米高射炮M31(捕获) | 88毫米Flak M31(r)高射炮 | 恢复原厂编号 |
| 装甲38(t)底盘 | 38(t)底盘 | — |

### 枪炮（31 条）

口径统一为毫米（.303→7.7、.50→12.7、5in→127），航空炮统一「机关炮」，补全 MG 的「机枪」：

| 旧 | 新 |
|---|---|
| .303 维克斯K机枪 | 7.7毫米维克斯K机枪 |
| .50 AN/M2机枪 | 12.7毫米AN/M2机枪 |
| 5厘米HVAR/HE火箭 | 127毫米HVAR/HE火箭弹 |
| 20毫米MG 151炮 | 20毫米MG151机关炮 |
| 7.92毫米 vz.24 步兵武器 | 7.92毫米vz.24步枪 |

### 验证

| 项 | 结果 |
|---|---|
| 装备修订 | 717 条（飞机 509 / 地面 177 / 枪炮 31） |
| 场景 CSV | 188 文件 / 398,480 行，0 失败 |

## v1.7.6 — 2026-11-03

**主题：装备命名规范（德/苏/飞机）与事件 CSV 结构修复。**

### 装备命名

依据 TM 30-506、Niehorster vol.3/5 p.81–83、TM-E 30-451、1944 OOB，以及本项目 161 份中文语料的词频（T-34 539、虎式坦克 145、KV-1 63、四号坦克 39、黄鼠狼 14）：

| 类别 | 条数 | 典型 |
|---|---:|---|
| 德军地面 | 86 | 装甲Ib型→一号B型坦克；Jagdpanther→“猎豹”；Jagdtiger→“猎虎”；Ferdinand→“斐迪南”；Nashorn→“犀牛”；Marder→“黄鼠狼” |
| 苏军地面 | 63 | T-34/85 1944年型；KV-1S 1942年型；M4A2“谢尔曼”；M3A1“斯图亚特”；SU-57（不是苏-57） |
| 飞机 | 50 | Ar 234B-2（旧「阿AFF」）；Do 217N；CR.42“隼”；流星 F.I；野马 III；台风 IB |

规则与完整清单见 [装备命名规范](docs/装备命名规范_德国苏联与飞机.md)。

### 事件 CSV 结构修复

审计发现 10 个文件的 168 格非文本列（事件脚本参数）被翻译并双重编码。新增 integration/restore_nontext_columns.py，逐格恢复源值。

审计结果：**188 文件 / 398,480 行，0 失败**；19 条仅为源文件 cp1252→UTF-8 的编码归一化警告。

### 验证

| 项 | 结果 |
|---|---|
| 词典 | 72,618 条 |
| checksums | 26/26 |
| 场景 CSV | 0 失败 |
| 装备修订 | 199 条 |

## v1.7.5 — 2026-11-03

**主题：反坦克术语裁决与人名硬伤清理。**

### Panzerjäger / Panzerjagd / Panzer-Zerstörer

依据 TM 30-506（1944）词条、Tessin《Verbände und Truppen》§7（S.179–180）、TM-E 30-451（1945）p.139/210、《Order of Battle of the German Army》（1944）p.71：

| 英文 | 旧译 | 新译 | 依据 |
|---|---|---|---|
| Panzerjaeger | 坦克歼击 | 坦克歼击 | 兵种/编制通名，不变 |
| Panzerjagd | 坦克歼击 | **坦克猎歼** | 1945 年 Panzerjagd 编组，任务义 |
| Panzer Destroyer | 装甲歼击 | **反坦克** | Panzer-Zerstörer 属步兵，装备 Panzerschreck |
| HJ Panzer Destroyer | 装甲歼灭 | **希特勒青年团反坦克** | HJ-Panzerschreckabteilung |

同批统一：Jagdpanzer=坦克歼击车；GroundTypes 的 Tank Destroyer 四型=坦克歼击车（旧「歼击坦克」清零）；Panzerschreck=反坦克火箭筒；Panzerfaust=铁拳反坦克榴弹；美军/苏军/自由法国三条 Destroyer 译名；两处「汽车化步兵」→「摩托化步兵」。

### 人名

清理 88 条硬伤：Model=莫德尔、Student=施图登特、Son=松（旧「儿子」，与 FirstName 连读成「奥列里安·儿子」）、Major=马约尔、Bull=布尔、Hunter=亨特、Price=普赖斯、Old=奥尔德、Down=唐、Geloso=杰洛索；另修 41 条未译、22 条「von」残留、15 条片段/过短。

构建守卫：UI 标签优先于场景 CSV。军衔 Major 仍为「少校」，人名 Major 在 Leaders.csv 为「马约尔」。

### 验证

| 项 | 结果 |
|---|---|
| 词典 | 72,642 条 |
| 字体 | 覆盖 2,416 字，缺字 0 |
| checksums | 26/26 |
| 「摩托化坦克猎歼营」 | 26 行（13 场景 × 2 OB） |
| 「装甲歼击营」「装甲歼灭」 | 0 |
| 「坦克歼击营」 | 676 行（Panzerjaeger 保留） |
| 「歼击坦克」 | 0（统一为坦克歼击车） |
| 场景 CSV 结构 | 188 文件 / 398,480 行，0 失败；GameEvents extra 列 168 格恢复源值 |

### 未做

P2 装备名（装甲Ib型/II型C型装甲车）尚未系统修复，留待下一轮。

## v1.7.4 — 2026-11-01

**主题：术语统一（剧本）与安装目录清理。**

### Scenario 统一译「剧本」

维护者裁定：Scenario 一律译「剧本」，不再用「想定」。词典中含「想定」的 **793 条**全部替换：

| 旧 | 新 |
|---|---|
| 选择想定 | 选择剧本 |
| 想定检查日志 | 剧本检查日志 |
| 剧本文本（ScenarioText） | 剧本文本 |

结果：词典内 **想定 = 0，剧本 = 1,292**。替换写入 `glossary/reference_overrides.json` 的 ui 组（793 条），重建后生效，词条总数不变（72,596）。

### 清理安装目录残留

删除 10-23/24 早期实验留在**游戏安装目录**的三个文件（先备份到 `_backup_install_leftovers_*`）：

- `Dat\translation.csv`
- `Dat\Scen\translation.csv`
- `Dat\Fonts\WitE2CN.ttf`

它们不在 Steam 清单里，所以「验证文件完整性」不会还原，也不会自动删除；现在游戏目录回到干净状态。

### 未做

大小写变体批量统一（598 组）**不做**：存在专名误伤风险（如 `Ob` 河 / `OB` 战斗序列），维护者裁定维持现状。

### 验证

| 项 | 结果 |
|---|---|
| 词典 | 72,596 条；想定 0 |
| 守卫 | 片段键、国籍守卫通过 |
| checksums | 26/26 |
| 字体 | 2,416 字形，缺字 0 |
| 安装目录 | 1.7.4，5 个文件，校验通过 |

### 发布纪律

自本版起执行**双更新**：本地安装目录与 GitHub 必须同时更新，见 `RELEASING.md` 的「双更新纪律」。

---

## v1.7.3 — 2026-11-01

**主题：全面核验后的硬伤订正。**

### 核验范围

- 词典 72,596 条：片段键、空值、脚本混入、占位符、括号、格式符、复读、模型自述；
- overlay 7 个 Info CSV 与原版逐项对照（行数/列数/编码/nat 分布）；
- 188 个场景 CSV 与原版结构对照；
- checksums 26 项、字体 cmap、安装目录与仓库一致性。

### 发现并修复（共 150 键）

| 类型 | 键数 | 例 |
|---|---:|---|
| Clear 动词义被误译为"晴朗" | 61 | `Clear Air Base?` → 晴朗机场？ → **清空机场？** |
| 大小写变体译法不一致 | 89 | `set by hex`/ `SET BY LINE`、`total on map`、`axis: human` |
| 内部标识泄漏 | 3 | `Disband Unit ?` 译文含 `uLocalization:16274` |
| 外文字符混入 | 1 | `1944 DIADEM` → 迪亚**뎀**战役（韩文字母） |
| 垃圾译名 | 2 | `mulberries built:` → **海腮**建成 |
| 术语误译 | 9 | tiles → **瓷砖**（应为图块） |
| 多义词误译 | 4 | `front line` → **方面军**前线（应为前线） |
| 编码名误译 | 1 | `af-ZA` → 阿非利加大陆（应为南非语） |

全部写入 `glossary/reference_overrides.json` 的 ui 组，重建后生效；词典条目数不变（72,596）。

### 保留与待裁

- **想定（793）与剧本（499）**两种译法并存，属译名取舍，待人工统一，本次未动；
- 仍有 **598 组**大小写变体是同义异译（多为可接受同义词，如"胜利点/胜利点数"的剩余项），未强行统一。

### 验证

| 项 | 结果 |
|---|---|
| 词典 | 72,596 条 |
| 片段键 / 国籍守卫 | 通过 |
| checksums | 26/26 |
| 字体 | 2,416 字形，缺字 0 |
| 发布 | 安装目录 1.7.3，6 个文件，校验通过 |

---

## v1.7.2 — 2026-11-01

**主题：把"一句话污染全军"的缺陷挡在构建阶段。**

### 背景

有玩家反馈"北线全都是罗马尼亚步兵师"。核查结论：不是逐词翻错，而是**兵种后缀是全局共用字符串**——
`Infantry Division` 一旦被译成"罗马尼亚步兵师"，所有用它拼名的部队会同时变成罗马尼亚步兵师；
缩写与全称走同一个键，所以两处一起中招。项目在 v1.3.0 踩过同源的"保加利亚步兵师"，这次把它固化成守卫。

当前 v1.7.1 词典核查：`Infantry Division` → 步兵师、`Rifle Division` → 步兵师；
只有 `Rum. Infantry Division` → 罗马尼亚步兵师（10 条 OB 行，Nation 全为 4）。

### 新增守卫

`mod/finalize.py` 在写 checksums 之前先跑两道守卫（顺序提前，拒绝时不留半成品）：

1. **片段键守卫**（沿袭）：纯数字 / 序数 / 罗马数字不得进词典；
2. **国籍守卫**（新增）：键名不含国籍记号、以兵种词结尾（Division/Brigade/Regiment/Battalion/Corps/Army/Company/Battery/Flotilla/Detachment/Group），
   而译文里出现国名（罗马尼亚/匈牙利/意大利/芬兰/保加利亚/斯洛伐克/克罗地亚/南斯拉夫/西班牙/德国/苏联）→ **拒绝构建**，并打印命中条目。

### 验证

| 项 | 结果 |
|---|---|
| 当前词典（72,596 条）跑国籍守卫 | 通过，0 误报 |
| 人为把 `Infantry Division` 改成"罗马尼亚步兵师" | 拒绝构建，退出码 1，checksums 未写入 |
| 片段键守卫 | 通过 |

译文零改动。

---

## v1.7.1 — 2026-11-01

**主题：版本戳统一（以当前内容为基线）。**

### 背景

v1.6.2–v1.6.5 连续提交时，`VERSION` 与 `payload/package.json` 的 `mod_version` 一直停在 `1.6.1`：
启动器标题显示 1.6.1，内容却已经是 1.6.5。版本戳链路（VERSION → package.json → 启动器标题）断在源头。

### 处置

- 以 **v1.6.5 的内容为基线**，统一版本号为 **1.7.1**（1.7.0 未单独发布）；
- `VERSION`、`payload/package.json`、本日志、git tag 四处一致；
- 重新生成 `payload/checksums.json`（26 个文件全通过），片段键守卫通过；
- 删除误提交的 `.github/workflows/python-package-conda.yml`（GitHub 模板，与本项目无关）；
- **译文零改动**：词典仍为 72,596 条，与 v1.6.5 完全一致。

### 验证

| 项 | 结果 |
|---|---|
| mod_version | 1.7.1 |
| 词典条目 | 72,596 |
| checksums | 26/26 |
| 片段键守卫 | OK |

启动器标题从本版起显示「WitE2 中文版 v1.7.1」。

### 启动器署名与正版校验（同版追加）

启动器窗口下方新增三行固定文字：

    中文汉化 Mod 制作人：Pig9013 · DeepSeek-V4.1-Flash1017
    仅供交流，严禁商用
    不含游戏本体，仅支持正版游戏

同时新增**正版校验**：未经登记的游戏主程序（哈希不在 compat.json 中）会被拒绝启动，除非同时满足
①游戏目录附近存在 Steam 清单 appmanifest_1775550.acf，②Steam 客户端正在运行。
已登记构建（正常 Steam 正版）不受影响，直接放行。

---

## v1.6.5 — 2026-11-01

**主题：修复地图黑格；EXE 界面字符串补齐收尾。**

### 事故与修复

v1.6.4 把 EXE 里约 1,600 条界面字符串补译，其中混进了**地形/天气/美术的枚举名**：

| 原词 | 误译 | 后果 |
|---|---|---|
| CLEAR | 晴朗 | |
| FOREST | 森林 | |
| SWAMP | 沼泽 | 引擎按名字查图块贴图失败 |
| WATER | 水域 | → 地图大面积六角格变黑 |
| ART / TILE / HEX / TERRAIN | 美术 / 图块 / 六角格 / 地形 | |

**处置**：82 条地形/美术/渲染类枚举词移出词典（进 master_drops.json），恢复英文原值；
并从 reference_overrides.json 删除，防止重建时被加回。

**规则**：全大写、无空格、含义是地形/天气/美术/渲染/图块 → 一律不译。已写入 skill。

### EXE 字符串补齐（v1.6.2–v1.6.4）

| 轮次 | 内容 | 条数 |
|---|---|---|
| 第一轮 | 界面单词与短语（Disband/Freight/Leader/manpower…） | 859 |
| 第二轮 | 复用既有译法 318 + 格式串 118 | 436 |
| 第三轮 | 七分块并行翻译 2,214 条，采纳 1,587 | 1,587 |

EXE 字符串缺失：**4,028 → 1,166**（其余为内部标识符与枚举，按规则不译）。

### 发布纪律（v1.6.1 起）

- 新增 `mod/publish.py`：把 payload/exe/dll 同步到实际运行的安装目录并校验 checksums；
- 新增 `VERSION` → `package.json` 的 `mod_version` → 启动器标题，一眼看出跑的是哪版。

起因：本机同时存在仓库与安装目录两份 mod，安装目录的 payload 停在 10-28，
10-28 之后的所有修改都没进游戏。

---

## v1.6.0 — 2026-11-01

**主题：全量清查收官。**

### 本版规模

| 项 | 数字 |
|---|---|
| 词典条目 | 69,807 |
| 字体字形 | 2,407（缺字 0） |
| 场景 CSV 结构校验 | 188 个全部通过 |
| 缺陷类型（可自动判定） | 28 类，全部归零或定性 |
| 被截断的单位战史重译 | 90 条 |
| 地名订正 | 699 条 |

### 90 条被截断的单位战史

同一类问题的两种形态：

1. **只剩致谢行**（38 条）：原文数百字，译文只有「约翰·汤姆林森提供」；
2. **只剩末句**（52 条）：原文上千字，译文只有「该师荣获红旗勋章。」

全部人工重译，覆盖苏联各坦克师、机械化师、步兵师与德军装甲师战史。

### 结构修复（终结重复劳动）

词典由多层数据叠加，后层覆盖前层，此前同一词条要改三四次。现在新增：

- glossary/master_overrides.json——构建时最后套用的统一覆盖层（1,477 条定译）；
- glossary/master_drops.json——技术性字符串丢弃层（59 条语言代码/编码名）。

### 新文档

- docs/全量问题清查.md——28 类缺陷的判定方法、命中数、根因、状态
- docs/术语与番号总表.md（+XLSX，224 条，带编号/来源/语料验证）
- docs/权威对照表.md（+XLSX）
- docs/仆从国番号对照表.md（97 条，七国语言）

---

## v1.4.5 — 2026-11-01

**主题：给地名找权威底本。**

### 数据源

| 来源 | 规模 | 用途 |
|---|---|---|
| GeoNames `cities500` | 236,857 条城镇（含经纬度、国家、别名） | 英文名 → 地点定位、同名消歧（按邻近地点的国家投票） |
| GeoNames `alternateNamesV2` | 787 MB 别名库 | 中文名——**实测不可用**：慕尼黑被记成「邱家垭」、罗斯托克成「建设」，欧洲城镇的中文名污染严重 |
| 维基百科跨语言链接（en→zh） | 1,739 条命中 | 地名标准中文名，OpenCC 转简体 |

### 成果

- **599 条地名订正**：维基百科 334 + 265，另加 22 条我按标准译名直接改的（勒热夫、维亚济马、博布鲁伊斯克等）。
- **64 条「未翻译」地名**（译文=英文原名）全部补上，如 Erfurt 埃尔福特、Verdun 凡尔登、Aleppo 阿勒颇。
- 关键错误示例：

| 英文 | 旧译 | 现译 |
|---|---|---|
| Rzhev | 鲁热瓦 | **勒热夫** |
| Bobruisk | 鲍里索夫（那是 Borisov！） | **博布鲁伊斯克** |
| Gzhatsk | 日托奇斯克 | **格扎茨克** |
| Arkhangelsk | 阿纳帕戈尔斯克 | **阿尔汉格尔斯克** |
| Gdynia | 格但斯克（那是 Gdańsk） | **格丁尼亚** |
| Trieste | 特里斯特 | **的里雅斯特** |

### 顺带发现的国名缩写错误

`Bul.`（保加利亚）曾被当成布良斯克：Bul. Army → 布良斯克集团军。Pol.（波兰）→ 波军或直接丢失。
已按规则重译 104 条 + 802 格。

### 字体

新地名带来 20 个缺字。原补字流程只从 Arial/EBrima/Malgun 取字，补不了汉字；
改用 DengXian（Deng.ttf，unitsPerEm 2048，与底字体一致），缺字归零（2,379 字形）。
## v1.4.4 — 2026-11-01

**主题：清译文里的「机器痕迹」——模型自述、内部占位符、叠字。**

### 三类脏数据

| 类型 | 例子 | 处理 |
|---|---|---|
| 模型自述 | 「瓦尔纳çe  注意：此处…应该是“瓦尔纳”」 | 取模型最后给出的答案；无答案则截断标记前的完整中文 |
| 内部占位符 | `装甲四型改@@车`、`<@PH1@@` | 一律删除 `@`/`@@PHn@@` 残渣 |
| 叠字 | 「第44集团军军」「突尼斯空军军」 | 合并为「军」 |

共清理 1,272 条 jsonl + 1,299 格 CSV + 词表 CSV。

### 保守规则（避免把好东西也删了）

第一版规则太野，把 `Army Group B`→「集团军群」、`Max AC`→「最大」、`Air Recon Value +`→「空侦价值」
这类**有名堂的拉丁/符号**也删了。已回滚重做，现行规则：

- 只删**小写**拉丁残片（`奥波莱ń`、`卡扎内什ti`），不动大写缩写（B、II、AC、AOGs）、符号（+ - %）、罗马数字；
- 解释标记截断要求标记前是 ≥2 字的完整中文，且不以「但/并且/以及/所以」结尾；
- 末段若是括号注释，退回首段。

### 结果

词典 69,736 条；假名/西里尔 0；`@` 占位符 0；叠字 0。
## v1.4.3 — 2026-11-01

**主题：专名不逐字直译。**

用户指出：`3 Gennaio` 这种按纪念日命名的番号，直译成「1月3日」反而看不懂——
就像 China 不能译成 center country。判据只有一条：**它是不是专有名词**。

### 改动

| 原文 | 旧译 | 现译 | 说明 |
|---|---|---|---|
| 3rd Gennaio / 23rd Marzo | 1月3日 / 3月23日 | **3 Gennaio / 23 Marzo** | 意大利黑衫军军名按纪念日命名，保留原文 |
| 1st Sep. / 507th Sep. / 442nd Nisei Sep. | 9月1日 / 第507步兵师 / 442师 | **第1独立 / 第507独立 / 日裔第442独立** | Sep. = Separate，不是 September；旧译还凭空补了「步兵师」 |
| Waren / Siegen | 物资 / 胜利 | **瓦伦 / 锡根** | 德语城镇名恰好也是常用词 |
| Agri / Aguilas / Airasca | 农业区 / 鹰群 / 空袭中 | **阿勒 / 阿吉拉斯 / 艾拉斯卡** | 地名按字面义译就失去地名功能 |
| Allier / Alle / Gave de Pau | 盟军 / 所有 / 帕乌战役 | **阿列河 / 阿勒 / 加沃德波** | 法国河流与地名 |

合计修订 20 条番号 + 12 条地名；全部登记在 `glossary/reference_overrides.json`，带出处。

### 文档

- `docs/术语与番号总表.md` 新增「七、专名不逐字直译」（T-220~T-224），把这条规则连同反例固化下来。
## v1.4.2 — 2026-11-01

**主题：给仆从国补文献层，并用文献回头校准译文。**

### 新增文献（已转成可检索文本）

- Hurri J. Finnish TO&E 1941–1944: from divisions to platoons, rev. 0.83, 2002（31 页，英文＋芬兰语术语）
- Falk V A. Of Fire, Iron and Blood, Vol. 1: A Short History of the Royal Hungarian Honvéd Army in the Second World War（219 页，英文）
- US War Department. Order of Battle of the Italian Army, 1943（322 页，含意大利语番号）
- Vojenská história 1/2007（斯洛伐克军事史季刊，181 页，斯洛伐克文）

罗马尼亚两份来源（rft.forter.ro 502、biblioteca-digitala.ro 403）下载失败，列入待补清单。

### 据文献校准

| 原文 | 旧译 | 现译 | 依据 |
|---|---|---|---|
| Hun. Light Division | 匈牙利轻型师 | 匈牙利轻装师 | 轻装师是编制概念，与坦克「轻型」无关 |
| Ital. Alpina Division | 意大利阿尔卑斯师 | 意大利阿尔卑斯山地师 | Alpini=阿尔卑斯山地兵 |
| 仆从国番号语序 | 第3罗马尼亚集团军 | 罗马尼亚第3集团军 | 汉语国名前置，202 条 |
| 3 Gennaio | 3月21日 | 1月3日 | 意大利黑衫军师按纪念日命名 |

### 文档

- docs/仆从国番号对照表.md 扩到 105 条，新增「文献依据」与「本轮据此校准的条目」两节。
## v1.4.1 — 2026-11-01

**主题：仆从国番号，以及给术语表加「编号 + 来源 + 语料验证」三列。**

### 仆从国（罗 / 匈 / 意 / 芬 / 斯洛伐克 / 克罗地亚 / 西班牙）

- 语序：中文写「罗马尼亚第3集团军」，不写「第3罗马尼亚集团军」。**202 条**改为国名前置
  （integration/fix_ally_designations.py，同时改 jsonl、unit_names_en_zh.csv、translation.csv）。
- 专名：Pasubio 帕苏比奥、Torino 都灵、Tridentina 特里登蒂纳、Principe Amedeo 阿梅代奥亲王、
  Sforzesca 斯福尔扎、Cosseria 科塞里亚、Ravenna 拉文纳、Cuneense 库内奥、Julia 朱利亚。
- 按日期命名的意大利黑衫军师：23 Marzo→3月23日、3 Gennaio→**1月3日**（旧译「3月21日」错）、
  21 Aprile→4月21日、28 Ottobre→10月28日。
- 新增 docs/仆从国番号对照表.md（97 条，编号 P-xxx）：七国语言建制词、师名、日期命名师、语序规则。

### 术语表升级

- docs/术语与番号总表.md 与 docs/权威对照表.md 每条加**编号**（T-xxx / R-xxx）、
  **来源**、**语料验证次数**（该中文在本机 2,300 万字语料里的出现次数；0 = 仅文献/规则依据）。
- 新增 docs/*.xlsx 导出（integration/export_tables_xlsx.py），按文档小节分工作表，便于作发布附件。

---

## v1.4.0 — 2026-11-01

**主题：把「凭规则」升级成「有文献」——建语料库，用出版译本反查番号与地名。**

### 语料库

新增 `integration/corpus/`：探测 → 抽取 → OCR → 统计 → 出表，全在本机跑。

- 探测本机 1,209 份 PDF（D:\书、D:\兵棋）：文字版 522、扫描件 608、混合 77。
- 文字版抽成逐页文本（保留页码，可回引）；扫描件用本机 Tesseract（chi_sim+eng）OCR，
  页内已有文字层的不重复 OCR。
- 已抽取/OCR 157 份文本、约 2,200 万字，含 WitE/WitE2 中文手册、
  OCS/SCS/BCS 规则书中文版、《泥足巨人》《东线》《焦土》《斯大林格勒三部曲》等。

### 文献核对

- 从《泥足巨人》中译本（格兰茨）附录「缩写语表」OCR 出 **91 条**苏军缩写对照
  （原语缩写—英文—译本中文），存 `docs/reference/abbr_glantz.tsv`。
  其中 PVOD 防空师、PVOB 防空旅、PVOC 防空军、FAD,PVO 防空歼击航空兵师、
  FAR,PVO 防空歼击航空兵团——**「防空」作前缀**的构造由此得到出版译本佐证，
  与「防空第6歼击航空军」一致。
- 语料统计（`integration/corpus/count_usage.py`）给出用法分布：
  航空军 56 / 航空兵军 1、航空团 22 / 航空兵团 19、集团军群 927、方面军 1,503。
  正式出版物与 WitE2 官方中文手册在「近卫第 N」与「第 N 近卫」上并不统一
  （焦土、斯大林格勒用前者；东线两式混用；游戏手册偏后者），本 Mod 取前者并在
  `docs/权威对照表.md` 里写明依据。

### 据此订正

- 地名：`Kuban` 库班（旧「克巴诺半岛」）、`Velikie Luki` 大卢基（旧「维捷布斯克」，
  与 Vitebsk 混淆）、`Fortress Velikie Luki` 大卢基要塞、`Velikie Luki Falls` 大卢基陷落、
  `Velikye Luki Garrison Corps HQ` 大卢基守备军司令部。
- 界面词：`Theatre Box / Theater Box` 战区框（旧「战区框选/战区面板」）。
- **地名冲突订正 37 条**：把「两个不同地名共用一个中文」的条目按标准译名拆开，
  例如 Kuybyshev 库尔斯克→**古比雪夫**、Stalinogorsk 斯大林格勒→**斯大林诺戈尔斯克**、
  Zhitomir 扎波罗热→**日托米尔**、Mga 盟军→**姆加**、Kalach 卡拉萨克→**卡拉奇**、
  Campania/Champagne/Csap 都译成「战役」→**坎帕尼亚/香槟/乔普**、
  Novorossiysk 诺沃罗西斯克→**新罗西斯克**、Novocherkassk 也译成诺沃罗西斯克→**新切尔卡斯克**。
- **字距拆开的地名键 55 条**（`M o s c o w`、`C o t e n t i n` 这种）：折叠空格后若已有同名键则沿用其译文；
  其余逐条订正——Cotentin「诺曼底登陆」→**科唐坦半岛**、Zealand「新西兰」→**西兰岛**、
  Westphalia「西里西亚」→**威斯特法伦**、Connaught「康纳ught」→**康诺特**、
  Munster「明斯特」→**芒斯特**（爱尔兰四省之一）。见 `integration/fix_place_spaced.py`。
- **假名/西里尔残留 273 条**：早期模型音译时把原文词尾留在中文里（`根欣ン`、`巴德伊舍ль`、
  `斯维尔德洛夫ск`），还有一条把「我没有提供…请使用…」的模型回复整段写进了译文。
  已按「剥除非中文字符 + 逐条重写」清完，字典里该类字符归零。见 `integration/fix_foreign_garbage.py`。
- **坐标验证**：对有争议的地名，用 Locations.csv 的 X/Y 找最近城镇反查真身，据此再纠 3 条——
  `Coo` 爱琴海科斯岛（旧译「库尔斯克」）、`Ana` 伊拉克阿纳（旧译「安娜」）、`Pec` 科索沃佩奇。
  验证表见 `docs/权威对照表.md` 第四节。
- 这些覆盖项集中登记在 `glossary/reference_overrides.json`，每条带出处；
  由 `integration/apply_reference_overrides.py` 写回 jsonl 与场景 CSV。

### 全量复检（按类别）

| 类别 | 检查办法 | 处理 |
|---|---|---|
| 装备名 2,887 条 | Howitzer/AT-Rifle/Field Gun/Flak 的类型词、口径单位 | 改 72 条 + 1,313 格：Haubitze 误作「加农炮/迫击炮」全部归位「榴弹炮」，Field Gun 统一「野战炮」，8.8cm 换算 88毫米 |
| 地名 5,711 条 | 译文混入拉丁字母/假名/西里尔、模型解释文字 | 158 条含拉丁残渣 → **0**；273 条含假名/西里尔 → **0** |
| 模型自述 459 条 | 译文里写出「注：…」「没有提供…」「正确译文如下：…」 | → **7**（其余为「目标区域」等正常词）；jsonl 666 处、CSV 190 格 |
| 番号序数 | 逐条比对原文数字与译文「第N」（含罗马数字） | 约 7 万条，**0 处真实错位** |
| 缩写 | 与《泥足巨人》附录 91 条、官方中译对照 | 见 `docs/术语与番号总表.md` |
| 地名冲突 | 同一中文对应多个地名 | 109 组，逐条拆分（含坐标验证） |

### 新增文档

- `docs/术语与番号总表.md`：俄/德/英/中四语对照（建制层级、苏军缩写、德军缩写、装备家族、界面词）。
- `docs/权威对照表.md`：文献附录 + 语料统计 + 已改动条目 + 坐标验证 + 存疑项。
- `docs/reference/abbr_glantz.tsv`：91 条苏军缩写对照（OCR 自纸本第 19–23 页）。

---

## v1.3.0 — 2026-10-31

**主题：番号缩写回到俄文/德文原语重译，并把「片段键」从源头堵死。**

### 根因（用户指出的 6 иак ПВО）

游戏里的部队番号是**英文转写的俄文/德文缩写**，早期流水线按英语语感翻译，于是：

| 原文 | 真义 | 旧译 | 现译 |
|---|---|---|---|
| 6 IAK PVO | 6-й истребительный авиационный корпус ПВО | 6 IAK PVO防空军 / 8独立航空兵防空师 | 防空第6歼击航空军 |
| 101st RVGK | 101-й гаубичный артполк РВГК | 第101近卫步兵师 | 最高统帅部预备队第101榴弹炮团 |
| 1 AOK | Armeeoberkommando 1 | 第1方面军群 | 第1集团军司令部 |
| 2 PAOK | Panzerarmeeoberkommando 2 | 2 帕奥克军 | 第2装甲集团军司令部 |
| FBD 1 | Feldeisenbahn-… 1 | 第1快速反应旅 | 第1野战铁道局 |
| 5th O.T. | Organisation Todt | 第五摩托化步兵师 | 托特组织第5建筑营 |
| 11 IAP-ChF | 11-й иап ВВС ЧФ | 第11歼击航空团（丢舰队） | 黑海舰队第11歼击航空团 |

还有两类同源问题：

- **编制表 OBs 的 Suffix 是全局共用字符串**。一处译错会污染所有拼装出来的番号：
  `Infantry Division` 曾译成「保加利亚步兵师」、`Rifle Division` 同样、`Tank Brigade` 译成「英军坦克旅」、
  `Sep.`（=Separate）译成「九月」、`Werfer`（火箭炮）译成「迫击炮」、`GD` 译成「步兵师」、`HG` 译成「高地」。
- **片段键（1st/2nd/41/XXIV）**：v1.2.1 只清了成品词典，源 jsonl 与场景 CSV 没动，重新构建就复发（这次一度又冒到 1,616 条）。

### 改动

- 新增 `glossary/designations.py`：术语库 + 确定性规则。每条术语带**俄文/德文全称**（иак = истребительный авиационный корпус；AOK = Armeeoberkommando），并固化 8 条译名规则。
- 新增 `integration/retranslate_designations.py`、`fix_ob_suffixes.py`、`fix_scenario_names.py`、`fix_garbage.py`、`export_termbase.py`。
- 修订单位 / 航空队 / 航校番号：**2,702 个不同原文**（跨 13 个剧本约 1.2 万格），其中舰队后缀 52 例、PVO 前缀 14 例、近卫语序 3,865 格、德军司令部 48 例。
- 编制表（OBs）逐行重校：**308 个名称、333 个编制名**。
- 片段键改为**在源头清除**（`unit.zh.jsonl`、`Units.zh.csv`、`OBs.zh.csv`、`UnitRenames.zh.csv`），`finalize.py` 守卫通过。
- 修掉 25 处乱码残渣（U+FFFD、混入的阿拉伯/泰/韩/埃塞俄比亚字母，如「转隶航空队至预备��态」「迪亚뎀」）。
- 新增 `docs/番号与缩写术语表.md`（由代码生成，含原语对照与易混表）。
- 删除 `payload/overlay/Dat/Info/groupInfo.csv`：与游戏原版字节相同的历史残留，会使 `build_maps.py` 的字符集收集崩溃。

### 结果

- 词典 69,764 条；字体 cmap 缺字 0；checksums 26 文件；188 个场景 CSV 的行数/列数/表头/BOM 与原始导出逐项一致。
- 残留：拉丁缩写仍出现在**百科正文**的括注里（如「（RVGK）」），属叙述需要，不删。

---

## v1.2.2 — 2026-10-28

**主题：修一个打包错误，补一份百科文档。**

### 修复

- `payload/overlay/Dat/Info/deviceInfo.csv` 从 B0015 起被错误地写成了 unitInfo 的副本（1,168 行、表头也不对；游戏原版只有 4 行）。已换回游戏原版字节，避免覆盖 runtime 里的 deviceInfo。
- 该文件不在实机显示路径上，所以不影响当前游戏内文字；但它会随包分发，属数据错误，必须修。

### 新增

- `docs/百科中文版_v1.0.md` 与 `.docx`：把 1,171 条已定稿中文正文导出为游戏外阅读版（单位 1,163、将领 2、地面 2、编组 2、航空队 1、飞机 1），条目名保留英文原名。原因是引擎的百科窗口无法显示中文正文（UTF-8/GBK 两种代码页方案实机均失败）。

---

## v1.2.1 — 2026-10-28

**主题：修回「第n / 第第」。**

### 根因

v1.2.0 为了不丢 v1.1.0 的词条，把仓库旧词典（70,866 条）里 3,405 条「工作线没有」的条目合并了进来。旧词典里还留着三类**片段键**：

- 16 个纯数字键（1、2、…、8、14、39–45 → 「第N」）；
- 1,507 个序数键（1st、2nd、…、999th → 「第N」）；
- 101 个罗马数字键（IV、XXIV、XXXXVI → 「第N」）。

钩子是整串精确匹配，表格里任何一格如果正好是「41」「1st」「XXIV」，就会被替换成「第41」「第1」「第24」；表格自身再带「第」时就成了「第第41」。

### 修复

- 删除上述 **1,624** 个片段键（含被 v1.1.0 带回来的 16 个数字键），词典 **72,260 → 70,636**。
- 删除清单留档：mod/_ops/.../B0025_purge/dropped_keys.json。
- 重新生成 translations.bin 与 checksums.json，27/27 通过。

### 影响

- 表格数字列、年份列、番号列恢复原样，不再出现「第n」「第第」。
- 之外的行为与 v1.2.0 完全一致。

### 教训

片段键（纯数字、序数、罗马数字、纯符号）一律不得进词典；这类键只能整串匹配真实文本，不能做「词根」。后续每次合并/重建词典都要跑一次这项检查。

---

## v1.2.0 — 2026-10-28

**主题：把机翻垃圾清干净。**

这是 2026-10-27 全天工程的收口版本。下面按「删了什么、改了什么、加了什么、还剩什么」四块写，数字都能从产物复算。

### 删了什么

| 对象 | 数量 | 例子 |
|:--|--:|:--|
| 提示词泄漏/元话语值 | 210 条 | 「切换临时港口_hex标记保留原意…」「_timofei_ 注意…」 |
| 假名/西里尔/其他文字混入 | 3,638 格 | 根欣ン、布伦н、丘克وف、新阿赫特尔스크 |
| 汉字夹拉丁残尾 | 652 格 | 吕贝ben、卡萨比亚nda、马洛阿赫瓦尔angel斯克 |
| 超长/复读机 | 42 格 | 约恩苏MemoryWarning…、特尔西娅iVarOHQVAR… |
| 地图机翻垃圾 | 2,784 格 | 每个剧本 233 格；回退英文 + 24 格改「伦巴第/皮萨」 |
| 同音异地错名 | 50 组 | Stolp↛施特拉尔松德、Cherbourg↛夏尔勒罗瓦、Kuybyshev↛库尔斯克 |
| 数字/序数/罗马片段键 | 1,624 个 | 见 v1.2.1 |

### 改了什么

- **人名 559 格**：Model→莫德尔、Student→施图登特、Major→马约尔、Berlin→贝林、Kaempfe→克姆普费、Bittrich→比特里希、Geloso→杰洛索、Utili→乌蒂利、Orosz→奥罗什 等「按词义翻」的姓氏；只在 Leaders.csv 的 Name/FirstName 列改，避免误伤 UI 同形词。
- **地名 3,987 格**：Neuenburg→诺伊恩堡、Stolp→斯武普斯克、Cashel→卡舍尔、Cherbourg→瑟堡、Gdynia→格丁尼亚、Grudziadz→格鲁琼兹、Kuybyshev→古比雪夫、Zhitomir→日托米尔、Oban→奥本、Trondheim→特隆赫姆 等。
- **地图标签 121 个英文 → 0**：Erfurt→埃尔福特、Brest Litovsk→布列斯特-立托夫斯克、Yoshkar-Ola→约什卡尔奥拉、Tyrrhenian Sea→第勒尼安海、Lofoten Islands→罗弗敦群岛 等。
- **百科链接文字 677 → 890**（37.5%）：编制语法、复数/拼写变体、已批准地名；专名不猜，剩 846 条无证据的留英文。
- **正文**：1,175/1,180 条已译（99.6%）；r500、r1029、67 条书目已按原文修复。

### 加了什么

- 词典合并 v1.1.0 的 3,405 条有效条目（避免老用户丢词条），删除 210 条垃圾，总数 72,260（v1.2.1 再清片段键后 70,636）。
- payload/package.json 写入 mod_version / mod_date。
- README 与更新日志补「百科正文仍英文、.scn 未重建」的已知限制。

### 还没做

- **百科正文仍是英文**：引擎按单字节渲染，UTF-8 与 GBK 两种代码页方案实机测试均失败（乱码 + 闪退），继续需要调试器级改动。
- **.scn 未重建**：单位悬停、事件、回合摘要仍是英文，需要用编辑器导入场景 CSV。
- 人名/地名未逐条对《世界人名翻译大辞典》核；按项目裁定，核不出的保留英文。
- 链接层仍有 846 条专名未译。

---

## v1.1.0 — 2026-10-25

**主题：游戏打补丁后，汉化不再「整体报废」。**

### 新增

- payload/compat.json：已实测可通过特征码接入的游戏构建白名单（SHA-256 + 版本号 + 备注）。**未登记构建也会尝试接入**，不再一票否决。
- mod_version / mod_date 写入 payload/package.json；启动器窗口标题显示「WitE2 中文版 v1.1.0」，日志首行记录汉化版本。
- logs/native.log 记录接入结果与实际地址：READY: hooked N call site(s); lookup at text+0x... 或 FAILED: localization lookup not found in .text (build changed)。这条日志就是「这个游戏版本到底行不行」的唯一判据。
- 《钢铁炼狱》官方手册中文版 v1.0（110 页，文本可选中/复制）作为 **Release 附件**发布，不属于 Mod 本体。

### 变更

- **启动器不再因版本哈希不符拒绝启动。** 旧版会弹「当前支持游戏版本 1.05.02；游戏已更新或文件不匹配，已停止启动」并退出，这是「更新后汉化打不开」的直接原因。
- **接入失败不再终止游戏。** 旧版握手失败会直接结束游戏进程；现在只弹一次提示，游戏以英文继续运行，补丁与存档不受影响。
- **游戏更新后私有 runtime 自动增量同步。** 只复制变化的文件，Dat/Save 原样保留，不再要求手工删除重建。
- **文本钩子不再写死内存地址。** 旧版绑定三个固定 RVA（0x456EF0 查表函数、0x43A36F / 0x43A861 调用点）。现在按函数头特征码 8B 54 24 04 81 EC FC 0A 00 00 在 .text 中定位，再反查所有指向它的 E8 rel32 调用点；若函数头出现多个候选，取**被调用点引用最多**的那个（避免栈帧相同的其它函数误判）。
- 等待游戏完成代码解密的方式：旧版轮询固定地址 0x456EF0，现在改为在内存中按特征码等待（最多 30 秒）；DLL 内部另有一次 20 秒重试，覆盖启动早期的解密与重定位。
- 错误文案不再写死版本号，改为显示实际 FileVersion 与 SHA-256。

### 兼容性对照

| 游戏更新类型 | v1.0.x | v1.1.0 |
|:--|:--|:--|
| 纯数据/资源补丁 | 无法启动 | 中文正常 |
| 小版本（EXE 重编，函数未重写） | 无法启动 | 中文正常（多数情况） |
| 小版本但函数被重写 | 无法启动 | 英文可玩 + 一次提示 |
| 大版本 / 编译器升级 | 无法启动 | 英文可玩 + 一次提示 |

### 已知限制

- 游戏 .text 在磁盘上是 SteamStub 加密的（熵 8.00，入口在 .bind 段），**无法离线判断**新构建能否挂钩；只能以运行时的 native.log 为准。
- 若官方重写该查表函数，特征码会失配，钩子安静放弃（英文运行，不崩溃），需要一次适配。

### 验证

- 钩子离线单测：诱饵签名被跳过、2 个真实调用点全部挂钩、1 万次 thiscall 往返无栈失衡、无签名镜像被拒、重复挂钩被拒。
- 启动器：csc 编译通过；--verify 25 个文件通过；沙盒验证「未登记构建照常准备」与「版本变化增量同步只更新变化文件、保留存档」。
- 实机接入由用户执行；工程侧不启动游戏。

---

## v1.0.1 — 2026-10-25（旧标签 v2026.10.25）

- 修复：payload 下的 txt/csv/json 被 Git 换行转换（CRLF→LF），与 checksums.json 不符，启动器报「汉化包文件缺失或损坏」。.gitattributes 对 mod/payload/** 设 -text，按字节存储。
- 启动器：新增 --where，把游戏路径解析结果写进日志；找不到游戏时弹窗手选目录，改在 STA 线程弹出。
- README：补充上述校验失败的说明。

## v1.0.0 — 2026-10-25

- 首个可运行版本：启动器 + 私有 runtime + 原生文本钩子 + 词典/字体/overlay + checksums + 场景 CSV 译文。
