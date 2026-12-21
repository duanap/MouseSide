<div align="center">

<img src="resources/MouseSide.png" width="84" alt="MouseSide 米白色双侧键鼠标">

# MouseSide

用鼠标侧键复制和粘贴。Windows 原生单文件工具，免安装，关闭窗口后驻留托盘。

[![CI](https://github.com/duanap/MouseSide/actions/workflows/ci.yml/badge.svg)](https://github.com/duanap/MouseSide/actions/workflows/ci.yml)
[![MIT](https://img.shields.io/badge/License-MIT-287745?style=flat-square)](LICENSE)
![Windows 10 和 11](https://img.shields.io/badge/Windows-10%20%7C%2011-0078D4?style=flat-square)
![x64](https://img.shields.io/badge/架构-x64-555555?style=flat-square)
![原生 Win32](https://img.shields.io/badge/C%2B%2B20-Win32-0078D4?style=flat-square)

**[下载 v1.1.2（Windows x64 ZIP）](https://github.com/duanap/MouseSide/releases/download/v1.1.2/MouseSide-v1.1.2-windows-x64.zip)**　·　[更新日志](CHANGELOG.md)　·　[反馈问题](https://github.com/duanap/MouseSide/issues/new)

</div>

![MouseSide v1.1.2 浅色与深色设置窗口，显示侧键映射、常规设置和 GitHub 入口](docs/images/settings.png)

*左侧为浅色模式，右侧为深色模式。预览由 MouseSide v1.1.2 的原生界面代码在 Windows 上离屏绘制，侧键 4 默认粘贴，侧键 5 默认复制。*

## 设置窗口

设置窗口跟随系统明暗主题。鼠标图示中的蓝色标记区分两个侧键，快捷键按键帽显示。点击「完成」后程序继续在托盘运行。点击 GitHub 可在浏览器打开本仓库。

查看[最新发行版与校验文件](https://github.com/duanap/MouseSide/releases/latest)，或[从源码构建](docs/build.md)。

## 快速开始

1. 下载 Windows x64 ZIP，完整解压到固定目录，双击 `MouseSide.exe` 打开设置。
2. 在记事本中选中一段文字，按侧键 5 复制。将光标移到新的一行，按侧键 4 粘贴。
3. 要换成其他操作，点击对应侧键的动作名称选择预设，或点击「录制」并按下快捷键。修改立即生效。

| 默认侧键 | 功能 | 快捷键 |
| --- | --- | --- |
| 第四按钮（XBUTTON1） | 粘贴 | Ctrl + V |
| 第五按钮（XBUTTON2） | 复制 | Ctrl + C |

支持发送标准侧键事件的鼠标。MouseSide 模拟按键，无需额外驱动，不读取或改写剪贴板内容。

## 功能

- 可选复制、粘贴、剪切、撤销、重做、全选、浏览器后退和前进。
- 自定义组合键支持 Ctrl、Alt、Shift 和 Win。录制时按 Esc 取消。
- 每个侧键都可以单独保留原始功能或禁用。暂停映射可同时恢复两个侧键的原始行为。
- 双击托盘图标打开设置，右键可暂停、恢复或退出。开机自启默认关闭，启用后登录时静默运行。

## 常见问题

**更新后为什么还是旧版本？**

重复运行只会打开已有实例。先从托盘退出，再替换原文件。配置存放在 `%LOCALAPPDATA%\MouseSide\config.ini`，升级时可保留。

**侧键没有响应怎么办？**

确认已启用映射，退出其他接管侧键的软件，先在普通权限的记事本中测试。管理员窗口、部分游戏和安全桌面可能限制模拟输入。发送失败后程序会暂停映射，请返回普通窗口重新启用。

**怎样彻底退出或卸载？**

关闭窗口会继续在托盘运行。卸载前取消开机自动启动，点击「退出程序」，再删除 EXE。无需保留设置时可一并删除配置文件。

## 开发与验证

- [源码结构与兼容性](docs/architecture.md) · [编译与版本管理](docs/build.md)
- [配置与升级](docs/configuration.md) · [测试方法](docs/testing.md) · [历史验证记录](docs/verification.md)

## 许可

MouseSide 采用 [MIT 许可证](LICENSE)。分发时请保留版权和许可声明。
