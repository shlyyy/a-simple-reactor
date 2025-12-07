#include <arpa/inet.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cstring>
#include <iostream>

std::string text = "xxx";

int main(int argc, char const* argv[]) {
    int client_sockfd;
    struct sockaddr_in server_addr;

    client_sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if (client_sockfd == -1) {
        std::cerr << "Socket creation failed" << std::endl;
        return -1;
    }

    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(9091);
    server_addr.sin_addr.s_addr = inet_addr("127.0.0.1");

    if (connect(client_sockfd, (struct sockaddr*)&server_addr, sizeof(server_addr)) == -1) {
        std::cerr << "Connection failed" << std::endl;
        std::cout << "errno: " << errno << std::endl;
        std::cout << "strerror: " << strerror(errno) << std::endl;
        close(client_sockfd);
        return -1;
    }

    std::cout << "Connected to server" << std::endl;

    // 循环从标准输入读取数据并发送到服务器
    while (true) {
        std::string input;
        std::cout << "Enter message (or 'exit' to quit): ";
        std::getline(std::cin,
                     input);  // 终端输入缓冲区为4096字节，一行不超过4096字节
        if (input == "exit") {
            break;
        }
        input += "\n";
        std::cout << "----------------------------------------" << std::endl;
        // std::cout << "Sending " << text.size() << " bytes to server"
        //           << std::endl;
        // ssize_t bytes_sent = send(client_sockfd, text.c_str(), text.size(),
        // 0);
        std::cout << "Send " << input.size() << " bytes to server" << std::endl;
        ssize_t bytes_sent = send(client_sockfd, input.c_str(), input.size() - 1, 0);

        if (bytes_sent == -1) {
            std::cerr << "Send failed" << std::endl;
            break;
        }
        // 接收服务器响应
        char buffer[4096];
        bzero(buffer, sizeof(buffer));
        ssize_t bytes_received = recv(client_sockfd, buffer, sizeof(buffer) - 1, 0);
        if (bytes_received == -1) {
            std::cerr << "Receive failed" << std::endl;
            break;
        } else if (bytes_received == 0) {
            std::cout << "Server closed the connection" << std::endl;
            break;
        }
        buffer[bytes_received] = '\0';  // Null-terminate the received data
        std::cout << "Server response: " << buffer << std::endl;
        std::cout << "----------------------------------------" << std::endl;
    }

    close(client_sockfd);
    return 0;
}
