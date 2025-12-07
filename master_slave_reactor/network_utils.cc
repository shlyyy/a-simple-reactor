#include "network_utils.h"

#include <fcntl.h>
#include <sys/socket.h>

#include "logger.h"

namespace reactor {

bool NetworkUtils::SetNonblocking(int fd) {
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags == -1) {
        LOG_PERROR("fcntl F_GETFL failed");
        return false;
    }
    if (fcntl(fd, F_SETFL, flags | O_NONBLOCK) == -1) {
        LOG_PERROR("fcntl F_SETFL failed");
        return false;
    }
    return true;
}

void NetworkUtils::SetTcpKeepalive(int fd) {
    int optval = 1;
    setsockopt(fd, SOL_SOCKET, SO_KEEPALIVE, &optval, sizeof(optval));
#ifdef TCP_KEEPIDLE
    optval = 30;
    setsockopt(fd, IPPROTO_TCP, TCP_KEEPIDLE, &optval, sizeof(optval));
#endif
#ifdef TCP_KEEPINTVL
    optval = 5;
    setsockopt(fd, IPPROTO_TCP, TCP_KEEPINTVL, &optval, sizeof(optval));
#endif
#ifdef TCP_KEEPCNT
    optval = 3;
    setsockopt(fd, IPPROTO_TCP, TCP_KEEPCNT, &optval, sizeof(optval));
#endif
}

}  // namespace reactor
