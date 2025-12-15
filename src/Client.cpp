#include "../include/Client.hpp"

Client::Client() : _fd(-1), _recv_buffer(""), _send_buffer(""), _server_password(""),
                  _state(NOT_AUTHENTICATED), _nickname(""), _username(""), _realname(""),
                  _hostname(""), _pass_ok(false), _nick_ok(false), _user_ok(false),
                  _last_activity(time(NULL)), _is_registered(false),
                  _server(NULL)
{}

Client::Client(int fd, const std::string& server_password, Server* server)
	: _fd(fd),
	  _recv_buffer(""),
	  _send_buffer(""),
	  _server_password(server_password),
	  _state(NOT_AUTHENTICATED),
	  _nickname(""),
	  _username(""),
	  _realname(""),
	  _hostname(""),
	  _pass_ok(false),
	  _nick_ok(false),
	  _user_ok(false),
	  _last_activity(time(NULL)),
	  _is_registered(false),
	  _server(server)
{
}


Client::Client(const Client& other) : _fd(other._fd), _recv_buffer(other._recv_buffer),
                                     _send_buffer(other._send_buffer), _server_password(other._server_password),
                                     _state(other._state), _nickname(other._nickname),
                                     _username(other._username), _realname(other._realname),
                                     _hostname(other._hostname), _pass_ok(other._pass_ok),
                                     _nick_ok(other._nick_ok), _user_ok(other._user_ok),
                                     _last_activity(other._last_activity), _is_registered(other._is_registered),
									 _server(other._server), _joined_channels(other._joined_channels){
}

Client& Client::operator=(const Client& other) {
        if (this != &other) {
            this->_fd = other._fd;
            this->_recv_buffer = other._recv_buffer;
            this->_send_buffer = other._send_buffer;
            this->_server_password = other._server_password;
            this->_state = other._state;
            this->_nickname = other._nickname;
            this->_username = other._username;
            this->_realname = other._realname;
            this->_hostname = other._hostname;
            this->_pass_ok = other._pass_ok;
            this->_nick_ok = other._nick_ok;
            this->_user_ok = other._user_ok;
            this->_last_activity = other._last_activity;
            this->_is_registered = other._is_registered;
            this->_server = other._server;
			this->_joined_channels = other._joined_channels;
        }
		return *this;
};

bool Client::appendData(const char* data, size_t len) {
    if (data == NULL || len == 0) {
        std::cerr << "Error on data or len" << std::endl;
        return false;
    }
    if (_recv_buffer.size() + len > MAX_RECV_BUFFER) {
        std::cerr << "Buffer too big" << std::endl;
        return false;
    }
    _recv_buffer.append(data, len);
	// std::cout << "DEBUG: " << _recv_buffer;
    updateLastActivity();
    return true;
}

std::vector<std::string> Client::extractMessages() {
    std::vector<std::string> messages;
    std::string::size_type pos = 0;

    while ((pos = _recv_buffer.find("\r\n", pos)) != std::string::npos) {
        std::string message = _recv_buffer.substr(0, pos);
        messages.push_back(message);
        _recv_buffer.erase(0, pos+2);
        pos = 0;
    }
    // std::cout << "MESSAGE DEBUG:" << std::endl;
    // for (size_t i = 0; i < messages.size(); i++) {
    //     std::cout << messages[i];
    //     std::cout << " ";
    // }
    std::cout << std::endl;
    return messages;
}

