#include "irc_server.hpp"
#include <csignal>
#include <iostream>
#include <sstream>
#include <string>

static IrcServer* g_server = NULL;

void handle_signal(int signum) {
    (void)signum;
    if (g_server) {
        std::cout << "\nStop requested. Stopping server..." << std::endl;
        g_server->request_stop();
    }
}

int main(int argc, char** argv) {
    // Parse arguments
    if (argc != 3) {
        std::cout << "Usage: ./ircserv <port> <password>" << std::endl;
        return 1;
    }
    int port;
    std::stringstream ss(argv[1]);
    ss >> port;
    if (ss.fail() || port < 0 || port > 65535) {
        std::cout
            << "Invalid port, the port must be a number between 0 and 65535"
            << std::endl;
        return 1;
    }
    std::string password(argv[2]);

    // Register signal handlers
    std::signal(SIGINT, handle_signal);
    std::signal(SIGTERM, handle_signal);

    // Create and start the server
    IrcServer server = IrcServer(port, password);
    g_server = &server;
    server.run();
    server.close();
    return 0;
}
