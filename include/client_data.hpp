#pragma once

#include "rc.hpp"
#include <string>
#include <vector>

struct ChannelInfo {
    std::string name;
    std::string topic;
    bool is_topic_protected;
    bool is_invite_only;
    int user_limit;
    std::string key;
    std::vector<std::string> invited_users;
};

class ClientData {
  public:
    std::string password;
    std::string nickname;
    std::string username;
    std::string realname;
    std::string quit_message;
    
    bool is_operator;

    std::vector<bool> operator_flags;
    std::vector<Rc<ChannelInfo> > channels;

    bool is_registered() const;
    void join_channel(const Rc<ChannelInfo>& channel, bool is_operator);
    void leave_channel(const std::string& channel);
    bool is_in_channel(const std::string& channel) const;
    bool is_channel_operator(const std::string& channel) const;
    void set_channel_operator(const std::string& channel, bool is_operator);

    ClientData();
};
