#include "Network.hpp"

ConnectionIterator::ConnectionIterator(std::map<int, Connection>::iterator it) : it(it) {}

Connection& ConnectionIterator::operator*() const {
    return it->second;
}

Connection* ConnectionIterator::operator->() const {
    return &(it->second);
}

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
