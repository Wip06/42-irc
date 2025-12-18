#include "irc_server.hpp"
#include <algorithm>

#define CMD_JOIN(nickname, channel) std::string(":") + nickname + " JOIN " + channel
#define CMD_MODE(sender, target, mode) std::string(":") + sender + " MODE " + target + " " + mode
#define CMD_INVITE(sender, target, channel) std::string(":") + sender + " INVITE " + target + " " + channel
#define CMD_TOPIC(sender, channel, topic) std::string(":") + sender + " TOPIC " + channel + " :" + topic
#define CMD_PART(nickname, channel) std::string(":") + nickname + " PART " + channel
#define CMD_KICK(sender, channel, target) std::string(":") + sender + " KICK " + channel + " " + target

#define RPL_TOPIC(sender, channel, topic) SERVER_PREFIX + " 332 " + sender + " " + channel + " :" + topic
#define RPL_NOTOPIC(sender, channel) SERVER_PREFIX + " 331 " + sender + " " + channel + " :No topic is set"
#define RPL_INVITING(sender, target, channel) SERVER_PREFIX + " 341 " + sender + " " + target + " " + channel

#define RPL_WHOREPLY(sender, channel, username, nickname, realname, flags)                                             \
    SERVER_PREFIX + " 352 " + sender + " " + channel + " " + username + " hidden.irc " + SERVER_NAME + " " +           \
        nickname + " H" + flags + " :0 " + realname
#define RPL_ENDOFWHO(channel) SERVER_PREFIX + " 315 " + channel + " :End of /WHO list"

#define ERR_NEEDMOREPARAMS(command) SERVER_PREFIX + " 461 " + command + " :Not enough parameters"
#define ERR_NOSUCHCHANNEL(channel) SERVER_PREFIX + " 403 " + channel + " :No such channel"
#define ERR_NOTONCHANNEL(channel) SERVER_PREFIX + " 442 " + channel + " :You're not on that channel"
#define ERR_INVITEONLYCHAN(channel) SERVER_PREFIX + " 473 " + channel + " :Cannot join channel (+i)"
#define ERR_CHANOPRIVSNEEDED(channel) SERVER_PREFIX + " 482 " + channel + " :You're not channel operator"
#define ERR_NOSUCHNICK(nickname) SERVER_PREFIX + " 401 " + nickname + " :No such nick/channel"
#define ERR_USERNOTINCHANNEL(nickname, channel)                                                                        \
    SERVER_PREFIX + " 441 " + nickname + " " + channel + " :They aren't on that channel"
#define ERR_USERONCHANNEL(nickname, channel)                                                                           \
    SERVER_PREFIX + " 443 " + nickname + " " + channel + " :is already on channel"
#define ERR_BADCHANNELKEY(user, channel) SERVER_PREFIX + " 475 " + user + " " + channel + " :Cannot join channel (+k)"
#define ERR_CHANNELISFULL(channel) SERVER_PREFIX + " 471 " + channel + " :Cannot join channel (+l)"
#define ERR_UNKNOWNMODE(mode) SERVER_PREFIX + " 472 " + mode + " :is unknown mode char to me"
#define ERR_KEYSET(channel) SERVER_PREFIX + " 467 " + channel + " :Channel key already set"

void IrcServer::handle_invite(Connection& connection, const Command& command) {
    if (command.arguments.size() < 2)
        throw std::runtime_error(ERR_NEEDMOREPARAMS("INVITE"));

    std::string target_nick = command.arguments[0];
    std::string channel_name = command.arguments[1];

    if (!is_channel_name(channel_name))
        throw std::runtime_error(ERR_NOSUCHCHANNEL(channel_name));
    if (!connection.data.is_in_channel(channel_name))
        throw std::runtime_error(ERR_NOTONCHANNEL(channel_name));
    if (!connection.data.is_channel_operator(channel_name) && !connection.data.is_operator)
        throw std::runtime_error(ERR_CHANOPRIVSNEEDED(channel_name));

    Connection* target_connection = find_connection_by_nickname(target_nick);
    if (!target_connection)
        throw std::runtime_error(ERR_NOSUCHNICK(target_nick));
    if (target_connection->data.is_in_channel(channel_name))
        throw std::runtime_error(ERR_USERONCHANNEL(target_nick, channel_name));

    bool created = false;
    Rc<ChannelInfo> channel = get_or_create_channel(channel_name, created);
    (void)created;

    if (std::find(channel->invited_users.begin(), channel->invited_users.end(), target_nick) ==
        channel->invited_users.end())
        channel->invited_users.push_back(target_nick);

    target_connection->send_message(CMD_INVITE(connection.data.nickname, target_nick, channel_name));
    connection.send_message(RPL_INVITING(connection.data.nickname, target_nick, channel_name));
}

