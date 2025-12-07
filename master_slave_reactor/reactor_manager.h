#pragma once

#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "event_loop.h"
#include "master_reactor.h"
#include "message_handler.h"

namespace reactor {

// ReactorManager - manages master and slave reactors
class ReactorManager {
public:
    ReactorManager(const std::string& ip, uint16_t port, std::unique_ptr<IMessageHandler> handler,
                   size_t num_slave_reactors = 4, size_t worker_threads_per_slave = 4, int idle_timeout_seconds = 60);
    ~ReactorManager();

    // Start all reactors
    void Start();

    // Stop all reactors
    void Stop();

    // Wait for all threads to finish
    void Join();

    // Disable copy and move
    ReactorManager(const ReactorManager&) = delete;
    ReactorManager& operator=(const ReactorManager&) = delete;
    ReactorManager(ReactorManager&&) = delete;
    ReactorManager& operator=(ReactorManager&&) = delete;

private:
    std::vector<std::unique_ptr<EventLoop>> slave_reactors_;
    std::unique_ptr<MasterReactor> master_reactor_;
    std::thread master_thread_;
    std::vector<std::thread> slave_threads_;
    std::unique_ptr<IMessageHandler> handler_;
};

}  // namespace reactor
