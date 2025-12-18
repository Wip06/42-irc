#pragma once

#include "client_data.hpp"
#include "network.hpp"
#include "parsing.hpp"

#define SERVER_NAME "pony.irc"
#define SERVER_PREFIX std::string(":") + SERVER_NAME

class IrcServer : public Network {
    std::string password;

    void on_client_message(Connection& connection, std::string& message);
    void on_client_command(Connection& connection, const Command& command);
    void on_client_disconnect(Connection& connection);

    // Command handlers for authentication and registration
    void handle_cap(Connection& connection, const Command& command);
    void handle_pass(Connection& connection, const Command& command);
    void handle_nick(Connection& connection, const Command& command);
    void handle_user(Connection& connection, const Command& command);
    void handle_quit(Connection& connection, const Command& command);
    void send_welcome_if_registered(Connection& connection);

    // Command handlers for channel
    void handle_invite(Connection& connection, const Command& command);
    void handle_join(Connection& connection, const Command& command);
    void handle_who(Connection& connection, const Command& command);
    void handle_mode(Connection& connection, const Command& command);
    void handle_topic(Connection& connection, const Command& command);
    void handle_part(Connection& connection, const Command& command);
    void handle_kick(Connection& connection, const Command& command);

    
    // Command handlers for messaging
    void handle_privmsg(Connection& connection, const Command& command);
    void handle_notice(Connection& connection, const Command& command);

    // Helper functions
    Connection* find_connection_by_nickname(const std::string& nickname);
    void broadcast_to_channel(const std::string& channel, const std::string& message,
                              FileDescriptor exclude_fd = INVALID_FD);
    bool is_nickname_taken(const std::string& nickname, FileDescriptor exclude_fd);

    Rc<ChannelInfo> get_or_create_channel(const std::string& channel_name, bool& created);
    void send_namereply(Connection& connection, const std::string& channel);

  public:
    IrcServer(std::string password);
};
