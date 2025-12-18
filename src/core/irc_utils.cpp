#include "irc_server.hpp"

Connection* IrcServer::find_connection_by_nickname(const std::string& nickname) {
    for (size_t i = 0; i < this->connections.size(); ++i) {
        if (this->connections[i]->data.nickname == nickname)
            return this->connections[i];
    }
    return NULL;
}

void IrcServer::broadcast_to_channel(const std::string& channel, const std::string& message,
                                     FileDescriptor exclude_fd) {
    for (size_t i = 0; i < this->connections.size(); ++i) {
        Connection& other = *this->connections[i];
        if (other.fd != exclude_fd && other.data.is_in_channel(channel))
            other.send_message(message);
    }
}

bool IrcServer::is_nickname_taken(const std::string& nickname, FileDescriptor exclude_fd) {
    for (size_t i = 0; i < this->connections.size(); ++i) {
        Connection& other = *this->connections[i];
        if (other.fd != exclude_fd && other.data.nickname == nickname)
            return true;
    }
    return false;
}
