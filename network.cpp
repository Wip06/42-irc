#include "network.hpp"
#include <iostream>

Connection::Connection(FileDescriptor connection_fd) : fd(connection_fd), read_buffer(""), message_queue() {}

FileDescriptor Connection::get_fd() const { return this->fd; }

void Connection::send_message(std::string message) {
    std::cout << "Queueing message to connection (" << this->fd << "): " << message << std::endl;
    this->message_queue.push(message + "\n\r");
}

Network::Network() {
    this->listener_fd = -1;
    this->connections = std::vector<Connection>();
    this->stop_requested = false;
}

std::vector<Connection>& Network::get_connections() { return this->connections; }

void Network::run(unsigned short port) {
    this->listener_fd = open_listener_socket(port);
    set_non_blocking(this->listener_fd);

    // Main loop
    this->stop_requested = false;
    std::vector<PollFileDescriptor> poll_fds = std::vector<PollFileDescriptor>();
    while (!this->stop_requested) {
        // Prepare the poll fds for polling
        poll_fds.clear();
        register_for_polling(poll_fds, this->listener_fd, POLL_READ);
        for (size_t i = 0; i < this->connections.size(); ++i) {
            FileDescriptor fd = this->connections[i].fd;
            if (!this->connections[i].message_queue.empty())
                register_for_polling(poll_fds, fd, POLL_READ | POLL_WRITE);
            else
                register_for_polling(poll_fds, fd, POLL_READ);
        }

        // Poll for events
        std::cout << "Polling " << poll_fds.size() << " file descriptors..." << std::endl;
        if (generic_poll(poll_fds) <= 0)
            continue;
        for (size_t i = 0; i < poll_fds.size(); ++i) {
            PollFileDescriptor& pfd = poll_fds[i];
            if (this->stop_requested || !has_events(pfd))
                continue;
            if (i == 0) {
                FileDescriptor connection_fd = accept_connection(this->listener_fd);
                set_non_blocking(connection_fd);
                this->connections.push_back(Connection(connection_fd));
                std::cout << "Connection (" << connection_fd << ") accepted" << std::endl;
                this->on_client_connected(this->connections.back());
            } else {
                Connection& connection = this->connections[i - 1];
                try {
                    this->update_connection(connection);
                } catch (std::exception& e) {
                    this->on_client_disconnected(connection);
                    std::cerr << "Connection (" << connection.fd << ") disconnected: " << e.what() << std::endl;
                    close_connection(connection.fd);
                    connection.fd = INVALID_FD;
                }
            }
        }

        // Remove closed connections
        for (size_t i = 0; i < this->connections.size(); ++i) {
            if (this->connections[i].fd != INVALID_FD)
                continue;
            this->connections.erase(this->connections.begin() + i--);
        }
    }

    // Close all connections
    while (!this->connections.empty()) {
        Connection& connection = this->connections.back();
        this->on_client_disconnected(connection);
        std::cout << "Connection (" << connection.fd << ") closed" << std::endl;
        close_connection(connection.fd);
        this->connections.pop_back();
    }

    close_listener_socket(this->listener_fd);
}

void Network::request_stop() { this->stop_requested = true; }

void Network::update_connection(Connection& connection) {
    // Handle read events
    char buffer[4096];
    int bytes_read = receive_data(connection.fd, buffer, sizeof(buffer));
    if (bytes_read > 0) {
        connection.read_buffer.append(buffer, bytes_read);
        size_t position;
        while ((position = connection.read_buffer.find('\n')) != std::string::npos) {
            std::string line = connection.read_buffer.substr(0, position);
            if (!line.empty() && line[line.size() - 1] == '\r')
                line.erase(line.size() - 1);
            connection.read_buffer.erase(0, position + 1);
            std::cout << "Received message from connection (" << connection.fd << "): " << line << std::endl;
            this->on_client_message(connection, line);
        }
    }

    // Handle write events
    if (!connection.message_queue.empty()) {
        std::string& message = connection.message_queue.front();
        int bytes_sent = send_data(connection.fd, message.c_str(), message.size());
        if (bytes_sent > 0) {
            if ((size_t)bytes_sent < message.size())
                message.erase(0, bytes_sent);
            else
                connection.message_queue.pop();
        }
    }
}

// Windows-specific implementation
#ifdef _WIN32
void set_non_blocking(FileDescriptor fd) {
    u_long mode = 1;
    if (ioctlsocket(fd, FIONBIO, &mode) != 0)
        throw std::runtime_error("Failed to set non-blocking mode");
}

FileDescriptor open_listener_socket(unsigned short port) {
    WSADATA wsa_data;
    if (WSAStartup(MAKEWORD(2, 2), &wsa_data) != 0)
        throw std::runtime_error("WSAStartup failed");

    FileDescriptor listener_fd = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listener_fd == INVALID_SOCKET)
        throw std::runtime_error("Failed to create socket");

    sockaddr_in addr = {};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(port);

    if (bind(listener_fd, (sockaddr*)&addr, sizeof(addr)) == SOCKET_ERROR) {
        closesocket(listener_fd);
        throw std::runtime_error("Failed to bind socket");
    }

    if (listen(listener_fd, SOMAXCONN) == SOCKET_ERROR) {
        closesocket(listener_fd);
        throw std::runtime_error("Failed to listen on socket");
    }

    return listener_fd;
}

