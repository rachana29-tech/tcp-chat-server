// Usage: ./chat_client [host] [port]
// Two threads: the main thread sends what you type, a second thread prints incoming messages.
#include <arpa/inet.h>
#include <netdb.h>
#include <sys/socket.h>
#include <unistd.h>

#include <atomic>
#include <csignal>
#include <iostream>
#include <string>
#include <thread>

#include "socket_utils.h"

namespace {

int connectTo(const std::string& host, const std::string& port) {
    addrinfo hints{};
    hints.ai_family = AF_UNSPEC;      // IPv4 or IPv6
    hints.ai_socktype = SOCK_STREAM;  // TCP
    addrinfo* result = nullptr;
    if (::getaddrinfo(host.c_str(), port.c_str(), &hints, &result) != 0) return -1;

    int fd = -1;
    for (addrinfo* p = result; p != nullptr; p = p->ai_next) {
        fd = ::socket(p->ai_family, p->ai_socktype, p->ai_protocol);
        if (fd < 0) continue;
        if (::connect(fd, p->ai_addr, p->ai_addrlen) == 0) break;
        ::close(fd);
        fd = -1;
    }
    ::freeaddrinfo(result);
    return fd;
}

}  // namespace

int main(int argc, char* argv[]) {
    std::signal(SIGPIPE, SIG_IGN);
    std::string host = argc > 1 ? argv[1] : "127.0.0.1";
    std::string port = argc > 2 ? argv[2] : "5555";

    int fd = connectTo(host, port);
    if (fd < 0) {
        std::cerr << "Could not connect to " << host << ":" << port << "\n";
        return 1;
    }

    std::atomic<bool> connected{true};

    std::thread receiver([fd, &connected] {
        chat::LineReader reader(fd);
        std::string line;
        while (reader.readLine(line)) std::cout << line << std::endl;
        connected = false;
        std::cout << "Disconnected from server." << std::endl;
    });

    std::string input;
    while (connected && std::getline(std::cin, input)) {
        if (!chat::sendAll(fd, input + "\n")) break;
        if (input == "/quit") break;
    }

    ::shutdown(fd, SHUT_RDWR);  // wakes the receiver thread so it can finish
    receiver.join();
    ::close(fd);
}
