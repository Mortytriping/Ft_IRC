#ifndef CLIENT_HPP
#define CLIENT_HPP

#include "IRC.hpp"

#define MAX_RECV_BUFFER 4096
#define MAX_SEND_BUFFER 8192

enum ClientState {
    NOT_AUTHENTICATED,
    PASS_RECEIVED,
    NICK_RECEIVED,
    AUTHENTICATED
};

class Server;
class Channel;

class Client {
public: 
    Client(int fd, const std::string& server_password, Server* server);
    Client();

	Client& operator=(const Client& other);
	Client(const Client& other);
    ~Client(){};

    bool appendData(const char* data, size_t len);
    void parseLine(const std::string& line);
    std::vector<std::string> extractMessages();

    bool allCharValid(const std::string& nickname);
    void handlePass(const std::string& password);
    void handleNick(const std::string& nickname);
    void handleUser(const std::string& user_infos);
	void handleJoin(const std::string& params);
	void handleTopic(const std::string& params);
	void handleInvite(const std::string& params);
	void handleKick(const std::string& params);
	void handleMode(const std::string& params);
	void handlePrivmsg(const std::string& params);

	const std::string& getSendBuffer() const;
	ssize_t flushSendBuffer();
	void consumeSendBuffer(std::size_t n);
	bool hasPendingSend() const;

    int getFd() const {return _fd;};
    const std::string& getNickname() const {return _nickname;};
    const std::string& getUsername() const {return _username;};
    const std::string& getRealname() const {return _realname;};
    const std::string& getHostname() const {return _hostname;};
    ClientState getState() const {return _state;};
    bool isAuthenticated() const {return _state == AUTHENTICATED;};
	std::string getPrefix() const {return _nickname + "!" + _username + "@" + _hostname;};
	const std::set<Channel*>& getJoinedChannels() const {return _joined_channels;};

    void sendMessage(const std::string& message);

    void updateLastActivity();
    bool isTimedOut(time_t time_out_sec) const;

    void clearBuffer();

	bool isInChannel(const std::string& channel_name) const;
	void removeChannel(const std::string& channel_name);
	void addJoinedChannel(Channel* channel);

    class IRCException : public std::exception {
        public:
            IRCException(int code, const std::string& msg) : _code(code), _message(msg) {}
            virtual ~IRCException() throw() {}
            int getCode() const { return _code; }
            const std::string& getMessage() const { return _message; }

        private:
            int _code;
            std::string _message;

    };
protected:


    int _fd;
    std::string _recv_buffer;
    std::string _send_buffer;

    std::string _server_password;

    ClientState _state;

    std::string _nickname;
    std::string _username;
    std::string _realname;
    std::string _hostname;
    bool _pass_ok;
    bool _nick_ok;
    bool _user_ok;

    time_t _last_activity;
    bool _is_registered;

    Server* _server;
    std::set<Channel*> _joined_channels;
};

#endif
