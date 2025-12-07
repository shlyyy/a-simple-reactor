#include "connection.h"

#include <unistd.h>

namespace reactor {

Connection::Connection(int fd) : fd_(fd), write_offset_(0) { UpdateActivity(); }

Connection::~Connection() {
    if (fd_ != -1) {
        ::close(fd_);
    }
}

void Connection::AppendRead(const char* data, size_t len) {
    read_buffer_.insert(read_buffer_.end(), data, data + len);
    UpdateActivity();
}

void Connection::ClearRead() { read_buffer_.clear(); }

size_t Connection::ReadSize() const { return read_buffer_.size(); }

const std::vector<char>& Connection::ReadBuffer() const { return read_buffer_; }

void Connection::AppendWrite(const char* data, size_t len) {
    std::lock_guard<std::mutex> lock(write_mutex_);
    write_buffer_.insert(write_buffer_.end(), data, data + len);
}

size_t Connection::WritePending() const {
    std::lock_guard<std::mutex> lock(write_mutex_);
    return (write_offset_ >= write_buffer_.size()) ? 0 : (write_buffer_.size() - write_offset_);
}

bool Connection::GetWriteRegion(const char*& out_ptr, size_t& out_len) {
    std::lock_guard<std::mutex> lock(write_mutex_);
    if (write_offset_ >= write_buffer_.size()) {
        out_ptr = nullptr;
        out_len = 0;
        return false;
    }
    out_ptr = write_buffer_.data() + write_offset_;
    out_len = write_buffer_.size() - write_offset_;
    return true;
}

void Connection::AdvanceWrite(size_t n) {
    std::lock_guard<std::mutex> lock(write_mutex_);
    write_offset_ += n;
    if (write_offset_ >= write_buffer_.size()) {
        write_buffer_.clear();
        write_offset_ = 0;
    }
}

void Connection::UpdateActivity() { last_active_ = std::time(nullptr); }

std::time_t Connection::LastActive() const { return last_active_; }

void Connection::CloseFd() {
    if (fd_ != -1) {
        ::close(fd_);
        fd_ = -1;
    }
}

}  // namespace reactor
