#ifndef CHANNEL_HPP
# define CHANNEL_HPP

# include "IRC.hpp"

enum ChannelMode {
	TOPIC_ENABLED,
	PASSWORD_ENABLED,
	USER_LIMIT_ENABLED,
	INVITE_ONLY,
};

class Client;
class Server;

class Channel {

	private:
		std::string 				_name;

		bool						_topic_enabled;
		std::string 				_topic;

		bool						_password_enabled;
		std::string					_password;

		bool						_user_limit_enabled;
		int							_user_limit;

		bool						_invite_only;
		std::set<int>				_invited;

		std::map<int, Client*>		_operators;
		std::map<int, Client*>		_clients;

		Server*						_server;

	public:
		Channel(const std::string& name, const std::string& topic = "", int admin_fd = -1, Server* server = NULL);
		~Channel();

		std::string getNicksList() const;

		Channel(const Channel& other);
		Channel& operator=(const Channel& other);

		bool	addClient(Client* client);
		void	removeClient(int fd);
		void	removeClientDirectly(int fd);
		void	kickClient(Client &source, const std::string &target, const std::string& reason);
		bool	isClientInChannel(std::string) const;
		const std::map<int, Client*>& getClients() const {return _clients;};
		size_t	getClientCount() const;

		void 	addOperator(Client* client);
		void	removeOperator(Client* client);
		bool	isOperator(int fd) const;

		void	setMode(int mode, bool enable);

		void	setPassword(const std::string& password);
		bool	isPasswordEnabled() const;
		const std::string& getPassword() const;

		void	setUserLimit(int limit);
		int		getUserLimit() const;
		bool	isUserLimitReached() const;
		bool	isUserLimitEnabled() const;

		void	setTopic(Client &source, const std::string& topic);
		bool	isTopicEnabled() const;
		const 	std::string& getTopic() const;

		void 	inviteClient(Client &source, const std::string& target);
		bool	isInviteOnly() const;
		bool	isInvited(const std::string& target) const;

		const std::string& getName() const;

		void broadcast(const std::string& message, int except_fd = -1) const;

};


#endif
