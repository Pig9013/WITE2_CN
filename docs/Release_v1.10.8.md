# Release v1.10.8（2026-11-22）

## 这次修好了什么

玩家反馈（v1.10.8 前）：部队详情 →「补给详情」里两个列头看不懂——`FrRec` 显示「自由日计数」、`FrLost` 显示「损失俘虏」；师详情 →「武器装备」里 `RGE`、`vMAN`、`vARM` 三条全是英文。用户要求对部队详情尤其是补给详情的 UI 信息、表头、缩写做一次有针对性的全面复查——本版照做，共改 **97 条词典键 + 1 条地址特化**。

### 一、玩家点名的五条

| 位置 | 原串 | 旧译 | 新译 |
|:--|:--|:--|:--|
| 补给详情 | `FrRec` | 自由日计数 | **实收货运** |
| 补给详情 | `FrLost` | 损失俘虏 | **损失货运** |
| 武器装备 | `RGE` | （无条目，显示英文） | **射程** |
| 武器装备 | `vMAN` | （无条目，显示英文） | **软攻** |
| 武器装备 | `vARM` | （无条目，显示英文） | **硬攻** |

手册 37.12.2 原文：`FrRec` = *freight received, in one ton increments*、`FrLost` = *freight lost in transit*；37.6：`RGE` = *max range at which it can be used*、`vMAN` / `vARM` = *combat effectiveness against manpower / armour*。旧译的「自由」「俘虏」与原文无关。

### 二、RGE / vMAN / vARM 为什么一直是英文

不是漏翻，是**从未进入候选**：`integration/build_ui_missing.py:38-52` 的收词条件只收「3–80 字符，且含空格 / 冒号 / 问号 / 撇号，或首字母大写且含小写」的串。`RGE` 全大写无空格、`vMAN` / `vARM` 首字母小写，三条全被过滤；`ACC` / `AMMO` / `MP` 有中文只是因为别处（`ui_extra` 等）碰巧收过。本轮把三个窗口的 15 个缩写全对了一遍，除上述三条外其余已有译文且正确。

### 三、补给详情窗（17 条）

`UNIT SUPPLY DETAIL`→部队补给详情、`In Unit`→部队现有、`Attrition`=消耗→损耗、`Required`=所需→需求、`Used`=使用中→已用、`Received`=收到→实收、`VehRec`=车辆接收数→实收车辆、`vehicles from pool`→车辆池拨给、`no freight`→无货运、`no manpower`→无人力、`replacements`=补充单位→补充兵员、`supplies consumed`→已消耗补给、`tons`=吨数→吨、`lbs`（缺条）→磅、`admin failures`→行政检定失败。

`Range` 在本窗是「到补给站的六角格距离」，但它同时是全局键（另 9 处是武器射程），所以只在 `0x5C06A0` 这一个字面量上走地址特化层（`glossary/addr_overrides.json` 新增 `0x5C18A0` → 距离）。

### 四、装备 / 装备详情窗（33 条）