void Client::parseLine(const std::string& line) {
    if (line.empty())
        return ;
    if (line.length() > MAX_RECV_BUFFER) {
        throw IRCException(421, "Line too long");
    }
    size_t space_pos = line.find(' ');

    std::string command;
    if (space_pos != std::string::npos)
        command = line.substr(0, space_pos);
    else
        command = line;
    std::transform(command.begin(), command.end(), command.begin(), ::toupper);

    std::string params;
    if (space_pos != std::string::npos)
        params = line.substr(space_pos+1);

    if (command == "PASS") {
        if (_state > PASS_RECEIVED)
            throw IRCException(462, "You may not reregister");
        handlePass(params);
    } else if (command == "NICK") {
        if (!_pass_ok)
            throw IRCException(464, "Password incorrect");
        handleNick(params);
    } else if (command == "USER") {
        if (!_pass_ok)
            throw IRCException(464, "Password incorrect");
        if (_state >= AUTHENTICATED)
            throw IRCException(462, "You may not reregister");
        handleUser(params);
    } else if (command == "JOIN") {
        if (!_is_registered)
            throw IRCException(451, "You have not registered");
        if (params.empty())
            throw IRCException(461, "Not enough parameters");
		handleJoin(params);
	}
	else if (command == "TOPIC")
	{
		if (!_is_registered)
			throw IRCException(451, "You have not registered");
		if (params.empty())
			throw IRCException(461, "Not enough parameters");
		handleTopic(params);
	} else if (command == "INVITE"){
		if (!_is_registered)
			throw IRCException(451, "You have not registered");
		if (params.empty())
			throw IRCException(461, "Not enough parameters");
		handleInvite(params);
	} else if (command == "KICK") {
		if (!_is_registered)
			throw IRCException(451, "You have not registered");
		if (params.empty())
			throw IRCException(461, "Not enough parameters");
		handleKick(params);
	} else if (command == "MODE") {
		if (!_is_registered)
			throw IRCException(451, "You have not registered");
		if (params.empty())
			throw IRCException(461, "Not enough parameters");
		handleMode(params);
	} else if (command == "PRIVMSG") {
		if (!_is_registered)
			throw IRCException(451, "You have not registered");
		if (params.empty())
			throw IRCException(461, "Not enough parameters");
		handlePrivmsg(params);
	} else if (command == "LIST") {
		if (!_is_registered)
			throw IRCException(451, "You have not registered");
	} else if (command == "QUIT") {
		std::string quitMsg = params.empty() ? "Client quit" : params;
		_server->clientFdCleaner(_fd, quitMsg);
	} else if (command == "PING") {
    	std::string token = line.substr(5);
    	sendMessage(":Server_42 PONG Server_42 " + token + "\r\n");
    	return;
	} else {
		throw IRCException(421, command + " :Unknown command");
	}
}

