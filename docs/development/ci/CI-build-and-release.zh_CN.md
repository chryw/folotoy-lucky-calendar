<p align="right">
  <strong>简体中文</strong> · <a href="CI-build-and-release.md">English</a>
</p>

# 自动构建与发布（CI / Build & Release）

本仓库提供一套基于 GitHub Actions 的自动构建与发布流水线，用于在打 tag 时自动编译固件并发布 Release。

本文件与 `.github/workflows/build-firmware.yml` 一同维护，工作流行为变化时必须同步更新。

## 触发条件

- **push 到应用分支**：推送到 `main` 时自动构建并上传可下载的 Actions 固件产物，不会创建 Release。
- **push tag**：当向仓库推送 tag（如 `v1.0.0`、`v0.1.0-feature/xxx`）时触发自动构建，并在构建成功后自动创建 Release（带固件产物）。
- **workflow_dispatch**：可在 GitHub Actions 页面手动触发（用于调试/预发布验证）。

> 只有推送到应用分支或 tag 才会自动触发构建；其它分支可通过 `workflow_dispatch` 手动运行。

## 流水线做了什么

1. **ccache 缓存恢复**：使用 `actions/cache` 缓存编译中间产物（`.ccache`），二次编译大幅提速。缓存 key 含 ref 与 commit SHA；缓存保留时间以仓库的 GitHub Actions 设置为准。
2. **编译与验证**（ESP-IDF 5.5.3 / esp32c3）：运行与本地相同的 `./tools/validate.sh --firmware`。脚本使用 `sdkconfig.defaults` 和 `partitions.csv` 构建固件，再执行 `idf.py merge-bin`。
3. **验证完整固件**：脚本按 `flash_args` 生成的实际偏移逐字节确认 bootloader、partition-table 和 app，确认使用 8 MB Flash，并检查当前配置的分区布局，最后输出 `build/FoloToy-AI-Passport-full.bin`。仓库默认偏移为 `0x0`、`0x8000` 和 `0x10000`；用户自定义分区表时可以改变 app 偏移。
4. **上传 artifact**：每次成功构建都上传 `lucky-calendar-full.bin`，与工具保留的已验证镜像 `FoloToy-AI-Passport-full.bin` 完全一致。应用分支 push、tag 和手动运行都会提供名为 `lucky-calendar-firmware` 的 Actions artifact。
5. **发布 tag**：只有 tag 构建完成后，独立 release job 才会下载上述 artifact 并创建 GitHub Release；应用分支 push 和手动运行不会发布 Release。

构建 job 只有 `contents: read` 权限；仅 release job 在 tag 发布时获得 `contents: write`。所有 Action 均固定到完整 commit SHA，行尾注释保留对应发布版本，升级时需同时核对 SHA 与版本。

## 产物

- `lucky-calendar-full.bin`：合并后的完整固件，可直接烧录。
- `lucky-calendar-preview.zip`：社区投稿资料包，与上述固件一并发布。

## 发布清单

1. 在 [`release-notes.en.txt`](../release/lucky-calendar/release-notes.en.txt) 和
   [`release-notes.zh.txt`](../release/lucky-calendar/release-notes.zh.txt) 中写好本次面向玩家的更新内容。
   第一行写新 tag，只描述本次发布。
2. 提交后从 `main` 推送 tag，例如
   `git tag v0.2.0-lucky-calendar && git push origin v0.2.0-lucky-calendar`。
   任一说明文件的第一行与 tag 不一致时，tag 构建会失败。
   CI 会创建 GitHub Release，附上版本说明、烧录方法、`lucky-calendar-full.bin` 和 `lucky-calendar-preview.zip`。
3. 发布到 FoloToy 是唯一的手动步骤：创作者中心只向已登录的会话签发一次性更新授权码。tag 构建的运行摘要会列出这些步骤和完整命令。打开创作者中心，选择“黄历”（作品 3802），申请开启海外同步的更新，复制提示词。然后运行
   `python3 -B tools/publish_lucky_calendar.py --tag v0.2.0-lucky-calendar`，
   按提示粘贴整段提示词或其中的 `fapc_` 授权码（输入不显示）。
   脚本先提交国内站，再提交 Global 站，两站使用同一份版本说明。

## 社区预览

