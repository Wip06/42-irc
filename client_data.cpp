#include "client_data.hpp"

ClientData::ClientData()
    : password(""), nickname(""), username(""), realname(""), is_operator(false), channels(std::vector<std::string>()) {
}

bool ClientData::is_registered() const { return !nickname.empty() && !username.empty() && !realname.empty(); }

void ClientData::join_channel(const std::string& channel, bool is_operator) {
    for (std::vector<std::string>::iterator it = this->channels.begin(); it != channels.end(); ++it) {
        if (*it == channel)
            return;
    }
    channels.push_back(channel);
    operator_flags.push_back(is_operator);
}

void ClientData::leave_channel(const std::string& channel) {
    for (std::vector<std::string>::iterator it = this->channels.begin(); it != channels.end(); ++it) {
        if (*it == channel) {
            channels.erase(it);
            operator_flags.erase(operator_flags.begin() + (it - channels.begin()));
            return;
        }
    }
}

bool ClientData::is_in_channel(const std::string& channel) const {
    for (size_t i = 0; i < this->channels.size(); ++i) {
        if (this->channels[i] == channel)
            return true;
    }
    return false;
}

bool ClientData::is_channel_operator(const std::string& channel) const {
    for (size_t i = 0; i < this->channels.size(); ++i) {
        if (this->channels[i] == channel)
            return this->operator_flags[i];
    }
    return false;
}
