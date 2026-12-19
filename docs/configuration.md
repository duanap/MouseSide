# 配置与升级

更新前从托盘退出，保留原配置并覆盖原路径下的程序。移动程序前先取消自启，在新位置重新启用。INI 中的 `Version=1` 标记配置格式，独立于软件版本。

默认位置：`%LOCALAPPDATA%\MouseSide\config.ini`

```ini
[MouseSide]
Version=1
Enabled=1
AutoStart=0
Button4=preset:paste
Button5=preset:copy
```

| 字段 | 取值 | 说明 |
|---|---|---|
| `Enabled` | `1` / `0` | 是否启用侧键映射（0 = 暂停，侧键恢复原始行为） |
| `AutoStart` | `1` / `0` | 开机自动启动状态的记录；实际状态以用户的 Run 注册表项为准，请在设置窗口修改 |
| `Button4` | 见下 | 鼠标第四按钮（XBUTTON1）的映射 |
| `Button5` | 见下 | 鼠标第五按钮（XBUTTON2）的映射 |

映射取值格式：

| 格式 | 示例 | 含义 |
|---|---|---|
| `preset:<名称>` | `preset:paste` | 预设功能，名称：`copy` `paste` `cut` `undo` `redo` `selectall` `browserback` `browserforward` |
| `custom:[ctrl+][alt+][shift+][win+]<vk>` | `custom:ctrl+shift+83` | 自定义快捷键，主键用虚拟键码十进制或 `0x` 十六进制表示（83 = S） |
| `original` | `original` | 保留鼠标原始功能（不拦截） |
| `disabled` | `disabled` | 禁用此侧键（拦截但不执行任何动作） |

首次运行自动生成默认配置；文件缺失或字段非法时，对应项自动回落为默认值（Enabled = 1，Button4 = 粘贴，Button5 = 复制）。`Enabled` 只接受 `0` 或 `1`，其他值使用默认值。

配置保存时先在同一目录生成临时文件，保留其他 INI 项并完整写入、刷新到磁盘，最后替换 `config.ini`。写入或替换失败时保留原文件，并清理临时文件；当前映射修改仍在本次运行中生效。开机自启通过注册表单独修改，不受 INI 保存结果影响。
