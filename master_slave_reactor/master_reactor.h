#pragma once

#include <sys/epoll.h>

#include <atomic>
#include <memory>
#include <vector>

#include "acceptor.h"
#include "event_loop.h"

namespace reactor {

// MasterReactor - handles accepting new connections and distributes them to slave reactors
class MasterReactor {
public:
    MasterReactor(const std::string& ip, uint16_t port, std::vector<std::unique_ptr<EventLoop>>* slave_reactors);
    ~MasterReactor();

    // Disable copy and move
    MasterReactor(const MasterReactor&) = delete;
    MasterReactor& operator=(const MasterReactor&) = delete;
    MasterReactor(MasterReactor&&) = delete;
    MasterReactor& operator=(MasterReactor&&) = delete;

    // Run the master reactor (blocking)
    void Run();

    // Stop the master reactor
    void Stop();

private:
    // Initialize epoll
    void Initialize();

    // Handle accept events
    void HandleAccept();

    // Select a slave reactor for load balancing (round-robin)
    EventLoop* SelectSlaveReactor();

    int epoll_fd_;
    Acceptor acceptor_;
    int listen_fd_;
    std::vector<std::unique_ptr<EventLoop>>* slave_reactors_;
    size_t next_slave_index_;
    std::atomic<bool> running_;
    std::vector<epoll_event> events_;
};

}  // namespace reactor
