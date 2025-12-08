#include "network.hpp"
#include <arpa/inet.h>
#include <iostream>
#include <unistd.h>

Connection::Connection(Network& network, int socket_fd) : network(network) {
    this->socket_fd = socket_fd;
    this->data = ClientData();
}

void Connection::send_message(std::string message) {
    message = ":pony_club " + message;
    std::cout << "Sending to " << this->socket_fd << ": " << message
              << std::endl;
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
