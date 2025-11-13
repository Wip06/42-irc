#include "IrcServer.hpp"
#include "Network.hpp"
#include <arpa/inet.h>

IrcServer::IrcServer(unsigned short port, std::string password)
    : Network(port) {
    this->password = password;
}

void IrcServer::on_client_connected(Connection& connection) {
    (void)connection;
}

void IrcServer::on_client_disconnected(Connection& connection) {
    (void)connection;
}

void IrcServer::on_client_message(Connection& connection, std::string message) {
    (void)connection;
    (void)message;
}