void Client::handleMode(const std::string& params)
{
	size_t channel_prefix_pos = params.find('#');
	if (channel_prefix_pos == std::string::npos)
		throw IRCException(403, "Invalid channel name");

	std::string before_channel = params.substr(0, channel_prefix_pos);
	if (before_channel.find_first_not_of(" \t") != std::string::npos)
		throw IRCException(403, "Invalid characters before channel name");

	size_t end_pos = channel_prefix_pos;
	while (end_pos < params.length() && params[end_pos] != ' ' && params[end_pos] != '\t')
		++end_pos;

	std::string channel_name = params.substr(channel_prefix_pos, end_pos - channel_prefix_pos);
	if (channel_name.empty() || channel_name.length() == 1)
		throw IRCException(403, "Invalid channel name");

	Channel *channel = _server->getChannelByName(channel_name);
	if (channel == NULL)
		throw IRCException(403, "This channel does not exist");
	if (!channel->isClientInChannel(_nickname))
		throw IRCException(442, "You're not on that channel");
	if (!channel->isOperator(_fd))
		throw IRCException(482, "You're not a channel operator");

	size_t mode_pos = params.find_first_of("+-", end_pos);
	if (mode_pos == std::string::npos)
		throw IRCException(461, "Not enough parameters");

	std::string before_mode = params.substr(end_pos, mode_pos - end_pos);
	if (before_mode.find_first_not_of(" \t") != std::string::npos)
		throw IRCException(403, "Invalid characters before mode");

	char mode_operator = params[mode_pos];
	bool enable_mode = (mode_operator == '+');

	if (mode_pos + 1 >= params.length())
		throw IRCException(461, "Not enough parameters");

	char mode_char = params[mode_pos + 1];
	std::string mode(1, mode_char);

	if (mode == "i") // invite only
	{
		std::string after_mode = params.substr(mode_pos + 2);

		if (after_mode.find_first_not_of(" \t") != std::string::npos)
			throw IRCException(461, "Unexpected characters after mode");

		if (enable_mode)
		{
			if (!channel->isInviteOnly()) {
            	std::string prefix = ":" + this->getNickname() + "!" + this->getUsername() + "@" + this->getHostname();
            	std::string msg = prefix + " MODE " + channel_name + " +i\r\n";
            	channel->broadcast(msg);
			}
			else
				throw IRCException(482, "Channel is already invite-only");
		}
		else
		{
			if (channel->isInviteOnly()) {
				std::string prefix = ":" + getNickname() + "!" + getUsername() + "@" + getHostname();
				std::string msg = prefix + " MODE " + channel_name + " -i\r\n";
				channel->broadcast(msg);
			}
			else
				throw IRCException(482, "Channel is not invite-only");
		}
		channel->setMode(INVITE_ONLY, enable_mode);
	}
	else if (mode == "t") // enable topic
	{
		std::string after_mode = params.substr(mode_pos + 2);

		if (after_mode.find_first_not_of(" \t") != std::string::npos)
			throw IRCException(461, "Unexpected characters after mode");

		channel->setMode(TOPIC_ENABLED, enable_mode);

		if (enable_mode)
		{
			if (!channel->isTopicEnabled()) {
				std::string prefix = ":" + getNickname() + "!" + getUsername() + "@" + getHostname();
				std::string msg = prefix + " MODE " + channel_name + " +t\r\n";
				channel->broadcast(msg);
			} else
				throw IRCException(482, "Topic is already enabled for this channel");
		}
		else
		{
			if (channel->isTopicEnabled()) {
				std::string prefix = ":" + getNickname() + "!" + getUsername() + "@" + getHostname();
				std::string msg = prefix + " MODE " + channel_name + " -t\r\n";
				channel->broadcast(msg);
			} else
				throw IRCException(482, "Topic is already disabled for this channel");
		}
	}
	else if (mode == "k") // password mode
	{
		if (enable_mode)
		{
			std::string after_mode = params.substr(mode_pos + 2);

			size_t pwd_start = after_mode.find_first_not_of(" \t");
			if (pwd_start == std::string::npos)
				throw IRCException(461, "Password missing after mode");

			size_t pwd_end = after_mode.find_first_of(" \t", pwd_start);

			std::string password;
			if (pwd_end == std::string::npos)
				password = after_mode.substr(pwd_start);
			else
				password = after_mode.substr(pwd_start, pwd_end - pwd_start);

			std::string after_password;
			if (pwd_end == std::string::npos)
				after_password = "";
			else
				after_password = after_mode.substr(pwd_end);

			if (after_password.find_first_not_of(" \t") != std::string::npos)
				throw IRCException(461, "Unexpected characters after password");

			channel->setPassword(password);
			channel->setMode(PASSWORD_ENABLED, true);
			std::string prefix = ":" + getNickname() + "!" + getUsername() + "@" + getHostname();
			std::string msg = prefix + " NOTICE " + channel_name + " :New password set for this channel.\r\n";
			channel->broadcast(msg);
		}
		else
		{
			if (channel->isPasswordEnabled())
			{
				channel->setMode(PASSWORD_ENABLED, false);
				channel->setPassword("");
				std::string prefix = ":" + getNickname() + "!" + getUsername() + "@" + getHostname();
				channel->broadcast(prefix + " NOTICE " + channel_name + " :Channel is no longer password protected.\r\n");
			} else
				throw IRCException(482, "Password is already disabled for this channel");
		}
	}
	else if (mode == "o") // operator mode
	{
		std::string after_mode = params.substr(mode_pos + 2);

		size_t target_start = after_mode.find_first_not_of(" \t");
		if (target_start == std::string::npos)
			throw IRCException(461, "Target missing after mode");

		size_t target_end = after_mode.find_first_of(" \t", target_start);

		std::string target;
		if (target_end == std::string::npos)
			target = after_mode.substr(target_start);
		else
			target = after_mode.substr(target_start, target_end - target_start);

		std::string after_target;
		if (target_end == std::string::npos)
			after_target = "";
		else
			after_target = after_mode.substr(target_end);

		if (after_target.find_first_not_of(" \t") != std::string::npos)
			throw IRCException(461, "Unexpected characters after target");

		Client* target_client = _server->getClientByName(target);
		if (!target_client)
			throw IRCException(401, "No such nick");

		if (enable_mode)
		{
			if (!channel->isOperator(target_client->_fd))
			{
				channel->addOperator(target_client);
				Client* sourceClient = this;
				if (sourceClient) {
        		    std::string prefix = ":" + sourceClient->getNickname() + "!" + sourceClient->getUsername() + "@" + sourceClient->getHostname();
        		    target_client->sendMessage(prefix + " MODE " + channel->getName() + " +o " + target_client->getNickname() + "\r\n");
        		}
        		else {
            		target_client->sendMessage(":Server_42!server@Server_42 MODE " + channel->getName() + " +o " + target_client->getNickname() + "\r\n");
				}
    		}
			else
				throw IRCException(482, "This user is already an operator");
		}
		else
		{
			if (channel->isOperator(target_client->_fd))
			{
				channel->removeOperator(target_client);
				Client* sourceClient = this;
				Client* targetClient = _server->getClientByName(target);
				if (targetClient)
				{
				    std::string prefix = ":" + sourceClient->getNickname() + "!" + sourceClient->getUsername() + "@" + sourceClient->getHostname();
				    targetClient->sendMessage(prefix + " MODE " + channel->getName() + " -o " + targetClient->getNickname() + "\r\n");
				}
			}
			else
				throw IRCException(482, "This user is not an operator");
		}
	}
	else if (mode == "l") // user limit mode
	{
		if (enable_mode)
		{
			std::string after_mode = params.substr(mode_pos + 2);

			size_t user_limit_start = after_mode.find_first_not_of(" \t");
			if (user_limit_start == std::string::npos)
				throw IRCException(461, "User limit missing after mode");

			size_t user_limit_end = after_mode.find_first_of(" \t", user_limit_start);

			std::string user_limit;
			if (user_limit_end == std::string::npos)
				user_limit = after_mode.substr(user_limit_start);
			else
				user_limit = after_mode.substr(user_limit_start, user_limit_end - user_limit_start);

			std::string after_target;
			if (user_limit_end == std::string::npos)
				after_target = "";
			else
				after_target = after_mode.substr(user_limit_end);

			if (after_target.find_first_not_of(" \t") != std::string::npos)
				throw IRCException(461, "Unexpected characters after user limit");

			std::istringstream iss(user_limit);
			int value;
			iss >> value;

			if (iss.fail() || !iss.eof())
				throw IRCException(461, "Invalid user limit format");

			if (value <= 0 || value > 127)
				throw IRCException(476, "Invalid user limit value");

			channel->setMode(USER_LIMIT_ENABLED, true);
			channel->setUserLimit(value);
			Client* sourceClient = this;
			std::string prefix = ":" + sourceClient->getNickname() + "!" + sourceClient->getUsername() + "@" + sourceClient->getHostname();
			std::string channelName = channel->getName();
			int limit = channel->getUserLimit();
			std::stringstream ss;
			ss << limit;
			std::string limit_str = ss.str();
			channel->broadcast(prefix + " MODE " + channelName + " +l " + limit_str + "\r\n");
		}
		else // -l: remove user limit
		{
			if (channel->isUserLimitEnabled())
			{
				channel->setMode(USER_LIMIT_ENABLED, false);
				channel->setUserLimit(-1);
				Client* sourceClient = this;
				std::string prefix = ":" + sourceClient->getNickname() + "!" + sourceClient->getUsername() + "@" + sourceClient->getHostname();
				std::string channelName = channel->getName();
				channel->broadcast(prefix + " MODE " + channelName + " -l\r\n");
			}
			else
				throw IRCException(461, "User limit is already disabled for this channel");
		}
	}
	else
	{
		throw IRCException(472, mode + " :is unknown mode");
	}
}

