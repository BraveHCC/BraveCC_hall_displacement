# BraveCC_hall_displacement

基于 **SS49E 线性霍尔传感器 + ADS1115 + 英飞凌 TC377** 的位移测量与标定系统，含三部分：立创EDA 硬件工程、TC377 固件、标定数据处理工具。

把霍尔传感器在 0–6.90 cm 行程内的电压输出标定成位移值，输出分辨率 **0.01 cm**，由 IPS200 屏实时显示；标定数据经 Excel → Python → C 查表数组闭环生成，烧进固件。

- 硬件：21 个器件，SS49E 霍尔 + LM358 放大 + ADS1115（I²C 16 位 ADC）+ AMS1117 5V + XT30 电池输入
- 固件：TC377（AURIX）平台，逐飞开源库框架，软 I²C 读 ADS1115，70 点查表 + 二分插值 + 7/8 IIR 滤波
- 工具：Python 脚本把标定 Excel（7001 行原始数据）压成 70 点 `raw_table[]`，3σ 剔除离群点

---

## 一、系统数据链

```text
位移 → SS49E 线性霍尔 → LM358 放大 → ADS1115(AIN0 单端, PGA ±4.096 V, 128 SPS)
                                          │ I²C（软件模拟：SCL=P10_1, SDA=P10_3, 7bit 地址 0x48）
                                          ▼
                                   TC377 固件
                     raw(16 bit) → mV（仅显示）→ raw_to_pos_0p01cm()
                     70 点查表(0–6.90 cm, 步进 0.1 cm) + 二分查找 + 线性插值 → 0.01 cm
                                          ▼
                     iir_filter_i32()：y = (7y + x) / 8  →  IPS200(SPI) 显示
```

标定闭环：

```text
标定位移台逐点移动 0.1 cm → 按键打点，每点连续打印 100 个 raw 值
        → 位移标定_自动拼接_v1.1.xlsx（raw_明细 7001 行）
        → mark_label_v1.1_final.py（3σ 剔除求均值，取 70 点）
        → 打印 C 数组 raw_table[]
        → 粘回 code/mark_label/label.c → 重新编译烧录
```

---

## 二、仓库结构与功能说明

```text
BraveCC_hall_displacement/
├─ hardware_hall_board_v145_final.eprj2        硬件最终版工程（立创EDA 专业版）
├─ hall_hardware_history_v67-v145.zip          硬件 8 个历史版本的打包归档
├─ firmware_tc377_final/
│  └─ Seekfree_TC377_general_Opensource_Library/
│     ├─ Seekfree_TC377_Opensource_Library/    AURIX 工程本体
│     └─ .metadata/                            工作区缓存（未入库，.gitignore 排除）
└─ tools_calib_final/
   ├─ mark_label_v1.1_final.py                 标定数据 → C 查表数组
   └─ 位移标定_自动拼接_v1.1.xlsx               标定原始数据与统计
```

### 2.1 顶层文件

| 文件 | 说明 |
| --- | --- |
| `hardware_hall_board_v145_final.eprj2` | **硬件最终版**。立创EDA 专业版工程（SQLite 库，db 版本 `25.10.31.1`），内含原理图 `p1`（30,920 B）与 PCB `pcb1`（616,833 B）；PCB 文档 MD5 `4f9b91e3c165d627789ca5569f0e03d1`，与历史版本 v145 备份内的 `.epcb` 完全一致。用立创EDA 专业版直接打开即可查看/导出 Gerber |
| `hall_hardware_history_v67-v145.zip` | 8 个立创EDA 自动备份包（v067 → v145）的归档，解压后每包都是完整可打开工程（`project.json` + `SHEET/*.esch` + `PCB/*.epcb` + `SYMBOL`/`FOOTPRINT`/`FONT`）。用于追溯设计演进，见第四节 |

### 2.2 固件工程

