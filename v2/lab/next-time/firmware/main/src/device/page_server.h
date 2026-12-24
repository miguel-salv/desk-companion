// A very small web server for the setup page. Never waits for a phone.
// Shared by the board and the simulator. Like RelaySocket, it uses plain sockets.
#pragma once
#include <string>
#include "../core/platform.h"

class PageServer {
public:
    // Only answers on this address, so the page can't be opened from the home
    // Wi-Fi. An empty ip answers on all of them.
    bool start(const std::string &ip, int port);
    void stop();
    bool running() const { return listener_ >= 0; }

    // Call often. Gives one request at a time. Reply before asking for another.
    bool request(WebRequest &out, int64_t now);
    void reply(const WebReply &r);

private:
    struct Visitor {
        int fd = -1;
        enum { Reading, Asking, Sending, Leaving } stage = Reading;
        int64_t since = 0;
        std::string in, out;
        const uint8_t *file = nullptr;
        size_t file_size = 0, sent = 0;
    };
    static constexpr int MOST = 5;

    void welcome(int64_t now);
    void serve(Visitor &v, int64_t now);
    void close(Visitor &v);
    static int parse(const std::string &in, WebRequest &out);  // 0: more to come, 1: ready, -1: bad

    int listener_ = -1;
    Visitor visitors_[MOST];
    Visitor *asking_ = nullptr;
};
