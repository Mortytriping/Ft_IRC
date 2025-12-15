#include "../include/TimeBot.hpp"
#include "../include/Client.hpp"

TimeBot::TimeBot(const std::string& server_password, Server* server) 
    : Client(-2, server_password, server), _lastAnnouncement(0) {
    
    _nickname = "TimeBot";
    _username = "timebot";
    _realname = "Automatic Time Bot";
    
    _pass_ok = true;
    _nick_ok = true;
    _user_ok = true;
    _is_registered = true;
    _state = AUTHENTICATED;
    
    _targetChannel = NULL;
}

void TimeBot::checkTimeAnnouncement() {
    time_t now = time(NULL);

    if (now - _lastAnnouncement >= 60) {
        announceTime();
        _lastAnnouncement = now;
    }
}

void TimeBot::announceTime() {
    if (_targetChannel) {
        char buffer[50];
        time_t now = time(NULL);
        struct tm* timeInfos = localtime(&now);
        strftime(buffer, sizeof(buffer), "%H:%M", timeInfos);

        std::string timeStr = buffer;
        std::string ircMessage = ":" + _nickname + " PRIVMSG " + _targetChannel->getName() + " :The current time is " + timeStr + "\r\n";
        _targetChannel->broadcast(ircMessage, -1);
    }
}

void TimeBot::setTargetChannel(Channel* channel) {
    _targetChannel = channel;
}