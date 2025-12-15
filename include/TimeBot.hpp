#ifndef TIMEBOT_HPP
#define TIMEBOT_HPP

#include "IRC.hpp"

class Client;

class TimeBot : public Client {
public:
    TimeBot(const std::string& server_password, Server* server);
    ~TimeBot() {};

    void setTargetChannel(Channel* channel);
    void checkTimeAnnouncement();
private:
    TimeBot(const TimeBot& other);
    TimeBot& operator=(const TimeBot& other) {
        (void)other;
        return (*this);
    }

    void announceTime();

    Channel* _targetChannel;
    time_t _lastAnnouncement;

};


#endif