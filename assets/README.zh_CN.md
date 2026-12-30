<p align="right">
  <strong>简体中文</strong> · <a href="README.md">English</a>
</p>

# 资源目录（Assets）

本目录集中存放可复用的资源（字库、图片、音乐、电池参数等），按资源类型分子目录管理。每个资源放在其类型对应的子目录，并记录放置路径、命名方式、集成方式与来源/许可。二进制资源（字体、图片、音频）不属于纯 markdown 文档，请勿与文档混放。涉及版权/授权的资源需注明来源与许可。

## 字库（fonts）

可复用的字库文件与生成的字库源码放在 `fonts/`。

- 命名要能反映字族、字重、字级与格式。
- 记录来源、许可、字符范围、转换命令与目标放置路径。
- 添加字库前评估 Flash 与内部 RAM 影响；ESP32-C3 无 PSRAM。
- 不提交许可不允许分发的字库。

### 黄历字体与图标

`fonts/lucky-calendar/*.c` 是由 [`tools/gen_fonts.py`](../tools/gen_fonts.py) 生成的 LVGL 字体，请勿手动修改；约占 820 KB Flash。

| 来源 | 版本 | 许可 | 用途 |
| --- | --- | --- | --- |
| [Noto Sans CJK SC](https://github.com/notofonts/noto-cjk) Regular 与 Medium OTF | noto-cjk 提交 `f8d1575`，脚本中固定 SHA-256 | SIL Open Font License 1.1 | English 与简体中文文字 |
| [Noto Sans CJK TC](https://github.com/notofonts/noto-cjk) Regular 与 Medium OTF | 同一提交 | SIL Open Font License 1.1 | 繁體中文文字 |
| [Lucide](https://lucide.dev) 图标字体（`lucide-static`） | 1.96.0 | ISC | 底栏、菜单、设置与电量图标 |
| `main/lc_fortune_*.c` 中的签文 | 本仓库 | 与仓库相同 | 只加入中文签诗（M17）与解签（R15）两种字号 |

- 文件名为 `lc_font_<lang>_<字重><字号>`：`lang` 为 `en`、`hans` 或 `hant`，`r`/`m` 表示 Regular/Medium；图标字体为 `lc_icons_<字号>`。全部为 4 bpp、不压缩。
- 每种语言的字符集为其 `main/lc_text_<lang>.c` 中的全部字符，加上 ASCII 与 `· … % : - /`；日期大数字、农历行和宜/忌印章只含所需字符。
- 图标字体先用 fontTools 裁剪并去掉排版表，再进行转换；`lv_font_conv` 无法解析 Lucide 的 GSUB/GPOS 表。
- 重新生成后，`tests/test_lucky_calendar_fonts.py` 会检查字形覆盖、图标字形和文字宽度。
- 许可证全文与字体放在同一目录：[`LICENSE-NotoSansCJK-OFL.txt`](fonts/lucky-calendar/LICENSE-NotoSansCJK-OFL.txt) 与 [`LICENSE-Lucide.txt`](fonts/lucky-calendar/LICENSE-Lucide.txt)。

## 图片（images）

可复用的源图与生成的显示资产放在 `images/`。

| 文件 | 尺寸与格式 | 用途与来源 |
| --- | --- | --- |
| [`images/home.jpg`](images/home.jpg) | 3840 × 2160，JPEG | 嵌入中英文项目 README 的产品主图，突出 AI Passport 产品形象与开放、人人可创作的理念。 |
| [`images/readme-hardware-specs.png`](images/readme-hardware-specs.png) | 2172 × 724，PNG RGBA | 保留为可选技术参考图，不再用于首页主视觉。于 2026-09-17 使用内置图像生成工具为本仓库生成；已根据文档中的硬件能力契约核对图中的六项标签与参数。 |
| [`images/logo-wordmark.png`](images/logo-wordmark.png) | 1648 × 336，PNG RGBA | 从仓库原始 `images/logo.png` 中精确裁切并去除背景的黑色字标；用于中英文项目 README 的浅色主题。 |
| [`images/logo-wordmark-dark.png`](images/logo-wordmark-dark.png) | 1648 × 336，PNG RGBA | 提取字标的白色版本；README 使用 `<picture>` 在 GitHub 深色主题下显示。 |

- 使用描述性命名，并记录尺寸、像素格式、转换步骤与目标路径。
- 优先采用适合 240 × 320 RGB565 显示的格式，并纳入 Flash 与内部 RAM 考量。
- 许可允许时保留可编辑源文件，并记录来源与许可。
- 图片中不得包含设备二维码秘密、凭证或个人数据。

### 黄历抽签图片

`images/lucky-calendar/*.c` 是由 [`tools/gen_fortune_art.py`](../tools/gen_fortune_art.py) 生成的 LVGL 图片。饼干使用本仓库原创的 [SVG](images/lucky-calendar/fortune-art.svg)，以 2 倍尺寸导出为[透明 PNG 图集](images/lucky-calendar/fortune-art.png)；签筒由 Pillow 绘制。[平安印](images/lucky-calendar/fortune-seal.png)使用[公有领域的《说文》小篆「吉」字](https://commons.wikimedia.org/wiki/File:%E5%90%89-seal.svg)，排成朱文印面。印面的原图就是 60 × 60 显示尺寸，需保留透明背景。修改饼干 SVG 后请导出 1520 × 420 的透明图集。更新任一图片后运行 `python tools/gen_fortune_art.py`，请勿手动修改生成的 C 文件。

| 文件 | 尺寸与格式 | 用途 |
| --- | --- | --- |
| `lc_img_cookie.c` | 124 × 92，ARGB8888 | 英文抽签页：露出纸条的幸运饼干 |
| `lc_img_cookie_open.c` | 140 × 60，ARGB8888 | 英文抽签页：纸条上方掰开的饼干 |
| `lc_img_qiantong.c` | 112 × 128，ARGB8888 | 中文抽签页：插着竹签的签筒 |
| `lc_img_seal.c` | 60 × 60，ARGB8888 | 盖在签文上的朱红“吉”印 |

四张图共占约 150 KiB Flash，无需在 RAM 中保存额外的图片副本：LVGL 直接从 Flash 绘制。摇签动画采用左右平移而非旋转，因为旋转需要在内部 RAM 中分配整图大小的图层缓冲。

应用音效由 `main/lc_sfx.c` 实时合成，不存储音频文件。

### 黄历社区发布图片

两个站点各使用一张封面和三张预览图，均为 900 × 1200 PNG，顺序如下：

| 位置 | Global 站 | 国内站 |
| --- | --- | --- |
| 封面：2027 年春节 | [英文](images/lucky-calendar/lucky-calendar-cover.en.png) | [简体中文](images/lucky-calendar/lucky-calendar-cover.zh.png) |
| 1. 同一天的宜忌 | [英文](images/lucky-calendar/lucky-calendar-almanac.en.png) | [简体中文](images/lucky-calendar/lucky-calendar-almanac.zh.png) |
| 2. 二月理发吉日 | [英文](images/lucky-calendar/lucky-calendar-haircut.en.png) | [简体中文](images/lucky-calendar/lucky-calendar-haircut.zh.png) |
| 3. 抽签盖平安印 | [英文](images/lucky-calendar/lucky-calendar-fortune.en.png) | [简体中文](images/lucky-calendar/lucky-calendar-fortune.zh.png) |

日历页面取自设置为 2027 年 2 月 6 日的 Passport 模拟器。抽签页面取自应用的桌面 LVGL 渲染：国内站展示盖好印的签文，Global 站展示盖印前的英文提示，确保画面没有中文文字。外框、说明文字和日期标注仅用于展示，不是应用界面。这些 PNG 不编入固件。更新时，成对日历页面使用同一个日期，并在上传前检查两套成品。发布文案及上传说明见应用 README 的[社区发布素材](../README.zh_CN.md#社区发布素材)。

## 音乐与音效（music）

可复用的音乐与音效源码放在 `music/`。

- 记录来源、许可、采样率、位深、声道、转换命令与目标路径。
- 与当前 BSP 音频路径匹配时优先采用 16 kHz、16 位单声道 PCM。
- 嵌入音频前评估 Flash 与内部 RAM 成本；长录音应流式或分块。
- 无再分发许可不提交媒体文件。

## 电池参数（battery）

[`battery/wanli-500mah-profile2-xil40x-20261020.txt`](battery/wanli-500mah-profile2-xil40x-20261020.txt)
保存万锂新能源 500 mAh 电芯的 CW2017 参数（profile2、XIL40X、2026-10-20）。
该文件是项目提供的 `喜梨_智能工卡_万锂新能源500mAh_profile2_XIL40X_20261020.txt`
的原样副本，按维护者要求保留用于本次固件更新；原文件没有附带单独的许可说明。

格式为 80 行两位十六进制数字，每行一个字节，按寄存器顺序排列。
BSP 在 `components/bsp/src/bsp_battery.c` 中嵌入这 80 字节，主机检查会验证
源文件及数组内容完全一致。文本文件 SHA-256：
`7ea96eba4634f4495a37c25ffacd54c1deaa0693b162c892d671a2ba68460919`。
解码后 80 字节 SHA-256：
`fa7365671093ef449c5bdcfb4adb279e3d275f888109f50b6b2f21e9b96220d5`。
这是电量计参数，不是充电配置，也不能通用于所有 500 mAh 电芯；详见
[硬件指南](../docs/hardware-design/AI_HARDWARE_DEVELOPMENT_GUIDE.zh_CN.md#9-cw2017-电池计)。
