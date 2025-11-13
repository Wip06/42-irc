#include "IrcServer.hpp"
#include <iostream>
#include <sstream>
#include <string>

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

    // Create and start the server
    IrcServer server(port, password);
    return server.run();
}
