<div align="center">
  <img src="assets/meltycat-icon.png" width="96" alt="MeltyCat">
  <h1>MeltyCat</h1>
  <p>MeltyCat 是一只软软地趴在窗口右上角的小猫桌宠。免费开源，支持 macOS 和 Windows。</p>
  <p><a href="https://meltycat.app">meltycat.app</a> · <a href="README.md">English</a> · <strong>简体中文</strong></p>
  <p>
    <a href="../../releases/latest"><img src="https://img.shields.io/badge/%E4%B8%8B%E8%BD%BD-%E6%9C%80%E6%96%B0%E7%89%88%E6%9C%AC-d9783a?style=flat-square" alt="下载最新版本"></a>
    <img src="https://img.shields.io/badge/Windows-10%20%7C%2011-7b6fcf?style=flat-square" alt="Windows 10 | 11">
    <img src="https://img.shields.io/badge/macOS-11%2B-7b6fcf?style=flat-square" alt="macOS 11+">
    <a href="LICENSE"><img src="https://img.shields.io/badge/License-MIT-8c8496?style=flat-square" alt="License MIT"></a>
  </p>
</div>

## 预览

<table>
  <tr>
    <td align="center"><img src="assets/preview-watch.gif" width="380" alt="橘猫趴在窗口右上角，盯着鼠标"><br>盯着 · 橘虎斑</td>
    <td align="center"><img src="assets/preview-hunt-level1.gif" width="380" alt="布偶猫注意到鼠标在晃"><br>捕猎 · 布偶猫</td>
  </tr>
  <tr>
    <td align="center"><img src="assets/preview-hunt-level3.gif" width="380" alt="奶牛猫认真起来了"><br>认真捕猎 · 奶牛猫</td>
    <td align="center"><img src="assets/preview-sleep.gif" width="380" alt="缅因猫在窗沿上打起瞌睡"><br>打盹 · 缅因猫</td>
  </tr>
</table>

## 它会做什么

- **趴着**：趴在你正在使用的窗口的右上角。你换窗口，它也跟着挪过去。
- **盯着**：鼠标去哪，它就看哪。
- **打盹**：没啥动静的话，它就睡了。越久没人理，睡得越沉。
- **捕猎**：快速晃晃鼠标试试。晃得越久，它越认真。
- **摸摸**：可以用鼠标轻轻地摸摸它。
- **跟着音乐点头**：在菜单里打开后，猫会跟着节拍点头。
- **打扮**：圣诞帽、围巾、小翅膀……戴上就不掉，它干什么都跟着。

还有一些小细节，留给你自己发现啦。

自带十种皮肤，支持 15 种界面语言。

## 跟着音乐点头

在菜单里打开 **跟着音乐点头**，猫就会跟着播放器正在放的歌点头或摇摆。一首歌能把它从午睡里叫醒，音乐响着的时候，它也不会
睡沉。需要 macOS 14.2+ 或 Windows 11。

它听的是 Spotify、网易云音乐、QQ 音乐和汽水音乐，Windows 上还有酷狗音乐；浏览器、通话、游戏和其他 App 的声音它都听不到。
MeltyCat 只在你的电脑上分析声音，不录音也不保存。在 macOS 上，它会请求一次录制系统声音的权限。

<p align="center"><img src="assets/preview-music.gif" width="380" alt="一只西伯利亚猫趴在正在放歌的窗口上，跟着节拍点头、摇摆，音符往上飘"><br>跟着音乐点头 · 西伯利亚猫</p>

## 际遇

在菜单里打开「际遇…」，小猫睡着时，偶尔会有只小螃蟹悄悄溜过来。接上 Claude Code 或 Codex 后，你用它们干活时螃蟹也会来。打开纸团，每扔掉一个文件，就有个纸团砸到小猫头上。你还可以导入别人做的际遇，或者让 AI 帮你做一个。

<table>
  <tr>
    <td align="center"><img src="assets/preview-encounters.gif" width="380" alt="一只螃蟹悄悄靠近睡着的奶牛猫，猫一睁眼它就定住、憋住气，猫跳起来时它溜回了家"><br>螃蟹 · Uni</td>
    <td align="center"><img src="assets/preview-paper-ball.gif" width="380" alt="一个文件被拖进废纸篓，一个纸团砸到狸花猫头上，弹开后沿着窗口滚走了"><br>纸团 · 狸花</td>
  </tr>
</table>

怎么玩、怎么接上你的 AI：[际遇](encounters/README.md)（英文）。

## 捏一只猫

