#pragma once

#include <map>
#include <queue>
#include <string>
#include "ClientData.hpp"

class Network;

class Connection {
    friend class Network;

    Network& network;
    int socket_fd;
    std::string read_buffer;
    std::queue<std::string> message_queue;

    Connection(Network& network, int socket_fd);

    void handle_read_events();
    void handle_write_events();

  public:
    ClientData data;

    void send_message(std::string message);
    void disconnect();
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
};
