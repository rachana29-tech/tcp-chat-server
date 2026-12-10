// A multi-client chat server: one thread per connected client.
#pragma once

#include <cstdint>
#include <map>
#include <mutex>
#include <string>
#include <vector>

namespace chat {

class ChatServer {
public:
    ChatServer(std::uint16_t port, std::size_t maxClients);
    ~ChatServer();

    ChatServer(const ChatServer&) = delete;             // owns a socket, so no copying
    ChatServer& operator=(const ChatServer&) = delete;

    // Opens the listening socket. Throws std::runtime_error on failure.
    void start();
    // Accepts clients forever, starting a new thread for each one.
    void run();

private:
    void handleClient(int fd);
    bool registerClient(int fd, const std::string& name, std::string& error);
    void removeClient(int fd);
    void broadcast(const std::string& message, int exceptFd = -1);
    std::vector<std::string> onlineNames();

    std::uint16_t port_;
    std::size_t maxClients_;
    int listenFd_ = -1;

    // Shared between all client threads, so every access holds clientsMutex_.
    std::mutex clientsMutex_;
    std::map<int, std::string> clients_;  // socket fd -> nickname
};

}  // namespace chat
