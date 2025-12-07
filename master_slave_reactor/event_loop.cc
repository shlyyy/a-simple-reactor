#include "event_loop.h"

#include <sys/socket.h>
#include <unistd.h>

#include <cerrno>
#include <cstring>
#include <ctime>

#include "logger.h"
#include "network_utils.h"

namespace reactor {

EventLoop::EventLoop(std::unique_ptr<IMessageHandler> handler, size_t worker_threads, int idle_timeout_seconds)
    : epoll_fd_(-1),
      timer_fd_(-1),
      event_fd_(-1),
      new_conn_event_fd_(-1),
      handler_(std::move(handler)),
      thread_pool_(worker_threads),
      idle_timeout_(idle_timeout_seconds),
      running_(true) {
    Initialize();
    LOG_INFO("EventLoop initialized (idle_timeout={}s)", idle_timeout_);
}

EventLoop::~EventLoop() {
    Stop();
    // Close all connections
    for (auto &kv : connections_) {
        if (kv.second) {
            kv.second->CloseFd();
        }
    }
    connections_.clear();

    if (timer_fd_ != -1) {
        ::close(timer_fd_);
    }
    if (event_fd_ != -1) {
        ::close(event_fd_);
    }
    if (new_conn_event_fd_ != -1) {
        ::close(new_conn_event_fd_);
    }
    if (epoll_fd_ != -1) {
        ::close(epoll_fd_);
    }
}

void EventLoop::Initialize() {
    epoll_fd_ = epoll_create1(0);
    if (epoll_fd_ == -1) {
        LOG_PERROR("epoll_create1 failed");
        throw std::runtime_error("epoll_create1 failed");
    }

    // Create timerfd for periodic cleanup
    timer_fd_ = timerfd_create(CLOCK_MONOTONIC, TFD_NONBLOCK | TFD_CLOEXEC);
    if (timer_fd_ == -1) {
        LOG_PERROR("timerfd_create failed");
        throw std::runtime_error("timerfd_create failed");
    }
    struct itimerspec its {};
    its.it_interval.tv_sec = 5;
    its.it_value.tv_sec = 5;
    if (timerfd_settime(timer_fd_, 0, &its, nullptr) == -1) {
        LOG_PERROR("timerfd_settime failed");
        throw std::runtime_error("timerfd_settime failed");
    }
    epoll_event tev{};
    tev.events = EPOLLIN | EPOLLET;
    tev.data.fd = timer_fd_;
    if (epoll_ctl(epoll_fd_, EPOLL_CTL_ADD, timer_fd_, &tev) == -1) {
        LOG_PERROR("epoll_ctl add timer_fd failed");
        throw std::runtime_error("epoll_ctl failed");
    }

    // Create eventfd for worker->main notifications
    event_fd_ = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
    if (event_fd_ == -1) {
        LOG_PERROR("eventfd failed");
        throw std::runtime_error("eventfd failed");
    }
    epoll_event ef{};
    ef.events = EPOLLIN | EPOLLET;
    ef.data.fd = event_fd_;
    if (epoll_ctl(epoll_fd_, EPOLL_CTL_ADD, event_fd_, &ef) == -1) {
        LOG_PERROR("epoll_ctl add event_fd failed");
        throw std::runtime_error("epoll_ctl failed");
    }

    // Create eventfd for new connection notifications
    new_conn_event_fd_ = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
    if (new_conn_event_fd_ == -1) {
        LOG_PERROR("eventfd failed");
        throw std::runtime_error("eventfd failed");
    }
    epoll_event ncef{};
    ncef.events = EPOLLIN | EPOLLET;
    ncef.data.fd = new_conn_event_fd_;
    if (epoll_ctl(epoll_fd_, EPOLL_CTL_ADD, new_conn_event_fd_, &ncef) == -1) {
        LOG_PERROR("epoll_ctl add new_conn_event_fd failed");
        throw std::runtime_error("epoll_ctl failed");
    }

    events_.resize(1024);
}

void EventLoop::AddNewConnection(ConnectionPtr conn) {
    {
        std::lock_guard<std::mutex> lg(new_conn_mutex_);
        pending_new_connections_.push_back(conn);
    }
    uint64_t one = 1;
    ssize_t wr = write(new_conn_event_fd_, &one, sizeof(one));
    (void)wr;  // best-effort notify
}

void EventLoop::Run() {
    while (running_) {
        int timeout_ms = 1000;
        int max_events = static_cast<int>(events_.size());
        int n = epoll_wait(epoll_fd_, events_.data(), max_events, timeout_ms);
        if (n == -1) {
            if (errno == EINTR) {
                continue;
            }
            LOG_PERROR("epoll_wait failed");
            break;
        }
        if (n == 0) {
            continue;
        }
        if (n == max_events) {
            events_.resize(max_events * 2);
        }

        for (int i = 0; i < n; ++i) {
            epoll_event &ev = events_[i];
            int fd = ev.data.fd;
            uint32_t evflags = ev.events;

            if (evflags & (EPOLLERR | EPOLLHUP | EPOLLRDHUP)) {
                LOG_WARN("connection {} error/hup, cleaning", fd);
                CleanupConnection(fd);
                continue;
            }

            if (fd == timer_fd_) {
                uint64_t expirations = 0;
                ssize_t bytes_read = read(timer_fd_, &expirations, sizeof(expirations));
                (void)bytes_read;
                PerformPeriodicCleanup();
            } else if (fd == event_fd_) {
                // Worker threads notified main thread: read counter and process pending writes
                uint64_t counter = 0;
                ssize_t br = read(event_fd_, &counter, sizeof(counter));
                (void)br;
                ProcessPendingWrites();
            } else if (fd == new_conn_event_fd_) {
                // Master reactor notified main thread of new connections
                uint64_t counter = 0;
                ssize_t br = read(new_conn_event_fd_, &counter, sizeof(counter));
                (void)br;
                ProcessPendingNewConnections();
            } else {
                if (evflags & EPOLLIN) {
                    HandleRead(fd);
                }
                if (evflags & EPOLLOUT) {
                    HandleWrite(fd);
                }
            }
        }
    }
}

void EventLoop::Stop() {
    running_ = false;
}

void EventLoop::AddConnection(ConnectionPtr conn) {
    int fd = conn->Fd();
    if (fd < 0) {
        LOG_ERROR("Invalid connection fd");
        return;
    }

    if (!NetworkUtils::SetNonblocking(fd)) {
        LOG_ERROR("SetNonblocking failed for fd={}", fd);
        conn->CloseFd();
        return;
    }
    NetworkUtils::SetTcpKeepalive(fd);

    epoll_event e{};
    e.events = EPOLLIN | EPOLLET;
    e.data.fd = fd;
    if (epoll_ctl(epoll_fd_, EPOLL_CTL_ADD, fd, &e) == -1) {
        LOG_PERROR("epoll_ctl add conn_fd failed");
        conn->CloseFd();
        return;
    }

    connections_.emplace(fd, conn);
    LOG_INFO("Added connection fd={} to EventLoop", fd);
}

void EventLoop::ProcessPendingNewConnections() {
    std::vector<ConnectionPtr> new_conns;
    {
        std::lock_guard<std::mutex> lg(new_conn_mutex_);
        new_conns.swap(pending_new_connections_);
    }

    for (auto &conn : new_conns) {
        AddConnection(conn);
    }
}

void EventLoop::HandleRead(int fd) {
    auto it = connections_.find(fd);
    if (it == connections_.end()) {
        return;
    }
    auto conn = it->second;

    constexpr size_t kBufSize = 4096;
    char buffer[kBufSize];

    while (true) {
        ssize_t n = ::recv(fd, buffer, sizeof(buffer), 0);
        if (n > 0) {
            conn->AppendRead(buffer, static_cast<size_t>(n));
        } else if (n == 0) {
            LOG_INFO("peer closed connection fd={}", fd);
            CleanupConnection(fd);
            return;
        } else {
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                break;
            }
            if (errno == EINTR) {
                continue;
            }
            LOG_PERROR("recv failed");
            CleanupConnection(fd);
            return;
        }
    }

