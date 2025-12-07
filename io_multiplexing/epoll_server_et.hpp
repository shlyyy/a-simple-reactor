#pragma once
#include <fcntl.h>
#include <sys/epoll.h>
#include <sys/ioctl.h>

#include <algorithm>
#include <iostream>
#include <string>
#include <unordered_map>
#include <vector>

#include "socket_helper.hpp"

class EpollServer {
private:
    ServerSocket server_socket_;
    int epoll_fd_;
    std::vector<epoll_event> events_buffer_;
    static constexpr int MAX_EVENTS = 1024;
    // 读写分离模式，读写缓冲区
    std::unordered_map<int, std::pair<std::vector<char>, std::vector<char>>>
        connection_buffers_;

public:
    EpollServer(const std::string& ip_address = "127.0.0.1", int port = 9091,
                int backlog = 10)
        : server_socket_() {
        server_socket_.bind(ip_address, port);
        server_socket_.listen(backlog);
        set_non_blocking(server_socket_);

        events_buffer_.resize(MAX_EVENTS);

        epoll_fd_ = epoll_create1(0);

        epoll_event event;
        event.data.fd = server_socket_;
        event.events = EPOLLIN | EPOLLET;
        epoll_ctl(epoll_fd_, EPOLL_CTL_ADD, server_socket_, &event);
    }

    void start() {
        std::cout << "Epoll Server started, waiting for connections..."
                  << std::endl;
        int rcvbuf = 0;
        socklen_t optlen = sizeof(rcvbuf);
        getsockopt(server_socket_, SOL_SOCKET, SO_RCVBUF, &rcvbuf, &optlen);
        std::cout << "SO_RCVBUF = " << rcvbuf << std::endl;

        int bytes_avail = 0;
        ioctl(server_socket_, FIONREAD, &bytes_avail);
        std::cout << "bytes available to read = " << bytes_avail << std::endl;

        while (true) {
            int n_fds = epoll_wait(epoll_fd_, events_buffer_.data(),
                                   static_cast<int>(events_buffer_.size()), -1);
            if (n_fds == -1) {
                if (errno == EINTR) {
                    continue;
                }
                std::cerr << "epoll_wait failed" << std::endl;
                break;
            } else if (n_fds == 0) {
                continue;
            }
            for (int i = 0; i < n_fds; ++i) {
                epoll_event& event = events_buffer_[i];
                int fd = event.data.fd;
                if (fd == server_socket_) {
                    handle_accept();
                } else {
                    if (event.events & EPOLLIN) {
                        handle_read(fd);
                    }
                    if (event.events & EPOLLOUT) {
                        handle_write(fd);
                    }
                    if (event.events & (EPOLLHUP | EPOLLERR)) {
                        std::cerr << "Epoll error on fd " << fd << std::endl;
                        close_connection(fd);
                        continue;
                    }
                }
            }
        }
    }

private:
    void handle_accept() {
        while (true) {
            sockaddr_in client_addr;
            ClientSocket client_socket = server_socket_.accept(client_addr);
            if (client_socket == -1) {
                if (errno == EAGAIN || errno == EWOULDBLOCK) {
                    break;  // no more connections to accept
                } else if (errno == EINTR) {
                    continue;  // interrupted, try again
                } else {
                    std::cerr << "Accept failed" << std::endl;
                    break;
                }
            }
            set_non_blocking(client_socket);

            epoll_event event;
            event.data.fd = client_socket;
            event.events = EPOLLIN | EPOLLET;
            epoll_ctl(epoll_fd_, EPOLL_CTL_ADD, client_socket, &event);

            std::cout << "New connection from "
                      << inet_ntoa(client_addr.sin_addr) << ":"
                      << ntohs(client_addr.sin_port) << " on fd "
                      << client_socket << std::endl;
        }
    }

    // 循环读取直到EAGAIN
    void handle_read(int fd) {
        char buffer[4096];
        while (true) {
            ssize_t count = recv(fd, buffer, sizeof(buffer), 0);
            if (count < 0) {
                if (errno == EAGAIN || errno == EWOULDBLOCK) {
                    break;  // all data read
                } else if (errno == EINTR) {
                    continue;  // interrupted, try again
                } else {
                    std::cerr << "Read error on fd " << fd << std::endl;
                    close_connection(fd);
                    return;
                }
            } else if (count == 0) {
                // connection closed by client
                std::cout << "Client disconnected on fd " << fd << std::endl;
                close_connection(fd);
                return;
            }
            std::cout << "Read " << count << " bytes from fd " << fd
                      << std::endl;
            // Store received data in the read buffer
            auto& buffers = connection_buffers_[fd];
            buffers.first.insert(buffers.first.end(), buffer, buffer + count);
        }

        // handle received data

        // For demonstration, echo back the received data
        auto& buffers = connection_buffers_[fd];
        if (!buffers.first.empty()) {
            // buffers.second.insert(buffers.second.end(),
            // buffers.first.begin(),
            //                       buffers.first.end());
            // buffers.first.clear();
            // "reveived xxx bytes:  前几个字节+...+最后几个字节" ->
            // 输出到输出缓冲区
            std::string prefix =
                "received " + std::to_string(buffers.first.size()) + " bytes: ";
            std::string suffix = "...";
            std::string content;
            if (buffers.first.size() <= 30) {
                content =
                    std::string(buffers.first.begin(), buffers.first.end());
            } else {
                content =
                    std::string(buffers.first.begin(),
                                buffers.first.begin() + 15) +
                    suffix +
                    std::string(buffers.first.end() - 15, buffers.first.end());
            }
            buffers.second.insert(buffers.second.end(), prefix.begin(),
                                  prefix.end());
            buffers.second.insert(buffers.second.end(), content.begin(),
                                  content.end());
            buffers.first.clear();

            // Modify epoll event to include EPOLLOUT
            modify_epoll_event(fd, EPOLLIN | EPOLLOUT | EPOLLET);
        }
    }

    // 循环写直到EAGAIN或缓冲区空
    void handle_write(int fd) {
        auto& buffers = connection_buffers_[fd];
        while (!buffers.second.empty()) {
            ssize_t count =
                send(fd, buffers.second.data(), buffers.second.size(), 0);
            if (count == -1) {
                if (errno == EAGAIN || errno == EWOULDBLOCK) {
                    break;  // cannot write more now
                } else if (errno == EINTR) {
                    continue;  // interrupted, try again
                } else {
                    std::cerr << "Write error on fd " << fd << std::endl;
                    close_connection(fd);
                    return;
                }
            }
            buffers.second.erase(buffers.second.begin(),
                                 buffers.second.begin() + count);
        }

        // If all data has been sent, modify epoll event to remove EPOLLOUT
        if (buffers.second.empty()) {
            modify_epoll_event(fd, EPOLLIN | EPOLLET);
        }
    }

    void close_connection(int fd) {
        epoll_ctl(epoll_fd_, EPOLL_CTL_DEL, fd, nullptr);
        ::close(fd);
        connection_buffers_.erase(fd);
        std::cout << "Closed connection on fd " << fd << std::endl;
    }

private:
    bool set_non_blocking(int fd) {
        int flags = fcntl(fd, F_GETFL, 0);
        if (flags == -1) {
            return false;
        }
        flags |= O_NONBLOCK;
        return fcntl(fd, F_SETFL, flags) != -1;
    }

    void modify_epoll_event(int fd, uint32_t events) {
        epoll_event event;
        event.data.fd = fd;
        event.events = events;
        epoll_ctl(epoll_fd_, EPOLL_CTL_MOD, fd, &event);
    }
};