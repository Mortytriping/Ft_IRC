#include "../include/Channel.hpp"
#include "../include/Client.hpp"

Channel::Channel(const std::string& name, const std::string& topic, int admin_fd, Server *server)
	: _name(name), _topic_enabled(!topic.empty()), _topic(topic),
	  _password_enabled(false), _user_limit_enabled(false), _user_limit(-1), _invite_only(false), _server(server)
{
	if (admin_fd >= 0)
		_operators[admin_fd] = NULL;
}

Channel::Channel(const Channel& other)
{
	_name = other._name;
	_topic = other._topic;
	_topic_enabled = other._topic_enabled;
	_password = other._password;
	_password_enabled = other._password_enabled;
	_user_limit = other._user_limit;
	_user_limit_enabled = other._user_limit_enabled;
	_invite_only = other._invite_only;
	_invited = other._invited;
	_operators = other._operators;
	_clients = other._clients;
	_server = other._server;
}

Channel& Channel::operator=(const Channel& other)
{
	if (this != &other)
	{
		_name = other._name;
		_topic = other._topic;
		_topic_enabled = other._topic_enabled;
		_password = other._password;
		_password_enabled = other._password_enabled;
		_user_limit = other._user_limit;
		_user_limit_enabled = other._user_limit_enabled;
		_invite_only = other._invite_only;
		_invited = other._invited;
		_operators = other._operators;
		_clients = other._clients;
		_server = other._server;
	}
	return *this;
}

Channel::~Channel()
{

}

bool Channel::addClient(Client* client)
{
	if (client == NULL || _clients.find(client->getFd()) != _clients.end())
		return false;
	_clients[client->getFd()] = client;
	client->addJoinedChannel(this);
	return true;
}

void Channel::removeClient(int fd)
{
	_clients[fd]->removeChannel(_name);
	_clients.erase(fd);
}

void Channel::removeClientDirectly(int fd)
{
	_clients.erase(fd);
}

void	Channel::kickClient(Client &source, const std::string &target, const std::string& reason)
{
	if (target.empty())
		return ;
	for (std::map<int, Client*>::iterator it = _clients.begin(); it != _clients.end(); ++it)
	{
		if (it->second->getNickname() == target)
		{
			std::string prefix = ":" + source.getNickname() + "!" + source.getUsername() + "@" + source.getHostname();
			std::string message = prefix + " KICK " + _name + " " + target + " " + reason + "\r\n";
			broadcast(message, it->first);

			std::string server_prefix = ":" + _server->getName();
			std::string kick_reason = "You have been kicked from the channel : " + reason;
			std::string msg = server_prefix + " NOTICE " + target + " :" + kick_reason + "\r\n";
			it->second->sendMessage(msg);
			removeClient(it->first);
			return ;
		}
	}
	std::string server_prefix = ":" + _server->getName();
	std::string msg = server_prefix + " 441 " + source.getNickname() + " " + target + " " + _name + " :They aren't on that channel\r\n";
	source.sendMessage(msg);
}

bool Channel::isClientInChannel(std::string target) const
{
	if (target.empty())
		return false;
	for (std::map<int, Client*>::const_iterator it = _clients.begin(); it != _clients.end(); ++it)
	{
		if (it->second->getNickname() == target)
			return true;
	}
	return false;
}

size_t	Channel::getClientCount() const
{
	return _clients.size();
}

void Channel::addOperator(Client* client)
{
	if (client == NULL || _operators.find(client->getFd()) != _operators.end())
		return;
	_operators[client->getFd()] = client;
}

void Channel::removeOperator(Client* client)
{
	if (client == NULL)
		return;
	_operators.erase(client->getFd());
}

bool Channel::isOperator(int fd) const
{
	return _operators.find(fd) != _operators.end();
}

