#include "irc_server.hpp"
#include <csignal>
#include <iostream>
#include <sstream>
#include <string>
#include "colors.hpp"

static IrcServer* g_server = NULL;

void handle_signal(int signum) {
    (void)signum;
    if (g_server) {
        std::cout << COLOR_RED << "\nStop requested. Stopping server..." << COLOR_RESET << std::endl;
        g_server->request_stop();
    }
}

int main(int argc, char** argv) {
    // Parse arguments
    if (argc != 3) {
        std::cerr << "Usage: ./ircserv <port> <password>" << std::endl;
        return 1;
    }
    int port;
    std::stringstream ss(argv[1]);
    ss >> port;
    if (ss.fail() || port < 0 || port > 65535) {
        std::cerr << "Invalid port, the port must be a number between 0 and 65535" << std::endl;
        return 1;
    }
    std::string password(argv[2]);

    // Create the server
    IrcServer server = IrcServer(password);
    g_server = &server;

    // Register signal handlers
    std::signal(SIGINT, handle_signal);
    std::signal(SIGTERM, handle_signal);

    // Start the server
    server.run(port);
    std::cout << COLOR_RED << "Server stopped." << COLOR_RESET << std::endl;
    return 0;
}
