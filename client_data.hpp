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
  
      std::vector<bool> operator_flags;
      std::vector<std::string> channels;
  
      bool is_registered() const;
      void join_channel(const std::string& channel, bool is_operator);
      void leave_channel(const std::string& channel);
      bool is_in_channel(const std::string& channel) const;
      bool is_channel_operator(const std::string& channel) const;
  
      ClientData();
  };
