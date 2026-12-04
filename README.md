# GhostCapSpeed

Windows x64 网络消息拦截与本地调试工具，以 DLL 形式注入目标进程，提供：

- 发送 / 接收钩子与消息观察
- 数据包构造与字段改写（用于本地联调与协议研究）
- Lua 脚本执行入口
- 运行时配置与 Win32 设置窗口
- 日志输出与调试开关

> 本仓库是**通用源码骨架**，不包含任何具体游戏版本的内存地址、特征码、资源数据或发布产物。

## 仓库范围

| 内容 | 是否包含 | 说明 |
|---|---|---|
| 通用 C++ 源码（钩子、消息、UI、配置、日志） | ✅ | `Src/` |
| 游戏内存地址 / 特征码 | ❌ | `Src/Offsets.h` 中的数值已全部置零 |
| 资源 Payload 数据 | ❌ | `Src/payload_227.h` 仅保留占位定义 |
| VMProtect SDK | ❌ | 商业组件，需自行获取；Release 配置已移除 `VMP_DEBUG` |
| 构建产物 / 发布包 / 更新工具 / 内部文档 | ❌ | 不参与开源 |

若要实际使用，需要自行补齐：

1. `Src/Offsets.h`：目标版本各函数的模块相对地址与特征码
2. `Src/payload_227.h`：所需的 payload 数据
3. 可选：VMProtect SDK（恢复 `VMP_DEBUG` 宏与 include/lib 配置）

## 构建

- Visual Studio 2022 或更高版本
- 平台工具集：`v145`
- 配置：`x64` / `Debug` 或 `Release`
- 输出：`bin\x64\<Configuration>\GhostCapSpeed.dll`

仓库未包含 `.vcxproj.user`，首次打开需自行确认输出目录与调试命令。

## 目录

```
GhostCapSpeed.sln
Src/
  dllmain.cpp            入口与初始化
  Handler.cpp            消息处理
  PacketData.cpp         数据包构造与发送
  ReceiveCall.cpp        接收链路
  MessageInterceptor.*   拦截器
  Offsets.h              地址/特征码占位表
  payload_227.h          Payload 占位
  SettingsWindow.*       设置界面
  Config.* / Filer.*     配置读写
  LuaExecutor.*          Lua 执行
  ...
```

## 免责声明

本项目仅用于个人学习、协议研究与本地调试。请勿用于破坏游戏公平性、侵犯他人权益或违反目标服务条款的用途。使用者需自行承担因使用本代码产生的一切后果，并确保行为符合所在地法律法规。
