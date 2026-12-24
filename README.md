# Hide&Seek V2 · 2.0.3

[下载 Mac 分享包](https://github.com/Huangjunhaoo/hide-and-seek/releases/download/v2.0.3/Hide-and-Seek-V2-2.0.3-Mac.zip) · [发布记录](https://github.com/Huangjunhaoo/hide-and-seek/releases/tag/v2.0.3) · [源码与构建文件](Source/)

适用于 Apple Silicon 与 macOS 15.6 或更高版本。分享包包含独立应用和 AU，支持 12 种效果、左右双引擎、Ramp、MIDI 同步和 128 个 PC 预设槽。公开版去除了内置吉他示范，初次使用请在 I/O 中选择真实输入和输出。

## 安装与使用

1. 解压 Mac 分享包，将 Hide&Seek V2.app 拖到“应用程序”。
2. 退出宿主，把 AU 目录内的 Hide&Seek V2.component 放到用户资源库的 ~/Library/Audio/Plug-Ins/Components/。重新打开宿主，必要时重新扫描 AU。
3. 独立版使用 Live stereo 或 Live MISO。MIDI 默认使用 CH3。Ramp 操作及控制器对应关系见 [使用说明](使用说明.txt)。

包内程序使用本地签名，未做 Apple 公证。下载前请确认来源。建议先保留旧版和现有预设。

## 从源码构建

在 Mac 上安装 Xcode 命令行工具、CMake 3.22 或更高版本、Python 3，另备一份独立的 [JUCE 8.0.6](https://github.com/juce-framework/JUCE/releases/tag/8.0.6)。在当前目录按 [构建说明](BuildSupport/构建说明.txt) 执行。使用 Source 下的源码、随附的普通版核心静态库及三份 JUCE 补丁。该发行配置仅面向 arm64。JUCE 的许可见 [JUCE-LICENSE.md](JUCE-LICENSE.md)。

## 验证

与 2.0.3 定档 AU 比较了 24 组离线渲染。12 个模式分别打开和关闭 Ramp，48 kHz 下 2,688,000 个浮点值逐个相同。另验证了预设保存、PC 切换、Ramp 和同步。详情见 [问题修复记录](Hide%26Seek%20V2%20Bug检查报告.txt)。本次未在其他 Mac 或实体 MIDI 设备上复测。
