# C++ Networking Playground

This repository contains two independent networking modules and examples built with modern C++ and CMake:

- io_multiplexing: Minimal, header-driven examples of TCP server/client using select/poll/epoll. The default example demonstrates an edge-triggered epoll server with read/write buffers.
- master_slave_reactor: A production-style master–slave reactor framework with connection management, message handling interface, thread pools, and example client/server. It integrates spdlog for structured logging.

Both modules compile to runnable binaries into bin/ for easy testing.

## Requirements

- Linux (tested on Ubuntu-like environments)
- CMake >= 3.16
- A C++17 compiler (g++/clang++)
- make or Ninja (cmake will use your default generator)

Optional:
- Internet access the first time to fetch spdlog (if not installed system-wide)

## Project Structure

```
.
├── CMakeLists.txt               # Top-level, adds both modules and sets bin output
├── compile.sh                   # Convenience script to configure & build (and clean)
├── io_multiplexing/             # Header-only lib + server/client examples
│   ├── CMakeLists.txt
│   ├── server.cpp               # Runs EpollServer (ET) on 127.0.0.1:9091
│   ├── client.cpp               # Simple interactive TCP client
│   ├── epoll_server_et.hpp      # Edge-triggered epoll server, echo-style
│   ├── socket_helper.hpp        # Minimal socket RAII helpers
│   └── ... (poll/select variants - may be commented in server.cpp)
└── master_slave_reactor/        # Master–Slave reactor framework and examples
    ├── CMakeLists.txt
    ├── acceptor.*               # Accept incoming connections
    ├── connection.*             # Connection object, read/write buffers
    ├── event_loop.*             # Reactor loop per thread
    ├── logger.*                 # spdlog-based logger utilities
    ├── master_reactor.*         # Master reactor: accept + dispatch to slaves
    ├── message_handler.*        # IMessageHandler interface to process data
    ├── network_utils.*          # Utilities for sockets
    ├── reactor_manager.*        # Orchestrates reactors and lifecycle
    ├── thread_pool.*            # Worker threads for processing
    ├── example_server.cc        # Example server using CustomHandler
    └── example_client.cc        # Interactive client for testing
```

Build artifacts are generated under build/ and the executables are placed into bin/io_multiplexing/ and bin/master_slave_reactor/.

## Quick Start

### Build (Release)

You can use the provided script:

```bash
./compile.sh
```

- The script runs cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
- Then builds with all available cores
- Prints a short tree of the bin/ layout

To clean:

```bash
./compile.sh clean
```

### Targets

After building, you should see these executables:

- bin/io_multiplexing/server
- bin/io_multiplexing/client
- bin/master_slave_reactor/example_server
- bin/master_slave_reactor/example_client

### Run: io_multiplexing

Start the epoll (edge-triggered) server (defaults to 127.0.0.1:9091):

```bash
bin/io_multiplexing/server
```

In another terminal, run the simple client:

```bash
bin/io_multiplexing/client
```

- Type a line and press Enter. The client sends the data and prints the server response.
- Server behavior: it accumulates received data into a read buffer and prepares an echo-like response of the form "received <N> bytes: <prefix>...<suffix>". Write readiness is registered with EPOLLOUT and flushed progressively.

Notes:
- The server uses non-blocking sockets and EPOLLET (edge-triggered) semantics.
- Connections are closed on errors, HUP, or client disconnect.

### Run: master_slave_reactor

Start the example server (defaults indicated below):

```bash
bin/master_slave_reactor/example_server [port] [num_slave_reactors] [worker_threads_per_slave]
```

Defaults:
- IP: 127.0.0.1
- port: 9091
- num_slave_reactors: 4
- worker_threads_per_slave: 4
- idle_timeout: 60 seconds

Example:

```bash
bin/master_slave_reactor/example_server 9091 4 4
```

Stop with Ctrl+C; signals are handled to perform graceful shutdown.

Connect with the interactive client:

```bash
bin/master_slave_reactor/example_client [server_ip] [server_port]
```

Example:

```bash
bin/master_slave_reactor/example_client 127.0.0.1 9091
```

- Type messages to send; server replies with "Server received: <message>" via CustomHandler.

## Module Details

### io_multiplexing (Header-only + examples)

Key components:
- socket_helper.hpp: Basic RAII wrappers for client/server sockets, SO_REUSEADDR/PORT, bind/listen/accept helpers, and implicit int conversion to file descriptor.
- epoll_server_et.hpp: EpollServer using EPOLLET (edge-triggered) for high-performance IO. Maintains per-connection read/write buffers, toggles EPOLLOUT when data is ready to flush.

Server flow:
1. Bind and listen on ServerSocket, set non-blocking.
2. Register server fd in epoll with EPOLLIN|EPOLLET.
3. Loop epoll_wait; accept multiple connections in a non-blocking loop.
4. On EPOLLIN, read until EAGAIN, append to read buffer.
5. Prepare response and enable EPOLLOUT.
6. On EPOLLOUT, send until EAGAIN or buffer empty; then remove EPOLLOUT.
7. On HUP/ERR, close connection and cleanup.

Customization:
- server.cpp shows commented alternatives for select/poll servers (if you add select_server.hpp/poll_server.hpp implementations).

### master_slave_reactor (Library + examples)

Design highlights:
- Acceptors dispatch connections to a set of slave reactors.
- Each slave reactor owns an EventLoop and a ThreadPool to process IO and tasks.
- IMessageHandler interface defines OnMessage(ConnectionPtr, const std::vector<char>&) and Clone() for per-connection handler copies.
- ReactorManager coordinates startup/shutdown and signal handling.
- spdlog integration provides structured logging (auto-downloaded if not found system-wide via CMake FetchContent).

Example server:
- Defines a CustomHandler that appends a response to each Connection's write buffer.
- ReactorManager is started and joined; Ctrl+C or SIGTERM triggers Stop().

Example client:
- Simple TCP client with Connect/Send/Receive and an interactive loop.

## Building Notes

- spdlog is fetched automatically if not found: CMake downloads gabime/spdlog@v1.13.0 and builds a static library.
- Ensure your environment can reach GitHub or pre-install spdlog to avoid network dependency.
- You can switch compilers by uncommenting the lines in the top-level CMakeLists.txt (clang/clang++ paths) or by setting CXX on the command line.

## Troubleshooting

- Port already in use: change the port in example server or stop the conflicting process.
- Permission denied on scripts: make sure compile.sh is executable.
  ```bash
  chmod +x compile.sh
  ```
- Build fails fetching spdlog: install spdlog via your package manager or ensure network access.
- Client cannot connect: verify the server is running and listening on the correct IP/port (127.0.0.1:9091 by default).
- No output: the io_multiplexing/server uses edge-triggered epoll; ensure you send input and press Enter; check terminal buffering.

