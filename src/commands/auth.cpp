#include "irc_server.hpp"

#define CMD_CAP_LS() SERVER_PREFIX + " CAP * LS :"

#define RPL_YOUREOPER() SERVER_PREFIX + " 381 :You are now an IRC operator"
#define RPL_WELCOME(nickname) SERVER_PREFIX + " 001 " + nickname + " :Welcome to the IRC Network " + nickname + "!"

#define ERR_NICKNAMEINUSE(nickname) SERVER_PREFIX + " 433 " + nickname + " :Nickname is already in use"
#define ERR_ALREADYREGISTRED() SERVER_PREFIX + " 462 :You may not register"
#define ERR_PASSWDMISMATCH() SERVER_PREFIX + " 464 :Password incorrect"
#define ERR_NEEDMOREPARAMS(command) SERVER_PREFIX + " 461 " + command + " :Not enough parameters"

void IrcServer::handle_cap(Connection& connection, const Command& command) {
    if (command.arguments.size() >= 1 && command.arguments[0] == "LS")
        connection.send_message(CMD_CAP_LS());
}

void IrcServer::handle_pass(Connection& connection, const Command& command) {
    if (connection.data.is_registered())
        throw std::runtime_error(ERR_ALREADYREGISTRED());
    if (command.arguments.size() < 1)
        throw std::runtime_error(ERR_NEEDMOREPARAMS("PASS"));

    connection.data.password = command.arguments[0];
}

void IrcServer::handle_nick(Connection& connection, const Command& command) {
    if (connection.data.is_registered())
        throw std::runtime_error(ERR_ALREADYREGISTRED());
    if (command.arguments.size() < 1)
        throw std::runtime_error(ERR_NEEDMOREPARAMS("NICK"));

    std::string nickname = command.arguments[0];
    if (is_nickname_taken(nickname, connection.fd))
        throw std::runtime_error(ERR_NICKNAMEINUSE(nickname));

    connection.data.nickname = nickname;
    send_welcome_if_registered(connection);
}

void IrcServer::handle_user(Connection& connection, const Command& command) {
    if (connection.data.is_registered())
        throw std::runtime_error(ERR_ALREADYREGISTRED());
    if (command.arguments.size() < 4)
        throw std::runtime_error(ERR_NEEDMOREPARAMS("USER"));

    connection.data.username = command.arguments[0];
    connection.data.realname = command.arguments[3];
    send_welcome_if_registered(connection);
}

void IrcServer::handle_oper(Connection& connection, const Command& command) {
    if (command.arguments.size() < 2)
        throw std::runtime_error(ERR_NEEDMOREPARAMS("OPER"));

    std::string username = command.arguments[0];
    std::string password = command.arguments[1];

    // Validate operator credentials (hardcoded as we don't have config)
    if (username != "admin" || password != "adminpass")
        throw std::runtime_error(ERR_PASSWDMISMATCH());

    connection.data.is_operator = true;
    connection.send_message(RPL_YOUREOPER());
}

void IrcServer::send_welcome_if_registered(Connection& connection) {
    if (connection.data.is_registered())
        connection.send_message(RPL_WELCOME(connection.data.nickname));
}
