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

    // Handle PASS command
    if (command.name == "PASS") {
        if (connection.data.is_registered()) {
            connection.send_message(
                "462 ERR_ALREADYREGISTERED :You may not reregister");
            return;
        }
        if (command.arguments.size() < 1) {
            connection.send_message(
                "461 ERR_NEEDMOREPARAMS PASS :Not enough parameters");
            return;
        }
        connection.data.password = command.arguments[0];
        return;
    }

    // Check password validity for next commands
    if (connection.data.password != this->password) {
        connection.send_message("464 ERR_PASSWDMISMATCH :Password incorrect");
        return;
    }

    // Handle NICK command
    if (command.name == "NICK") {
        if (command.arguments.size() < 1) {
            connection.send_message(
                "461 ERR_NEEDMOREPARAMS NICK :Not enough parameters");
            return;
        }
        std::string nickname = command.arguments[0];

        // Check for nickname uniqueness
        for (ConnectionIterator it = this->begin(); it != this->end(); ++it) {
            Connection& other_connection = *it;
            if (&other_connection != &connection &&
                other_connection.data.nickname == nickname) {
                connection.send_message("433 ERR_NICKNAMEINUSE " + nickname +
                                        " :Nickname is already in use");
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
            connection.send_message(
                "462 ERR_ALREADYREGISTERED :You may not reregister");
            return;
        }
        if (command.arguments.size() < 4) {
            connection.send_message(
                "461 ERR_NEEDMOREPARAMS USER :Not enough parameters");
            return;
        }
        connection.data.username = command.arguments[0];
        connection.data.realname = command.arguments[3];
        return;
    }

    // Don't allow other commands until registration is complete
    if (!connection.data.is_registered()) {
        connection.send_message(
            "451 ERR_NOTREGISTERED :You have not registered");
        return;
    }

    // Handle OPER command
    if (command.name == "OPER") {
        if (command.arguments.size() < 2) {
            connection.send_message(
                "461 ERR_NEEDMOREPARAMS OPER :Not enough parameters");
            return;
        }
        std::string username = command.arguments[0];
        std::string password = command.arguments[1];

        // Validate operator credentials (we don't have config so it is
        // hardcoded here)
        if (username != "admin" || password != "adminpass") {
            connection.send_message(
                "464 ERR_PASSWDMISMATCH :Operator password incorrect");
            return;
        }

        // Grant operator status
        connection.data.is_operator = true;
        connection.send_message(
            "381 RPL_YOUREOPER :You are now an IRC operator");
        return;
    }
}