| 路径 | 功能 |
| --- | --- |
| `firmware_tc377_final/…/Seekfree_TC377_Opensource_Library/` | AURIX Development Studio 工作区目录，导入这个文件夹即可（见第七节） |
| `…/Seekfree_TC377_Opensource_Library/` | **工程本体**：`.cproject`（153 KB，编译配置与源文件清单）、`.project`（工程名）、`.settings/`、链接脚本 `Lcf_Tasking_Tricore_Tc.lsl` |
| `user/cpu0_main.c` | **主程序**：`ADS1115_AppInit()` 初始化软 I²C 与 ADC（AIN0 / PGA ±4.096 V / 128 SPS / 单次转换）→ 循环里读 raw、算 mV、换算位移、滤波、上屏；含按键打点采集的注释代码（一次连续打印 100 个 raw 值，供标定用） |
| `user/cpu0_main.h` | 主程序头文件（逐飞库默认） |
| `user/cpu1_main.c`、`user/cpu2_main.c` | TC377 其余两个核的入口，当前为空跑（逐飞库默认） |
| `user/isr.c`、`isr.h`、`isr_config.h` | 中断服务与中断配置（逐飞库默认，本项目未额外挂中断） |
| `code/ADS1115/ADS1115.c`、`ADS1115.h` | **ADS1115 驱动**：寄存器读写、单次转换阻塞读、`raw → mV` 换算；枚举定义 7 位地址（0x48–0x4B）、MUX、PGA、采样率 |
| `code/mark_label/label.c`、`label.h` | **标定核心**：`raw_table[70]` 查表（0–6.90 cm，步进 0.1 cm）、`raw_to_pos_0p01cm()` 二分查找 + 线性插值输出 0.01 cm、`iir_filter_i32()` 一阶 IIR 滤波 |
| `code/Key/key.c`、`key.h` | **按键**：`P20_2` 输入、30 ms 延时消抖，返回键值 5 表示按下（用于打点采集） |
| `code/param.c`、`param.h` | 参数占位文件（逐飞库模板，当前为空） |
| `code/本文件夹作用.txt` | 逐飞库自带说明：自定义代码文件放 `code/` 下，不要另建子文件夹 |
| `libraries/zf_driver/`（28 文件） | 逐飞底层驱动：GPIO、延时、PWM、编码器、SPI、IIC 等 |
| `libraries/zf_device/`（63 文件） | 逐飞外设驱动：IPS200 屏、ICM20602、摄像头、无线转串口等 |
| `libraries/zf_components/`（6 文件） | 逐飞组件：软件 I²C、滤波器、环形缓冲等（本项目的软 I²C 即来自此处的 `soft_iic`） |
| `libraries/zf_common/`（14 文件） | 公共头文件汇总 `zf_common_headfile.h`、数据类型、函数库 |
| `libraries/infineon_libraries/`（537 文件） | 英飞凌 iLLD 官方库与 TC37A 寄存器定义 |
| `libraries/doc/`（2 文件） | 逐飞库版本说明与 GPL3 授权声明 |
| `推荐IO分配.txt` | 逐飞库给的智能车参考引脚分配（摄像头/编码器/舵机等）。**注意**：本项目的 ADS1115 软 I²C 占用 `P10_1`/`P10_3`，与该表里的编码器引脚重号；本项目不用编码器，故无冲突 |
| `尽量不要使用的引脚.txt` | Boot 引脚清单（`P14_2`–`P14_6`、`P10_5`、`P10_6`），误用会导致单片机无法启动 |
| `AURIX修改工程名称.bat`、`AURIX修改工程名称教程.txt` | 逐飞提供的工程改名脚本与视频教程链接 |
| `删除临时文件.bat` | 一键清理 `Debug/`、`.ads/`、`*.launch` 等编译中间产物 |

### 2.3 标定工具

| 文件 | 功能 |
| --- | --- |
| `tools_calib_final/mark_label_v1.1_final.py` | **标定数据 → C 数组**。交互输入 Excel 路径，按 `--step 0.1` 取位移点、`--sigma 3.0` 做 3σ 离群剔除后求均值，输出可直接粘贴的 `static const int32_t raw_table[70]`；另有 `--sheet`、`--min_cm`、`--max_cm`、`--name` 参数 |
| `tools_calib_final/位移标定_自动拼接_v1.1.xlsx` | **标定原始数据**。3 个 sheet：`raw_明细`（7001 行逐点原始值）、`统计(可删)`（71 行各点均值/标准差）、`解析提示`（数据格式说明） |