void Client::handlePrivmsg(const std::string& params)
{
	size_t pos = params.find_first_not_of(" \t");
	if (pos == std::string::npos)
		throw IRCException(461, "Not enough parameters");

	size_t end_pos = params.find_first_of(" \t", pos);
	std::string target;
	if (end_pos == std::string::npos)
		target = params.substr(pos);
	else
		target = params.substr(pos, end_pos - pos);

	if (target.empty())
		throw IRCException(411, "No recipient given");

	size_t colon_pos = params.find(':', end_pos);
	if (colon_pos == std::string::npos)
		throw IRCException(412, "No text to send");

	std::string message = params.substr(colon_pos + 1);
	size_t trim_end = message.find_last_not_of(" \t");
	if (trim_end == std::string::npos)
		throw IRCException(412, "No text to send");
	message = message.substr(0, trim_end + 1);

	if (target[0] == '#')
	{
		// std::cout << "=== PRIVMSG DEBUG ===" << std::endl;
    	// std::cout << "Sender: " << getNickname() << " (fd=" << getFd() << ")" << std::endl;
    	// std::cout << "Target channel: " << target << std::endl;
    	// std::cout << "Message: '" << message << "'" << std::endl;
		Channel *channel = _server->getChannelByName(target);
		if (channel == NULL)
			throw IRCException(403, "This channel does not exist");
		if (!channel->isClientInChannel(_nickname))
			throw IRCException(442, "You're not on that channel");

		std::string prefix = ":" + getNickname() + "!" + getUsername() + "@" + getHostname();
		std::string full_msg = prefix + " PRIVMSG " + channel->getName() + " :" + message + "\r\n";

		channel->broadcast(full_msg, getFd());

	}
	else
	{
		if (!_server->checkClientExists(target))
			throw IRCException(401, "User not found");

		Client* target_client = _server->getClientByName(target);
		if (target_client == NULL)
			throw IRCException(401, "User not found");

		if (target_client->getFd() == _fd)
			throw IRCException(404, "Cannot send message to yourself");
		std::string prefix = ":" + getNickname() + "!" + getUsername() + "@" + getHostname();
		std::string full_msg = prefix + " PRIVMSG " + target_client->getNickname() + " :" + message + "\r\n";
		target_client->sendMessage(full_msg);
	}
}

