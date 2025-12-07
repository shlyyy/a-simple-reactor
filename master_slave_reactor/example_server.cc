#include <signal.h>

#include <iostream>
#include <string>

#include "message_handler.h"
#include "reactor_manager.h"

using namespace reactor;

// Custom message handler example
class CustomHandler : public IMessageHandler {
public:
    void OnMessage(ConnectionPtr conn, const std::vector<char>& data) override {
        std::string message(data.begin(), data.end());
        std::string response = "Server received: " + message;
        conn->AppendWrite(response.data(), response.size());
    }

    std::unique_ptr<IMessageHandler> Clone() const override {
        return std::make_unique<CustomHandler>();
    }
};

// Global reactor manager for signal handling
std::unique_ptr<ReactorManager> g_reactor_manager = nullptr;

void SignalHandler(int signal) {
    if (signal == SIGINT || signal == SIGTERM) {
        std::cout << "\nReceived signal, shutting down..." << std::endl;
        if (g_reactor_manager) {
            g_reactor_manager->Stop();
        }
    }
}

int main(int argc, char* argv[]) {
    // Parse command line arguments
    std::string ip = "127.0.0.1";
    uint16_t port = 9091;
    size_t num_slave_reactors = 4;
    size_t worker_threads_per_slave = 4;
    int idle_timeout = 60;

    if (argc > 1) {
        port = static_cast<uint16_t>(std::stoi(argv[1]));
    }
    if (argc > 2) {
        num_slave_reactors = std::stoul(argv[2]);
    }
    if (argc > 3) {
        worker_threads_per_slave = std::stoul(argv[3]);
    }

    // Register signal handlers
    signal(SIGINT, SignalHandler);
    signal(SIGTERM, SignalHandler);

    try {
        // Create custom handler
        auto handler = std::make_unique<CustomHandler>();

        // Create and start reactor manager
        g_reactor_manager = std::make_unique<ReactorManager>(ip, port, std::move(handler), num_slave_reactors,
                                                             worker_threads_per_slave, idle_timeout);

        std::cout << "Starting Master-Slave Reactor server on " << ip << ":" << port << std::endl;
        std::cout << "Slave reactors: " << num_slave_reactors << std::endl;
        std::cout << "Worker threads per slave: " << worker_threads_per_slave << std::endl;
        std::cout << "Press Ctrl+C to stop..." << std::endl;

        g_reactor_manager->Start();

        // Wait for shutdown
        g_reactor_manager->Join();

        std::cout << "Server stopped." << std::endl;
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}
