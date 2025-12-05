#include "Network.hpp"
#include <arpa/inet.h>
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <iostream>
#include <netinet/in.h>
#include <stdexcept>
#include <string>
#include <sys/epoll.h>
#include <sys/socket.h>
#include <unistd.h>
#include <vector>

Connection::Connection(Network& network, int socket_fd) : network(network) {
    this->socket_fd = socket_fd;
    this->data = ClientData();
}

void Connection::handle_read_events() {
    char buffer[4096];
    while (true) {
        // Read from the tcp connection
        ssize_t size = read(this->socket_fd, buffer, sizeof(buffer));
        if (size < 0) {
            if (errno == EAGAIN || errno == EWOULDBLOCK)
                break;
            else if (errno == EINTR)
                continue;
            else
                throw std::runtime_error(std::string("read failed: ") +
                                         strerror(errno));
        } else if (size == 0) {
            this->disconnect();
            return;
        }
        this->read_buffer.append(buffer, size);

        // Process commands
        size_t position;
        while ((position = this->read_buffer.find('\n')) != std::string::npos) {
            std::string line = this->read_buffer.substr(0, position);
            if (!line.empty() && line[line.size() - 1] == '\r')
                line.erase(line.size() - 1);
            this->read_buffer.erase(0, position + 1);
            network.on_client_message(*this, line);
        }
    }
}

void Connection::handle_write_events() {
    while (!message_queue.empty()) {
        std::string& message = message_queue.front();
        ssize_t sent = send(socket_fd, message.c_str(), message.size(), 0);
        if (sent < 0) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                return;
            } else if (errno == EINTR)
                continue;
            else
                throw std::runtime_error(std::string("send failed: ") +
                                         strerror(errno));
        }
        if ((size_t)sent < message.size())
            message.erase(0, sent);
        else
            message_queue.pop();
    }
}

void Connection::send_message(std::string message) {
    message = ":10.18.195.26 " + message; // TODO: Find automaticly server address
    std::cout << "SENDING MESSAGE: " << message << std::endl;
    message.push_back('\n');
    this->message_queue.push(message);
    this->handle_write_events();
}

void Connection::disconnect() {
    if (this->socket_fd <= 0)
        return;

    // Deregister from epoll: remove read and write events
    epoll_ctl(this->network.epoll_fd, EPOLL_CTL_DEL, this->socket_fd, NULL);

    // Close the socket
    close(this->socket_fd);
    this->socket_fd = 0;
}

void Network::handle_listener_events() {
    while (true) {
        // We accept incoming connection
        sockaddr_in client_addr;
        socklen_t addr_len = sizeof(client_addr);
        int client_fd =
            accept(this->listener_fd, reinterpret_cast<sockaddr*>(&client_addr),
                   &addr_len);
        if (client_fd < 0) {
            if (errno == EAGAIN || errno == EWOULDBLOCK)
                break;
            else if (errno == EINTR)
                continue;
            else
                std::cerr << "unable to accept a connection: "
                          << strerror(errno) << std::endl;
        }

        // We set the client socket to non blocking
        int flags = fcntl(client_fd, F_GETFL, 0);
        if (flags < 0)
            throw std::runtime_error("fcntl(F_GETFL) failed");
        if (fcntl(client_fd, F_SETFL, flags | O_NONBLOCK) == -1)
            throw std::runtime_error("fcntl(F_SETFL) failed");

        // Register the client socket to the epoll
        struct epoll_event event;
        event.events = EPOLLIN | EPOLLOUT | EPOLLRDHUP;
        event.data.fd = client_fd;
        if (epoll_ctl(epoll_fd, EPOLL_CTL_ADD, client_fd, &event) < 0)
            throw std::runtime_error("epoll_ctl add failed");

        // We create a Connection from the socket
        this->connections.insert(std::map<int, Connection>::value_type(
            client_fd, Connection(*this, client_fd)));
        std::map<int, Connection>::iterator it =
            this->connections.find(client_fd);
        if (it != this->connections.end()) {

            std::cout << "client connected: " << client_fd << std::endl;
            this->on_client_connected(it->second);
        }
    }
}

