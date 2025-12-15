#define IRC_HPP

/* FUNCTIONS INCLUDES */
#include <iostream>
#include <iomanip>
#include <ctime>
#include <algorithm>
#include <cctype>
#include <string>
#include <cstring>
#include <vector>
#include <poll.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <fcntl.h>
#include <unistd.h>
#include <sstream>
#include <errno.h>
#include <arpa/inet.h>
#include <map>
#include <cstdio>
#include <set>
#include <csignal>

extern "C" void handle_sigint(int);

/* CLASSES INCLUDES */
#include "Channel.hpp"
#include "Client.hpp"
#include "Server.hpp"

#endif
