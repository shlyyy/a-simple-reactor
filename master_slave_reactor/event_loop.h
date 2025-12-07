#pragma once

#include <sys/epoll.h>
#include <sys/eventfd.h>
#include <sys/timerfd.h>

#include <atomic>
#include <memory>
#include <mutex>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "connection.h"
#include "message_handler.h"
#include "thread_pool.h"

namespace reactor {

// EventLoop (Slave Reactor) - handles IO events for established connections
class EventLoop {
public:
    EventLoop(std::unique_ptr<IMessageHandler> handler, size_t worker_threads = 4, int idle_timeout_seconds = 60);
    ~EventLoop();

    // Disable copy and move
    EventLoop(const EventLoop &) = delete;
    EventLoop &operator=(const EventLoop &) = delete;
    EventLoop(EventLoop &&) = delete;
    EventLoop &operator=(EventLoop &&) = delete;

    // Add a new connection (called by master reactor)
    void AddNewConnection(ConnectionPtr conn);

    // Run the event loop (blocking)
    void Run();

    // Stop the event loop
    void Stop();

    // Get the event loop's epoll file descriptor (for master reactor to add connections)
    int GetEpollFd() const {
        return epoll_fd_;
    }

private:
    // Initialize epoll and related file descriptors
    void Initialize();

    // Handle read events
    void HandleRead(int fd);

    // Handle write events
    void HandleWrite(int fd);

    // Clean up a connection
    void CleanupConnection(int fd);

    // Modify epoll events for a file descriptor
    void ModifyEvent(int fd, uint32_t events);

    // Perform periodic cleanup of idle connections
    void PerformPeriodicCleanup();

    // Process pending writes from worker threads
    void ProcessPendingWrites();

    // Process pending new connections from master reactor
    void AddConnection(ConnectionPtr conn);
    void ProcessPendingNewConnections();

    int epoll_fd_;
    int timer_fd_;
    std::unique_ptr<IMessageHandler> handler_;
    ThreadPool thread_pool_;
    std::unordered_map<int, ConnectionPtr> connections_;
    int idle_timeout_;
    std::atomic<bool> running_;
    std::vector<epoll_event> events_;

    // 工作线程通知主线程将写事件加入epoll
    int event_fd_;
    std::mutex pending_mutex_;
    std::vector<int> pending_writes_vec_;
    std::unordered_set<int> pending_writes_set_;

    // 主reactor通知从reactor添加新连接
    int new_conn_event_fd_;
    std::mutex new_conn_mutex_;
    std::vector<ConnectionPtr> pending_new_connections_;
};

}  // namespace reactor
