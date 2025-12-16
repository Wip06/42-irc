#pragma once

#include "client_data.hpp"
#include "network.hpp"
#include "parsing.hpp"

class IrcServer : public Network {
    std::string password;

    void on_client_message(Connection& connection, std::string& message);

    Rc<ChannelInfo> get_or_create_channel(const std::string& channel_name, std::string creator);

    void send_namereply(Connection& connection, const std::string& channel);

  public:
    IrcServer(std::string password);
};