void IrcServer::handle_join(Connection& connection, const Command& command) {
    if (command.arguments.size() < 1)
        throw std::runtime_error(ERR_NEEDMOREPARAMS("JOIN"));

    // Parse channel names and validate
    std::vector<std::string> channels = split_string(command.arguments[0], ',');
    for (size_t i = 0; i < channels.size(); ++i) {
        if (!is_channel_name(channels[i]))
            throw std::runtime_error(ERR_NOSUCHCHANNEL(channels[i]));
    }

    // Parse keys if provided
    std::vector<std::string> keys;
    if (command.arguments.size() >= 2)
        keys = split_string(command.arguments[1], ',');

    // Process each channel join
    for (size_t i = 0; i < channels.size(); ++i) {
        std::string channel_name = channels[i];
        std::string key = (i < keys.size()) ? keys[i] : "";

        bool created = false;
        Rc<ChannelInfo> channel = get_or_create_channel(channel_name, created);

        // Check channel key
        if (!created && !channel->key.empty() && channel->key != key)
            throw std::runtime_error(ERR_BADCHANNELKEY(connection.data.nickname, channel_name));

        // Check user limit
        if (!created && channel->user_limit > 0) {
            int user_count = 0;
            for (size_t j = 0; j < this->connections.size(); ++j) {
                if (this->connections[j]->data.is_in_channel(channel_name))
                    user_count++;
            }
            if (user_count >= channel->user_limit)
                throw std::runtime_error(ERR_CHANNELISFULL(channel_name));
        }

        // Check invite-only permission
        if (!created && channel->is_invite_only && !connection.data.is_operator) {
            bool invited = std::find(channel->invited_users.begin(), channel->invited_users.end(),
                                     connection.data.nickname) != channel->invited_users.end();
            if (!invited)
                throw std::runtime_error(ERR_INVITEONLYCHAN(channel_name));
        }

        connection.data.join_channel(channel, created);

        // Remove user from invited list if they were invited
        if (!channel->invited_users.empty()) {
            std::vector<std::string>::iterator it =
                std::find(channel->invited_users.begin(), channel->invited_users.end(), connection.data.nickname);
            if (it != channel->invited_users.end())
                channel->invited_users.erase(it);
        }

        broadcast_to_channel(channel_name, CMD_JOIN(connection.data.nickname, channel_name));
        if (!channel->topic.empty())
            connection.send_message(RPL_TOPIC(connection.data.nickname, channel_name, channel->topic));
        else
            connection.send_message(RPL_NOTOPIC(connection.data.nickname, channel_name));
        send_namereply(connection, channel_name);
    }
}

void IrcServer::handle_who(Connection& connection, const Command& command) {
    if (command.arguments.size() < 1)
        throw std::runtime_error(ERR_NEEDMOREPARAMS("WHO"));

    std::string target = command.arguments[0];

    for (size_t i = 0; i < this->connections.size(); ++i) {
        Connection& other = *this->connections[i];
        if (!other.data.is_in_channel(target))
            continue;

        std::string flags = other.data.is_operator ? "*" : "";
        flags += other.data.is_channel_operator(target) ? "@" : "";
        connection.send_message(RPL_WHOREPLY(connection.data.nickname, target, other.data.username, other.data.nickname,
                                             other.data.realname, flags));
    }
    connection.send_message(RPL_ENDOFWHO(target));
}

