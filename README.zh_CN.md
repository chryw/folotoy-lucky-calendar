[English](README.md) · **简体中文**

# 黄历 · Lucky Calendar

随身翻看传统黄历：查看公历、农历与节日，浏览每日宜忌和理发吉日；也能摇签或拆开幸运饼干，再轻轻出声或按下 OK，为签文盖上朱红平安印。

适用于 FoloToy AI Passport 标准版和 Motion 版。支持 English、简体中文和繁體中文，内置 2023–2031 年历，可离线使用，也可通过 Wi-Fi 更新。

[在浏览器中试玩](https://apsimulator.folotoy.com/?play=403) ·
[查看 FoloToy 社区作品](https://ai-passport.folotoy.cn/plays/3802/) ·
[快速入门](docs/development/release/lucky-calendar/how-to-play.zh.txt) ·
[下载固件](https://github.com/chryw/folotoy-lucky-calendar/releases)

## 玩法预览

<p align="center">
  <a href="assets/images/lucky-calendar/lucky-calendar-cover.zh.png"><img src="assets/images/lucky-calendar/lucky-calendar-cover.zh.png" width="340" alt="黄历春节封面，显示二〇二七年二月六日和农历正月初一"></a>
  <a href="assets/images/lucky-calendar/lucky-calendar-almanac.zh.png"><img src="assets/images/lucky-calendar/lucky-calendar-almanac.zh.png" width="340" alt="同一天的黄历建议分为宜、忌两页"></a>
</p>
<p align="center">
  <a href="assets/images/lucky-calendar/lucky-calendar-haircut.zh.png"><img src="assets/images/lucky-calendar/lucky-calendar-haircut.zh.png" width="340" alt="二月月历用剪刀标记理发吉日，并显示下一个吉日"></a>
  <a href="assets/images/lucky-calendar/lucky-calendar-fortune.zh.png"><img src="assets/images/lucky-calendar/lucky-calendar-fortune.zh.png" width="340" alt="读完签文后，签纸上盖着朱红平安印"></a>
</p>

## 页面与按键

页面分三层：月历 → 日历 → 宜 / 忌。短按 OK 选择或进入下一层，长按 OK 返回。在任一日历页面双击 UP 回到今天，双击 DOWN 打开标出理发吉日的月历。在日历页长按 UP 抽签。这款按键不易双击成功，所以菜单里也能打开理发吉日和抽签。开机显示月历。日历页面不显示按键提示，完整说明见**设置 → 使用方法**。

| 页面 | UP / DOWN | OK | 长按 OK |
| --- | --- | --- | --- |
| 月历 | 前一天 / 后一天；长按切换上月 / 下月 | 打开当天 | 先退出理发模式，再打开菜单 |
| 日历：日期、农历、节日、理发吉日、时间 | 前一天 / 后一天；长按 UP 抽签 | 打开“宜” | 月历 |
| 宜 | 滚动；到底再按进入“忌” | — | 日历 |
| 忌 | 滚动；到顶再按回到“宜” | — | 日历 |
| 抽签 | 看签时按 DOWN 盖印 | 摇签；看签时再抽一签 | 返回 |
| 盖印 | — | 不用麦克风也能盖印；盖好后返回 | 返回签文 |
| 菜单 | 选择 | 打开 | 返回 |
| 设置 | 选择 | 修改或打开 | 返回 |

UP 和 DOWN 松开后会等待约 300 ms 来区分单击和双击，因此快速按两次会触发快捷手势，而不是移动两步。

列表底部用描边键帽表示实体按键；键帽后的朱红标记表示手势：两个点是双击，一条横线是长按。

所有页面布局一致：左上角是页面名称（月历、日历、黄历或设置页），右上角是电量，下方是正在查看的月份或日期。今天始终用实心朱红标出：月历中是实心圆，日历页是“今天”标签。

月历和日历共用同一个选中日期。月历中，选中日期用墨色圆圈标出，周末用深红字；网格下方显示选中日期及农历，有节日时一并显示。理发模式下，吉日用墨绿数字加小剪刀标记；网格下方的卡片使用同样的剪刀标记，并显示本月吉日数和下一个理发吉日。

宜 / 忌页在页面名称下方显示日期和农历，再显示“适宜”或“不宜”标题和页码。

菜单包含**回到今天**、**理发吉日**、**抽签**（英文为 Fortune cookie）和**设置**。设置可调整语言、日历界面、日期时间、时区（默认美国太平洋时间）、Wi-Fi、黄历更新、亮度、息屏时间、音效和**使用方法**。两种日历界面都把日期、农历和“今天”、节日、理发吉日标签放在上方，时间放在下方；“日期”界面放大日期，“时钟”界面放大时间。两种界面都用朱红标出节日、用墨绿标出理发吉日，并在[美国全国性联邦假日][us-holidays]把公历日期标红，包括周末假日的补休日期；时钟颜色不变。

[us-holidays]: https://www.opm.gov/policy-data-oversight/pay-leave/federal-holidays/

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

固件内置 2023–2031 年，共约 39 KiB。联网时检查本仓库今年和明年的数据。修订号更新的文件经校验后可以覆盖内置版本；NVS 最多保留两年的下载数据，不会删掉内置数据。

数据由 [6tail/lunar-python](https://github.com/6tail/lunar-python)（MIT）生成，遵循常见黄历网站采用的《协纪辨方书》规则；已用 laohuangli.org 核对 2027-02-06 的内容。未来的农历日期和宜忌可提前推算；不同黄历的宜忌可能不同。

重新生成或新增年份：

```bash
pip install lunar_python==1.5.2
python tools/gen_almanac.py 2023 2024 2025 2026 2027 2028 2029 2030 2031
```

修改已发布数据时，请调高 `tools/gen_almanac.py` 中的 `DATA_REVISION`，设备才会替换已存数据。

## 抽签

中文版采用抽签：按 OK 摇动签筒，随后显示签号、签等、两句四字签诗和简短的解签。签文围绕居家风水：采光、整洁、绿植、通风和座位朝向。英文版则是美式中餐馆的幸运饼干：按 OK 掰开饼干，读纸条上的一句话和六个幸运数字。

每种语言各 32 条，全部原创。参照常见的签语写作建议，内容简短、积极，不对钱财、健康或感情作承诺，遇到阻碍也会给出可行的下一步。中文签只有上上、上吉、中吉三等；中吉签点出小阻碍，同时说明化解办法。再次抽签不会与上一签重复。

签文打开时按 **DOWN** 进入盖印。对着麦克风持续轻轻出声（吹气、哼声均可），也可以直接按 **OK**，朱红“吉”印会伴着铃声盖在签上。每支签都是好签，盖好后随身带走；中吉签还会附上解签中的可行建议。长按 **OK** 返回原签文。麦克风仅在等待盖印时监听约五秒，只检测音量，不识别语音，也不保存或上传声音。

## 音效

扬声器会播放简短音效：翻一天是纸张轻响，切换月份和宜忌是翻页声，进入和返回是木鱼轻敲，回到今天是上行的铃音，理发吉日是剪刀声，抽签是摇签筒声（英文是掰饼干声）。音效在设备上实时合成，不存储音频文件。**设置 → 音效**可选关、低（默认）、高；静音几秒后音频芯片自动休眠。

## 字体与图标

文字只用无衬线的 Noto Sans CJK：English 和简体中文使用 SC 字体，繁體中文使用 TC 字体，每种语言只用一个字体家族，不混排字形。图标来自 [Lucide](https://lucide.dev)。两者都按 `main/lc_text_*.c` 中实际用到的字符裁剪；`main/lc_fortune_*.c` 中的中文签文只加入实际显示签文的两种字号。

幸运饼干和签筒图片由 `tools/gen_fortune_art.py`（Pillow）绘制到 `assets/images/lucky-calendar/`，详见 [assets/README.zh_CN.md](assets/README.zh_CN.md#黄历抽签图片)。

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

- `tests/test_lucky_calendar.c`：日期计算、数据文件、页面导航、文字格式、抽签和音效。
- `tests/test_lucky_calendar_fonts.py`：各语言字形覆盖、图标字形，以及文字宽度是否符合布局。

`--firmware` 导出 `build/lucky-calendar-full.bin`，与工具使用的已校验镜像 `FoloToy-AI-Passport-full.bin` 逐字节一致。烧录方法见[构建与测试](docs/development/engineering/build-and-test.zh_CN.md)。

## 源码导览

本分支替换了基线硬件测试 demo，板级约定、BSP 和仓库规则保持不变，详见[项目文档](docs/README.zh_CN.md)。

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
| `main/lc_fortune*.c` | 签文与抽签 |
| `main/lc_sfx.c`、`main/lc_audio.c` | 音效合成与播放任务 |
| `tools/gen_almanac.py`、`tools/gen_fonts.py`、`tools/gen_fortune_art.py` | 数据、字体与图片生成工具 |

## 社区发布素材

[构建流水线](docs/development/ci/CI-build-and-release.zh_CN.md#社区预览)会把已校验的合并固件、中英文 README 的标题与首段简介、独立快速入门，以及上方同一套[本地化封面与预览图](assets/README.zh_CN.md#黄历社区发布图片)一起打包。发布时选择**两版通用（标准版 + Motion 版）**。
