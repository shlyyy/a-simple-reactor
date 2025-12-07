#pragma once
#include <sys/epoll.h>

#include <algorithm>
#include <iostream>
#include <string>
#include <vector>

#include "socket_helper.hpp"

class EpollServer {
private:
    ServerSocket server_socket_;
    int epoll_fd_;
    std::vector<epoll_event> events_;

public:
    EpollServer(const std::string& ip_address = "127.0.0.1", int port = 9091,
                int backlog = 10)
        : server_socket_() {
        server_socket_.bind(ip_address, port);
        server_socket_.listen(backlog);

        epoll_fd_ = epoll_create1(0);

        epoll_event event;
        event.data.fd = server_socket_;
        event.events = EPOLLIN;
        epoll_ctl(epoll_fd_, EPOLL_CTL_ADD, server_socket_, &event);
        events_.push_back(event);
    }
    ~EpollServer() {
        server_socket_.close();
        ::close(epoll_fd_);
    }
    void start() {
        std::cout << "Epoll Server started, waiting for connections..."
                  << std::endl;
        while (true) {
            std::vector<epoll_event> active_events(events_.size());
            int n_fds = epoll_wait(epoll_fd_, active_events.data(),
                                   active_events.size(), -1);
            if (n_fds == -1) {
                std::cerr << "epoll_wait failed" << std::endl;
                break;
            } else if (n_fds == 0) {
                continue;
            }
            for (int i = 0; i < n_fds; ++i) {
                if (active_events[i].data.fd == server_socket_) {
                    sockaddr_in client_addr;
                    ClientSocket client_socket =
                        server_socket_.accept(client_addr);
                    epoll_event event;
                    event.data.fd = client_socket;
                    event.events = EPOLLIN;
                    epoll_ctl(epoll_fd_, EPOLL_CTL_ADD, client_socket, &event);
                    events_.push_back(event);
                    std::cout << "New connection accepted from "
                              << inet_ntoa(client_addr.sin_addr) << ":"
                              << ntohs(client_addr.sin_port)
                              << ", fd: " << client_socket << std::endl;
                } else {
                    int client_fd = active_events[i].data.fd;
                    char buffer[1024];
                    ssize_t bytes_read =
                        read(client_fd, buffer, sizeof(buffer));
                    if (bytes_read > 0) {
                        std::cout << "Received message from fd " << client_fd
                                  << ": " << buffer << std::endl;
                        std::string response = "Message received";
                        write(client_fd, response.c_str(), response.size() + 1);
                    } else {
                        std::cout << "Closing connection, fd: " << client_fd
                                  << std::endl;
                        epoll_ctl(epoll_fd_, EPOLL_CTL_DEL, client_fd, nullptr);
                        ::close(client_fd);
                        events_.erase(
                            std::remove_if(events_.begin(), events_.end(),
                                           [client_fd](const epoll_event& ev) {
                                               return ev.data.fd == client_fd;
                                           }),
                            events_.end());
                    }
                }
            }
        }
    }
};