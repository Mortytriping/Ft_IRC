#include "./include/IRC.hpp"
#include "./include/TimeBot.hpp"

int main(int argc, char **argv) {
    if (argc != 3) {
        std::cerr << "Invalid arguments, expected: \"./ircserv <port> <password>\"" << std::endl;
        std::cerr << "Port should be between 1024-65535 (recommended: 6665-6669 or 6697)" << std::endl;
        return 1;
    }

    int port = atoi(argv[1]);
    if (port < 1024 || port > 65535) {
        std::cerr << "Error: Port must be between 1024 and 65535" << std::endl;
        return 1;
    }

    std::string password = argv[2];
    Server IRC(port, password);
	TimeBot* bot = new TimeBot(password, &IRC);
	
	// Channel* chan = IRC.joinBotToChannel(bot, "#general");
	// bot->setTargetChannel(chan);
	// IRC.setBot(bot);
	try {
		IRC.run();
		delete bot;
	}
    catch (std::exception& e){
		std::runtime_error(e.what());
		IRC.ending();
		delete bot;
	}
    return 0;
}