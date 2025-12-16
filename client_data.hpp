#pragma once

#include "rc.hpp"
#include <string>
#include <vector>

struct ChannelInfo {
    std::string name;
    std::vector<std::string> operators;
    bool is_topic_protected;
    bool is_invite_only;
    int user_limit;
    std::string key;
};

class ClientData {
  public:
    std::string password;
    std::string nickname;
    std::string username;
    std::string realname;

    bool is_operator;

    std::vector<Rc<ChannelInfo> > channels;

    bool is_registered() const;
    void join_channel(const Rc<ChannelInfo>& channel);
    void leave_channel(const std::string& channel);
    bool is_in_channel(const std::string& channel) const;
    bool is_channel_operator(const std::string& channel) const;

    ClientData();
};