---

## 三、硬件设计（v145 最终版）

| 项目 | 内容 |
| --- | --- |
| 器件数 | 21 |
| 核心器件 | `SLSS49E`（线性霍尔）、`LM358N`（运放）、`ADS1115IDGSR`（16 位 I²C ADC）、`AMS1117-5`（5V LDO）、`3362P-1-103`（10 kΩ 可调电位器，调零/调增益） |
| 接口 | `XT30PW-M` / `XT30U-M` 电池输入、3P/4P 排针（升压模块接入与引出、信号引出）、拨动开关（模式选择）、LED 指示、若干测试点 |
| 供电方案 | 电池经外部升压模块升至 5V 后接入，板载 AMS1117 稳压；无 USB 供电（v102 起去掉 USB Type-C） |
| 丝印 | `5V` / `GND` / `SDA` 引脚标注 + 作者署名（华驰骋、刘馨阳、魏涵睿、赵炫华、周芯彤） |
| PCB 完成度 | 35 过孔、68 处铺铜、41 处泪滴、15 条网络；编辑器版本 2.2.43.4 |

原理图分区标注：`霍尔` → `运放` → `模数转换` → `输出引出`，以及 `供电引脚`、`模式选择`、`升压模块接入/引出`、`稳压5V输出`、`只是用来给运放供电`。

---

## 四、硬件版本谱系（8 个自动备份）

`hall_hardware_history_v67-v145.zip` 内按版本号排列：

| 版本 | 备份时间 | PCB 数据 | 器件 | 过孔 | 铺铜 | 泪滴 | 网络 | 关键变化 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| v067 | 2025-11-16 23:49 | 38 KB | 21 | 0 | 0 | 0 | 14 | 初版：USB Type-C 供电 + AMS1117 5V + LM358 + SS49E + 4P 排针，**无 ADC** |
| v077 | 2025-11-17 00:49 | 570 KB | 21 | 3 | 65 | 35 | 14 | 首轮铺铜/布线（器件未变） |
| v081 | 2025-11-22 21:17 | 570 KB | 21 | 3 | 65 | 35 | 14 | **加 ADS1115IDGSR + 电容**，注释加「模数转换」；PCB 与 v077 相同 |
| v102 | 2025-11-22 23:21 | 35 KB | 21 | 0 | 0 | 0 | 15 | **去掉 USB-C**，改 XT30 电池 + 外接升压模块（3P 排针）+ 模式选择；**PCB 清空重画** |
| v107 | 2025-11-23 00:21 | 54 KB | 21 | 7 | 0 | 0 | 15 | 重新布线中 |
| v118 | 2025-11-23 01:21 | 88 KB | 21 | 9 | 68 | 0 | 15 | 铺铜完成 |
| v143 | 2025-11-23 11:27 | 481 KB | 21 | 35 | 68 | 41 | 15 | 布线收尾 + 加 SDA/GND/5V 丝印（**布局定稿**） |
| **v145** | 2025-12-31 23:32 | 602 KB | 21 | 35 | 68 | 41 | 15 | 只改丝印：加作者署名 → **交付版** |

v145 与 v143 的布线指标完全一致（35/68/41），差别仅丝印文字，因此 v143 是「PCB 定稿」、v145 是「定稿 + 署名」的最终交付版本。

---

## 五、固件关键参数

