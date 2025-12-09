# C++ 网络编程练习场

本仓库包含两个相互独立的网络编程模块与示例，均使用现代 C++ 与 CMake 构建：

- io_multiplexing：以头文件为主的最小 TCP 服务端/客户端示例，涵盖 `select`/`poll`/`epoll`，默认示例为边缘触发（EPOLLET）的 epoll 服务端。
- master_slave_reactor：更贴近生产的主从 Reactor 框架，包含连接管理、消息处理接口、线程池与示例客户端/服务端，并集成 `spdlog` 做结构化日志。

两个模块都会在 `bin/` 下生成可执行文件，便于直接运行测试。

## 环境要求

- Linux（在类 Ubuntu 环境测试）
- CMake >= 3.16
- C++17 编译器（g++/clang++）
- make 或 Ninja（CMake 使用你的默认生成器）

可选：
- 首次构建需要网络以自动下载 `spdlog`（若系统未预装）

## 项目结构

```
.
├── CMakeLists.txt               # 顶层，添加两个子模块并设置 bin 输出目录
├── compile.sh                   # 便利脚本：配置/构建/清理
├── io_multiplexing/             # 头文件库 + 服务端/客户端示例
│   ├── CMakeLists.txt
│   ├── server.cpp               # 运行边缘触发 EpollServer（127.0.0.1:9091）
│   ├── client.cpp               # 简易交互式 TCP 客户端
│   ├── epoll_server_et.hpp      # 使用 EPOLLET 的 epoll 服务端，维护读/写缓冲
│   ├── socket_helper.hpp        # 极简 socket RAII 封装
│   └── …（select/poll 变体头文件，可在 server.cpp 中切换）
└── master_slave_reactor/        # 主从 Reactor 框架与示例
    ├── CMakeLists.txt
    ├── acceptor.*               # 监听与接受连接
    ├── connection.*             # 连接对象，读/写缓冲
    ├── event_loop.*             # 每个从 Reactor 的事件循环
    ├── logger.*                 # 基于 spdlog 的日志工具
    ├── master_reactor.*         # 主 Reactor：accept + 分发到从 Reactor
    ├── message_handler.*        # 消息处理接口（策略模式）
    ├── network_utils.*          # socket 相关工具
    ├── reactor_manager.*        # 统一启动/停止/信号处理
    ├── thread_pool.*            # 工作线程处理业务
    ├── example_server.cc        # 使用自定义 Handler 的示例服务端
    └── example_client.cc        # 交互式客户端
```

构建产物位于 `build/`，可执行文件位于 `bin/io_multiplexing/` 与 `bin/master_slave_reactor/`。

## 快速开始

### 构建（Release）

你可以使用提供的脚本：

```bash
./compile.sh
```

- 脚本执行 `cmake -S . -B build -DCMAKE_BUILD_TYPE=Release`
- 使用所有可用核进行并行编译
- 最后打印 `bin/` 目录的简短树形结构

清理：

```bash
./compile.sh clean
```

### 可执行目标

构建完成后将生成以下可执行文件：

- `bin/io_multiplexing/server`
- `bin/io_multiplexing/client`
- `bin/master_slave_reactor/example_server`
- `bin/master_slave_reactor/example_client`

### 运行：io_multiplexing

启动边缘触发（EPOLLET）的示例服务端（默认监听 `127.0.0.1:9091`）：

```bash
bin/io_multiplexing/server
```

在另一个终端运行客户端：

```bash
bin/io_multiplexing/client
```

- 在终端输入一行并回车，客户端会发送数据并打印服务端响应。
- 服务端行为：读事件到来时循环读取直到 `EAGAIN`，把数据累积到读缓冲并准备回写；当写缓冲有待发送数据时注册 `EPOLLOUT`，写事件到来时尽可能把缓冲发送完后移除 `EPOLLOUT`。

说明：
- 服务端使用非阻塞套接字与 EPOLLET（边缘触发）语义。
- 在错误、`HUP`、或客户端断开时关闭连接并清理。

### 运行：master_slave_reactor

启动示例服务端（默认参数如下）：

```bash
bin/master_slave_reactor/example_server [port] [num_slave_reactors] [worker_threads_per_slave]
```

默认值：
- IP：`127.0.0.1`
- 端口：`9091`（`master_slave_reactor/example_server.cc:40`）
- 从 Reactor 个数：`4`
- 每个从 Reactor 的工作线程数：`4`
- 空闲连接清理超时：`60s`

示例：

```bash
bin/master_slave_reactor/example_server 9091 4 4
```

使用 Ctrl+C 停止；信号由 `SignalHandler` 处理以实现优雅关闭（`master_slave_reactor/example_server.cc:56-58`）。

连接客户端：

```bash
bin/master_slave_reactor/example_client [server_ip] [server_port]
```

示例：

```bash
bin/master_slave_reactor/example_client 127.0.0.1 9091
```

- 在客户端输入要发送的消息；服务端通过 `CustomHandler` 回覆 `Server received: <message>`（`master_slave_reactor/example_server.cc:14-18`）。

## 模块详解

### io_multiplexing（头文件库 + 示例）