void Channel::setMode(int mode, bool status)
{
	if (mode == TOPIC_ENABLED)
		_topic_enabled = status;
	else if (mode == PASSWORD_ENABLED)
		_password_enabled = status;
	else if (mode == USER_LIMIT_ENABLED)
	{
		_user_limit_enabled = status;
		if (!status)
			_user_limit = 0;
	}
	else if (mode == INVITE_ONLY)
		_invite_only = status;
}

void	Channel::setPassword(const std::string& password)
{
	_password = password;
	_password_enabled = true;
}

bool	Channel::isPasswordEnabled() const
{
	return _password_enabled;
}

const std::string& Channel::getPassword() const // Goofy pour la securite
{
	return _password;
}

void	Channel::setUserLimit(int limit)
{
	_user_limit = limit;
	_user_limit_enabled = true;
}

bool	Channel::isUserLimitEnabled() const
{
	return _user_limit_enabled;
}

int	Channel::getUserLimit() const
{
	return _user_limit;
}

bool Channel::isUserLimitReached() const
{
	if (!_user_limit_enabled || _user_limit < 0)
		return false;
	return _user_limit_enabled && static_cast<int>(getClientCount()) >= _user_limit;
}

void Channel::setTopic(Client &source, const std::string& topic)
{
	if (!isTopicEnabled())
	{
		source.sendMessage(":Server_42 482 " + source.getNickname() + " " + _name + " :Topic is not enabled for this channel\r\n");
		return ;
	}
	std::string old_topic = _topic;

	std::string prefix = ":" + source.getNickname() + "!" + source.getUsername() + "@" + source.getHostname();
	std::string message = prefix + " TOPIC " + _name + " :" + topic + "\r\n";
	broadcast(message);

	_topic = topic;
}

bool	Channel::isTopicEnabled() const
{
	return _topic_enabled;
}

const std::string& Channel::getTopic() const
{
	return _topic;
}

bool	Channel::isInviteOnly() const
{
	return _invite_only;
}

void Channel::inviteClient(Client &source, const std::string &target)
{
	if (target.empty())
		return ;
	Client *client = _server->getClientByName(target);
	if (!client)
	{
		source.sendMessage(":Server_42 401 " + source.getNickname() + " " + target + " :No such nick/channel\r\n");
		return ;
	}
	if (!_invite_only)
	{
		source.sendMessage(":Server_42 482 " + source.getNickname() + " " + _name + " :Channel is not invite-only\r\n");
		return ;
	}
	_invited.insert(client->getFd());

	std::string prefix = ":" + source.getNickname() + "!" + source.getUsername() + "@" + source.getHostname();
	std::string invite_broadcast = prefix + " INVITE " + target + " " + _name + "\r\n";
	broadcast(invite_broadcast, client->getFd());
	Client* target_client = _server->getClientByName(target);
	if (target_client)
	{
	    std::string invite_private = prefix + " INVITE " + target + " :" + _name + "\r\n";
	    target_client->sendMessage(invite_private);
	}
}

bool Channel::isInvited(const std::string& target) const
{
	if (target.empty())
		return false;
	Client* client = _server->getClientByName(target);
	if (!client)
		return false;
	return _invited.find(client->getFd()) != _invited.end();
}

const std::string& Channel::getName() const
{
	return _name;
}

void Channel::broadcast(const std::string& message, int except_fd) const
{
	
	std::map<int, Client*>::const_iterator it = _clients.begin();
	while (it != _clients.end())
	{
		std::cout << "  fd=" << it->first << " nick=" << it->second->getNickname();
		if (it->first != except_fd)
		{
			
			it->second->sendMessage(message);
			it->second->flushSendBuffer();
			
		} else {
			// std::cout << " -> EXCLUDED (sender)" << std::endl;
		}
		++it;
	}
}

std::string Channel::getNicksList() const {
    std::string result;
    std::map<int, Client*>::const_iterator it = _clients.begin();
    while (it != _clients.end()) {
        if (!result.empty()) result += " ";
        result += it->second->getNickname();
        ++it;
    }
    return result;
}
