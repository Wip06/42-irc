#include "irc_server.hpp"
#include "client_data.hpp"
#include <algorithm>
#include <iostream>
#include <vector>

#define SERVER_NAME "pony.irc"
#define SERVER_PREFIX std::string(":") + SERVER_NAME

#define CMD_CAP_LS() SERVER_PREFIX + " CAP * LS :"
#define CMD_JOIN(nickname, channel) std::string(":") + nickname + " JOIN " + channel
#define CMD_PRIVMSG(sender, target, message) std::string(":") + sender + " PRIVMSG " + target + " :" + message
#define CMD_MODE(sender, target, mode) std::string(":") + sender + " MODE " + target + " " + mode
#define CMD_INVITE(sender, target, channel) std::string(":") + sender + " INVITE " + target + " " + channel

#define RPL_WELCOME(nickname) SERVER_PREFIX + " 001 " + nickname + " :Welcome to the IRC Network " + nickname + "!"

#define RPL_INVITING(sender, target, channel) SERVER_PREFIX + " 341 " + sender + " " + target + " " + channel

#define RPL_YOUREOPER() SERVER_PREFIX + " 381 :You are now an IRC operator"
#define RPL_TOPIC(channel, topic) SERVER_PREFIX + " 332 " + channel + " :" + topic
#define RPL_WHOREPLY(sender, channel, username, nickname, realname, flags)                                             \
    SERVER_PREFIX + " 352 " + sender + " " + channel + " " + username + " hidden.irc " + SERVER_NAME + " " +           \
        nickname + " H" + flags + " :0 " + realname

#define RPL_ENDOFWHO(channel) SERVER_PREFIX + " 315 " + channel + " :End of /WHO list"

#define RPL_NAMEREPLY(nickname, channel, names_list)                                                                   \
    SERVER_PREFIX + " 353 " + nickname + " = " + channel + " :" + names_list
#define RPL_ENDOFNAMES(channel) SERVER_PREFIX + " 366 " + channel + " :End of /NAMES list"

#define ERR_NOSUCHNICK(nickname) SERVER_PREFIX + " 401 " + nickname + " :No such nick/channel"
#define ERR_NOSUCHCHANNEL(channel) SERVER_PREFIX + " 403 " + channel + " :No such channel"
#define ERR_CANNOTSENDTOCHAN(channel) SERVER_PREFIX + " 404 " + channel + " :Cannot send to channel"
#define ERR_TOOMANYCHANNELS(channel) SERVER_PREFIX + " 405 " + channel + " :You have joined too many channels"
#define ERR_WASNOSUCHNICK(nickname) SERVER_PREFIX + " 406 " + nickname + " :There was no such nickname"
#define ERR_TOOMANYTARGETS(target) SERVER_PREFIX + " 407 " + target + " :Duplicate recipients. No message delivered"

#define ERR_NICKNAMEINUSE(nickname) SERVER_PREFIX + " 433 " + nickname + " :Nickname is already in use"
#define ERR_NOTREGISTERED() SERVER_PREFIX + " 451 :You have not registered"

#define ERR_NEEDMOREPARAMS(command) SERVER_PREFIX + " 461 " + command + " :Not enough parameters"
#define ERR_ALREADYREGISTRED() SERVER_PREFIX + " 462 :You may not register"
#define ERR_PASSWDMISMATCH() SERVER_PREFIX + " 464 :Password incorrect"
#define ERR_UNKNOWNCOMMAND(command) SERVER_PREFIX + " 421 " + command + " :Unknown command"

#define ERR_USERNOTINCHANNEL(nickname, channel)                                                                        \
    SERVER_PREFIX + " 441 " + nickname + " " + channel + " :They aren't on that channel"
#define ERR_NOTONCHANNEL(channel) SERVER_PREFIX + " 442 " + channel + " :You're not on that channel"
#define ERR_USERONCHANNEL(nickname, channel)                                                                           \
    SERVER_PREFIX + " 443 " + nickname + " " + channel + " :is already on channel"
#define ERR_INVITEONLYCHAN(channel) SERVER_PREFIX + " 473 " + channel + " :Cannot join channel (+i)"
#define ERR_CHANOPRIVSNEEDED(channel) SERVER_PREFIX + " 482 " + channel + " :You're not channel operator"

