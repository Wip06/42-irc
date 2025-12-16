#pragma once

#include "network.hpp"
#include "parsing.hpp"
#include <map>

class ClientData {
  public:
    std::string password;
    std::string nickname;
    std::string username;
    std::string realname;

    bool is_operator;

    std::vector<bool> operator_flags;
    std::vector<std::string> channels;

    bool is_registered() const;
    void join_channel(const std::string& channel, bool is_operator);
    void leave_channel(const std::string& channel);
    bool is_in_channel(const std::string& channel) const;
    bool is_channel_operator(const std::string& channel) const;

    ClientData();
};

class IrcServer : public Network {
    std::string password;
    std::map<FileDescriptor, ClientData> clients;

    void on_client_connected(Connection& connection);
    void on_client_disconnected(Connection& connection);
    void on_client_message(Connection& connection, std::string& message);

    std::vector<ClientData*> get_clients_in_channel(const std::string& channel);

    void broadcast_message(std::string& channel, const std::string& prefix, const std::string& message,
                           FileDescriptor exclude_fd = INVALID_FD);
    void send_namereply(Connection& connection, const std::string& channel);

  public:
    IrcServer(std::string password);
};
