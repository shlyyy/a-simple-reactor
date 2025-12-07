#include "acceptor.h"

#include <arpa/inet.h>
#include <fcntl.h>
#include <unistd.h>

#include "logger.h"
#include "network_utils.h"

namespace reactor {

Acceptor::Acceptor(const std::string& ip, uint16_t port) : listen_fd_(-1) {
    listen_fd_ = ::socket(AF_INET, SOCK_STREAM, 0);
    if (listen_fd_ == -1) {
        LOG_PERROR("socket failed");
        throw std::runtime_error("socket failed");
    }

    int opt = 1;
    setsockopt(listen_fd_, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
#ifdef SO_REUSEPORT
    setsockopt(listen_fd_, SOL_SOCKET, SO_REUSEPORT, &opt, sizeof(opt));
#endif

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    if (inet_pton(AF_INET, ip.c_str(), &addr.sin_addr) != 1) {
        LOG_ERROR("inet_pton failed for ip: {}", ip);
        ::close(listen_fd_);
        throw std::runtime_error("inet_pton failed");
    }

    if (bind(listen_fd_, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == -1) {
        LOG_PERROR("bind failed");
        ::close(listen_fd_);
        throw std::runtime_error("bind failed");
    }

    if (listen(listen_fd_, SOMAXCONN) == -1) {
        LOG_PERROR("listen failed");
        ::close(listen_fd_);
        throw std::runtime_error("listen failed");
    }

    // Set FD_CLOEXEC flag: close file descriptor on exec()
    // This prevents the file descriptor from being inherited by child processes
    // created via exec() system calls
    int flags = fcntl(listen_fd_, F_GETFD);
    if (flags != -1) {
        fcntl(listen_fd_, F_SETFD, flags | FD_CLOEXEC);
    }

    // Note: Non-blocking mode is set in MasterReactor::Initialize()
    // because it needs to be set before adding to epoll with EPOLLET
    // Setting it here would also work, but we keep the responsibility
    // in MasterReactor for consistency

    LOG_INFO("Listening on {}:{}", ip, port);
}

Acceptor::~Acceptor() {
    if (listen_fd_ != -1) {
        ::close(listen_fd_);
    }
}

}  // namespace reactor
