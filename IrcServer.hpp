#ifndef SERVER_H
#define SERVER_H

#include <string>

class IrcServer {
  public:
    IrcServer(unsigned short port, std::string password);
    int run();
};

#endif