| 参数 | 值 | 位置 |
| --- | --- | --- |
| 软 I²C 引脚 | SCL = `P10_1`，SDA = `P10_3`，速率参数 50 | `user/cpu0_main.c` |
| ADS1115 地址 | `ADS1115_ADDR_GND` = 0x48 | 同上 |
| 输入通道 / PGA / 速率 / 模式 | AIN0-GND / ±4.096 V / 128 SPS / 单次转换 | 同上 |
| 转换超时 | 5000（`ads1115_read_single_raw_blocking`） | 同上 |
| 位移量程 | 0 – 6.90 cm（`POS_MAX_0P01CM = 690`） | `code/mark_label/label.h` |
| 查表点数 / 步进 | 70 点 / 0.1 cm（`RAW_TABLE_SIZE 70`、`POS_STEP_0P01CM 10`） | 同上 |
| 输出分辨率 | 0.01 cm | `raw_to_pos_0p01cm()` |
| 滤波 | 一阶 IIR：`y = (7y + x) / 8` | `iir_filter_i32()` |
| 按键 | `P20_2`，30 ms 消抖，键值 5 | `code/Key/key.h` |
| 显示 | IPS200（SPI），显示 raw、mV、0.01cm、cm | `cpu0_main.c` |

---

## 六、编译与烧录

1. 打开 **AURIX Development Studio**（英飞凌官方，基于 Eclipse CDT）。
2. `File → Import → General → Existing Projects into Workspace`，选 `firmware_tc377_final/Seekfree_TC377_general_Opensource_Library/Seekfree_TC377_Opensource_Library`。
3. 首次导入后 IDE 会重建索引（约 1–2 分钟；仓库里没有 `.metadata/`，这是正常的）。
4. `Project → Build Project` 编译，`Run/Debug` 通过 DAP minWiggler 或板载调试器烧录。
5. 编译中间的 `Debug/`、`.ads/`、`*.launch` 可用工程根目录的 `删除临时文件.bat` 一键清理。

需要改工程名时用 `AURIX修改工程名称.bat`（会同步改 `.project` 里的工程名），不要手动重命名文件夹。

---

## 七、命名规则

| 对象 | 规则 | 示例 |
| --- | --- | --- |
| 仓库 | `[范围_]品牌_主题[_技术栈]`，全小写、下划线分隔 | `BraveCC_hall_displacement` |
| 硬件工程 | `hardware_hall_board_v<三位版本>_<状态>` | `hardware_hall_board_v145_final.eprj2` |
| 固件目录 | `firmware_<平台>_<状态>` | `firmware_tc377_final` |
| 工具目录 | `tools_<用途>_<状态>` | `tools_calib_final` |
| 历史归档 | `hall_hardware_history_v67-v145.zip` | 版本区间直接写在名字里 |

源文件（`cpu0_main.c`、`label.c`、`ADS1115.c`、`key.c`）与 AURIX 工程目录名保持原名——它们被 `#include` 和 Eclipse 工程配置引用，改名会编译失败。

---

## 八、边界与说明

- `firmware_tc377_final/…/.metadata/`（约 42 MB 的 CDT 索引与构建日志）**未入库**，属于本机缓存，可随时删除重建。
- 按键打点采集那一段在 `cpu0_main.c` 里是注释状态（`mark_flag` / `count`），需要采集标定数据时取消注释即可，串口会按 `raw,raw,...,raw` 打印每点 100 个值。
- `推荐IO分配.txt` 是逐飞库的智能车参考分配，与本科设实际用脚不完全一致（见 2.2 说明），以 `cpu0_main.c` 和 `key.h` 里的实际定义为准。
- 硬件含立创EDA 工程与 8 个历史备份，**未包含** Gerber/BOM 导出文件；需要投产时用 `hardware_hall_board_v145_final.eprj2` 在立创EDA 里导出。

## 九、第三方许可

- `libraries/zf_*`、`libraries/doc/`：逐飞科技 TC377 开源库，**GPL 3.0**（见 `libraries/doc` 内的授权声明）。
- `libraries/infineon_libraries/`：英飞凌 iLLD，遵循英飞凌随库附带的许可条款。
- 本仓库自写部分（`code/ADS1115`、`code/mark_label`、`code/Key`、`user/cpu0_main.c`、`tools_calib_final/`、硬件工程）：课程设计作品，使用与引用请注明出处。