void Client::handleJoin(const std::string& params)
{
    size_t channel_prefix_pos = params.find('#');
    if (channel_prefix_pos == std::string::npos)
        throw IRCException(403, "Invalid channel name");
    std::string before_channel = params.substr(0, channel_prefix_pos);
    if (before_channel.find_first_not_of(" \t") != std::string::npos)
        throw IRCException(403, "Invalid characters before channel name : FORMAT JOIN #[channel] [password]");
    size_t end_pos = channel_prefix_pos;
    while (end_pos < params.length() && params[end_pos] != ' ' && params[end_pos] != '\t')
        ++end_pos;
    std::string channel_name = params.substr(channel_prefix_pos, end_pos - channel_prefix_pos);
    if (channel_name.empty() || channel_name.length() == 1)
        throw IRCException(403, "Invalid channel name");

    Channel *channel = _server->getChannelByName(channel_name);
    if (channel == NULL)
    {
        Channel* new_channel = _server->add_channel(channel_name, "", _fd);
        new_channel->addOperator(this);
        _joined_channels.insert(new_channel);
        new_channel->addClient(this);

        std::string prefix = ":Server_42!server@Server_42";
        std::string msg = prefix + " NOTICE " + new_channel->getName() + " :Channel created\r\n";
        new_channel->broadcast(msg);

        std::string join_msg = ":" + getNickname() + "!" + getUsername() + "@" + getHostname() + " JOIN :" + channel_name + "\r\n";
        sendMessage(join_msg);
        sendMessage(":Server_42 353 " + getNickname() + " = " + channel_name + " :" + getNickname() + "\r\n");
        sendMessage(":Server_42 366 " + getNickname() + " " + channel_name + " :End of /NAMES list\r\n");

        std::cout << "Log: Client " << _fd << " joined new channel " << channel_name << "." << std::endl;
        return;
    }

    if (channel->isPasswordEnabled())
    {
        size_t password_pos = params.find(' ', end_pos);
        if (password_pos == std::string::npos)
            throw IRCException(475, "Password is requited : JOIN #[cannel] <password>");
        std::string password = params.substr(password_pos + 1);
        size_t first_non_space = password.find_first_not_of(" \t");
        if (first_non_space != std::string::npos)
            password = password.substr(first_non_space);
        else
            password.clear();
        size_t last_non_space = password.find_last_not_of(" \t");
        if (last_non_space != std::string::npos)
            password = password.substr(0, last_non_space + 1);
        else
            password.clear();
        if (password.empty())
            throw IRCException(475, "Empty password");
        if (channel->getPassword() != password)
            throw IRCException(475, "Password is requited : JOIN #[cannel] <password>");
    }
    _server->joinChannel(*this, channel_name);
    std::string join_msg = ":" + getNickname() + "!" + getUsername() + "@" + getHostname() + " JOIN :" + channel_name + "\r\n";
    channel->broadcast(join_msg, _fd);
    sendMessage(join_msg);
    std::string names_list = channel->getNicksList();
    sendMessage(":Server_42 353 " + getNickname() + " = " + channel_name + " :" + names_list + "\r\n");
    sendMessage(":Server_42 366 " + getNickname() + " " + channel_name + " :End of /NAMES list\r\n");
}