关键组件：
- `socket_helper.hpp`：基础的 socket RAII 封装，设置 `SO_REUSEADDR/PORT`，提供 `bind/listen/accept` 等便利函数。
- `epoll_server_et.hpp`：边缘触发（EPOLLET）方式的高性能 IO，维护每连接读/写缓冲，根据写缓冲状态在 epoll 中动态启用/移除 `EPOLLOUT`。
- 示例服务入口位于 `io_multiplexing/server.cpp:15`，默认监听 `127.0.0.1:9091`。

服务端流程（EPOLLET）：
1. 绑定并监听，设置非阻塞。
2. 在 epoll 中注册监听 fd（`EPOLLIN|EPOLLET`）。
3. 循环 `epoll_wait`；在可读事件中非阻塞接受尽可能多的连接。
4. 在连接的可读事件中循环 `recv` 直到 `EAGAIN`，累积到读缓冲。
5. 生成响应并启用 `EPOLLOUT`。
6. 在可写事件中循环 `send` 直到 `EAGAIN` 或写缓冲耗尽；随后移除 `EPOLLOUT`。
7. 发生错误/挂断时清理连接。

### master_slave_reactor（库 + 示例）

设计要点：
- 主 Reactor 接受新连接并以**轮询（round-robin）**分发到多个从 Reactor（`master_slave_reactor/master_reactor.cc:141-149`）。
- 每个从 Reactor 拥有独立的 `EventLoop` 与 `ThreadPool`，负责 IO 与业务任务（`master_slave_reactor/event_loop.h:21-24`，`thread_pool.*`）。
- 业务通过 `IMessageHandler::OnMessage` 定义（`master_slave_reactor/message_handler.h:14`），示例包含 `EchoHandler`（`message_handler.cc:7-15`）。
- `ReactorManager` 统一创建/启动/停止主从 Reactor，并设置忽略 `SIGPIPE` 和初始化日志（`master_slave_reactor/reactor_manager.cc:9-14, 41-51`）。
- 集成 `spdlog` 做结构化日志（若系统无，则通过 CMake `FetchContent` 自动拉取，见 `master_slave_reactor/CMakeLists.txt:7-27`）。

事件循环细节（从 Reactor 的 `EventLoop`）：
- 采用 `epoll` + 非阻塞 IO，额外使用 `timerfd` 做**周期性清理**（默认 5s 一次，`master_slave_reactor/event_loop.cc:60-76`），按连接的最近活跃时间关闭超时连接（`master_slave_reactor/event_loop.cc:360-376`）。
- 使用 `eventfd` 作为**工作线程到主事件循环的通知**：业务线程写入响应后，通知事件循环设置 `EPOLLOUT`（`master_slave_reactor/event_loop.cc:267-287, 379-392`）。
- 使用另一 `eventfd` 实现**主 Reactor 到从 Reactor 的新连接通知**，由主 Reactor 调用 `AddNewConnection` 推入队列并写通知（`master_slave_reactor/event_loop.cc:111-119, 211-221`；主 Reactor 中的分发见 `master_slave_reactor/master_reactor.cc:126-131`）。

连接与缓冲：
- `Connection` 持有读/写缓冲；读缓冲只在事件循环线程访问，写缓冲通过互斥量保护（`master_slave_reactor/connection.h:50-57`）。
- 读事件中先把数据追加到读缓冲，然后把其快照交给工作线程处理，随即清空事件循环的读缓冲（`master_slave_reactor/event_loop.cc:233-259`）。
- 写事件中按写指针分片发送，直到缓冲清空或返回 `EAGAIN`，并动态修改 epoll 关注集合（`master_slave_reactor/event_loop.cc:297-331`）。

网络工具与日志：
- `NetworkUtils` 提供设置非阻塞与 TCP 保活（`master_slave_reactor/network_utils.cc:10-38`）。
- `Logger` 基于 `spdlog`，提供便捷宏与错误输出（`master_slave_reactor/logger.h:36-48`，初始化见 `logger.cc:7-13`）。

## 构建说明

- 若系统未安装 `spdlog`，CMake 将自动下载 `gabime/spdlog@v1.13.0` 并构建静态库（`master_slave_reactor/CMakeLists.txt`）。
- 你可以在顶层 `CMakeLists.txt` 中切换编译器（示例已给出 clang/clang++ 的注释行），或在命令行设置 `CXX` 环境变量。
- 本仓库提供 `.clang-format`，可统一代码风格（可使用 `clang-format` 本地格式化）。

## 故障排查

- 端口被占用：修改示例服务端的端口或关闭占用端口的进程。
- 脚本权限：确保 `compile.sh` 可执行。
  ```bash
  chmod +x compile.sh
  ```
- 构建时下载 `spdlog` 失败：请确保可以访问 GitHub 或通过包管理器预先安装 `spdlog`。
- 客户端无法连接：确认服务端已启动且监听正确的 IP/端口（默认 `127.0.0.1:9091`）。
- io_multiplexing 服务端无输出：其为**边缘触发**模型，请确保输入后回车；必要时检查终端缓冲与客户端是否按行发送。

——

若你希望进一步扩展（例如替换业务 Handler、增加协议解析或指标采集），建议从 `IMessageHandler` 与 `EventLoop` 的交互入手，并保持写缓冲通知机制（`eventfd` + `EPOLLOUT`）的一致性，以确保在高并发场景下的可预测吞吐与延迟。

