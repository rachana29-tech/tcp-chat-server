// Usage: ./chat_server [port] [max_clients]
#include <csignal>
#include <iostream>
#include <string>

#include "chat_server.h"

int main(int argc, char* argv[]) {
    std::signal(SIGPIPE, SIG_IGN);  // writing to a closed socket returns an error instead of killing us

    try {
        int port = argc > 1 ? std::stoi(argv[1]) : 5555;
        int maxClients = argc > 2 ? std::stoi(argv[2]) : 10;
        if (port < 1 || port > 65535 || maxClients < 1) {
            std::cerr << "Usage: " << argv[0] << " [port 1-65535] [max_clients >= 1]\n";
            return 1;
        }
        chat::ChatServer server(static_cast<std::uint16_t>(port), static_cast<std::size_t>(maxClients));
        server.start();
        server.run();
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }
}
