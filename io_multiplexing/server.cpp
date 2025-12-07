#include <iostream>
#include <memory>

// #include "epoll_server.hpp"
// #include "poll_server.hpp"
// #include "select_server.hpp"
#include "epoll_server_et.hpp"

int main(int argc, char const* argv[]) {
    // std::unique_ptr<SelectServer> server =
    //     std::make_unique<SelectServer>("127.0.0.1", 9091);
    // server->start();
    // std::unique_ptr<PollServer> server =
    //     std::make_unique<PollServer>("127.0.0.1", 9091);
    // server->start();
    std::unique_ptr<EpollServer> server = std::make_unique<EpollServer>("127.0.0.1", 9091);
    server->start();
    return 0;
}