    // Copy data out (event loop thread owns read_buffer_; we pass a snapshot to worker)
    std::vector<char> data_snapshot = conn->ReadBuffer();

    // Clear event loop thread read buffer (we already copied). business handled in worker
    conn->ClearRead();

    // Submit the business task to thread pool.
    // After the handler writes response into conn->write_buffer_, we need to notify event loop so it can add EPOLLOUT.
    // We do this by pushing fd into pending_writes_ and writing to event_fd_.
    int fd_for_notify = fd;
    auto handler_ptr = handler_.get();
    auto &pool = thread_pool_;

    pool.Submit([this, handler_ptr, conn, data_snapshot, fd_for_notify]() {
        try {
            handler_ptr->OnMessage(conn, data_snapshot);  // worker thread executes business logic
        } catch (const std::exception &e) {
            LOG_ERROR("handler exception in worker: {}", e.what());
        } catch (...) {
            LOG_ERROR("handler unknown exception in worker");
        }

        // Mark fd as pending write and notify event loop via eventfd
        {
            std::lock_guard<std::mutex> lg(pending_mutex_);
            // Use set-like behavior to avoid duplicate entries
            if (pending_writes_set_.insert(fd_for_notify).second) {
                pending_writes_vec_.push_back(fd_for_notify);
            }
        }
        uint64_t one = 1;
        ssize_t wr = write(event_fd_, &one, sizeof(one));
        (void)wr;  // best-effort notify
    });
}

