#include "reactor_manager.h"

#include <signal.h>

#include "logger.h"

namespace reactor {

ReactorManager::ReactorManager(const std::string& ip, uint16_t port, std::unique_ptr<IMessageHandler> handler,
                               size_t num_slave_reactors, size_t worker_threads_per_slave, int idle_timeout_seconds)
    : handler_(std::move(handler)) {
    Logger::Init();
    ::signal(SIGPIPE, SIG_IGN);

    // Create slave reactors
    for (size_t i = 0; i < num_slave_reactors; ++i) {
        // Each slave reactor needs its own handler instance Clone the handler for each slave reactor
        std::unique_ptr<IMessageHandler> slave_handler;
        if (handler_) {
            slave_handler = handler_->Clone();
        } else {
            // Default to EchoHandler if no handler provided
            slave_handler = std::make_unique<EchoHandler>();
        }
        slave_reactors_.emplace_back(
            std::make_unique<EventLoop>(std::move(slave_handler), worker_threads_per_slave, idle_timeout_seconds));
    }

    // Create master reactor
    master_reactor_ = std::make_unique<MasterReactor>(ip, port, &slave_reactors_);

    LOG_INFO("ReactorManager initialized with {} slave reactors, {} worker threads per slave", num_slave_reactors,
             worker_threads_per_slave);
}

ReactorManager::~ReactorManager() {
    Stop();
    Join();
}

void ReactorManager::Start() {
    // Start slave reactors in separate threads
    for (auto& slave : slave_reactors_) {
        slave_threads_.emplace_back([&slave]() { slave->Run(); });
    }

    // Start master reactor in separate thread
    master_thread_ = std::thread([this]() { master_reactor_->Run(); });

    LOG_INFO("All reactors started");
}

void ReactorManager::Stop() {
    if (master_reactor_) {
        master_reactor_->Stop();
    }
    for (auto& slave : slave_reactors_) {
        slave->Stop();
    }
}

void ReactorManager::Join() {
    if (master_thread_.joinable()) {
        master_thread_.join();
    }
    for (auto& thread : slave_threads_) {
        if (thread.joinable()) {
            thread.join();
        }
    }
}

}  // namespace reactor
