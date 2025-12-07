#pragma once
#include <sys/select.h>

#include <algorithm>
#include <iostream>
#include <string>
#include <vector>

#include "socket_helper.hpp"

class SelectServer {
private:
    ServerSocket server_socket_;
    std::vector<ClientSocket> client_sockets_;

    fd_set read_fds_;
    int max_fd_;

public:
    SelectServer(const std::string& ip_address = "127.0.0.1", int port = 9091,
                 int backlog = 10)
        : server_socket_() {
        server_socket_.bind(ip_address, port);
        server_socket_.listen(backlog);
        std::cout << "Server started on " << ip_address << ":" << port
                  << std::endl;
    }
    ~SelectServer() {
        for (auto& client_socket : client_sockets_) {
            client_socket.close();
        }
        server_socket_.close();
    }

    void start() {
        FD_ZERO(&read_fds_);
        FD_SET(server_socket_, &read_fds_);
        max_fd_ = server_socket_;
        while (true) {
            fd_set temp_fds = read_fds_;
            timeval timeout = {5, 0};
            int activity =
                select(max_fd_ + 1, &temp_fds, nullptr, nullptr, &timeout);
            if (activity < 0) {
                std::cerr << "Select error" << std::endl;
                continue;
            } else if (activity == 0) {
                std::cout << "Waiting for connections..." << std::endl;
                continue;
            }
            if (FD_ISSET(server_socket_, &temp_fds)) {
                handle_new_connection();
                if (--activity <= 0) {
                    continue;
                }
            }
            for (auto& client_socket : client_sockets_) {
                if (FD_ISSET(client_socket, &temp_fds)) {
                    handle_client_message(client_socket);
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
        client_sockets_.push_back(client_socket);
        FD_SET(client_socket, &read_fds_);
        if (client_socket > max_fd_) {
            max_fd_ = client_socket;
        }
        std::cout << "New connection from " << inet_ntoa(client_addr.sin_addr)
                  << ":" << ntohs(client_addr.sin_port) << std::endl;
    }

    void handle_client_message(ClientSocket& client_socket) {
        char buffer[1024];
        ssize_t bytes_received = recv(client_socket, buffer, sizeof(buffer), 0);
        if (bytes_received <= 0) {
            std::cout << "Client disconnected" << std::endl;
            FD_CLR(client_socket, &read_fds_);
            client_socket.close();
            client_sockets_.erase(
                std::remove(client_sockets_.begin(), client_sockets_.end(),
                            client_socket),
                client_sockets_.end());
            if (client_socket == max_fd_) {
                max_fd_ = server_socket_;
                for (const auto& cs : client_sockets_) {
                    if (cs > max_fd_) {
                        max_fd_ = cs;
                    }
                }
            }
        } else {
            std::cout << "Received message: " << buffer << std::endl;
            std::string response = "Echo: " + std::string(buffer);
            send(client_socket, response.c_str(), response.size() + 1, 0);
        }
    }
};