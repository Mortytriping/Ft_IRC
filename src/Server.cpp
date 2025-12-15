#include "../include/Server.hpp"
#include "../include/TimeBot.hpp"

Server* g_server = NULL;

Server::Server(int port, std::string password) : _running(true), _creationTime(std::time(NULL)), _version("1.0"), _name("Server_42"), _port(port), _password(password), _listenFd(-1)
{
	g_server = this;
	std::cout << "Port : " << _port << "  ---> Serveur " << _name << " version "  << _version << " created at " << std::ctime(&_creationTime) <<  "." << std::endl;
}

extern "C" void handle_sigint(int){
	if (g_server)
        g_server->stop();
}

void Server::stop() {
    _running = false;
}

Server::~Server()
{
	std::cout << "Port : " << _port << "  ---> Serveur off..." << std::endl;
}

std::string Server::getName()
{
	return _name;
}

std::string Server::getVersion()
{
	return _version;
}

std::string Server::getFormattedCreationTime() const {
    char buffer[20];
    std::tm* timeinfo = std::localtime(&_creationTime);
    if (!timeinfo) {
        return "Invalid date";
    }
    size_t result = std::strftime(buffer, sizeof(buffer), "%b %d %Y", timeinfo);
    if (result == 0) {
        return "Format error";
    }
    return std::string(buffer);
}

