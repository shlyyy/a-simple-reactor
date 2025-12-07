#pragma once
#include <poll.h>

#include <algorithm>
#include <iostream>
#include <string>
#include <vector>

#include "socket_helper.hpp"

class PollServer {
private:
    ServerSocket server_socket_;
    std::vector<pollfd> poll_fds_;

public:
    PollServer(const std::string& ip_address = "127.0.0.1", int port = 9091,
               int backlog = 10)
        : server_socket_() {
        server_socket_.bind(ip_address, port);
        server_socket_.listen(backlog);

        pollfd server_pollfd;
        server_pollfd.fd = server_socket_;
        server_pollfd.events = POLLIN;
        poll_fds_.push_back(server_pollfd);

        std::cout << "Server started on " << ip_address << ":" << port
                  << std::endl;
    }

    ~PollServer() {
        for (auto& pfd : poll_fds_) {
            if (pfd.fd != server_socket_) {
                ::close(pfd.fd);
            }
        }
        server_socket_.close();
    }

    void start() {
        while (true) {
            int activity = poll(poll_fds_.data(), poll_fds_.size(), 5000);
            if (activity < 0) {
                std::cerr << "Poll error" << std::endl;
                continue;
            } else if (activity == 0) {
                std::cout << "Waiting for connections..." << std::endl;
                continue;
            }

            if (poll_fds_[0].revents & POLLIN) {
                handle_new_connection();
                if (--activity <= 0) {
                    continue;
                }
            }

            for (size_t i = 1; i < poll_fds_.size(); ++i) {
                if (poll_fds_[i].revents & POLLIN) {
                    handle_client_message(poll_fds_[i].fd);
                    if (--activity <= 0) {
                        break;
                    }
                }
            }
        }
    }

private:
    void handle_new_connection() {
        sockaddr_in client_addr;
        ClientSocket client_socket = server_socket_.accept(client_addr);

        pollfd client_pollfd;
        client_pollfd.fd = client_socket;
        client_pollfd.events = POLLIN;
        poll_fds_.push_back(client_pollfd);

        std::cout << "New client connected from "
                  << inet_ntoa(client_addr.sin_addr) << ":"
                  << ntohs(client_addr.sin_port) << std::endl;
    }

    void handle_client_message(int client_fd) {
        char buffer[1024];
        ssize_t bytes_received = recv(client_fd, buffer, sizeof(buffer) - 1, 0);
        if (bytes_received <= 0) {
            std::cout << "Client disconnected: " << client_fd << std::endl;
            close(client_fd);
            poll_fds_.erase(std::remove_if(poll_fds_.begin(), poll_fds_.end(),
                                           [client_fd](const pollfd& pfd) {
                                               return pfd.fd == client_fd;
                                           }),
                            poll_fds_.end());
            return;
        }

        buffer[bytes_received] = '\0';
        std::cout << "Message from client " << client_fd << ": " << buffer
                  << std::endl;

        std::string response = "Message received";
        std::cout << "Sending response to client " << client_fd
                  << " size: " << response.size()
                  << " bytes, content: " << response << std::endl;
        send(client_fd, response.c_str(), response.size() + 1, 0);
    }
};