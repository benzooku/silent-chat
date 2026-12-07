#pragma once

#include <boost/asio.hpp>
#include <array>
#include <cstdint>
#include <cstring>
#include <ctime>
#include <functional>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#define MAX_CONNECTIONS 20
#define DEFAULT_PORT 48932
#define MAX_MESSAGE_SIZE 1024

// NATs drop UDP mappings after 30s to a few minutes of silence, so the
// keepalive has to stay well under that to hold the hole open.
#define PING_INTERVAL_SECONDS 5

enum MessageType {
    eText,
    eLongText,
    eFile,
    eStatus
};

enum SessionType {
    eRequest,
    eAccept,
    eReject,
    eOngoing,
    eDisabled
};
