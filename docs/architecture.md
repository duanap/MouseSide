# 目录与运行流程

| 路径 | 用途 |
| --- | --- |
| src/main.cpp | 单实例、隐藏窗口、消息分发和生命周期 |
| src/Common.h | 公共类型、消息编号及版本显示常量 |
| src/core/MouseHook.* | 识别侧键，配对处理按下和松开 |
| src/core/KeyMapper.* | 生成快捷键文本，发送按键并恢复修饰键状态 |
| src/core/Config.* | INI 配置 |
| src/platform/Startup.cpp | 用户级开机启动 |
| src/ui/SettingsWindow.* | 窗口消息、设置与动作选择 |
| src/ui/ShortcutRecorder.* | 快捷键捕获、取消、超时与结果交付 |
| src/ui/Layout.h、Drawing.* | 逻辑坐标、明暗主题、键帽及侧键绘制 |
| src/platform/TrayUI.* | 托盘、菜单与 Explorer 恢复 |
| resources/ | 正常及暂停图标、资源编号、应用清单和资源脚本模板 |
| cmake/ | 程序版本头文件模板 |
| tests/regression.cpp | 直接包含实现文件，替换测试中的系统调用 |
| dist/ | 历史便携程序 |

鼠标钩子判断是否拦截侧键，通过 `PostMessageW` 将映射请求交给隐藏窗口。窗口读取当前配置，通过 `SendInput` 模拟快捷键。已拦截的按下事件对应的松开事件也会被拦截，即使中间暂停了映射。

## 使用限制

* **管理员权限窗口** 程序以标准权限运行时，无法向以管理员身份运行的窗口发送模拟输入（UIPI 限制）。本程序不通过提权绕过系统限制；发送失败时暂停映射并提示用户。
* **安全桌面与系统安全快捷键** UAC 提示、锁屏、Ctrl + Alt + Del 等场景下的输入不受支持，也不尝试模拟。
* **部分游戏 / 全屏独占程序** 可能直接读取原始输入（Raw Input）或使用反作弊驱动，侧键映射可能不生效。
* **与 X-Mouse Button Control 冲突** MouseSide 用于替代 XMBC，请勿让两者同时管理相同侧键，测试前请完全退出 XMBC。
* **映射粒度** 当前版本仅支持侧键直接点击的映射，不区分应用、不支持修饰键条件组合、不支持长按 / 双击 / 宏。

## 后续方向

* 修饰键组合映射（Alt / Ctrl / Shift + 侧键）
* 应用专属映射（按前台程序切换规则）
* 设备信息与电量显示（视设备暴露的 Windows / 蓝牙接口而定）
