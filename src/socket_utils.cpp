#include "socket_utils.h"

#include <sys/socket.h>
#include <sys/types.h>

#include <cerrno>

namespace chat {

namespace {
constexpr std::size_t kMaxLineLength = 1024;  // protects the server from endless lines

#ifdef MSG_NOSIGNAL
constexpr int kSendFlags = MSG_NOSIGNAL;  // don't crash with SIGPIPE if the peer is gone
#else
constexpr int kSendFlags = 0;  // macOS: SIGPIPE is ignored in main() instead
#endif
}  // namespace

bool sendAll(int fd, const std::string& data) {
    std::size_t sent = 0;
    while (sent < data.size()) {
        ssize_t n = ::send(fd, data.data() + sent, data.size() - sent, kSendFlags);
        if (n < 0) {
            if (errno == EINTR) continue;  // interrupted by a signal: just retry
            return false;
        }
        sent += static_cast<std::size_t>(n);
    }
    return true;
}

bool LineReader::readLine(std::string& line) {
    while (true) {
        std::size_t pos = buffer_.find('\n');
        if (pos != std::string::npos) {
            line = buffer_.substr(0, pos);
            buffer_.erase(0, pos + 1);
            if (!line.empty() && line.back() == '\r') line.pop_back();  // accept Windows/telnet line endings
            return true;
        }
        if (buffer_.size() > kMaxLineLength) {
            // Line too long: hand back what we have so memory can't grow forever.
            line = buffer_.substr(0, kMaxLineLength);
            buffer_.erase(0, kMaxLineLength);
            return true;
        }
        char chunk[512];
        ssize_t n = ::recv(fd_, chunk, sizeof(chunk), 0);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) return false;  // 0 = peer closed the connection, <0 = error
        buffer_.append(chunk, static_cast<std::size_t>(n));
    }
}

}  // namespace chat
