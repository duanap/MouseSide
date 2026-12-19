# 更新日志

## 尚未发布

- 将图标、资源编号、应用清单和资源脚本集中到 `resources/`，保留现有构建脚本和下载路径。
- 统一从 `VERSION` 生成程序版本、应用清单及 Windows 文件和产品版本信息。
- 整理使用说明、构建、配置与测试文档，采用 MIT 许可证。
- 本次整理保留现有界面、按键映射和 INI 格式。

## [1.0.2](https://github.com/duanap/MouseSide/commit/911786bb9cc5add9867e3e410eec6e6652f8ef6e)

- 修复连续录制时上一次快捷键结果可能被覆盖的问题。
- 配置先写入临时文件，再替换原文件。保存失败时保留原配置。
- 非法的 Enabled 值回落到默认启用状态。回归用例增至 35 个，详见[验证记录](docs/verification.md)。

## [1.0.1](https://github.com/duanap/MouseSide/commit/3d54e85833b5313b7f1c40f262d0a06ea034b165)

- 修复托盘菜单响应和资源管理器重启后的托盘恢复问题。
- 改进快捷键录制和取消操作，处理已按住的修饰键、扩展键和部分发送失败。
- 加入 29 个回归用例。

## [1.0.0](https://github.com/duanap/MouseSide/commit/0652eabefbd574f117d25f7dbd7d307af33d1cf5)

- 首次纳入版本管理，默认将第四、第五按钮映射为粘贴和复制。
- 支持预设操作、自定义快捷键、托盘控制、开机启动和本地配置。
