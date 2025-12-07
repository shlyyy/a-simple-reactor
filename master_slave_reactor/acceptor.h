#pragma once

#include <cstdint>
#include <string>

namespace reactor {

// Acceptor class for accepting incoming connections
class Acceptor {
public:
    Acceptor(const std::string& ip, uint16_t port);
    ~Acceptor();

    // Get the listening file descriptor
    int Fd() const { return listen_fd_; }

    // Disable copy and move
    Acceptor(const Acceptor&) = delete;
    Acceptor& operator=(const Acceptor&) = delete;
    Acceptor(Acceptor&&) = delete;
    Acceptor& operator=(Acceptor&&) = delete;

private:
    int listen_fd_;
};

}  // namespace reactor