void Client::handleKick(const std::string& params)
{
	size_t channel_prefix_pos = params.find('#');
	if (channel_prefix_pos == std::string::npos)
		throw IRCException(403, "Invalid channel name");

	std::string before_channel = params.substr(0, channel_prefix_pos);
	if (before_channel.find_first_not_of(" \t") != std::string::npos)
		throw IRCException(403, "Invalid characters before channel name");

	size_t end_pos = channel_prefix_pos;
	while (end_pos < params.length() && params[end_pos] != ' ' && params[end_pos] != '\t')
		++end_pos;

	std::string channel_name = params.substr(channel_prefix_pos, end_pos - channel_prefix_pos);
	if (channel_name.empty() || channel_name.length() == 1)
		throw IRCException(403, "Invalid channel name");

	Channel *channel = _server->getChannelByName(channel_name);
	if (channel == NULL)
		throw IRCException(403, "This channel does not exist");
	if (!channel->isClientInChannel(_nickname))
		throw IRCException(442, "You're not on that channel");
	if (!channel->isOperator(_fd))
		throw IRCException(482, "You are not a channel operator");

	size_t user_pos = params.find_first_not_of(" \t", end_pos);
	if (user_pos == std::string::npos)
		throw IRCException(461, "Not enough parameters");

	size_t user_end_pos = params.find_first_of(" \t", user_pos);
	std::string target_nickname;

	if (user_end_pos == std::string::npos)
		target_nickname = params.substr(user_pos);
	else
		target_nickname = params.substr(user_pos, user_end_pos - user_pos);

	if (target_nickname.empty())
		throw IRCException(401, "User not found");

	if (!_server->checkClientExists(target_nickname))
		throw IRCException(401, "User not found");

	if (!channel->isClientInChannel(target_nickname))
		throw IRCException(441, "User not in this channel");

	std::string reason = "No reason given";
	size_t colon_pos = params.find(':', user_end_pos);
	if (colon_pos != std::string::npos) {
		reason = params.substr(colon_pos + 1);
		size_t end = reason.find_last_not_of(" \t");
		if (end != std::string::npos)
			reason = reason.substr(0, end + 1);
	}

	channel->kickClient(*this, target_nickname, reason);
}

void Client::handleInvite(const std::string& params)
{
	size_t pos = params.find_first_not_of(" \t");
	if (pos == std::string::npos)
		throw IRCException(461, "'DEBUG : Not enough parameters' Format : INVITE target_nickname #channel");
	std::string target_nickname = params.substr(pos, params.find_first_of(" \t", pos) - pos);
	if (target_nickname.empty())
		throw IRCException(403, "Invalid nickname");
	if (_server->checkClientExists(target_nickname) == false)
		throw IRCException(401, "This user does not exist");

	size_t channel_pos = params.find('#', pos);
	if (channel_pos == std::string::npos)
		throw IRCException(403, "Invalid channel name");

	size_t end = params.find_first_of(" \t", channel_pos);
	std::string channel_name;

	size_t after_channel_pos;
	if (end == std::string::npos)
		after_channel_pos = params.length();
	else
		after_channel_pos = end;

	std::string after = params.substr(after_channel_pos);
	if (after.find_first_not_of(" \t") != std::string::npos)
		throw IRCException(403, "'DEBUG : Unexpected characters after channel name' Format : INVITE target_nickname #channel");

	channel_name = params.substr(channel_pos, end - channel_pos);

	if (channel_name.length() == 1)
		throw IRCException(403, "Invalid channel name");

	Channel *channel = _server->getChannelByName(channel_name);
	if (channel == NULL)
		throw IRCException(403, "This channel does not exist");
	if (!channel->isClientInChannel(_nickname))
		throw IRCException(442, "You're not on that channel");
	if (!channel->isInviteOnly())
		throw IRCException(482, "Channel is not invite-only");
	if (!channel->isOperator(_fd))
		throw IRCException(482, "You are not a channel operator");
	channel->inviteClient(*this, target_nickname);
}

