#include "master_reactor.h"

#include <arpa/inet.h>
#include <unistd.h>

#include <cerrno>
#include <cstring>

#include "logger.h"
#include "network_utils.h"

namespace reactor {

MasterReactor::MasterReactor(const std::string& ip, uint16_t port,
                             std::vector<std::unique_ptr<EventLoop>>* slave_reactors)
    : epoll_fd_(-1),
      acceptor_(ip, port),
      listen_fd_(acceptor_.Fd()),
      slave_reactors_(slave_reactors),
      next_slave_index_(0),
      running_(true) {
    if (listen_fd_ < 0) {
        throw std::runtime_error("invalid listen fd");
    }
    Initialize();
    LOG_INFO("MasterReactor initialized");
}

MasterReactor::~MasterReactor() {
    Stop();
    if (epoll_fd_ != -1) {
        ::close(epoll_fd_);
    }
}

void MasterReactor::Initialize() {
    epoll_fd_ = epoll_create1(0);
    if (epoll_fd_ == -1) {
        LOG_PERROR("epoll_create1 failed");
        throw std::runtime_error("epoll_create1 failed");
    }

    if (!NetworkUtils::SetNonblocking(listen_fd_)) {
        throw std::runtime_error("set_nonblocking listen fd failed");
    }

    epoll_event ev{};
    ev.events = EPOLLIN | EPOLLET;
    ev.data.fd = listen_fd_;
    if (epoll_ctl(epoll_fd_, EPOLL_CTL_ADD, listen_fd_, &ev) == -1) {
        LOG_PERROR("epoll_ctl add listen fd failed");
        ::close(epoll_fd_);
        throw std::runtime_error("epoll_ctl failed");
    }

    events_.resize(1024);
}

void MasterReactor::Run() {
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
            epoll_event& ev = events_[i];
            int fd = ev.data.fd;
            uint32_t evflags = ev.events;

            if (evflags & (EPOLLERR | EPOLLHUP | EPOLLRDHUP)) {
                if (fd == listen_fd_) {
                    LOG_ERROR("listen fd error/hup");
                    running_ = false;
                    break;
                }
            }

            if (fd == listen_fd_) {
                HandleAccept();
            }
        }
    }
}

void MasterReactor::Stop() {
    running_ = false;
}

void MasterReactor::HandleAccept() {
    while (true) {
        sockaddr_in client_addr{};
        socklen_t client_len = sizeof(client_addr);
        int conn_fd = ::accept(listen_fd_, reinterpret_cast<sockaddr*>(&client_addr), &client_len);
        if (conn_fd == -1) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                break;
            }
            if (errno == EINTR) {
                continue;
            }
            LOG_PERROR("accept failed");
            break;
        }

        // Select a slave reactor for this connection
        EventLoop* slave = SelectSlaveReactor();
        if (!slave) {
            LOG_ERROR("No slave reactor available");
            ::close(conn_fd);
            continue;
        }

        // Create connection and add to selected slave reactor
        // auto conn = std::make_shared<Connection>(conn_fd);
        // slave->AddConnection(conn);
        auto conn = std::make_shared<Connection>(conn_fd);
        slave->AddNewConnection(conn);

        char ipbuf[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &client_addr.sin_addr, ipbuf, sizeof(ipbuf));
        LOG_INFO(
            "accepted connection fd={} from {}:{}, assigned "
            "to slave reactor",
            conn_fd, ipbuf, ntohs(client_addr.sin_port));
    }
}

EventLoop* MasterReactor::SelectSlaveReactor() {
    if (slave_reactors_->empty()) {
        return nullptr;
    }
    // Round-robin load balancing
    size_t index = next_slave_index_ % slave_reactors_->size();
    next_slave_index_++;
    return (*slave_reactors_)[index].get();
}

}  // namespace reactor
