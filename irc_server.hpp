#pragma once

#include "client_data.hpp"
#include "network.hpp"
#include "parsing.hpp"
#include <map>

class IrcServer : public Network {
    std::string password;

    void on_client_message(Connection& connection, std::string& message);

    void broadcast_message(std::string& channel, const std::string& prefix, const std::string& message,
                           FileDescriptor exclude_fd = INVALID_FD);
    void send_namereply(Connection& connection, const std::string& channel);

  public:
    IrcServer(std::string password);
};