void Client::handleTopic(const std::string& params)
{
	size_t channel_prefix_pos = params.find('#');
	if (channel_prefix_pos == std::string::npos)
		throw IRCException(403, "Invalid channel name");

	std::string before_channel = params.substr(0, channel_prefix_pos);
	if (before_channel.find_first_not_of(" \t") != std::string::npos)
		throw IRCException(403, "Invalid characters before channel name");

	size_t end_pos = channel_prefix_pos;
	while (end_pos < params.length() && params[end_pos] != ' ' && params[end_pos] != '\t')
		++end_pos;

	std::string channel_name = params.substr(channel_prefix_pos, end_pos - channel_prefix_pos);
	if (channel_name.empty() || channel_name.length() == 1)
		throw IRCException(403, "Invalid channel name");

	Channel *channel = _server->getChannelByName(channel_name);
	if (channel == NULL)
		throw IRCException(403, "This channel does not exist");
	if (!channel->isClientInChannel(_nickname))
		throw IRCException(442, "You're not on that channel");

	size_t colon_pos = params.find(':', end_pos);
	if (colon_pos == std::string::npos)
	{
		for (size_t pos = end_pos; pos < params.length(); ++pos)
		{
			if (params[pos] != ' ' && params[pos] != '\t')
				throw IRCException(403, "Invalid characters after channel name");
		}
		if (channel->isTopicEnabled() && !channel->getTopic().empty())
			sendMessage(":" + _server->getName() + " 332 " + _nickname + " " + channel_name + " :" + channel->getTopic() + "\r\n");
		else
			sendMessage(":" + _server->getName() + " 331 " + _nickname + " " + channel_name + " :No topic is set\r\n");
		return;
	}

	std::string before_colon = params.substr(end_pos, colon_pos);
	if (before_colon.find_first_not_of(" \t") != std::string::npos)
		throw IRCException(403, "Invalid characters before topic");
	std::string topic;
	if (colon_pos != std::string::npos)
	{
		topic = params.substr(colon_pos + 1);
		size_t end = topic.length();
		while (end > 0 && (topic[end - 1] == ' ' || topic[end - 1] == '\t'))
			--end;
		topic = topic.substr(0, end);
	}
	if (topic.empty())
		throw IRCException(403, "Topic cannot be empty");
	if (channel->isOperator(_fd))
	{
		if (topic.length() > 200)
			throw IRCException(403, "Topic is too long");
		if (!channel->isTopicEnabled())
			throw IRCException(482, "Topic is not enabled for this channel");
		channel->setTopic(*this, topic);
	}
	else
		throw IRCException(482, "You are not a channel operator");
}

void Client::handlePass(const std::string& password) {
    if (!password.empty() && password == _server_password) {
        _pass_ok = true;
        _state = PASS_RECEIVED;
    } else {
        _pass_ok = false;
        throw IRCException(464, "Password incorrect");
    }
	// std::cout << "DEBUG: BASE PASSWORD = '" << _server_password << "' RECEIVED PASSWORD = '" << password << "'"<<  std::endl;
}

/* RULES:
    Longueur max 9 caractères
    Commence par une lettre ou _, [, ], {, }, \, |
    Peut contenir lettres, chiffres, -, _, etc.
    Pas d'espaces
*/
void Client::handleNick(const std::string& nickname) {
    if (nickname.empty() || nickname.size() > 9 || !allCharValid(nickname) || nickname.find(' ') != std::string::npos) {
		throw IRCException(432, "Erroneous nickname");
    }  else if (_server->isNicknameTaken(nickname)) {
		sendMessage(":Server_42 433 * " + nickname + " :Nickname is already in use\r\n");
		return;
	} else {
		_nickname = nickname;
		_state = NICK_RECEIVED;
		_nick_ok = true;
		_server->registerNickname(nickname);
	}
}

