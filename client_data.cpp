#include "client_data.hpp"
#include "rc.hpp"

ClientData::ClientData()
    : password(""), nickname(""), username(""), realname(""), is_operator(false),
      channels(std::vector<Rc<ChannelInfo> >()) {}

bool ClientData::is_registered() const { return !nickname.empty() && !username.empty() && !realname.empty(); }

void ClientData::join_channel(const Rc<ChannelInfo>& channel) {
    for (size_t i = 0; i < channels.size(); ++i) {
        if (channels[i]->name == channel->name)
            return;
    }
    this->channels.push_back(channel);
}

void ClientData::leave_channel(const std::string& channel) {
    for (size_t i = 0; i < this->channels.size(); ++i) {
        if (this->channels[i]->name == channel) {
            this->channels.erase(this->channels.begin() + i);
            return;
        }
    }
}

bool ClientData::is_in_channel(const std::string& channel) const {
    for (size_t i = 0; i < this->channels.size(); ++i) {
        if (this->channels[i]->name == channel)
            return true;
    }
    return false;
}

bool ClientData::is_channel_operator(const std::string& channel) const {
    for (size_t i = 0; i < this->channels.size(); ++i) {
        if (this->channels[i]->name == channel) {
            for (size_t j = 0; j < this->channels[i]->operators.size(); ++j) {
                if (this->channels[i]->operators[j] == this->nickname)
                    return true;
            }
            return false;
        }
    }
    return false;
}
