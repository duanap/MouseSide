# 从源码构建

在仓库根目录执行命令。Windows 用户也可以运行 [build_msvc.bat](../build_msvc.bat)。从旧版切换后建议使用全新构建目录。

## Visual Studio

环境：Visual Studio 2022（含「使用 C++ 的桌面开发」工作负载）+ CMake ≥ 3.20。

```bat
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

产物：`build\Release\MouseSide.exe`

Release 配置默认静态链接 C 运行时（`/MT`），不依赖 VC 运行库，可单独拷贝到任意目录运行。

## MinGW-w64

```bash
cmake -S . -B build-mingw -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_SYSTEM_NAME=Windows \
  -DCMAKE_CXX_COMPILER=x86_64-w64-mingw32-g++ \
  -DCMAKE_RC_COMPILER=x86_64-w64-mingw32-windres
cmake --build build-mingw
```

## 版本管理

只在 [VERSION](../VERSION) 维护主版本、次版本和修订号。使用三段十进制整数，每段 0 到 65535，不含前导零或 v 前缀。修改后重新构建，CMake 会更新生成目录中的头文件、应用清单和 Windows 资源脚本。窗口显示 v 前缀，文件与产品版本及应用清单在末尾追加 .0。

发布前核对 [更新日志](../CHANGELOG.md)、程序版本和文件属性。构建不会覆盖 dist 中的历史程序。运行 [回归测试](testing.md) 后再分发。

## 持续集成与发布

Windows 上使用 PowerShell 7 执行 `./scripts/verify.ps1`，运行 MSVC 构建、CTest、版本与归档校验。CI 在主分支推送和拉取请求中执行同一脚本。产物位于 `out/package`，包括 EXE、便携包及 SHA-256 清单。

发布时在更新日志中添加形如 `## 1.2.3` 的独立标题及条目。从 main 手动运行 Release，输入与 VERSION 相同的版本号。工作流重新执行 CI，校验通过后使用同次运行的产物创建发行版。普通推送不会发布。