void IrcServer::handle_mode(Connection& connection, const Command& command) {
    if (command.arguments.size() < 1)
        throw std::runtime_error(ERR_NEEDMOREPARAMS("MODE"));

    std::string target = command.arguments[0];

    if (!is_channel_name(target))
        throw std::runtime_error(ERR_NOSUCHCHANNEL(target));
    if (!connection.data.is_in_channel(target))
        throw std::runtime_error(ERR_NOTONCHANNEL(target));
    if (!connection.data.is_channel_operator(target))
        throw std::runtime_error(ERR_CHANOPRIVSNEEDED(target));
    if (command.arguments.size() < 2)
        throw std::runtime_error(ERR_NEEDMOREPARAMS("MODE"));

    std::string mode = command.arguments[1];

    // Handle operator mode (+o / -o)
    if (mode == "+o" || mode == "-o") {
        if (command.arguments.size() < 3)
            throw std::runtime_error(ERR_NEEDMOREPARAMS("MODE"));

        std::string nick_to_op = command.arguments[2];
        Connection* target_connection = find_connection_by_nickname(nick_to_op);

        if (!target_connection)
            throw std::runtime_error(ERR_NOSUCHNICK(nick_to_op));
        if (!target_connection->data.is_in_channel(target))
            throw std::runtime_error(ERR_USERNOTINCHANNEL(nick_to_op, target));

        bool created = false;
        Rc<ChannelInfo> channel_info = get_or_create_channel(target, created);
        (void)channel_info;

        target_connection->data.set_channel_operator(target, mode == "+o");
        broadcast_to_channel(target, CMD_MODE(connection.data.nickname, target, mode + " " + nick_to_op));
        return;
    }

    // Handle invite-only mode (+i / -i)
    if (mode == "+i" || mode == "-i") {
        if (command.arguments.size() != 2)
            throw std::runtime_error(ERR_NEEDMOREPARAMS("MODE"));

        bool created = false;
        Rc<ChannelInfo> channel_info = get_or_create_channel(target, created);
        channel_info->is_invite_only = (mode == "+i");

        broadcast_to_channel(target, CMD_MODE(connection.data.nickname, target, mode));
        return;
    }

    // Handle topic protection mode (+t / -t)
    if (mode == "+t" || mode == "-t") {
        if (command.arguments.size() != 2)
            throw std::runtime_error(ERR_NEEDMOREPARAMS("MODE"));

        bool created = false;
        Rc<ChannelInfo> channel_info = get_or_create_channel(target, created);
        channel_info->is_topic_protected = (mode == "+t");

        broadcast_to_channel(target, CMD_MODE(connection.data.nickname, target, mode));
        return;
    }

    // Handle channel key mode (+k / -k)
    if (mode == "+k" || mode == "-k") {
        bool created = false;
        Rc<ChannelInfo> channel_info = get_or_create_channel(target, created);

        if (mode == "+k") {
            if (command.arguments.size() < 3)
                throw std::runtime_error(ERR_NEEDMOREPARAMS("MODE"));
            if (!channel_info->key.empty())
                throw std::runtime_error(ERR_KEYSET(target));

            std::string new_key = command.arguments[2];
            channel_info->key = new_key;
            broadcast_to_channel(target, CMD_MODE(connection.data.nickname, target, mode + " " + new_key));
        } else {
            if (command.arguments.size() != 2)
                throw std::runtime_error(ERR_NEEDMOREPARAMS("MODE"));
            channel_info->key = "";
            broadcast_to_channel(target, CMD_MODE(connection.data.nickname, target, mode));
        }
        return;
    }

    // Handle user limit mode (+l / -l)
    if (mode == "+l" || mode == "-l") {
        bool created = false;
        Rc<ChannelInfo> channel_info = get_or_create_channel(target, created);

        if (mode == "+l") {
            if (command.arguments.size() < 3)
                throw std::runtime_error(ERR_NEEDMOREPARAMS("MODE"));

            std::string limit_str = command.arguments[2];
            int limit = atoi(limit_str.c_str());
            if (limit <= 0)
                throw std::runtime_error(ERR_NEEDMOREPARAMS("MODE"));

            channel_info->user_limit = limit;
            broadcast_to_channel(target, CMD_MODE(connection.data.nickname, target, mode + " " + limit_str));
        } else {
            channel_info->user_limit = 0;
            broadcast_to_channel(target, CMD_MODE(connection.data.nickname, target, mode));
        }
        return;
    }

    // Unknown mode
    throw std::runtime_error(ERR_UNKNOWNMODE(mode));
}

