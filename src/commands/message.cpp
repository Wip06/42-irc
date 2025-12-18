#include "irc_server.hpp"

#define CMD_PRIVMSG(sender, target, message) std::string(":") + sender + " PRIVMSG " + target + " :" + message
#define CMD_NOTICE(sender, target, message) std::string(":") + sender + " NOTICE " + target + " :" + message

#define ERR_NEEDMOREPARAMS(command) SERVER_PREFIX + " 461 " + command + " :Not enough parameters"
#define ERR_CANNOTSENDTOCHAN(channel) SERVER_PREFIX + " 404 " + channel + " :Cannot send to channel"
#define ERR_NOSUCHNICK(nickname) SERVER_PREFIX + " 401 " + nickname + " :No such nick/channel"

void IrcServer::handle_privmsg(Connection& connection, const Command& command) {
    if (command.arguments.size() < 2)
        throw std::runtime_error(ERR_NEEDMOREPARAMS("PRIVMSG"));

    std::vector<std::string> targets = split_string(command.arguments[0], ',');
    std::string msg = command.arguments[1];

    for (size_t i = 0; i < targets.size(); ++i) {
        std::string target = targets[i];

        if (is_channel_name(target)) {
            if (!connection.data.is_in_channel(target))
                throw std::runtime_error(ERR_CANNOTSENDTOCHAN(target));
            broadcast_to_channel(target, CMD_PRIVMSG(connection.data.nickname, target, msg), connection.fd);
        } else {
            Connection* target_connection = find_connection_by_nickname(target);
            if (!target_connection)
                throw std::runtime_error(ERR_NOSUCHNICK(target));
            target_connection->send_message(CMD_PRIVMSG(connection.data.nickname, target, msg));
        }
    }
}

void IrcServer::handle_notice(Connection& connection, const Command& command) {
    if (command.arguments.size() < 2)
        return;

    std::vector<std::string> targets = split_string(command.arguments[0], ',');
    std::string msg = command.arguments[1];

    for (size_t i = 0; i < targets.size(); ++i) {
        std::string target = targets[i];

        if (is_channel_name(target)) {
            if (!connection.data.is_in_channel(target))
                return;
            broadcast_to_channel(target, CMD_NOTICE(connection.data.nickname, target, msg), connection.fd);
        } else {
            Connection* target_connection = find_connection_by_nickname(target);
            if (!target_connection)
                return;
            target_connection->send_message(CMD_NOTICE(connection.data.nickname, target, msg));
        }
    }
}
