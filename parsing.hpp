#pragma once

#include <sstream>
#include <string>

void remove_leading_spaces(std::string& str);
std::string parse_channel_name(const std::string& arg);

template <typename T> std::string to_string(const T& value) {
    std::ostringstream oss;
    oss << value;
    return oss.str();
}
