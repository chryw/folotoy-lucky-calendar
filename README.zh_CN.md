[English](README.md) · **简体中文**

# 黄历 · Lucky Calendar

为 FoloToy AI Passport 设计的黄历应用。每天显示公历日期、农历日期和节日；两个详情页分别列出当天的“宜”和“忌”；理发页按月标出适合理发的日子。

- 界面语言：English、简体中文、繁體中文
- 数据：内置 2027 全年，之后的年份可通过 Wi-Fi 下载
- 操作：三个硬件按键（UP、DOWN、OK）

本分支替换了基线硬件测试 demo，板级约定、BSP 和仓库规则保持不变，详见[项目文档](docs/README.zh_CN.md)。

## 页面与按键

在任何页面长按 OK 都是返回；在首页长按 OK 打开菜单。

| 页面 | UP / DOWN | OK | 长按 OK |
| --- | --- | --- | --- |
| 首页：日期、农历、节日 | 前一天 / 后一天 | 打开“宜” | 菜单 |
| 宜 | 滚动；到底再按进入“忌” | 理发吉日 | 首页 |
| 忌 | 滚动；到顶再按回到“宜” | 理发吉日 | 首页 |
| 理发吉日 | 上个月 / 下个月 | — | 回到进入前的页面 |
| 菜单 | 选择 | 打开 | 返回 |
| 设置 | 选择 | 修改或打开 | 返回 |

菜单包含**回到今天**、**理发吉日**和**设置**。设置可调整语言、日期时间、时区（默认美国太平洋时间）、Wi-Fi、黄历更新、亮度和息屏时间。

宜忌不逐条罗列几十个古语，而是归并为 17 个通俗类别，例如婚嫁、出行、搬家。中文用两列网格显示；英文每行一项、上下滚动，绝不折行。

宜中含“理发”或“剃头”、且忌中两者都没有的日子，即为理发吉日。

## 日期、时间与 Wi-Fi

配好 Wi-Fi 后，日期通过网络对时（SNTP）获取，也可以在**设置 → 日期**中手动设置。

在**设置 → Wi-Fi → 蓝牙配网**中配置 Wi-Fi：

1. 在微信中打开小程序 **蓝牙配网-FoloToy AI PASSPORT**。
2. 选择设备 **BLUFI_FoloPassport**。
3. 输入 2.4 GHz 网络。

设备会保存网络；屏幕亮着时每天自动对时一次，并检查新的黄历数据。**立即同步**和**更新数据**可随时手动执行同样的步骤。

## 黄历数据

`data/almanac/<year>.bin` 每年一个紧凑文件（约 4.4 KB），记录每天的农历日期、节日、宜忌类别和理发标记。

固件内置 2027 年。更新时从本仓库下载今年和明年的数据，校验通过后存入 NVS；只有修订号更新的文件才会替换已存数据。

数据由 [6tail/lunar-python](https://github.com/6tail/lunar-python)（MIT）生成，遵循常见黄历网站采用的《协纪辨方书》规则；已用 laohuangli.org 核对 2027-02-06 的内容。

重新生成或新增年份：

```bash
pip install lunar_python==1.5.2
python tools/gen_almanac.py 2027 2028
```

修改已发布数据时，请调高 `tools/gen_almanac.py` 中的 `DATA_REVISION`，设备才会替换已存数据。

## 字体与图标

文字只用无衬线的 Noto Sans CJK：English 和简体中文使用 SC 字体，繁體中文使用 TC 字体，每种语言只用一个字体家族，不混排字形。图标来自 [Lucide](https://lucide.dev)。两者都按 `main/lc_text_*.c` 中实际用到的字符裁剪。

修改界面文字后重新生成：

```bash
python tools/gen_fonts.py
```

脚本会把固定版本的源文件下载到 `build/font-cache/`，并需要 Node.js 运行 `lv_font_conv`。来源与许可证见 [assets/README.zh_CN.md](assets/README.zh_CN.md#黄历字体与图标)。

## 构建与测试

使用 ESP-IDF 5.5.3。官方 Docker 镜像可在任何主机上运行：

```bash
docker run --rm -v "$PWD":/project -w /project espressif/idf:v5.5.3 \
  bash -lc "./tools/validate.sh"
```

`--static` 运行仓库检查、字形覆盖检查和主机测试：

- `tests/test_lucky_calendar.c`：日期计算、数据文件、页面导航和文字格式。
- `tests/test_lucky_calendar_fonts.py`：各语言字形覆盖、图标字形，以及文字宽度是否符合布局。

`--firmware` 构建合并镜像 `FoloToy-AI-Passport-full.bin`。烧录方法见[构建与测试](docs/development/engineering/build-and-test.zh_CN.md)。

## 源码导览

| 路径 | 作用 |
| --- | --- |
| `main/main.c` | 事件、按键、电源与息屏 |
| `main/lc_ui.c` | 所有页面（LVGL） |
| `main/lc_nav.c` | 页面导航状态机 |
| `main/lc_almanac.c` | 数据解析、查询与理发吉日 |
| `main/lc_calendar.c`、`main/lc_format.c` | 日期计算与本地化文字 |
| `main/lc_text_*.c` | 界面文字，每种语言一个文件 |
| `main/lc_net.c`、`main/lc_blufi_security.c` | Wi-Fi、对时、数据下载与蓝牙配网 |
| `main/lc_store.c`、`main/lc_time.c` | 设置保存与时钟 |
| `tools/gen_almanac.py`、`tools/gen_fonts.py` | 数据与字体生成工具 |