void IrcServer::handle_topic(Connection& connection, const Command& command) {
    if (command.arguments.size() < 1)
        throw std::runtime_error(ERR_NEEDMOREPARAMS("TOPIC"));

    std::string channel_name = command.arguments[0];

    if (!is_channel_name(channel_name))
        throw std::runtime_error(ERR_NOSUCHCHANNEL(channel_name));
    if (!connection.data.is_in_channel(channel_name))
        throw std::runtime_error(ERR_NOTONCHANNEL(channel_name));

    bool created = false;
    Rc<ChannelInfo> channel = get_or_create_channel(channel_name, created);
    (void)created;

    // If only the channel is provided, return current topic or notopic
    if (command.arguments.size() == 1) {
        if (!channel->topic.empty())
            connection.send_message(RPL_TOPIC(connection.data.nickname, channel_name, channel->topic));
        else
            connection.send_message(RPL_NOTOPIC(connection.data.nickname, channel_name));
        return;
    }

    // Setting a new topic
    if (channel->is_topic_protected && !connection.data.is_channel_operator(channel_name) &&
        !connection.data.is_operator)
        throw std::runtime_error(ERR_CHANOPRIVSNEEDED(channel_name));

    std::string new_topic = command.arguments[1];
    channel->topic = new_topic;

    broadcast_to_channel(channel_name, CMD_TOPIC(connection.data.nickname, channel_name, new_topic));
}

void IrcServer::handle_part(Connection& connection, const Command& command) {
    if (command.arguments.size() < 1)
        throw std::runtime_error(ERR_NEEDMOREPARAMS("PART"));

    std::vector<std::string> channels = split_string(command.arguments[0], ',');

    for (size_t i = 0; i < channels.size(); ++i) {
        std::string channel_name = channels[i];

        if (!is_channel_name(channel_name))
            throw std::runtime_error(ERR_NOSUCHCHANNEL(channel_name));
        if (!connection.data.is_in_channel(channel_name))
            throw std::runtime_error(ERR_NOTONCHANNEL(channel_name));

        connection.data.leave_channel(channel_name);
        if (command.arguments.size() >= 2) {
            std::string part_message = command.arguments[1];
            broadcast_to_channel(channel_name, CMD_PART(connection.data.nickname, channel_name + " :" + part_message));
        } else
            broadcast_to_channel(channel_name, CMD_PART(connection.data.nickname, channel_name));
    }
}

void IrcServer::handle_kick(Connection& connection, const Command& command) {
    if (command.arguments.size() < 2)
        throw std::runtime_error(ERR_NEEDMOREPARAMS("KICK"));
    std::vector<std::string> channel_name = split_string(command.arguments[0], ',');
    std::vector<std::string> target_nicks = split_string(command.arguments[1], ',');
    std::string kick_message = "";
    if (command.arguments.size() == 3)
        kick_message = command.arguments[2];
    for (size_t i = 0; i < channel_name.size(); ++i) {
        if (!is_channel_name(channel_name[i]))
            throw std::runtime_error(ERR_NOSUCHCHANNEL(channel_name[i]));
        if (!connection.data.is_in_channel(channel_name[i]))
            throw std::runtime_error(ERR_NOTONCHANNEL(channel_name[i]));
        if (!connection.data.is_channel_operator(channel_name[i]))
            throw std::runtime_error(ERR_CHANOPRIVSNEEDED(channel_name[i]));
        for (size_t j = 0; j < target_nicks.size(); j++) {
            Connection* target_connection = find_connection_by_nickname(target_nicks[j]);
            if (!target_connection)
                throw std::runtime_error(ERR_NOSUCHNICK(target_nicks[j]));
            if (!target_connection->data.is_in_channel(channel_name[i]))
                throw std::runtime_error(ERR_USERNOTINCHANNEL(target_nicks[j], channel_name[i]));
            if (kick_message.empty())
                broadcast_to_channel(channel_name[i],
                                     CMD_KICK(connection.data.nickname, channel_name[i], target_nicks[j]));
            else
                broadcast_to_channel(channel_name[i], CMD_KICK(connection.data.nickname, channel_name[i],
                                                               target_nicks[j] + " :" + kick_message));
        }
    }
}
