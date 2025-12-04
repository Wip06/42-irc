#include "ClientData.hpp"

ClientData::ClientData()
    : password(""), nickname(""), username(""), realname(""),
      is_operator(false), channels(std::vector<std::string>()) {}

bool ClientData::is_registered() const {
    return !nickname.empty() && !username.empty() && !realname.empty();
}

void ClientData::join_channel(const std::string& channel) {
    if (std::find(channels.begin(), channels.end(), channel) == channels.end())
        channels.push_back(channel);
}

void ClientData::leave_channel(const std::string& channel) {
    channels.erase(std::remove(channels.begin(), channels.end(), channel),
                   channels.end());
}
