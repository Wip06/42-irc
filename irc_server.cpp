#include "irc_server.hpp"

ClientData::ClientData()
    : password(""), nickname(""), username(""), realname(""), is_operator(false), channels(std::vector<std::string>()) {
}

bool ClientData::is_registered() const { return !nickname.empty() && !username.empty() && !realname.empty(); }

void ClientData::join_channel(const std::string& channel, bool is_operator) {
    for (std::vector<std::string>::iterator it = this->channels.begin(); it != channels.end(); ++it) {
        if (*it == channel)
            return;
    }
    channels.push_back(channel);
    operator_flags.push_back(is_operator);
}

void ClientData::leave_channel(const std::string& channel) {
    for (std::vector<std::string>::iterator it = this->channels.begin(); it != channels.end(); ++it) {
        if (*it == channel) {
            channels.erase(it);
            operator_flags.erase(operator_flags.begin() + (it - channels.begin()));
            return;
        }
    }
}

bool ClientData::is_in_channel(const std::string& channel) const {
    for (size_t i = 0; i < this->channels.size(); ++i) {
        if (this->channels[i] == channel)
            return true;
    }
    return false;
}

bool ClientData::is_channel_operator(const std::string& channel) const {
    for (size_t i = 0; i < this->channels.size(); ++i) {
        if (this->channels[i] == channel)
            return this->operator_flags[i];
    }
    return false;
}

IrcServer::IrcServer(std::string password) { this->password = password; }

void IrcServer::on_client_connected(Connection& connection) { this->clients[connection.get_fd()] = ClientData(); }

void IrcServer::on_client_disconnected(Connection& connection) { this->clients.erase(connection.get_fd()); }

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

    // Get the client data
    std::map<FileDescriptor, ClientData>::iterator it = this->clients.find(connection.get_fd());
    if (it == this->clients.end())
        return;
    ClientData& client_data = it->second;

    // Handle CAP command
    if (command.name == "CAP") {
        if (command.arguments.size() >= 1 && command.arguments[0] == "LS")
            send_message(connection, "CAP * LS :");
        return;
    }

    // Handle PASS command
    if (command.name == "PASS") {
        if (client_data.is_registered()) {
            send_numeric_reply(connection, 462, "You may not register");
            return;
        }
        if (command.arguments.size() < 1) {
            send_numeric_reply(connection, 461, "Not enough parameters");
            return;
        }
        client_data.password = command.arguments[0];
        return;
    }

    // Check password validity for next commands
    if (client_data.password != this->password) {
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
        for (std::map<FileDescriptor, ClientData>::iterator i = this->clients.begin(); i != this->clients.end(); ++i) {
            ClientData& other_client_data = i->second;
            if (i->first != connection.get_fd() && other_client_data.nickname == nickname) {
                send_numeric_reply(connection, 433, nickname + " :Nickname is already in use");
                return;
            }
        }

        // Store the nickname
        client_data.nickname = command.arguments[0];
        return;
    }

    // Handle USER command
    if (command.name == "USER") {
        if (client_data.is_registered()) {
            send_numeric_reply(connection, 462, "You may not register");
            return;
        }
        if (command.arguments.size() < 4) {
            send_numeric_reply(connection, 461, "Not enough parameters");
            return;
        }
        client_data.username = command.arguments[0];
        client_data.realname = command.arguments[3];
        return;
    }

    // Don't allow other commands until registration is complete
    if (!client_data.is_registered()) {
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
        client_data.is_operator = true;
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
            client_data.join_channel(channel_name, get_clients_in_channel(channel_name).empty());
            broadcast_message(channel_name, client_data.nickname, "JOIN " + channel_name);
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

        for (size_t i = 0; i < targets.size(); ++i) {
            std::string target = targets[i];
            if (is_channel_name(target)) {
                if (!client_data.is_in_channel(target)) {
                    send_numeric_reply(connection, 404, target + " :Cannot send to channel");
                    continue;
                }
            } else {
                // Check if the target nickname exists
                bool found = false;
                for (std::map<FileDescriptor, ClientData>::iterator it = this->clients.begin();
                     it != this->clients.end(); ++it) {
                    ClientData& other_client_data = it->second;
                    if (other_client_data.nickname == target) {
                        for (size_t i = 0; i < this->get_connections().size(); ++i) {
                            Connection& conn = this->get_connections()[i];
                            if (conn.get_fd() == it->first) {
                                send_message(conn, "PRIVMSG " + target + " :" + msg, client_data.nickname);
                                break;
                            }
                        }
                        found = true;
                        break;
                    }
                }
                if (!found) {
                    send_numeric_reply(connection, 401, target + " :No such nick/channel");
                }
            }
            // TODO: Check for permissions
            broadcast_message(target, client_data.nickname, "PRIVMSG " + target + " :" + msg, connection.get_fd());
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
        for (std::map<FileDescriptor, ClientData>::iterator i = this->clients.begin(); i != this->clients.end(); ++i) {
            ClientData& other_client_data = i->second;
            if (other_client_data.is_in_channel(target)) {
                send_numeric_reply(connection, 352,
                                   client_data.nickname + " " + target + " " + other_client_data.username +
                                       " pony.irc pony.irc " + other_client_data.nickname + " H :0 " +
                                       other_client_data.realname); // TODO: Handle operator flag
            }
        }
        send_numeric_reply(connection, 315, target + " :End of /WHO list");

        // All done
        return;
    }

    // Unknown command
    send_numeric_reply(connection, 421, command.name + " :Unknown command");
}

std::vector<ClientData*> IrcServer::get_clients_in_channel(const std::string& channel) {
    std::vector<ClientData*> clients_in_channel;
    for (std::map<FileDescriptor, ClientData>::iterator it = this->clients.begin(); it != this->clients.end(); ++it) {
        ClientData& client_data = it->second;
        if (client_data.is_in_channel(channel))
            clients_in_channel.push_back(&client_data);
    }
    return clients_in_channel;
}

void IrcServer::broadcast_message(std::string& channel, const std::string& prefix, const std::string& message,
                                  FileDescriptor exclude_fd) {
    for (size_t i = 0; i < this->get_connections().size(); ++i) {
        Connection& connection = this->get_connections()[i];
        if (connection.get_fd() == exclude_fd)
            continue;
        ClientData& client_data = this->clients[connection.get_fd()];
        if (!client_data.is_in_channel(channel))
            continue;
        send_message(connection, message, prefix);
    }
}

void IrcServer::send_namereply(Connection& connection, const std::string& channel) {
    ClientData& client_data = this->clients[connection.get_fd()];
    std::string names_list = "";
    for (std::map<FileDescriptor, ClientData>::iterator it = this->clients.begin(); it != this->clients.end(); ++it) {
        ClientData& client_data = it->second;
        if (client_data.is_in_channel(channel)) {
            if (!names_list.empty())
                names_list += " ";
            if (client_data.is_channel_operator(channel))
                names_list += "@";
            names_list += client_data.nickname;
        }
    }
    send_numeric_reply(connection, 353, client_data.nickname + " = " + channel + " :" + names_list);
    send_numeric_reply(connection, 366, channel + " :End of /NAMES list");
}
