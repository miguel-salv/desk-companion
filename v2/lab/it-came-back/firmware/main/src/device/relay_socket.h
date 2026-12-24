// The connection to the relay. Plain sockets, which the ESP32 and the Mac both
// have, so the simulator runs the same code as the board. Never blocks.
#pragma once
#include <string>
#include "../core/platform.h"

class RelaySocket {
public:
    ~RelaySocket() { close(); }
    bool open(const std::string &address);  // "192.168.1.5:7707". Numbers only, as looking up a name can block
    Poll status();
    bool send(const std::string &line);
    bool receive(std::string &line);
    void close();

private:
    void pump();
    int fd_ = -1;
    bool connected_ = false, failed_ = false;
    std::string out_, in_;
};
