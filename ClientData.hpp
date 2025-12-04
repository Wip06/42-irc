#pragma once

#include <string>

class ClientData {
    public:
        std::string password;
        std::string nickname;
        std::string username;
        std::string realname;

        bool is_operator;

        bool is_registered() const {
            return !nickname.empty() && !username.empty() && !realname.empty();
        }
    
    ClientData();
};