IrcServer::IrcServer(std::string password) { this->password = password; }

void IrcServer::on_client_message(Connection& connection, std::string& message) {
    // Parse the command
    Command command(message);

    // Handle CAP command
    if (command.name == "CAP") {
        if (command.arguments.size() >= 1 && command.arguments[0] == "LS")
            connection.send_message(CMD_CAP_LS());
        return;
    }

    // Handle PASS command
    if (command.name == "PASS") {
        if (connection.data.is_registered()) {
            connection.send_message(ERR_ALREADYREGISTRED());
            return;
        }
        if (command.arguments.size() < 1) {
            connection.send_message(ERR_NEEDMOREPARAMS("PASS"));
            return;
        }
        connection.data.password = command.arguments[0];
        return;
    }

    // Check password validity for next commands
    if (connection.data.password != this->password) {
        connection.send_message(ERR_PASSWDMISMATCH());
        return;
    }

    // Handle NICK command
    if (command.name == "NICK") {
        if (connection.data.is_registered()) {
            connection.send_message(ERR_ALREADYREGISTRED());
            return;
        }
        if (command.arguments.size() < 1) {
            connection.send_message(ERR_NEEDMOREPARAMS("NICK"));
            return;
        }
        std::string nickname = command.arguments[0];

        // Check for nickname uniqueness
        for (size_t i = 0; i < this->connections.size(); ++i) {
            Connection& other = *this->connections[i];
            if (other.fd != connection.fd && other.data.nickname == nickname) {
                connection.send_message(ERR_NICKNAMEINUSE(nickname));
                return;
            }
        }

        // Store the nickname
        connection.data.nickname = command.arguments[0];

        // Send welcome if registration is complete
        if (connection.data.is_registered()) {
            connection.send_message(RPL_WELCOME(connection.data.nickname));
        }
        return;
    }

    // Handle USER command
    if (command.name == "USER") {
        if (connection.data.is_registered()) {
            connection.send_message(ERR_ALREADYREGISTRED());
            return;
        }
        if (command.arguments.size() < 4) {
            connection.send_message(ERR_NEEDMOREPARAMS("USER"));
            return;
        }
        connection.data.username = command.arguments[0];
        connection.data.realname = command.arguments[3];

        // Send welcome if registration is complete
        if (connection.data.is_registered()) {
            connection.send_message(RPL_WELCOME(connection.data.nickname));
        }
        return;
    }

    // Don't allow other commands until registration is complete
    if (!connection.data.is_registered()) {
        connection.send_message(ERR_NOTREGISTERED());
        return;
    }

    // Handle OPER command
    if (command.name == "OPER") {
        if (command.arguments.size() < 2) {
            connection.send_message(ERR_NEEDMOREPARAMS("OPER"));
            return;
        }
        std::string username = command.arguments[0];
        std::string password = command.arguments[1];

        // Validate operator credentials (we don't have config so it is
        // hardcoded here)
        if (username != "admin" || password != "adminpass") {
            connection.send_message(ERR_PASSWDMISMATCH());
            return;
        }

        // Grant operator status
        connection.data.is_operator = true;
        connection.send_message(RPL_YOUREOPER());
        return;
    }

    // Handle INVITE command
    if (command.name == "INVITE") {
        if (command.arguments.size() < 2) {
            connection.send_message(ERR_NEEDMOREPARAMS("INVITE"));
            return;
        }

        std::string target_nick = command.arguments[0];
        std::string channel_name = command.arguments[1];

        if (!is_channel_name(channel_name)) {
            connection.send_message(ERR_NOSUCHCHANNEL(channel_name));
            return;
        }

        if (!connection.data.is_in_channel(channel_name)) {
            connection.send_message(ERR_NOTONCHANNEL(channel_name));
            return;
        }

        if (!connection.data.is_channel_operator(channel_name) && !connection.data.is_operator) {
            connection.send_message(ERR_CHANOPRIVSNEEDED(channel_name));
            return;
        }

        Connection* target_connection = NULL;
        for (size_t i = 0; i < this->connections.size(); ++i) {
            Connection& other = *this->connections[i];
            if (other.data.nickname == target_nick) {
                target_connection = &other;
                break;
            }
        }

        if (!target_connection) {
            connection.send_message(ERR_NOSUCHNICK(target_nick));
            return;
        }

        if (target_connection->data.is_in_channel(channel_name)) {
            connection.send_message(ERR_USERONCHANNEL(target_nick, channel_name));
            return;
        }

        bool created = false;
        Rc<ChannelInfo> channel = get_or_create_channel(channel_name, created);
        (void)created;
        if (std::find(channel->invited_users.begin(), channel->invited_users.end(), target_nick) ==
            channel->invited_users.end())
            channel->invited_users.push_back(target_nick);

        target_connection->send_message(CMD_INVITE(connection.data.nickname, target_nick, channel_name));
        connection.send_message(RPL_INVITING(connection.data.nickname, target_nick, channel_name));
        return;
    }

    // Handle JOIN command
    if (command.name == "JOIN") {
        if (command.arguments.size() < 1) {
            connection.send_message(ERR_NEEDMOREPARAMS("JOIN"));
            return;
        }

        // Parse channel names
        std::vector<std::string> channels = split_string(command.arguments[0], ',');
        for (size_t i = 0; i < channels.size(); ++i) {
            if (!is_channel_name(channels[i])) {
                connection.send_message(ERR_NOSUCHCHANNEL(channels[i]));
                return;
            }
        }

        // Parse keys if provided
        std::vector<std::string> keys = std::vector<std::string>();
        if (command.arguments.size() >= 2)
            keys = split_string(command.arguments[1], ',');

        // Process each channel join
        for (size_t i = 0; i < channels.size(); ++i) {
            std::string channel_name = channels[i];
            std::string key = (i < keys.size()) ? keys[i] : "";
            (void)key; // TODO: handle channel keys
            bool created = false;
            Rc<ChannelInfo> channel = get_or_create_channel(channel_name, created);

            if (!created && channel->is_invite_only && !connection.data.is_operator) {
                bool invited = std::find(channel->invited_users.begin(), channel->invited_users.end(),
                                         connection.data.nickname) != channel->invited_users.end();
                if (!invited) {
                    connection.send_message(ERR_INVITEONLYCHAN(channel_name));
                    continue;
                }
            }
            connection.data.join_channel(channel, created);
            if (!channel->invited_users.empty()) {
                std::vector<std::string>::iterator it =
                    std::find(channel->invited_users.begin(), channel->invited_users.end(), connection.data.nickname);
                if (it != channel->invited_users.end())
                    channel->invited_users.erase(it);
            }
            for (size_t j = 0; j < this->connections.size(); ++j) {
                Connection& other = *this->connections[j];
                if (other.data.is_in_channel(channel_name))
                    other.send_message(CMD_JOIN(connection.data.nickname, channel_name));
            }
            connection.send_message(RPL_TOPIC(channel_name, "Very good topic")); // TODO: Handle the topic
            send_namereply(connection, channel_name);
        }

        // All done
        return;
    }

    // Handle PRIVMSG command
    if (command.name == "PRIVMSG") {
        if (command.arguments.size() < 2) {
            connection.send_message(ERR_NEEDMOREPARAMS("PRIVMSG"));
            return;
        }
        std::vector<std::string> targets = split_string(command.arguments[0], ',');
        std::string msg = command.arguments[1];

        // TODO: Check for permissions
        for (size_t i = 0; i < targets.size(); ++i) {
            std::string target = targets[i];
            if (is_channel_name(target)) {
                if (!connection.data.is_in_channel(target)) {
                    connection.send_message(ERR_CANNOTSENDTOCHAN(target));
                    continue;
                }
                for (size_t j = 0; j < this->connections.size(); ++j) {
                    Connection& other = *this->connections[j];
                    if (other.fd != connection.fd && other.data.is_in_channel(target))
                        other.send_message(CMD_PRIVMSG(connection.data.nickname, target, msg));
                }
            } else {
                // Check if the target nickname exists
                bool found = false;
                for (size_t i = 0; i < this->connections.size(); ++i) {
                    Connection& other = *this->connections[i];
                    if (other.data.nickname == target) {
                        other.send_message(CMD_PRIVMSG(connection.data.nickname, target, msg));
                        found = true;
                        break;
                    }
                }
                if (!found) {
                    connection.send_message(ERR_NOSUCHNICK(target));
                }
            }
        }
        return;
    }

    // Handle WHO command
    if (command.name == "WHO") {
        if (command.arguments.size() < 1) {
            connection.send_message(ERR_NEEDMOREPARAMS("WHO"));
            return;
        }
        std::string target = command.arguments[0];

        // List users in the target channel
        for (size_t i = 0; i < this->connections.size(); ++i) {
            Connection& other = *this->connections[i];
            if (!other.data.is_in_channel(target))
                continue;
            std::string flags = other.data.is_operator ? "*" : "";
            flags += other.data.is_channel_operator(target) ? "@" : "";
            connection.send_message(RPL_WHOREPLY(connection.data.nickname, target, other.data.username,
                                                 other.data.nickname, other.data.realname, flags));
        }
        connection.send_message(RPL_ENDOFWHO(target));

        // All done
        return;
    }

    // Handle MODE command
    if (command.name == "MODE") {
        if (command.arguments.size() < 1) {
            connection.send_message(ERR_NEEDMOREPARAMS("MODE"));
            return;
        }
        std::string target = command.arguments[0];

        if (!is_channel_name(target)) {
            connection.send_message(ERR_NOSUCHCHANNEL(target));
            return;
        }

        if (!connection.data.is_in_channel(target)) {
            connection.send_message(ERR_NOTONCHANNEL(target));
            return;
        }

        if (!connection.data.is_channel_operator(target)) {
            connection.send_message(ERR_CHANOPRIVSNEEDED(target));
            return;
        }

        if (command.arguments.size() < 2) {
            connection.send_message(ERR_NEEDMOREPARAMS("MODE"));
            return;
        }

        if (command.arguments[1] == "+o" || command.arguments[1] == "-o") {
            if (command.arguments.size() < 3) {
                connection.send_message(ERR_NEEDMOREPARAMS("MODE"));
                return;
            }
            std::string nick_to_op = command.arguments[2];

            // Find the target connection
            Connection* target_connection = NULL;
            for (size_t i = 0; i < this->connections.size(); ++i) {
                Connection& other = *this->connections[i];
                if (other.data.nickname == nick_to_op) {
                    target_connection = &other;
                    break;
                }
            }
            if (!target_connection) {
                connection.send_message(ERR_NOSUCHNICK(nick_to_op));
                return;
            }

            // Check if the target is in the channel
            if (!target_connection->data.is_in_channel(target)) {
                connection.send_message(ERR_USERNOTINCHANNEL(nick_to_op, target));
                return;
            }

            bool created = false;
            Rc<ChannelInfo> channel_info = this->get_or_create_channel(target, created);
            if (command.arguments[1] == "+o") {
                target_connection->data.set_channel_operator(target, true);
            } else {
                target_connection->data.set_channel_operator(target, false);
            }

            // Notify all channel members about the mode change
            for (size_t j = 0; j < this->connections.size(); ++j) {
                Connection& other = *this->connections[j];
                if (other.data.is_in_channel(target))
                    other.send_message(
                        CMD_MODE(connection.data.nickname, target, command.arguments[1] + " " + nick_to_op));
            }
            return;
        }

        if (command.arguments[1] == "+i" || command.arguments[1] == "-i") {
            if (command.arguments.size() != 2) {
                connection.send_message(ERR_NEEDMOREPARAMS("MODE"));
                return;
            }

            // Update channel invite-only mode
            bool created = false;
            Rc<ChannelInfo> channel_info = this->get_or_create_channel(target, created);
            if (command.arguments[1] == "+i") {
                channel_info->is_invite_only = true;
            } else {
                channel_info->is_invite_only = false;
            }

            // Notify all channel members about the mode change
            for (size_t j = 0; j < this->connections.size(); ++j) {
                Connection& other = *this->connections[j];
                if (other.data.is_in_channel(target))
                    other.send_message(CMD_MODE(connection.data.nickname, target, command.arguments[1]));
            }
            return;
        }

        return;
    }

    // Unknown command
    connection.send_message(ERR_UNKNOWNCOMMAND(command.name));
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