void EventLoop::HandleWrite(int fd) {
    auto it = connections_.find(fd);
    if (it == connections_.end()) {
        return;
    }
    auto conn = it->second;

    while (true) {
        const char *ptr = nullptr;
        size_t len = 0;
        if (!conn->GetWriteRegion(ptr, len) || ptr == nullptr || len == 0) {
            break;
        }

        ssize_t n = ::send(fd, ptr, len, MSG_NOSIGNAL);
        if (n > 0) {
            conn->AdvanceWrite(static_cast<size_t>(n));
            continue;
        } else if (n == 0) {
            LOG_WARN("send returned 0 on fd={}", fd);
            CleanupConnection(fd);
            return;
        } else {
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                break;
            }
            if (errno == EINTR) {
                continue;
            }
            LOG_PERROR("send failed");
            CleanupConnection(fd);
            return;
        }
    }

    // After attempting write, modify epoll interest accordingly
    if (conn->WritePending() == 0) {
        ModifyEvent(fd, EPOLLIN);
    } else {
        ModifyEvent(fd, EPOLLIN | EPOLLOUT);
    }
}

void EventLoop::CleanupConnection(int fd) {
    epoll_ctl(epoll_fd_, EPOLL_CTL_DEL, fd, nullptr);
    auto it = connections_.find(fd);
    if (it != connections_.end()) {
        it->second->CloseFd();
        connections_.erase(it);
        LOG_INFO("closed connection {}", fd);
    } else {
        ::close(fd);
    }
}

void EventLoop::ModifyEvent(int fd, uint32_t events) {
    epoll_event ev{};
    ev.events = events | EPOLLET;
    ev.data.fd = fd;
    if (epoll_ctl(epoll_fd_, EPOLL_CTL_MOD, fd, &ev) == -1) {
        if (errno == ENOENT) {
            if (epoll_ctl(epoll_fd_, EPOLL_CTL_ADD, fd, &ev) == -1) {
                LOG_PERROR("epoll_ctl ADD in ModifyEvent failed");
            }
        } else {
            LOG_PERROR("epoll_ctl MOD failed");
        }
    }
}

void EventLoop::PerformPeriodicCleanup() {
    std::time_t now = std::time(nullptr);
    std::vector<int> to_close;
    for (auto &kv : connections_) {
        auto conn = kv.second;
        if (!conn) {
            continue;
        }
        auto idle = now - conn->LastActive();
        if (idle >= idle_timeout_) {
            to_close.push_back(kv.first);
        }
    }
    for (int fd : to_close) {
        LOG_INFO("connection {} idle for >= {}s, closing", fd, idle_timeout_);
        CleanupConnection(fd);
    }
}

void EventLoop::ProcessPendingWrites() {
    std::vector<int> pending_copy;
    {
        std::lock_guard<std::mutex> lg(pending_mutex_);
        pending_copy.swap(pending_writes_vec_);
        pending_writes_set_.clear();
    }
    for (int fd : pending_copy) {
        // If connection still exists, make sure EPOLLOUT is set
        if (connections_.count(fd)) {
            ModifyEvent(fd, EPOLLIN | EPOLLOUT);
        }
    }
}

}  // namespace reactor
