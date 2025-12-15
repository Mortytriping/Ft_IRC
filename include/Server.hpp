#ifndef SERVER_HPP
#define SERVER_HPP

#include "IRC.hpp"

class Client;
class Channel;
class TimeBot;

class Server {

	public:

		Server(int port, std::string password);
		~Server();
		std::string getVersion();
		std::string getName();
		std::string getFormattedCreationTime() const;
		void run();

		void handleClientWrite(int fd);
		void enableWriteEvent(int fd);
		void disableWriteEvent(int fd);

		Channel* joinChannel(Client &client, const std::string& channel_name);
		void setBot(TimeBot* bot) {
			_bot = bot;
		};

		Channel* joinBotToChannel(Client* bot, const std::string& channel_name);

		bool isNicknameTaken(const std::string& nick) const;
		void registerNickname(std::string nickname);

		bool checkClientExists(const std::string& username) const;
		bool checkChannelExists(const std::string& channel_name) const;
		Client* getClientByName(const std::string& username) const;
		Channel* getChannelByName(const std::string& channel_name) const;
		Channel* add_channel(const std::string& name, const std::string& topic = "", int admin_fd = -1);

		void clientFdCleaner(int fd, const std::string& quitMessage);
		void stop();
		void ending();
	private:

		bool _running;

		void handleClientData(int fd);
		void mewClientFd();
		void setupSocket();
  		void setNonBlocking(int fd);

		TimeBot* _bot;

		void remove_channel(const std::string& name);

		const time_t 						_creationTime;
		const std::string					_version;
		const std::string					_name;
		const int 							_port;
		const std::string 					_password;

		int									_listenFd;
		std::vector<pollfd>					_fds;
		std::map<int, Client>				_clients;
		std::map<std::string, Channel>		_channels;

		std::vector<std::string> _nicknames;

};

#endif // SERVER_HPP