每次构建都会同时打包 `lucky-calendar-preview.zip`。在本地先运行
`./tools/validate.sh --firmware`，再运行 `python3 -B tools/package_lucky_calendar.py`。
脚本先核对固件及其验证档案，再从应用的中英文 README 读取标题和简介，连同独立的快速入门、版本说明与[中英文竖版图片](../../../assets/README.zh_CN.md#黄历社区发布图片)打包。CI 不授权、不上传至社区。

已上架作品：[国内站 3802](https://ai-passport.folotoy.cn/plays/3802/) 和
[Global 站 403](https://ai-passport.folotoy.com/plays/403/)，兼容性均为 `standard`。
[浏览器预览](https://apsimulator.folotoy.com/?play=403)运行 Global 站最新审核通过的固件。

发布脚本需要在本机安装[官方发布工具](https://ai-passport.folotoy.cn/skills/folotoy-ai-passport-publisher.zip)（1.16.0 或更高）。
授权码只在本机兑换；授权码、令牌和发布工具配置不要放入 CI 或仓库。
上传前，脚本会预览两站并核对 `standard` 兼容性；只更新现有作品，不创建新作品。国内站使用中文图片，Global 站使用英文图片。

- `--dry-run`：只预览，不需要授权码，也不上传。
- `--package`：发布本地 ZIP，而不是 Release 中的 ZIP。
- `--changelog-zh-file`、`--changelog-en-file`：覆盖打包的版本说明。
- `--publisher`：指定安装在其他位置的发布工具。

投稿响应不明确时，先运行 `publisher.py projects --profile cn` 和 `--profile com` 查看状态，再决定是否重试。不要为了重试新建作品。审核中的版本不会替换公开固件或浏览器预览。

## 在线烧录

使用浏览器在本机完成写入与校验，固件不会上传服务器。打开 **在线刷机工具**：

`https://ai-passport.folotoy.cn/tools/web-flasher/`

步骤：连接设备（USB JTAG/serial debug unit）→ 选择本 Release 的合并固件 `lucky-calendar-full.bin` → 选择波特率（如 460800）→ 从 `0x0` 开始写入。目标是 8MB Flash 板卡，无需其它参数。

## Release 标题

当本仓库从同一棵源码树发布多个不同应用时，只有版本号看不出这个 Release 是哪个应用。给每个 tag 起一个
同时带版本与应用名的名字，并确保 Release 标题两者都显示。

- **Tag 命名约定**：按 `v<版本>-<应用名>` 小写连字符命名，例如 `v0.1.0-voice-keychain`、
  `v1.0.0-pocket-pomodoro`。`<应用名>` 是该 Release 构建的应用（见
  相对仓库根目录的 `docs/reference/<username>/<app-name>/` 档案命名）。多应用共享同一棵树时，只写版本号的 tag 会有歧义。
- **发布成功后，核对 Release 标题**：workflow 会把标题设为 tag 名，因此命名正确的 tag 本身就显示成
  `v0.1.0-voice-keychain`。若 tag 没带应用名，或标题一眼看不出是哪个应用，就编辑该 Release
  （GitHub：`Edit release`；GitLab：编辑 tag），让标题为 `<版本> <应用名>`，例如 `v0.1.0 Voice
  Keychain`。快速扫一遍 Release 列表，就能区分每个 Release 是哪个应用。
- **标题与 tag 保持一致**：用 `<版本>-<应用名>`，让应用名在 tag 列表和 Release 列表里都可见。不要只靠
  人类可读的正文承载应用名。

## 变更日志准备

普通功能、应用和文档 PR 不修改中英文变更日志。创建并推送发布 tag 前，发布负责人需要：

1. 确认上一版本，并检查此后已合并的 PR，以及对应的产品和应用权威文档。
2. 汇总用户可见功能、修复、兼容性变化和发布流程变化；忽略内部重构、CI 维护、拼写修复与生成文件刷新。
3. 同时更新 `docs/CHANGELOG.md` 和 `docs/CHANGELOG.zh_CN.md`，把本次发布条目放入
   `## <tag> - YYYY-MM-DD` 标题下，保留一个新的 `Unreleased` 章节，再提交发布准备变更。

现有 `Unreleased` 条目只作为待核对输入：必须与实际合并内容及目标版本核对，不能直接照搬。该发布准备
变更是共享变更日志的唯一写入方，并且必须包含在 tag 所指向的 commit 中。

## Release 说明

tag 触发的 Release 只有在合并固件与它的 Release 说明一起发布时才完整。打 tag 前，按[发布清单](#发布清单)在两个
`release-notes.*.txt` 文件中写好说明。内容简短、面向用户：本次新增或变更的功能、行为或修复，不是 commit 日志。
以发布准备阶段的变更日志为依据，确保两者一致。

打包脚本会在每种语言后追加通用的构建与烧录说明，生成 `release-notes.md` 作为 GitHub Release 正文；
不含这些说明的同一份内容会作为 FoloToy 的更新说明。本地构建时运行 `./tools/validate.sh --firmware`，
从 `0x0` 烧录 `lucky-calendar-full.bin`。单独执行 `idf.py build` 仅做增量编译，不生成也不校验合并完整镜像。

## 相关文件

- `.github/workflows/build-firmware.yml`：本流水线定义。
- 详见 `docs/hardware-design/AI_HARDWARE_DEVELOPMENT_GUIDE.md`（硬件/烧录细节）。