在[皮肤页面](https://meltycat.app/zh/skins/)挑一只猫，改毛色、眼睛和花纹，再给它戴上圣诞帽、围巾、圆眼镜、小翅膀、尾巴铃铛。捏好了点**带它回家**，把 `.meltycat` 文件拖进换皮肤窗口就行。配饰要 MeltyCat 0.6 及以后才看得到。

<p align="center"><img src="assets/preview-skins.png" width="760" alt="戴贝雷帽、圆眼镜和领结的奶牛猫，戴蝴蝶结、小翅膀和铃铛项圈的布偶猫，戴圣诞帽和围巾、尾巴系着铃铛的橘猫，一起趴在窗口顶上"><br>小绅士 · 棉花糖 · 圣诞小橘</p>

### 照着你家猫的照片做

1. 打开菜单，选**换皮肤…**，点**复制 AI 指南**。
2. 找一个能看图的 AI 助手，粘贴指南，再附上你家猫的照片。一张正脸、一张能看清花纹的侧身，效果最好。
3. 把 AI 给你的 `.meltycat` 文件拖进换皮肤窗口、点**选择文件…**，或者直接粘贴它给的文字。双击文件也能导入。Windows 上请先启动一次 MeltyCat，让它注册这个文件类型；如果这类文件默认由别的应用打开，可以用**打开方式**选择 `meltycat.exe`。
4. 不够像？截一张预览图发回给 AI，让它对照照片再改。

### 投稿

做了一只别人也会喜欢的猫或配饰？在皮肤页面点**投稿**：填个表单，或者把提示词交给你的编程 Agent，它就会进[公共仓库](https://github.com/viztopia/meltycat-cattery)，出现在皮肤页面上，谁都能用。

皮肤格式（包括配饰）见 [skins/AI-GUIDE.md](skins/AI-GUIDE.md)。

## 下载与安装

到 [Releases 页面](../../releases/latest) 下载最新版本。每个版本都附有 `SHA256SUMS.txt`，可用来校验下载文件。

### Windows 10 / 11（x64）

1. 下载 `meltycat-windows-x64.zip`，解压到一个有写入权限的文件夹。设置会保存在程序旁边，所以不要放进 `Program Files`。
2. 双击 `meltycat.exe`，无需安装，也不需要额外的运行库。
3. 小猫会出现在当前窗口上，系统托盘里会出现猫图标。右键点击它可以换皮肤或退出，也可以打开「设置…」调整小猫的大小、切换语言等。如果看不到图标，请点开任务栏右下角 `^` 下的隐藏图标。
4. 如果 Windows SmartScreen 提示“Windows 已保护你的电脑”，点击**更多信息**，再点**仍要运行**。这个程序没有代码签名。

卸载时，先在托盘菜单里选择**退出 meltycat**，再删除文件夹。导入的皮肤保存在 `%APPDATA%\meltycat\skins`，也可以一并删除。

### macOS 11+（Apple 芯片和 Intel）

1. 下载 `meltycat-macos-universal.zip`，解压后把 `meltycat.app` 拖进**应用程序**文件夹。
2. 首次打开时，macOS 可能提示无法验证应用，因为它没有经过公证。macOS 15 及以上版本请打开**系统设置 > 隐私与安全性**，在“安全性”一栏点击**仍要打开**。更早的版本可以右键点击应用，选择**打开**。
3. 小猫会出现在当前窗口上，菜单位于顶部菜单栏，可以在那里换皮肤或退出；菜单里的「设置…」可以调小猫的大小、切换语言等。应用不会在 Dock 里显示图标。

卸载时，先在菜单栏里退出，再把 `meltycat.app` 移到废纸篓。导入的皮肤保存在 `~/Library/Application Support/meltycat`，也可以一并删除。

## 从源码编译

**Windows（x64）：** 安装 MSVC C++ Build Tools 和 Windows SDK，运行 `build.cmd`，然后打开 `build\meltycat.exe`。

**macOS：** 安装 Xcode 或 Xcode 命令行工具，运行 `bash macos/build.sh`，然后打开 `macos/build/meltycat.app`。

## 开源许可证

MeltyCat 是开源软件，采用 [MIT 许可证](LICENSE)。欢迎使用、修改、分享，也欢迎把它变成你自己的猫。

用 MeltyCat 做了什么好玩的，或者想一起合作，欢迎在 [Issues](../../issues) 里告诉我们。

## 致谢

灵感来自 [BongoCat](https://github.com/ayangweb/BongoCat)、[KuroCat](https://github.com/chanke17/KuroCat) 和 [kurocat](https://github.com/qianyiai/kurocat)。