`Front Armor`=装甲方面军→正面装甲、`Top Armor`=顶级装甲→顶部装甲、`Side Armor:   %d`=侧装甲→侧面装甲、`First/Last Year·Month`=第一年 / 去年 / 上月→起始年·月 / 终止年·月（含 `:  %d` 双空格变体）、`Size:`=(大小→规模:、`Load Cost`=载入费用→装载成本、`Build Cost: %d`=建造花费→建造成本、`Ammo Use:`=弹药使用→弹药消耗:、`Men`=人员→人数。冒号与空格数按原串保留，否则标签列会错位。

### 五、部队详情主窗（44 条）

`Elements`=单位元素→分队、`Organic Support`=内置支援→建制支援、`Construction Value`=建造价值→构筑值、`Ammo/Need` 等五条「弹药需求」→弹药/需求、`In Supply`=有补给→补给正常、`Beach/Air Supply`→滩头/空运补给、`Go to HHQ`=前往总部司令部→前往上级司令部、`DEMOTORIZE UNIT`=单位→取消摩托化、`CONVERT UNIT (/3)`=转换部队（/3）→拆分部队 (/3)、`Set formation counter color.`=设置队形计数器颜色。→设置编队算子颜色。、`4 - V.High Priority`=4 - 高优先级（与 3 号撞名）→4 - 极高优先级；指挥官技能 tooltip（169 字符）此前整条缺译，补齐并保留 `~` 换行标记。

### 六、连带订正

`SU LOST (%d)`=支援单位损失→苏军损失（与同块 `AX LOST (%d)`=轴心损失配对，SU = Soviet）、`AXIS POINTS`=轴心国点数→轴心得分（与 `SOVIET POINTS`=苏联得分 对齐）。

## 这次变了什么

- `glossary/reference_overrides.json`（ui 组）：97 条改译，其中 12 条为此前词典完全没有、界面显示英文的键；5 条原在 terms 组的同名词（`Front Armor:`、`First Month:`、`Last Year:`、`Last Month:`、`Ammo Use:`）迁入 ui 组。
- `glossary/addr_overrides.json`：新增 `0x5C18A0` → 距离（补给站表的 `Range`），共 28 条。
- 词典 74,513 条（文本 74,501 + 12 条地址键），比 v1.10.7 多 12 条真新增键；四语言包重建，缺字 0。
- `VERSION`、`payload/package.json` 的 `mod_version` → 1.10.8；`payload/checksums.json` 重新生成（125 条）。
- **没动**：`WitE2CN_Text.dll`（71,168 字节，哈希同 v1.10.7）、188 个剧本 CSV、覆盖层数据集、地图算子美术。

## 怎么看本版生效

- 启动器标题显示 `1.10.8` 即为本版（游戏主界面右下角仍是游戏自身的 1.0.5.02）。
- 打开任一部队 →「补给详情」：列头应为 部队现有 / 需求 / 已用 / 实收货运 / 损失货运 / 实收车辆；补给站表的 Range 列显示「距离」。
- 师详情 →「武器装备」：`RGE`=射程、`vMAN`=软攻、`vARM`=硬攻；同窗 `First/Last Year·Month` = 起始 / 终止年·月，`Front/Top Armor` = 正面 / 顶部装甲。
- 若开了 trace，`mod/logs/native.log` 里补给站 Range 那条会记 `ADDR override: rva=5c18a0 out=zh`。

## 复查记录

- **取证**：EXE `.rdata` UTF-16 全表 18,897 条（RVA = 文件偏移 + 0x1200）；手册 37.6（PDF p475）/ 37.12（p478–479）逐字段定义。
- **构建**：`build_master_overrides`（覆盖层 6,221 条）→ `build_maps`（74,513 条、地址源回读 28 / 10 相符）→ `complete_font`（2,448 字）→ `build_variants`（四语言包各 74,513、键集合一致）→ `finalize`（24 道守卫全 OK、每包 `strings: 69481 exact: 69481 missing: 0`、`Integrity metadata: 125 files`）→ `publish`（1.10.8、74,513、校验通过）。
- **回读审计**：安装目录 `payload/translations.json` 中 97 条逐条命中、mismatch 0；`@@RVA:5C18A0` → 距离。
- **未启动游戏**（工程纪律）；补给站表三列是 4 个汉字（原英文 5–7 个半角字符），窄列是否挤压需实机确认，若挤压可退为「实收 / 损失 / 车辆」。

## 随本版收录的两份工程评估

- [工程复核_v1.10.8.md](工程复核_v1.10.8.md)：代码与构建链风险清单（MapText 基线污染、runtime 只增不删、`master_overrides.json` 解析失败被静默忽略、守卫缺 `settings.local.json` 时静默跳过、hook 调用点上限 16、活动词典非原子替换、启动器不在 checksums 内）。**本轮只记录，未改代码。**
- [显示层汉化可行性_v1.10.8.md](显示层汉化可行性_v1.10.8.md)：航空指挥部名 / 百科正文 / 事件正文 / 悬浮窗的显示层路线与判定（结论：先做只读显示链诊断，不宜直接改词典或放宽名称守卫）。

---

版本：1.10.8 · 词典 74,513 条（文本 74,501 + 12 条地址键）· 四语言包缺字 0 · 24 道构建守卫 · 游戏版本 1.0.5.02
