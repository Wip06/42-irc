#include "IrcServer.hpp"
#include "Network.hpp"
#include <arpa/inet.h>
#include <iostream>

static void remove_leading_spaces(std::string& str) {
    size_t pos = str.find_first_not_of(' ');
    if (pos != std::string::npos) {
        str.erase(0, pos);
    } else {
        str.clear();
    }
}

static std::string parse_channel_name(const std::string& arg) {
    if (arg.empty()) {
        throw std::invalid_argument("empty channel name");
    }
    if (arg.length() > 200) {
        throw std::invalid_argument("channel name too long");
    }
    if (arg[0] != '#' && arg[0] != '&') {
        throw std::invalid_argument("invalid channel prefix");
    }
    if (arg.find(' ') != std::string::npos ||
        arg.find('\a') != std::string::npos) {
        throw std::invalid_argument("invalid character in channel name");
    }
    return arg;
}

static void send_numeric_reply(Connection& connection, const int code,
                               const std::string& message) {
    connection.send_message(std::to_string(code) + " " +
                            connection.data.nickname + " " + message);
}

Command::Command(std::string message) {
    // Parse prefix if present
    this->prefix = "";
    if (message.size() > 1 && message[0] == ':') {
        message.erase(0, 1);
        size_t position = message.find(' ');
        if (position != std::string::npos) {
            this->prefix = message.substr(0, position);
            message.erase(0, position + 1);
        } else
            throw std::invalid_argument("invalid irc message format");
        remove_leading_spaces(message);
    }

    // Parse command name
    this->name = "";
    size_t position = message.find(' ');
    if (position != std::string::npos) {
        this->name = message.substr(0, position);
        message.erase(0, position + 1);
    } else {
        this->name = message;
        message.clear();
    }
    remove_leading_spaces(message);

    // Parse arguments
    this->arguments = std::vector<std::string>();
    while (!message.empty()) {
        if (message[0] == ':') {
            message.erase(0, 1);
            this->arguments.push_back(message);
            message.clear();
        } else {
            size_t position = message.find(' ');
            if (position != std::string::npos) {
                this->arguments.push_back(message.substr(0, position));
                message.erase(0, position + 1);
                remove_leading_spaces(message);
            } else {
                this->arguments.push_back(message);
                message.clear();
            }
        }
    }
}

IrcServer::IrcServer(unsigned short port, std::string password)
    : Network(port) {
    this->password = password;
}

void IrcServer::on_client_connected(Connection& connection) {
    (void)connection;
}

void IrcServer::on_client_disconnected(Connection& connection) {
    (void)connection;
}

void IrcServer::on_client_message(Connection& connection, std::string message) {
    std::cout << "NEW MESSAGE: " << message << std::endl;
    try {
        Command command = Command(message);
        this->on_client_command(connection, command);
    } catch (const std::invalid_argument& e) {
        std::cerr << "Error parsing message: " << e.what() << std::endl;
    }
}

void IrcServer::on_client_command(Connection& connection, Command command) {
    // Debug output (can be removed later)
    std::cout << "COMMAND RECEIVED: " << command.name << std::endl;
    std::cout << "PREFIX: " << command.prefix << std::endl;
    std::cout << "ARGUMENTS: ";
    for (size_t i = 0; i < command.arguments.size(); ++i) {
        std::cout << "[" << command.arguments[i] << "] ";
    }
    std::cout << std::endl;

    // Handle CAP command
    if (command.name == "CAP") {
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
        for (ConnectionIterator it = this->begin(); it != this->end(); ++it) {
            Connection& other_connection = *it;
            if (&other_connection != &connection &&
                other_connection.data.nickname == nickname) {
                send_numeric_reply(connection, 433,
                                   nickname + " :Nickname is already in use");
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
            connection.data.join_channel(channel_name);
            send_numeric_reply(connection, 332,
                               channel_name + " :No topic is set");
            // TODO: Handle the topic
        }
    }
}