void Server::setupSocket()
{
	// creation du socket
	int opt = 1;
	_listenFd = socket(AF_INET, SOCK_STREAM, 0);
	if (setsockopt(_listenFd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) || _listenFd == -1)
		throw std::runtime_error("error : socket creation failed...");
	//creation de l'addresse et verif du port
	struct sockaddr_in	addr;
	int					port = _port;
	if (port < 1024 || _port > 65535)
		throw std::runtime_error("error : please choose port between < 1024 & > 65535");
	addr.sin_family = AF_INET;
	addr.sin_port = htons(_port);
	addr.sin_addr.s_addr = htonl(INADDR_ANY);
	// binding du _listenFd au port + IPV4
	if (bind(_listenFd,reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0)
		throw std::runtime_error("error : bind() failed");
	if (listen(_listenFd, SOMAXCONN) < 0)
		throw std::runtime_error("error : listen() failed");
	setNonBlocking(_listenFd);
	pollfd pfd;
	pfd.fd      = _listenFd;
	pfd.events  = POLLIN;
	pfd.revents = 0;
	_fds.push_back(pfd);
}

void Server::setNonBlocking(int fd)
{
	if (fcntl(fd, F_SETFL, O_NONBLOCK) < 0)
        throw std::runtime_error("error: fcntl(F_SETFL) failed");
}

void Server::run()
{
	std::signal(SIGINT, handle_sigint);
	setupSocket();

	while (_running)
	{
		int ready = poll(_fds.data(), _fds.size(), -1);
		if (ready < 0)
			throw std::runtime_error("error : poll() / timeout");
		for (size_t i = 0; i < _fds.size(); i++)
		{
			if (_fds[i].revents & POLLIN)
			{
				if (_fds[i].fd == _listenFd)
					mewClientFd();
				else
					handleClientData(_fds[i].fd );
			}
    		if (_fds[i].revents & POLLOUT)
				handleClientWrite(_fds[i].fd);
		}
	}
}

void Server::ending()
{
	close(_listenFd);
	// Fermer tous les clients encore ouverts
	for (std::map<int,Client>::iterator it = _clients.begin(); it != _clients.end(); ++it)
		close(it->first);
	std::cout << "Serveur arrêté proprement.\n";
}


const std::string& Client::getSendBuffer() const
{
	return _send_buffer;
}

void Server::handleClientWrite(int fd){
	Client& c = _clients.at(fd);
    const std::string& buf = c.getSendBuffer();

    // Si plus rien à envoyer, on retire POLLOUT et on sort
    if (buf.empty()) {
        disableWriteEvent(fd);
        return;
    }

    // Envoi d’un seul fragment
    if (c.flushSendBuffer() > 0) {
        if (!c.hasPendingSend())
            disableWriteEvent(fd);
    }
    else {
        // erreur ou socket fermé => on nettoie tout
        clientFdCleaner(fd, "fatal error... Client disconected");
    }
}


void Server::enableWriteEvent(int fd){
	for (size_t i = 0; i < _fds.size(); ++i) {
        if (_fds[i].fd == fd) {
            _fds[i].events |= POLLOUT;
            break;
        }
    }
}

void Server::disableWriteEvent(int fd){
	for (size_t i = 0; i < _fds.size(); ++i) {
		if (_fds[i].fd == fd) {
			_fds[i].events &= ~POLLOUT;
			break;
		}
	}
}

void Server::mewClientFd()
{
	struct sockaddr_in	addr;
	socklen_t len = sizeof(addr);

	int clientFd = accept(_listenFd, reinterpret_cast<sockaddr*>(&addr), &len);
	if (clientFd < 0){
		perror("accept");
		return;
	}
	setNonBlocking(clientFd);
	pollfd pfd;
	pfd.fd      = clientFd;
	pfd.events  = POLLIN;
	pfd.revents = 0;
	_fds.push_back(pfd);

	_clients[clientFd] = Client(clientFd, _password, this);

	// AFFICHAGE ----
	char* ipStr = inet_ntoa(addr.sin_addr);   // conversion IPv4 binaire → "x.y.z.w"
    unsigned short port = ntohs(addr.sin_port); // conversion big-endian → host order
    std::cout << "New client from " << ipStr
              << ":" << port
              << " (fd=" << clientFd << ")\n";
}


void Server::handleClientData(int fd)
{
    Client& c = _clients.at(fd);
    char buf[512];

    // 1 seule lecture après poll() :
    ssize_t n = recv(fd, buf, sizeof(buf), 0);

    if (n > 0)
    {
        // Traitement normal des données reçues
        if (!c.appendData(buf, n))
        {
            // Numeric 417 et reset du buffer en cas d’erreur d’input
            std::ostringstream oss;
            oss << 417;
            c.sendMessage(":" + _name + " " + oss.str() + " "
                          + (c.getNickname().empty() ? "*" : c.getNickname())
                          + " :Input error");
            c.clearBuffer();
            std::cerr << "Client input error; replying 417 and clearing buffer\n";
            return;
        }

        // Extraction et parsing des lignes
        std::vector<std::string> lines = c.extractMessages();
        try {
            for (size_t i = 0; i < lines.size(); ++i)
                c.parseLine(lines[i]);
        }
        catch (const Client::IRCException& e) {
            std::ostringstream oss;
            oss << e.getCode();
            std::string reply = ":" + _name + " "
                                + oss.str() + " "
                                + (c.getNickname().empty() ? "*" : c.getNickname())
                                + " :" + e.getMessage();
            c.sendMessage(reply);
            c.clearBuffer();
        }
    }
    else if (n == 0)
    {
        // Le client a fermé proprement la connexion
        clientFdCleaner(fd, "Connection closed");
    }
    else
    {
        // Toute erreur (y compris EAGAIN/EWOULDBLOCK) est considérée comme
        // fin de connexion ici, car poll() garantissait la disponibilité
        clientFdCleaner(fd, "Connection closed");
    }
}

void Server::clientFdCleaner(int fd, const std::string& quitMessage)
{
	std::map<int, Client>::iterator it = _clients.find(fd);
	if (it == _clients.end()) {
		return;
	}

	std::string prefix = it->second.getPrefix();
	std::string nickname = it->second.getNickname();
	std::set<Channel*> joined = it->second.getJoinedChannels();
	std::string quitMsg = ":" + prefix + " QUIT :" + quitMessage + "\r\n";

	for (std::set<Channel*>::iterator chIt = joined.begin(); chIt != joined.end(); ++chIt)
	{
		Channel* channel = *chIt;
		channel->broadcast(quitMsg, fd);

		channel->removeClientDirectly(fd);

		if (channel->getClientCount() == 0)
			_channels.erase(channel->getName());
	}

	std::vector<std::string>::iterator itN = std::find(_nicknames.begin(), _nicknames.end(), nickname);
	if (itN != _nicknames.end()) {
		_nicknames.erase(itN);
	}

	close(fd);
	_clients.erase(it);

	for (size_t i = 0; i < _fds.size(); i++)
	{
		if (_fds[i].fd == fd)
		{
			_fds.erase(_fds.begin() + i);
			break;
		}
	}
    std::cout << "Client " << fd << " has disconnected: " << quitMsg << std::endl;
}

Channel* Server::add_channel(const std::string& name, const std::string& topic, int admin_fd)
{
	if (_channels.find(name) != _channels.end())
	{
		std::cerr << "Channel " << name << " already exists." << std::endl;
		return &_channels.at(name);
    }

	_channels.insert(std::make_pair(name, Channel(name, topic, admin_fd, this)));
	std::cout << "Channel " << name << " created." << std::endl;
	return &_channels.at(name);
}

void Server::remove_channel(const std::string& name)
{
	if (_channels.find(name) == _channels.end())
	{
		std::cerr << "Channel " << name << " does not exist." << std::endl;
		return;
	}
	_channels.erase(name);
	std::cout << "Channel " << name << " removed." << std::endl;
}

Channel* Server::joinChannel(Client &client, const std::string& channel_name)
{
	if (_clients.find(client.getFd()) == _clients.end())
	{
		std::cerr << "Client with fd " << client.getFd() << " does not exist." << std::endl;
		return NULL;
	}

	if (_channels.find(channel_name) == _channels.end())
	{
		Channel* new_channel = add_channel(channel_name, "", client.getFd());
		if (new_channel && new_channel->addClient(&client))
		{
			std::cout << "Log: Client " << client.getFd() << " created and joined new channel " << channel_name << "." << std::endl;
			return new_channel;
		}
		return NULL;
	}

	Channel& channel = _channels.at(channel_name);

	if (channel.isInviteOnly() && !channel.isInvited(client.getNickname()))
	{
		std::cerr << "Client " << client.getFd() << " is not invited to channel " << channel_name << "." << std::endl;
		client.sendMessage(":" + _name + " 473 " + client.getNickname() + " " + channel_name + " :Cannot join channel (+i)\r\n");
		return NULL;
	}

	if (channel.isUserLimitEnabled() && channel.isUserLimitReached())
	{
		std::cerr << "Client " << client.getFd() << " cannot join channel " << channel_name << " - user limit reached." << std::endl;
		client.sendMessage(":" + _name + " 471 " + client.getNickname() + " " + channel_name + " :Cannot join channel (+l)\r\n");
		return NULL;
	}

	if (!channel.addClient(&client))
	{
		std::cerr << "Failed to add client to channel " << channel_name << "." << std::endl;
		client.sendMessage(":" + _name + " 403 " + client.getNickname() + " " + channel_name + " :No such channel\r\n");
		return NULL;
	}

	std::cout << "Log: Client " << client.getFd() << " joined existing channel " << channel_name << "." << std::endl;
	std::string prefix = client.getPrefix();
	channel.broadcast(":" + prefix + " JOIN :" + channel_name + "\r\n", client.getFd());
	return &channel;
}

bool Server::checkClientExists(const std::string& username) const
{
	for (std::map<int, Client>::const_iterator it = _clients.begin(); it != _clients.end(); ++it)
	{
		if (it->second.getNickname() == username)
		{
			return true;
		}
	}
	return false;
}

bool Server::checkChannelExists(const std::string& channel_name) const
{
	for (std::map<std::string, Channel>::const_iterator it = _channels.begin(); it != _channels.end(); ++it)
	{
		if (it->first == channel_name)
		{
			return true;
		}
	}
	return false;
}

Client* Server::getClientByName(const std::string& username) const
{
	for (std::map<int, Client>::const_iterator it = _clients.begin(); it != _clients.end(); ++it)
	{
		if (it->second.getNickname() == username)
		{
			return const_cast<Client*>(&it->second);
		}
	}
	return NULL;
}

Channel* Server::getChannelByName(const std::string& channel_name) const
{
	std::map<std::string, Channel>::const_iterator it = _channels.begin();
	while (it != _channels.end())
	{
		if (it->first == channel_name)
			return const_cast<Channel*>(&it->second);
		++it;
	}
	return NULL;
}

Channel* Server::joinBotToChannel(Client* bot, const std::string& channel_name)
{
    if (_channels.find(channel_name) == _channels.end())
        add_channel(channel_name);
    Channel& channel = _channels.at(channel_name);
    if (!channel.addClient(bot)) {
        std::cerr << "Bot could not join " << channel_name << std::endl;
        return NULL;
    }
    std::string prefix = ":" + bot->getNickname() + "!" + bot->getUsername() + "@" + bot->getHostname();
    channel.broadcast(prefix + " JOIN :" + channel_name + "\r\n", -1);
    return &channel;
}

bool Server::isNicknameTaken(const std::string& nick) const {
	for (size_t i = 0; i < _nicknames.size(); ++i) {
		if (_nicknames[i] == nick)
			return true;
	}
	return false;
}

void Server::registerNickname(std::string nickname) {
	_nicknames.push_back(nickname);
}
