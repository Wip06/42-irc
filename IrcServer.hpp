#ifndef IRC_SERVER_H
#define IRC_SERVER_H

#include "Network.hpp"

class Command {
    public:
        std::string prefix;
        std::string name;
        std::vector<std::string> arguments;

        Command(std::string message);
};

class IrcServer : public Network {
    std::string password;

    void on_client_connected(Connection& connection);
    void on_client_disconnected(Connection& connection);
    void on_client_message(Connection& connection, std::string message);

    void on_client_command(Connection& connection, Command command);

  public:
    IrcServer(unsigned short port, std::string password);
};

#endif
