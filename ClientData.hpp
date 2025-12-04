#pragma once

#include <string>

class ClientData {
    public:
        std::string password;
        bool is_registered;
        std::string nickname;
    
    ClientData();
};