Network::Network(unsigned short port) {
    // Create the listener socket
    this->listener_fd = socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK, 0);
    if (this->listener_fd < 0)
        throw std::runtime_error(std::string("failed to create socket: ") +
                                 strerror(errno));
    int opt = 1;
    if (setsockopt(this->listener_fd, SOL_SOCKET, SO_REUSEADDR, &opt,
                   sizeof(opt)) < 0)
        throw std::runtime_error(std::string("failed to configure socket: ") +
                                 strerror(errno));
    sockaddr_in addr;
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    addr.sin_addr.s_addr = inet_addr("0.0.0.0");
    if (bind(this->listener_fd, reinterpret_cast<sockaddr*>(&addr),
             sizeof(addr)) < 0)
        throw std::runtime_error(std::string("failed to bind socket: ") +
                                 strerror(errno));
    if (listen(this->listener_fd, SOMAXCONN) < 0)
        throw std::runtime_error(std::string("failed to listen on socket: ") +
                                 strerror(errno));

    // Create the epoll
    this->epoll_fd = epoll_create1(0);
    if (this->epoll_fd < 0)
        throw std::runtime_error(std::string("failed to create epoll: ") +
                                 strerror(errno));

    // Register the listener socket to the epoll
    struct epoll_event event;
    event.events = EPOLLIN;
    event.data.fd = this->listener_fd;
    if (epoll_ctl(epoll_fd, EPOLL_CTL_ADD, this->listener_fd, &event) < 0)
        throw std::runtime_error("epoll_ctl add failed");
}

void Network::close() {
    for (std::map<int, Connection>::iterator it = this->connections.begin();
         it != this->connections.end(); ++it) {
        it->second.disconnect();
        this->on_client_disconnected(it->second);
        std::cout << "client disconnected: " << it->first << std::endl;
    }
    this->connections.clear();
    ::close(this->epoll_fd);
    ::close(this->listener_fd);
}

void Network::run() {
    this->stop_requested = false;
    struct epoll_event events[64];
    while (!this->stop_requested) {
        int event_count = epoll_wait(this->epoll_fd, events, 64, -1);
        if (event_count < 0) {
            if (errno == EINTR)
                continue;
            throw std::runtime_error(std::string("epoll_wait failed: ") +
                                     strerror(errno));
        }
        for (int i = 0; i < event_count; ++i) {
            int fd = events[i].data.fd;
            if (fd == this->listener_fd) {
                this->handle_listener_events();
                continue;
            }
            std::map<int, Connection>::iterator it = this->connections.find(fd);
            if (it != this->connections.end()) {
                try {
                    if (events[i].events & EPOLLRDHUP)
                        it->second.disconnect();
                    else {
                        if (events[i].events & EPOLLIN)
                            it->second.handle_read_events();
                        if (events[i].events & EPOLLOUT)
                            it->second.handle_write_events();
                    }
                } catch (std::exception e) {
                    std::cerr << "client error: " << e.what() << std::endl;
                    it->second.disconnect();
                }
            } else
                std::cerr << "received an event on a non managed fd: " << fd
                          << std::endl;
        }

        // Clear disconnected clients
        std::vector<int> to_remove = std::vector<int>();
        for (std::map<int, Connection>::iterator it = this->connections.begin();
             it != this->connections.end(); ++it) {
            if (it->second.socket_fd <= 0) {
                to_remove.push_back(it->first);
                this->on_client_disconnected(it->second);
                std::cout << "client disconnected: " << it->first << std::endl;
            }
        }
        for (std::vector<int>::iterator it = to_remove.begin();
             it != to_remove.end(); ++it) {
            this->connections.erase(*it);
        }
    }
}

void Network::request_stop() { this->stop_requested = true; }
