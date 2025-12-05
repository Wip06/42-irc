#include "Network.hpp"
#include <arpa/inet.h>
#include <iostream>
#include <unistd.h>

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
                this->register_write_event();
                break;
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
    message =
        ":10.18.195.26 " + message; // TODO: Find automaticly server address
    std::cout << "SENDING MESSAGE: " << message << std::endl;
    message.push_back('\n');
    this->message_queue.push(message);
    this->handle_write_events();
}

ConnectionIterator::ConnectionIterator(std::map<int, Connection>::iterator it)
    : it(it) {}

Connection& ConnectionIterator::operator*() const { return it->second; }

Connection* ConnectionIterator::operator->() const { return &(it->second); }

void Network::request_stop() { this->stop_requested = true; }

ConnectionIterator& ConnectionIterator::operator++() {
    ++it;
    return *this;
}

ConnectionIterator ConnectionIterator::operator++(int) {
    ConnectionIterator temp = *this;
    ++it;
    return temp;
}

bool ConnectionIterator::operator==(const ConnectionIterator& other) const {
    return it == other.it;
}

bool ConnectionIterator::operator!=(const ConnectionIterator& other) const {
    return it != other.it;
}

ConnectionIterator Network::begin() {
    return ConnectionIterator(connections.begin());
}

ConnectionIterator Network::end() {
    return ConnectionIterator(connections.end());
}