void close_listener_socket(FileDescriptor listener_fd) {
    if (listener_fd != INVALID_FD)
        closesocket(listener_fd);
    WSACleanup();
}

FileDescriptor accept_connection(FileDescriptor listener_fd) {
    FileDescriptor connection_fd = accept(listener_fd, nullptr, nullptr);
    if (connection_fd == INVALID_SOCKET)
        throw std::runtime_error("Failed to accept connection");
    return connection_fd;
}

void close_connection(FileDescriptor connection_fd) {
    if (connection_fd != INVALID_FD)
        closesocket(connection_fd);
}

int receive_data(FileDescriptor connection_fd, char* buffer, size_t size) {
    int bytes_read = recv(connection_fd, buffer, (int)size, 0);
    if (bytes_read == SOCKET_ERROR) {
        int error = WSAGetLastError();
        if (error == WSAEWOULDBLOCK || error == WSAEINTR)
            return 0;
        throw std::runtime_error("Failed to receive data");
    }
    if (bytes_read == 0)
        throw std::runtime_error("Connection closed by client");
    return bytes_read;
}

int send_data(FileDescriptor connection_fd, const char* buffer, size_t size) {
    int bytes_sent = send(connection_fd, buffer, (int)size, 0);
    if (bytes_sent == SOCKET_ERROR) {
        int error = WSAGetLastError();
        if (error == WSAEWOULDBLOCK || error == WSAEINTR)
            return 0;
        throw std::runtime_error("Failed to send data");
    }
    return bytes_sent;
}

void register_for_polling(std::vector<PollFileDescriptor>& poll_fds, FileDescriptor fd, short events) {
    PollFileDescriptor pfd;
    pfd.fd = fd;
    pfd.events = events;
    pfd.revents = 0;
    poll_fds.push_back(pfd);
}

int generic_poll(std::vector<PollFileDescriptor>& poll_fds) {
    return WSAPoll(poll_fds.data(), (ULONG)poll_fds.size(), -1);
}

bool has_events(const PollFileDescriptor& pfd) { return pfd.revents != 0; }
#endif

// Unix-specific implementation
#ifndef _WIN32
void set_non_blocking(FileDescriptor fd) {
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags == -1)
        throw std::runtime_error("Failed to get file descriptor flags");
    if (fcntl(fd, F_SETFL, flags | O_NONBLOCK) == -1)
        throw std::runtime_error("Failed to set non-blocking mode");
}

FileDescriptor open_listener_socket(unsigned short port) {
    FileDescriptor listener_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (listener_fd < 0)
        throw std::runtime_error("Failed to create socket");

    int opt = 1;
    if (setsockopt(listener_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
        close(listener_fd);
        throw std::runtime_error("Failed to set socket options");
    }

    sockaddr_in addr = {};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(port);

    if (bind(listener_fd, (sockaddr*)&addr, sizeof(addr)) < 0) {
        close(listener_fd);
        throw std::runtime_error("Failed to bind socket");
    }

    if (listen(listener_fd, SOMAXCONN) < 0) {
        close(listener_fd);
        throw std::runtime_error("Failed to listen on socket");
    }

    return listener_fd;
}

void close_listener_socket(FileDescriptor listener_fd) {
    if (listener_fd != INVALID_FD)
        close(listener_fd);
}

FileDescriptor accept_connection(FileDescriptor listener_fd) {
    FileDescriptor connection_fd = accept(listener_fd, NULL, NULL);
    if (connection_fd < 0)
        throw std::runtime_error("Failed to accept connection");
    return connection_fd;
}

void close_connection(FileDescriptor connection_fd) {
    if (connection_fd != INVALID_FD)
        close(connection_fd);
}

int receive_data(FileDescriptor connection_fd, char* buffer, size_t size) {
    int bytes_read = recv(connection_fd, buffer, size, 0);
    if (bytes_read < 0) {
        if (errno == EWOULDBLOCK || errno == EAGAIN)
            return 0;
        throw std::runtime_error("Failed to receive data");
    }
    if (bytes_read == 0)
        throw std::runtime_error("Connection closed by client");
    return bytes_read;
}

int send_data(FileDescriptor connection_fd, const char* buffer, size_t size) {
    int bytes_sent = send(connection_fd, buffer, size, 0);
    if (bytes_sent < 0) {

        if (errno == EWOULDBLOCK || errno == EAGAIN)
            return 0;
        throw std::runtime_error("Failed to send data");
    }
    return bytes_sent;
}

void register_for_polling(std::vector<PollFileDescriptor>& poll_fds, FileDescriptor fd, short events) {
    PollFileDescriptor pfd;
    pfd.fd = fd;
    pfd.events = events;
    pfd.revents = 0;
    poll_fds.push_back(pfd);
}

int generic_poll(std::vector<PollFileDescriptor>& poll_fds) { return poll(poll_fds.data(), poll_fds.size(), -1); }

bool has_events(const PollFileDescriptor& pfd) { return pfd.revents != 0; }
#endif
