// Small helpers shared by the server and the client.
#pragma once

#include <string>

namespace chat {

// Sends the whole string. send() may write only part of it, so we loop.
// Returns false if the connection is broken.
bool sendAll(int fd, const std::string& data);

// Reads from a TCP stream one line at a time.
// TCP has no message boundaries: one recv() can return half a line or three
// lines at once, so we keep leftover bytes in a buffer between calls.
class LineReader {
public:
    explicit LineReader(int fd) : fd_(fd) {}
    // Puts the next line (without '\n') into `line`. Returns false on disconnect.
    bool readLine(std::string& line);

private:
    int fd_;
    std::string buffer_;
};

}  // namespace chat
