#pragma once

#include <sstream>
#include <string>
#include <vector>

std::vector<std::string> split_string(const std::string& str, char delimiter);
void remove_leading_spaces(std::string& str);
bool is_channel_name(const std::string& arg);
bool is_nickname_char(char c);

template <typename T> std::string to_string(const T& value) {
    std::ostringstream oss;
    oss << value;
    return oss.str();
}

class Command {
  public:
    std::string prefix;
    std::string name;
    std::vector<std::string> arguments;

    Command(std::string message);
};
