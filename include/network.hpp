#pragma once

#include "client_data.hpp"
#include <queue>
#include <string>

#ifdef _WIN32
#include <WinSock2.h>
#pragma comment(lib, "ws2_32.lib")

typedef SOCKET FileDescriptor;
typedef WSAPOLLFD PollFileDescriptor;

#define INVALID_FD INVALID_SOCKET
#define POLL_READ POLLIN
#define POLL_WRITE POLLOUT
#endif

#ifndef _WIN32
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/poll.h>
#include <unistd.h>

typedef int FileDescriptor;
typedef struct pollfd PollFileDescriptor;

#define INVALID_FD -1
#define POLL_READ POLLIN
#define POLL_WRITE POLLOUT
#endif

class Connection {
    friend class Network;

  private:
    std::string read_buffer;
    std::queue<std::string> message_queue;

    Connection(FileDescriptor connection_fd);

  public:
    FileDescriptor fd;
    ClientData data;

    void send_message(std::string message);
    void disconnect();
};

std::ostream& operator<<(std::ostream& os, const Connection& connection);

class Network {
  private:
    FileDescriptor listener_fd;
    bool stop_requested;

    void read_incoming_data(Connection& connection);
    void write_pending_messages(Connection& connection);

  public:
    std::vector<Connection*> connections;

    Network();

    void run(unsigned short port);
    void request_stop();

    virtual void on_client_message(Connection& connection, std::string& message) = 0;
    virtual void on_client_disconnect(Connection& connection) = 0;
};

void set_non_blocking(FileDescriptor fd);

FileDescriptor open_listener_socket(unsigned short port);
void close_listener_socket(FileDescriptor listener_fd);
FileDescriptor accept_connection(FileDescriptor listener_fd);
void close_connection(FileDescriptor connection_fd);

int receive_data(FileDescriptor connection_fd, char* buffer, size_t size);
int send_data(FileDescriptor connection_fd, const char* buffer, size_t size);

void register_for_polling(std::vector<PollFileDescriptor>& poll_fds, FileDescriptor fd, short events);
int generic_poll(std::vector<PollFileDescriptor>& poll_fds);
bool has_events(const PollFileDescriptor& pfd);
