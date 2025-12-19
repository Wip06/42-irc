#include "parsing.hpp"

std::vector<std::string> split_string(const std::string& str, char delimiter) {
    std::vector<std::string> result;
    std::string temp = str;
    while (!temp.empty()) {
        size_t position = temp.find(delimiter);
        if (position != std::string::npos) {
            result.push_back(temp.substr(0, position));
            temp.erase(0, position + 1);
        } else {
            result.push_back(temp);
            temp.clear();
        }
    }
    return result;
}

void remove_leading_spaces(std::string& str) {
    size_t pos = str.find_first_not_of(' ');
    if (pos != std::string::npos) {
        str.erase(0, pos);
    } else {
        str.clear();
    }
}

bool is_channel_name(const std::string& arg) {
    if (arg.empty())
        return false;
    if (arg.length() > 200)
        return false;
    if (arg[0] != '#' && arg[0] != '&')
        return false;
    if (arg.find(' ') != std::string::npos || arg.find('\a') != std::string::npos)
        return false;
    return true;
}

bool is_nickname_char(char c) {
    return (std::isalnum(c) || c == '-' || c == '_' || c == '[' || c == ']' || c == '\\' || c == '`' || c == '^' || c == '{' ||
            c == '}' || c == '|');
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

    // Validate command name
    if (this->name.empty())
        throw std::invalid_argument("invalid irc message format");
    for (size_t i = 0; i < this->name.length(); ++i)
        this->name[i] = std::toupper(this->name[i]);
}
