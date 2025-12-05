#pragma once

#include "ClientData.hpp"
#include <arpa/inet.h>
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <iostream>
#include <map>
#include <netinet/in.h>
#include <queue>
#include <stdexcept>
#include <string>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
#include <vector>

class Network;

class Connection {
    friend class Network;

    Network& network;
    int socket_fd;
    std::string read_buffer;
    std::queue<std::string> message_queue;

    Connection(Network& network, int socket_fd);

    void register_write_event();

    void handle_read_events();
    void handle_write_events();

  public:
    ClientData data;

    void send_message(std::string message);
    void disconnect();
};

class ConnectionIterator {
    friend class Network;

    std::map<int, Connection>::iterator it;

    ConnectionIterator(std::map<int, Connection>::iterator it);

  public:
    Connection& operator*() const;
    Connection* operator->() const;
    ConnectionIterator& operator++();
    ConnectionIterator operator++(int);
    bool operator==(const ConnectionIterator& other) const;
    bool operator!=(const ConnectionIterator& other) const;
};

class Network {
    friend class Connection;

    int listener_fd;
    int epoll_fd;
    std::map<int, Connection> connections;
    bool stop_requested;

    void handle_listener_events();

    virtual void on_client_connected(Connection& connection) = 0;
    virtual void on_client_disconnected(Connection& connection) = 0;
    virtual void on_client_message(Connection& connection,
                                   std::string message) = 0;

  public:
    Network(unsigned short port);
    void run();
    void request_stop();
    void close();

    ConnectionIterator begin();
    ConnectionIterator end();
};
