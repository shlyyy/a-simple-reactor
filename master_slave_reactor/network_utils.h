#pragma once

namespace reactor {

class NetworkUtils {
public:
    // Set socket to non-blocking mode
    static bool SetNonblocking(int fd);

    // Configure TCP keepalive options
    static void SetTcpKeepalive(int fd);

    // Disable copy and move
    NetworkUtils() = delete;
    NetworkUtils(const NetworkUtils&) = delete;
    NetworkUtils& operator=(const NetworkUtils&) = delete;
};

}  // namespace reactor
