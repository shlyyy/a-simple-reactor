#pragma once
#include <arpa/inet.h>
#include <sys/socket.h>
#include <unistd.h>

#include <string>

class Socket {
protected:
    int sockfd_;

public:
    Socket(int domain, int type, int protocol) {
        sockfd_ = socket(domain, type, protocol);
    }
    Socket(int sockfd) : sockfd_(sockfd) {}
    Socket(const Socket&) = default;
    Socket& operator=(const Socket&) = default;
    ~Socket() = default;

    void close() {
        if (sockfd_ != -1) {
            ::close(sockfd_);
            sockfd_ = -1;
        }
    }
    // int get_fd() const { return sockfd_; }
};

class ClientSocket : public Socket {
public:
    ClientSocket(int domain, int type, int protocol)
        : Socket(domain, type, protocol) {}
    ClientSocket(int sockfd) : Socket(sockfd) {}

    bool connect(const std::string& ip_address, int port) {
        struct sockaddr_in server_addr;
        server_addr.sin_family = AF_INET;
        server_addr.sin_port = htons(port);
        server_addr.sin_addr.s_addr = inet_addr(ip_address.c_str());
        return ::connect(sockfd_, (struct sockaddr*)&server_addr,
                         sizeof(server_addr)) != -1;
    }
    ssize_t receive(char* buffer, size_t length, int flags = 0) {
        return recv(sockfd_, buffer, length, flags);
    }
    ssize_t send(const char* buffer, size_t length, int flags = 0) {
        return ::send(sockfd_, buffer, length, flags);
    }
    operator int() const { return sockfd_; }
};

class ServerSocket : public Socket {
public:
    ServerSocket(int domain = AF_INET, int type = SOCK_STREAM,
                 int protocol = IPPROTO_TCP)
        : Socket(domain, type, protocol) {
        reuse_address();
        reuse_port();
    }

    bool bind(const std::string& ip_address, int port) {
        struct sockaddr_in addr;
        addr.sin_family = AF_INET;
        addr.sin_port = htons(port);
        addr.sin_addr.s_addr = inet_addr(ip_address.c_str());

        return ::bind(sockfd_, (struct sockaddr*)&addr, sizeof(addr)) != -1;
    }
    bool listen(int backlog = 10) { return ::listen(sockfd_, backlog) != -1; }
    ClientSocket accept(sockaddr_in& client_addr) {
        socklen_t addr_len = sizeof(client_addr);
        int client_sockfd =
            ::accept(sockfd_, (struct sockaddr*)&client_addr, &addr_len);
        return ClientSocket(client_sockfd);
    }

    // ssize_t receive(ClientSocket& client_socket, char* buffer, size_t length,
    //                 int flags = 0) {
    //     return recv(client_socket, buffer, length, flags);
    // }
    // ssize_t send(ClientSocket& client_socket, const char* buffer, size_t
    // length,
    //              int flags = 0) {
    //     return ::send(client_socket, buffer, length, flags);
    // }
    operator int() const { return sockfd_; }

private:
    bool reuse_address() {
        int opt = 1;
        return setsockopt(sockfd_, SOL_SOCKET, SO_REUSEADDR, &opt,
                          sizeof(opt)) != -1;
    }
    bool reuse_port() {
        int opt = 1;
        return setsockopt(sockfd_, SOL_SOCKET, SO_REUSEPORT, &opt,
                          sizeof(opt)) != -1;
    }
};
