#include <arpa/inet.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cerrno>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <string>

// Simple TCP client for testing Master-Slave Reactor server
class TcpClient {
public:
    TcpClient(const std::string& server_ip, uint16_t server_port)
        : server_ip_(server_ip), server_port_(server_port), socket_fd_(-1), connected_(false) {
    }

    ~TcpClient() {
        Disconnect();
    }

    // Connect to server
    bool Connect() {
        if (connected_) {
            std::cerr << "Already connected" << std::endl;
            return true;
        }

        socket_fd_ = socket(AF_INET, SOCK_STREAM, 0);
        if (socket_fd_ == -1) {
            std::cerr << "Socket creation failed: " << strerror(errno) << std::endl;
            return false;
        }

        sockaddr_in server_addr{};
        server_addr.sin_family = AF_INET;
        server_addr.sin_port = htons(server_port_);

        if (inet_pton(AF_INET, server_ip_.c_str(), &server_addr.sin_addr) != 1) {
            std::cerr << "Invalid IP address: " << server_ip_ << std::endl;
            close(socket_fd_);
            socket_fd_ = -1;
            return false;
        }

        if (connect(socket_fd_, reinterpret_cast<sockaddr*>(&server_addr), sizeof(server_addr)) == -1) {
            std::cerr << "Connection failed: " << strerror(errno) << std::endl;
            close(socket_fd_);
            socket_fd_ = -1;
            return false;
        }

        connected_ = true;
        std::cout << "Connected to server " << server_ip_ << ":" << server_port_ << std::endl;
        return true;
    }

    // Disconnect from server
    void Disconnect() {
        if (socket_fd_ != -1) {
            close(socket_fd_);
            socket_fd_ = -1;
            connected_ = false;
            std::cout << "Disconnected from server" << std::endl;
        }
    }

    // Send data to server
    bool Send(const std::string& message) {
        if (!connected_ || socket_fd_ == -1) {
            std::cerr << "Not connected to server" << std::endl;
            return false;
        }

        ssize_t bytes_sent = send(socket_fd_, message.c_str(), message.size(), MSG_NOSIGNAL);
        if (bytes_sent == -1) {
            std::cerr << "Send failed: " << strerror(errno) << std::endl;
            return false;
        }

        if (static_cast<size_t>(bytes_sent) != message.size()) {
            std::cerr << "Partial send: " << bytes_sent << " of " << message.size() << " bytes" << std::endl;
            return false;
        }

        return true;
    }

    // Receive data from server
    bool Receive(std::string& response) {
        if (!connected_ || socket_fd_ == -1) {
            std::cerr << "Not connected to server" << std::endl;
            return false;
        }

        char buffer[4096];
        ssize_t bytes_received = recv(socket_fd_, buffer, sizeof(buffer) - 1, 0);

        if (bytes_received == -1) {
            std::cerr << "Receive failed: " << strerror(errno) << std::endl;
            return false;
        }

        if (bytes_received == 0) {
            std::cout << "Server closed the connection" << std::endl;
            connected_ = false;
            return false;
        }

        buffer[bytes_received] = '\0';
        response.assign(buffer, static_cast<size_t>(bytes_received));
        return true;
    }

    // Check if connected
    bool IsConnected() const {
        return connected_;
    }

private:
    std::string server_ip_;
    uint16_t server_port_;
    int socket_fd_;
    bool connected_;
};

void PrintUsage(const char* program_name) {
    std::cout << "Usage: " << program_name << " [server_ip] [server_port]" << std::endl;
    std::cout << "Default: server_ip=127.0.0.1, server_port=9091" << std::endl;
}

int main(int argc, char* argv[]) {
    std::string server_ip = "127.0.0.1";
    uint16_t server_port = 9091;  // Default port matches server

    // Parse command line arguments
    if (argc > 1) {
        if (std::string(argv[1]) == "-h" || std::string(argv[1]) == "--help") {
            PrintUsage(argv[0]);
            return 0;
        }
        server_ip = argv[1];
    }
    if (argc > 2) {
        server_port = static_cast<uint16_t>(std::stoi(argv[2]));
    }

    std::cout << "==========================================" << std::endl;
    std::cout << "Master-Slave Reactor Client" << std::endl;
    std::cout << "==========================================" << std::endl;
    std::cout << "Server: " << server_ip << ":" << server_port << std::endl;
    std::cout << "Type 'exit' or 'quit' to disconnect" << std::endl;
    std::cout << "==========================================" << std::endl;

    TcpClient client(server_ip, server_port);

    // Connect to server
    if (!client.Connect()) {
        std::cerr << "Failed to connect to server" << std::endl;
        return 1;
    }

    // Interactive loop
    std::string input;
    while (client.IsConnected()) {
        std::cout << "\nEnter message: ";
        std::getline(std::cin, input);

        // Check for exit commands
        if (input == "exit" || input == "quit" || input == "q") {
            break;
        }

        // Skip empty input
        if (input.empty()) {
            continue;
        }

        // Send message to server
        std::cout << "Sending: " << input << std::endl;
        if (!client.Send(input)) {
            std::cerr << "Failed to send message" << std::endl;
            break;
        }

        // Receive response from server
        std::string response;
        if (client.Receive(response)) {
            std::cout << "Server response: " << response << std::endl;
        } else {
            std::cerr << "Failed to receive response or connection closed" << std::endl;
            break;
        }
    }

    client.Disconnect();
    std::cout << "\nClient terminated." << std::endl;
    return 0;
}
