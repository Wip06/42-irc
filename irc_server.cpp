#include "irc_server.hpp"
#include <iostream>

IrcServer::IrcServer(std::string password) { this->password = password; }

static void send_message(Connection& connection, const std::string& message, const std::string& prefix = "pony.irc") {
    std::ostringstream oss;
    oss << ":" << prefix << " " << message;
    connection.send_message(oss.str());
}

static void send_numeric_reply(Connection& connection, int code, const std::string& message,
                               const std::string& prefix = "pony.irc") {
    std::ostringstream oss;
    oss << code << " " << message;
    send_message(connection, oss.str(), prefix);
}

void IrcServer::on_client_message(Connection& connection, std::string& message) {
    // Parse the command
    Command command(message);

    // Handle CAP command
    if (command.name == "CAP") {
        if (command.arguments.size() >= 1 && command.arguments[0] == "LS")
            send_message(connection, "CAP * LS :");
        return;
    }

    // Handle PASS command
    if (command.name == "PASS") {
        if (connection.data.is_registered()) {
            send_numeric_reply(connection, 462, "You may not register");
            return;
        }
        if (command.arguments.size() < 1) {
            send_numeric_reply(connection, 461, "Not enough parameters");
            return;
        }
        connection.data.password = command.arguments[0];
        return;
    }

    // Check password validity for next commands
    if (connection.data.password != this->password) {
        send_numeric_reply(connection, 464, "Password incorrect");
        return;
    }

    // Handle NICK command
    if (command.name == "NICK") {
        if (command.arguments.size() < 1) {
            send_numeric_reply(connection, 461, "Not enough parameters");
            return;
        }
        std::string nickname = command.arguments[0];

        // Check for nickname uniqueness
        for (size_t i = 0; i < this->connections.size(); ++i) {
            Connection& other = *this->connections[i];
            if (other.fd != connection.fd && other.data.nickname == nickname) {
                send_numeric_reply(connection, 433, nickname + " :Nickname is already in use");
                return;
            }
        }

        // Store the nickname
        connection.data.nickname = command.arguments[0];
        return;
    }

    // Handle USER command
    if (command.name == "USER") {
        if (connection.data.is_registered()) {
            send_numeric_reply(connection, 462, "You may not register");
            return;
        }
        if (command.arguments.size() < 4) {
            send_numeric_reply(connection, 461, "Not enough parameters");
            return;
        }
        connection.data.username = command.arguments[0];
        connection.data.realname = command.arguments[3];
        return;
    }

    // Don't allow other commands until registration is complete
    if (!connection.data.is_registered()) {
        send_numeric_reply(connection, 451, "You have not registered");
        return;
    }

    // Handle OPER command
    if (command.name == "OPER") {
        if (command.arguments.size() < 2) {
            send_numeric_reply(connection, 461, "Not enough parameters");
            return;
        }
        std::string username = command.arguments[0];
        std::string password = command.arguments[1];

        // Validate operator credentials (we don't have config so it is
        // hardcoded here)
        if (username != "admin" || password != "adminpass") {
            send_numeric_reply(connection, 464, "Password incorrect");
            return;
        }

        // Grant operator status
        connection.data.is_operator = true;
        send_numeric_reply(connection, 381, "You are now an IRC operator");
        return;
    }

    // Handle JOIN command
    if (command.name == "JOIN") {
        if (command.arguments.size() < 1) {
            send_numeric_reply(connection, 461, "Not enough parameters");
            return;
        }

        // Parse channel names
        std::vector<std::string> channels = split_string(command.arguments[0], ',');
        for (size_t i = 0; i < channels.size(); ++i) {
            if (!is_channel_name(channels[i])) {
                send_numeric_reply(connection, 403, channels[i] + " :No such channel");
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
            bool channel_exists = false;
            for (size_t j = 0; j < this->connections.size(); ++j) {
                Connection& other = *this->connections[j];
                if (other.data.is_in_channel(channel_name)) {
                    channel_exists = true;
                    break;
                }
            }
            connection.data.join_channel(channel_name, !channel_exists);
            broadcast_message(channel_name, connection.data.nickname, "JOIN " + channel_name);
            send_numeric_reply(connection, 332, channel_name + " :Very good topic"); // TODO: Handle the topic
            send_namereply(connection, channel_name);
        }

        // All done
        return;
    }

    // Handle PRIVMSG command
    if (command.name == "PRIVMSG") {
        if (command.arguments.size() < 2) {
            send_numeric_reply(connection, 461, "Not enough parameters");
            return;
        }
        std::vector<std::string> targets = split_string(command.arguments[0], ',');
        std::string msg = command.arguments[1];

        // TODO: Check for permissions
        for (size_t i = 0; i < targets.size(); ++i) {
            std::string target = targets[i];
            if (is_channel_name(target)) {
                if (!connection.data.is_in_channel(target)) {
                    send_numeric_reply(connection, 404, target + " :Cannot send to channel");
                    continue;
                }
                broadcast_message(target, connection.data.nickname, "PRIVMSG " + target + " :" + msg, connection.fd);
            } else {
                // Check if the target nickname exists
                bool found = false;
                for (size_t i = 0; i < this->connections.size(); ++i) {
                    Connection& other = *this->connections[i];
                    if (other.data.nickname == target) {
                        send_message(other, "PRIVMSG " + target + " :" + msg, connection.data.nickname);
                        found = true;
                        break;
                    }
                }
                if (!found) {
                    send_numeric_reply(connection, 401, target + " :No such nick/channel");
                }
            }
        }
        return;
    }

    // Handle WHO command
    if (command.name == "WHO") {
        if (command.arguments.size() < 1) {
            send_numeric_reply(connection, 461, "Not enough parameters");
            return;
        }
        std::string target = command.arguments[0];

        // List users in the target channel
        for (size_t i = 0; i < this->connections.size(); ++i) {
            Connection& other = *this->connections[i];
            if (!other.data.is_in_channel(target))
                continue;
            send_numeric_reply(connection, 352,
                               connection.data.nickname + " " + target + " " + other.data.username +
                                   " pony.irc pony.irc " + other.data.nickname + " H :0 " +
                                   other.data.realname); // TODO: Handle operator flag
        }
        send_numeric_reply(connection, 315, target + " :End of /WHO list");

        // All done
        return;
    }

    // Unknown command
    send_numeric_reply(connection, 421, command.name + " :Unknown command");
}

void IrcServer::broadcast_message(std::string& channel, const std::string& prefix, const std::string& message,
                                  FileDescriptor exclude_fd) {
    for (size_t i = 0; i < this->connections.size(); ++i) {
        Connection& connection = *this->connections[i];
        if (connection.fd == exclude_fd)
            continue;
        if (!connection.data.is_in_channel(channel))
            continue;
        send_message(connection, message, prefix);
    }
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
    send_numeric_reply(connection, 353, connection.data.nickname + " = " + channel + " :" + names_list);
    send_numeric_reply(connection, 366, channel + " :End of /NAMES list");
}
