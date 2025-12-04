#pragma once

#include <string>
#include <vector>

class ClientData {
  public:
    std::string password;
    std::string nickname;
    std::string username;
    std::string realname;

    bool is_operator;

    std::vector<std::string> channels;

    bool is_registered() const;
    void join_channel(const std::string& channel);
    void leave_channel(const std::string& channel);

    ClientData();
};
