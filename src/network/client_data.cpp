#include "client_data.hpp"
#include "rc.hpp"

ClientData::ClientData()
    : password(""), nickname(""), username(""), realname(""), quit_message(""), is_operator(false), operator_flags(std::vector<bool>()),
      channels(std::vector<Rc<ChannelInfo> >()) {}

bool ClientData::is_registered() const { return !nickname.empty() && !username.empty() && !realname.empty(); }

void ClientData::join_channel(const Rc<ChannelInfo>& channel, bool is_operator) {
    for (size_t i = 0; i < channels.size(); ++i) {
        if (channels[i]->name == channel->name)
            return;
    }
    this->channels.push_back(channel);
    this->operator_flags.push_back(is_operator);
}

void ClientData::leave_channel(const std::string& channel) {
    for (size_t i = 0; i < this->channels.size(); ++i) {
        if (this->channels[i]->name == channel) {
            this->channels.erase(this->channels.begin() + i);
            this->operator_flags.erase(this->operator_flags.begin() + i);
            return;
        }
    }
}

bool ClientData::is_in_channel(const std::string& channel) const {
    for (size_t i = 0; i < this->channels.size(); ++i)
        if (this->channels[i]->name == channel)
            return true;
    return false;
}

bool ClientData::is_channel_operator(const std::string& channel) const {
    for (size_t i = 0; i < this->channels.size(); ++i)
        if (this->channels[i]->name == channel)
            return this->operator_flags[i];
    return false;
}

void ClientData::set_channel_operator(const std::string& channel, bool is_operator) {
    for (size_t i = 0; i < this->channels.size(); ++i) {
        if (this->channels[i]->name == channel) {
            this->operator_flags[i] = is_operator;
            return;
        }
    }
}
