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
    if (arg.find(' ') != std::string::npos ||
        arg.find('\a') != std::string::npos) {
        throw std::invalid_argument("invalid character in channel name");
    }
    return arg;
}