/*
    Espaces multiples : Entre les parametress 1 a 3
    Paramètres 1-3 : Ne peuvent pas contenir d'espaces
    Paramètre 4 : Peut contenir des espaces car il suit le :
    Realname vide : Autorisé (juste : sans texte après)
*/
void Client::handleUser(const std::string& user_infos) {
    std::istringstream iss(user_infos);
    std::string servername;

    if (!(iss >> _username >> _hostname >> servername)) {
        return;
    }

    size_t colon_pos = servername.find(":");
    std::string realname_part;
    if (colon_pos != std::string::npos) {
        realname_part = servername.substr(colon_pos);
        servername = servername.substr(0, colon_pos);
    } else {
        size_t realname_delimiter = user_infos.find(":");
        if (realname_delimiter != std::string::npos) {
            realname_part = user_infos.substr(realname_delimiter);
        }
    }
    size_t realname_delimiter = realname_part.find(":");
    if (realname_delimiter != std::string::npos) {
        _realname = realname_part.substr(realname_delimiter + 1);
        _user_ok = true;

        if (_pass_ok && _nick_ok && _user_ok) {
            _state = AUTHENTICATED;
            _is_registered = true;
            sendMessage(":" + _server->getName() + " 001 " + _nickname + " :Welcome to the IRC network, " + _nickname + "!\r\n");
            sendMessage(":" + _server->getName() + " 002 " + _nickname + " :Your host is " + _server->getName() + ", running version " + _server->getVersion() + "\r\n");
            sendMessage(":" + _server->getName() + " 003 " + _nickname + " :This server was created on " + _server->getFormattedCreationTime() + "\r\n");
        }
    } else {
        return;
    }
}

ssize_t Client::flushSendBuffer() {
    const std::string& buf = _send_buffer;
    if (buf.empty()) return 0;
    ssize_t sent = ::send(_fd, buf.data(), buf.size(), 0);
    if (sent > 0) {
        consumeSendBuffer((std::size_t)sent);
    }
    return sent;
}

bool Client::hasPendingSend() const {
    return !_send_buffer.empty();
}

void Client::consumeSendBuffer(std::size_t n) {
	if (n >= _send_buffer.size())
		_send_buffer.clear();
    else
		_send_buffer.erase(0, n);
}

void Client::sendMessage(const std::string& message) {
    if (_fd <= 0) {
        throw IRCException(500, "Invalid socket");
    }
    std::string formatted_message = message;
    if (formatted_message.length() < 2 ||
         formatted_message.substr(formatted_message.length()-2) != "\r\n") {
        formatted_message += "\r\n";
    }
    if (formatted_message.size() + _send_buffer.size() > MAX_SEND_BUFFER) {
        throw IRCException(500, "Send buffer overflow");
    }
	_send_buffer += formatted_message;
	_server->enableWriteEvent(_fd);
    updateLastActivity();
}

bool Client::isTimedOut(time_t time_out_sec) const {
    return ((time(NULL) - _last_activity) > time_out_sec);
}

void Client::updateLastActivity() {
    _last_activity = time(NULL);
}

bool Client::allCharValid(const std::string& nickname) {
    char b = nickname[0];
    if (!std::isalpha(b)) {
		// std::cout << "DEBUG: " << nickname << " NOT OK" << std::endl;
        return false;
    }
        for (size_t i = 1; i < nickname.length(); i++) {
        char c = nickname[i];
        if (!std::isalnum(c) && c != '-' &&
            c != '[' && c != ']' && c != '{' && c != '}' &&
            c != '^' && c != '`' && c != '|' && c != '_' &&
            c != '\\') {
			// std::cout << "DEBUG: " << nickname << " NOT OK" << std::endl;
            return false;
        }
    }
	// std::cout << "DEBUG: " << nickname << " OK" << std::endl;
    return true;
}

void Client::clearBuffer() {
    _recv_buffer.erase(0);
}

void Client::removeChannel(const std::string& channel_name)
{
	std::set<Channel*>::iterator it = _joined_channels.begin();
	while (it != _joined_channels.end())
	{
		if ((*it)->getName() == channel_name)
		{
			_joined_channels.erase(it);
			break;
		}
		++it;
	}
}

bool Client::isInChannel(const std::string& channel_name) const
{
	std::set<Channel*>::const_iterator it = _joined_channels.begin();
	while (it != _joined_channels.end())
	{
		if ((*it)->getName() == channel_name)
			return true;
		++it;
	}
	return false;
}

void Client::addJoinedChannel(Channel* channel)
{
	if (channel != NULL)
		_joined_channels.insert(channel);
}

