#include "chat_server.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cctype>
#include <cerrno>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <system_error>
#include <thread>

#include "socket_utils.h"

namespace chat {

namespace {
bool isValidName(const std::string& name) {
    if (name.empty() || name.size() > 20) return false;
    for (char c : name) {
        if (!(std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '-')) return false;
    }
    return true;
}
}  // namespace

ChatServer::ChatServer(std::uint16_t port, std::size_t maxClients) : port_(port), maxClients_(maxClients) {}

ChatServer::~ChatServer() {
    if (listenFd_ >= 0) ::close(listenFd_);
}

void ChatServer::start() {
    listenFd_ = ::socket(AF_INET, SOCK_STREAM, 0);
    if (listenFd_ < 0) throw std::runtime_error(std::string("socket: ") + std::strerror(errno));

    // Lets us restart the server right away instead of waiting for the old port to be released.
    int yes = 1;
    ::setsockopt(listenFd_, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(port_);

    if (::bind(listenFd_, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0)
        throw std::runtime_error(std::string("bind: ") + std::strerror(errno));
    if (::listen(listenFd_, 16) < 0)
        throw std::runtime_error(std::string("listen: ") + std::strerror(errno));

    std::cout << "Chat server listening on port " << port_ << " (max " << maxClients_ << " clients)\n";
}

void ChatServer::run() {
    while (true) {
        sockaddr_in clientAddr{};
        socklen_t len = sizeof(clientAddr);
        int fd = ::accept(listenFd_, reinterpret_cast<sockaddr*>(&clientAddr), &len);
        if (fd < 0) {
            if (errno == EINTR) continue;
            std::cerr << "accept failed: " << std::strerror(errno) << "\n";
            continue;  // one failed accept shouldn't stop the server
        }
        char ip[INET_ADDRSTRLEN];
        ::inet_ntop(AF_INET, &clientAddr.sin_addr, ip, sizeof(ip));
        std::cout << "Connection from " << ip << ":" << ntohs(clientAddr.sin_port) << "\n";

        // Thread-per-client: each client gets its own thread, so a slow client never blocks the others.
        // The thread is detached because it cleans up after itself in handleClient().
        try {
            std::thread(&ChatServer::handleClient, this, fd).detach();
        } catch (const std::system_error& e) {
            std::cerr << "could not start thread: " << e.what() << "\n";
            ::close(fd);
        }
    }
}

void ChatServer::handleClient(int fd) {
    LineReader reader(fd);
    std::string name;

    // Step 1: ask for a nickname until we get a valid, unused one.
    sendAll(fd, "Welcome! Enter your name:\n");
    while (true) {
        if (!reader.readLine(name)) {  // client left before choosing a name
            ::close(fd);
            return;
        }
        std::string error;
        if (registerClient(fd, name, error)) break;
        sendAll(fd, error + "\n");
        if (error.rfind("Server full", 0) == 0) {  // no point retrying
            ::close(fd);
            return;
        }
    }

    sendAll(fd, "Hi " + name + "! Commands: /list, /quit\n");
    broadcast("* " + name + " joined the chat", fd);

    // Step 2: relay messages until the client quits or disconnects.
    std::string line;
    while (reader.readLine(line)) {
        if (line.empty()) continue;
        if (line == "/quit") break;
        if (line == "/list") {
            std::string list = "Online:";
            for (const auto& n : onlineNames()) list += " " + n;
            sendAll(fd, list + "\n");
            continue;
        }
        broadcast("[" + name + "] " + line, fd);
    }

    // Step 3: clean up. This runs for /quit, a closed window, or a dropped network.
    removeClient(fd);
    ::close(fd);
    broadcast("* " + name + " left the chat");
    std::cout << name << " disconnected\n";
}

bool ChatServer::registerClient(int fd, const std::string& name, std::string& error) {
    if (!isValidName(name)) {
        error = "Invalid name: use 1-20 letters, digits, _ or -. Try again:";
        return false;
    }
    std::lock_guard<std::mutex> lock(clientsMutex_);
    // The capacity check and the insert happen under one lock, so two clients
    // joining at the same moment can't both take the last free slot.
    if (clients_.size() >= maxClients_) {
        error = "Server full (" + std::to_string(maxClients_) + " clients). Try again later.";
        return false;
    }
    for (const auto& [otherFd, otherName] : clients_) {
        if (otherName == name) {
            error = "Name '" + name + "' is taken. Try another:";
            return false;
        }
    }
    clients_[fd] = name;
    return true;
}

void ChatServer::removeClient(int fd) {
    std::lock_guard<std::mutex> lock(clientsMutex_);
    clients_.erase(fd);
}

void ChatServer::broadcast(const std::string& message, int exceptFd) {
    std::lock_guard<std::mutex> lock(clientsMutex_);
    for (const auto& [fd, name] : clients_) {
        if (fd != exceptFd) sendAll(fd, message + "\n");  // a failed send is cleaned up by that client's own thread
    }
}

std::vector<std::string> ChatServer::onlineNames() {
    std::lock_guard<std::mutex> lock(clientsMutex_);
    std::vector<std::string> names;
    for (const auto& [fd, name] : clients_) names.push_back(name);
    return names;
}

}  // namespace chat
