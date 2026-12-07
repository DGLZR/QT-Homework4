# 多线程多用户聊天室（实验四）

基于 Qt 6 + TCP Socket + QThread + JSON 的多用户聊天室，采用 `subdirs` 组织为共享协议、服务器和客户端三个子项目。

## 工程结构

```text
ChatRoom/
├── ChatRoom.pro          # subdirs 根工程
├── shared/
│   ├── protocol.h/cpp    # 一行一个 JSON 数据包，统一客户端/服务器协议
│   └── shared.pro
├── server/
│   ├── chatserver.h/cpp  # QTcpServer、用户表、广播/私聊、断线清理
│   ├── clientworker.h/cpp# 每个连接一个 QThread，Socket 在 worker 线程读写
│   ├── mainwindow.h/cpp  # 服务器监控界面
│   ├── protocol_test.cpp # 协议边界测试
│   └── server.pro
└── client/
    ├── chatclient.h/cpp  # QTcpSocket、JSON 解析、消息信号
    ├── mainwindow.h/cpp  # 登录页/聊天页、用户列表、私聊
    └── client.pro
```

## 运行方法

### 方法一：Qt Creator

1. 打开 `ChatRoom/ChatRoom.pro`。
2. 选择 Desktop Qt 6.x MinGW 64-bit 构建套件。
3. 分别运行 `ChatServer` 和 `ChatClient`。
4. 服务器默认端口为 `6029`，客户端默认连接 `127.0.0.1:6029`。

### 方法二：打包好的 exe

进入 `ChatServer_pkg` 双击 `ChatServer.exe`，再分别启动三个 `ChatClient_pkg/ChatClient.exe`，填写不同昵称即可。

服务器命令行：

```bash
ChatServer.exe --port 6029 --log-file server.log
```

客户端自动化演示：

```bash
ChatClient.exe --port 6029 --auto 甲
ChatClient.exe --port 6029 --auto 乙
ChatClient.exe --port 6029 --auto 丙
```

## 线程与同步设计

- `QTcpServer` 在 GUI 主线程监听；每接入一个连接，就创建 `ClientWorker + QThread`。
- `QTcpSocket` 的 `setSocketDescriptor()`、`readyRead`、`write()`、`close()` 都在对应 worker 线程执行。
- worker 通过 `Qt::QueuedConnection` 把完整 JSON 包交给服务器主线程。
- 用户表、昵称查重、广播和私聊只在服务器主线程处理，避免多个线程同时修改用户表。
- worker 发送队列由 `QMutex + QQueue<QByteArray> + QSemaphore(64)` 保护；队列满时断开慢客户端，避免无限积压。
- 断开信号 queued 回主线程清理用户表并广播最新用户列表；worker 使用 `deleteLater`，线程使用 `quit`。

## 已验证场景

- 3 个客户端同时在线，用户列表一致。
- 广播消息每个客户端恰好收到一次。
- 私聊只发送给目标用户。
- 重复昵称、非法 JSON、空昵称返回错误并断开。
- 客户端异常退出后用户列表同步更新。
- 50 条快速消息按顺序到达，无丢失、无重复。
- 超过 64KB 的数据包被安全断开。
- 服务器关闭时向在线客户端发送 `goodbye`，端口释放，进程干净退出。

## 实验报告

报告见 `实验四报告.docx`，功能截图见 `截图/`，测试视频见 `测试视频.mp4`。
