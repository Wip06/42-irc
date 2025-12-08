#include "client_data.hpp"
#include <vector>

ClientData::ClientData()
    : password(""), nickname(""), username(""), realname(""),
      is_operator(false), channels(std::vector<std::string>()) {}

bool ClientData::is_registered() const {
    return !nickname.empty() && !username.empty() && !realname.empty();
}

void ClientData::join_channel(const std::string& channel) {
    for (std::vector<std::string>::iterator it = this->channels.begin();
         it != channels.end(); ++it) {
        if (*it == channel)
            return;
    }
    channels.push_back(channel);
}

void ClientData::leave_channel(const std::string& channel) {
    for (std::vector<std::string>::iterator it = this->channels.begin();
         it != channels.end(); ++it) {
        if (*it == channel)
            channels.erase(it);
    }
}
