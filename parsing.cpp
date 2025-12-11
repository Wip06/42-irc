#include "parsing.hpp"

void remove_leading_spaces(std::string& str) {
    size_t pos = str.find_first_not_of(' ');
    if (pos != std::string::npos) {
        str.erase(0, pos);
    } else {
        str.clear();
    }
}

std::string parse_channel_name(const std::string& arg) {
    if (arg.empty()) {
        throw std::invalid_argument("empty channel name");
    }
    if (arg.length() > 200) {
        throw std::invalid_argument("channel name too long");
    }
    if (arg[0] != '#' && arg[0] != '&') {
        throw std::invalid_argument("invalid channel prefix");
    }
    if (arg.find(' ') != std::string::npos || arg.find('\a') != std::string::npos) {
        throw std::invalid_argument("invalid character in channel name");
    }
    return arg;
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
