#include "irc_server.hpp"
#include "client_data.hpp"
#include "colors.hpp"
#include <algorithm>
#include <iostream>

#define SERVER_NAME "pony.irc"
#define SERVER_PREFIX std::string(":") + SERVER_NAME

#define RPL_WELCOME(nickname) SERVER_PREFIX + " 001 " + nickname + " :Welcome to the IRC Network " + nickname + "!"
#define RPL_NAMEREPLY(nickname, channel, names_list)                                                                   \
    SERVER_PREFIX + " 353 " + nickname + " = " + channel + " :" + names_list
#define RPL_ENDOFNAMES(channel) SERVER_PREFIX + " 366 " + channel + " :End of /NAMES list"

#define ERR_NOTREGISTERED() SERVER_PREFIX + " 451 :You have not registered"
#define ERR_PASSWDMISMATCH() SERVER_PREFIX + " 464 :Password incorrect"
#define ERR_UNKNOWNCOMMAND(command) SERVER_PREFIX + " 421 " + command + " :Unknown command"

IrcServer::IrcServer(std::string password) { this->password = password; }

void IrcServer::on_client_message(Connection& connection, std::string& message) {
    try {
        // Parse the command
        Command command(message);

        // Delegate to command handler
        try {
            on_client_command(connection, command);
        } catch (const std::exception& e) {
            connection.send_message(e.what());
        }
    } catch (...) {
        // Invalid command format
        std::cout << connection << " received invalid command: " << COLOR_RED << message << COLOR_RESET << std::endl;
        return;
    }
}

void IrcServer::on_client_command(Connection& connection, const Command& command) {
    // Commands that don't require authentication
    if (command.name == "CAP") {
        handle_cap(connection, command);
        return;
    }
    if (command.name == "PASS") {
        handle_pass(connection, command);
        return;
    }

    // Check password validity for authenticated commands
    if (connection.data.password != this->password)
        throw std::runtime_error(ERR_PASSWDMISMATCH());

    // Registration commands
    if (command.name == "NICK") {
        handle_nick(connection, command);
        return;
    }
    if (command.name == "USER") {
        handle_user(connection, command);
        return;
    }

    // All other commands require full registration
    if (!connection.data.is_registered())
        throw std::runtime_error(ERR_NOTREGISTERED());

    // Dispatch to appropriate command handler
    if (command.name == "INVITE") {
        handle_invite(connection, command);
    } else if (command.name == "JOIN") {
        handle_join(connection, command);
    } else if (command.name == "PRIVMSG") {
        handle_privmsg(connection, command);
    } else if (command.name == "NOTICE") {
        handle_notice(connection, command);
    } else if (command.name == "WHO") {
        handle_who(connection, command);
    } else if (command.name == "MODE") {
        handle_mode(connection, command);
    } else if (command.name == "TOPIC") {
        handle_topic(connection, command);
    } else if (command.name == "PART") {
        handle_part(connection, command);
    } else if (command.name == "QUIT") {
        handle_quit(connection, command);
    } else if (command.name == "KICK") {
        handle_kick(connection, command);
    } else {
        throw std::runtime_error(ERR_UNKNOWNCOMMAND(command.name));
    }
}

void IrcServer::on_client_disconnect(Connection& connection) {
    for (size_t i = 0; i < this->connections.size(); ++i) {
        Connection& other = *this->connections[i];
        if (connection.fd == other.fd)
            continue;
        if (connection.data.quit_message.empty())
            other.send_message(std::string(":") + connection.data.nickname + " QUIT :Client Quit");
        else
            other.send_message(std::string(":") + connection.data.nickname + " QUIT :" + connection.data.quit_message);
    }
}

Rc<ChannelInfo> IrcServer::get_or_create_channel(const std::string& channel_name, bool& created) {
    for (size_t i = 0; i < this->connections.size(); ++i) {
        Connection& other = *this->connections[i];
        for (size_t j = 0; j < other.data.channels.size(); ++j) {
            if (other.data.channels[j]->name == channel_name) {
                created = false;
                return other.data.channels[j];
            }
        }
    }
    Rc<ChannelInfo> new_channel(new ChannelInfo());
    new_channel->name = channel_name;
    new_channel->topic = "";
    new_channel->is_topic_protected = true;
    new_channel->is_invite_only = false;
    new_channel->user_limit = 10;
    new_channel->key = "";
    created = true;
    return new_channel;
}

void IrcServer::send_namereply(Connection& connection, const std::string& channel) {
    std::string names_list = "";
    for (size_t i = 0; i < this->connections.size(); ++i) {
        Connection& other = *this->connections[i];
        if (!other.data.is_in_channel(channel))
            continue;
        if (!names_list.empty())
            names_list += " ";
        if (other.data.is_channel_operator(channel))
            names_list += "@";
        names_list += other.data.nickname;
    }
    connection.send_message(RPL_NAMEREPLY(connection.data.nickname, channel, names_list));
    connection.send_message(RPL_ENDOFNAMES(channel));
}
