#pragma once

#include <ctime>
#include <memory>
#include <mutex>
#include <vector>

namespace reactor {

// Connection class managing a single TCP connection
// Thread-safe for write operations (read buffer only accessed by event loop)
class Connection {
public:
    explicit Connection(int fd);
    ~Connection();

    // Disable copy and move
    Connection(const Connection&) = delete;
    Connection& operator=(const Connection&) = delete;
    Connection(Connection&&) = delete;
    Connection& operator=(Connection&&) = delete;

    // Get file descriptor
    int Fd() const {
        return fd_;
    }

    // Read buffer operations (only accessed by event loop thread)
    void AppendRead(const char* data, size_t len);
    void ClearRead();
    size_t ReadSize() const;
    const std::vector<char>& ReadBuffer() const;

    // Write buffer operations (thread-safe, accessed by worker threads and event
    // loop)
    void AppendWrite(const char* data, size_t len);
    size_t WritePending() const;
    bool GetWriteRegion(const char*& out_ptr, size_t& out_len);
    void AdvanceWrite(size_t n);

    // Activity tracking
    void UpdateActivity();
    std::time_t LastActive() const;

    // Close the file descriptor
    void CloseFd();

private:
    int fd_;
    // Read buffer: only accessed by event loop thread
    std::vector<char> read_buffer_;

    // Write buffer: protected by mutex (accessed by worker threads and event loop)
    mutable std::mutex write_mutex_;
    std::vector<char> write_buffer_;
    size_t write_offset_;
    std::time_t last_active_;
};

using ConnectionPtr = std::shared_ptr<Connection>;

}  // namespace reactor
