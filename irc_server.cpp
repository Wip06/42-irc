#include "irc_server.hpp"

ClientData::ClientData()
    : password(""), nickname(""), username(""), realname(""), is_operator(false), channels(std::vector<std::string>()) {
}

bool ClientData::is_registered() const { return !nickname.empty() && !username.empty() && !realname.empty(); }

void ClientData::join_channel(const std::string& channel) {
    for (std::vector<std::string>::iterator it = this->channels.begin(); it != channels.end(); ++it) {
        if (*it == channel)
            return;
    }
    channels.push_back(channel);
}

void ClientData::leave_channel(const std::string& channel) {
    for (std::vector<std::string>::iterator it = this->channels.begin(); it != channels.end(); ++it) {
        if (*it == channel)
            channels.erase(it);
    }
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
        std::string channels_arg = command.arguments[0];
        std::vector<std::string> channels = std::vector<std::string>();
        while (!channels_arg.empty()) {
            size_t position = channels_arg.find(',');
            if (position != std::string::npos) {
                channels.push_back(channels_arg.substr(0, position));
                channels_arg.erase(0, position + 1);
            } else {
                channels.push_back(parse_channel_name(channels_arg));
                channels_arg.clear();
            }
        }

        // Parse keys if provided
        std::vector<std::string> keys = std::vector<std::string>();
        if (command.arguments.size() >= 2) {
            std::string keys_arg = command.arguments[1];
            while (!keys_arg.empty()) {
                size_t position = keys_arg.find(',');
                if (position != std::string::npos) {
                    keys.push_back(keys_arg.substr(0, position));
                    keys_arg.erase(0, position + 1);
                } else {
                    keys.push_back(keys_arg);
                    keys_arg.clear();
                }
            }
        }

        // Process each channel join
        for (size_t i = 0; i < channels.size(); ++i) {
            std::string channel_name = channels[i];
            std::string key = (i < keys.size()) ? keys[i] : "";
            (void)key; // TODO: handle channel keys
            client_data.join_channel(channel_name);
            broadcast_message(channel_name, client_data.nickname, "JOIN " + channel_name);
            send_numeric_reply(connection, 332, channel_name + " :Very good topic");
            // TODO: Handle the topic
        }
    }

    // Handle PRIVMSG command
    if (command.name == "PRIVMSG") {
        if (command.arguments.size() < 2) {
            send_numeric_reply(connection, 461, "Not enough parameters");
            return;
        }
        std::string target = command.arguments[0];
        std::string msg = command.arguments[1];

        // TODO: Check for permissions
        broadcast_message(target, client_data.nickname, "PRIVMSG " + target + " :" + msg, connection.get_fd());
        return;
    }
}

void IrcServer::broadcast_message(std::string& channel, const std::string& prefix, const std::string& message,
                                  FileDescriptor exclude_fd) {
    for (size_t i = 0; i < this->get_connections().size(); ++i) {
        Connection& connection = this->get_connections()[i];
        if (connection.get_fd() == exclude_fd)
            continue;
        ClientData& client_data = this->clients[connection.get_fd()];
        for (size_t j = 0; j < client_data.channels.size(); ++j) {
            if (client_data.channels[j] == channel) {
                send_message(connection, message, prefix);
                break;
            }
        }
    }
}
