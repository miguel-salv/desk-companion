#include "page_server.h"
#include <arpa/inet.h>
#include <cctype>
#include <cerrno>
#include <cstdlib>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

static constexpr size_t MAX_REQUEST = 8 * 1024;
static constexpr int64_t READ_MS = 6000, SEND_MS = 15000, LEAVE_MS = 1000;

static void prepare(int fd) {
    fcntl(fd, F_SETFL, fcntl(fd, F_GETFL, 0) | O_NONBLOCK);
#ifndef ARDUINO
    fcntl(fd, F_SETFD, FD_CLOEXEC);  // the simulator restarts by running itself again
#endif
#ifdef SO_NOSIGPIPE
    int on = 1;
    setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &on, sizeof on);
#endif
}

bool PageServer::start(const std::string &ip, int port) {
    stop();
    struct sockaddr_in at = {};
    at.sin_family = AF_INET;
    at.sin_port = htons((uint16_t)port);
    at.sin_addr.s_addr = htonl(INADDR_ANY);
    if (!ip.empty() && inet_pton(AF_INET, ip.c_str(), &at.sin_addr) != 1) return false;
    listener_ = socket(AF_INET, SOCK_STREAM, 0);
    if (listener_ < 0) return false;
    int on = 1;
    setsockopt(listener_, SOL_SOCKET, SO_REUSEADDR, &on, sizeof on);
    prepare(listener_);
    if (bind(listener_, (struct sockaddr *)&at, sizeof at) == 0 && listen(listener_, 8) == 0) return true;
    stop();
    return false;
}

void PageServer::stop() {
    for (Visitor &v : visitors_) close(v);
    if (listener_ >= 0) ::close(listener_);
    listener_ = -1;
}

void PageServer::close(Visitor &v) {
    if (asking_ == &v) asking_ = nullptr;
    if (v.fd >= 0) ::close(v.fd);
    v = Visitor();
}

void PageServer::welcome(int64_t now) {
    for (int i = 0; i < MOST; i++) {
        Visitor *seat = nullptr, *quiet = nullptr;
        for (Visitor &v : visitors_) {
            if (v.fd < 0) seat = &v;
            else if (v.stage == Visitor::Leaving || (v.stage == Visitor::Reading && v.in.empty()))
                if (!quiet || v.since < quiet->since) quiet = &v;
        }
        // Phones open spare connections and say nothing. Those give way.
        if (!seat && !quiet) return;
        const int fd = accept(listener_, nullptr, nullptr);
        if (fd < 0) return;
        if (!seat) { close(*quiet); seat = quiet; }
        prepare(fd);
        seat->fd = fd;
        seat->since = now;
    }
}

int PageServer::parse(const std::string &in, WebRequest &out) {
    const size_t end = in.find("\r\n\r\n");
    if (end == std::string::npos) return in.size() > MAX_REQUEST / 2 ? -1 : 0;
    const size_t line = in.find("\r\n"), a = in.find(' '), b = in.find(' ', a + 1);
    if (a == std::string::npos || b == std::string::npos || b > line) return -1;
    out = {};
    out.method = in.substr(0, a);
    out.path = in.substr(a + 1, b - a - 1);
    out.path = out.path.substr(0, out.path.find('?'));
    size_t length = 0;
    for (size_t at = line + 2; at < end + 2;) {
        const size_t stop = in.find("\r\n", at), colon = in.find(':', at);
        if (colon != std::string::npos && colon < stop) {
            std::string name = in.substr(at, colon - at);
            for (char &c : name) c = (char)tolower((unsigned char)c);
            size_t from = colon + 1;
            while (from < stop && in[from] == ' ') from++;
            const std::string value = in.substr(from, stop - from);
            if (name == "host") out.host = value;
            else if (name == "x-setup") out.ours = true;
            else if (name == "transfer-encoding") return -1;
            else if (name == "content-length") {
                if (value.empty() || value.size() > 6 || value.find_first_not_of("0123456789") != std::string::npos) return -1;
                length = (size_t)atoi(value.c_str());
            }
        }
        at = stop + 2;
    }
    if (length > MAX_REQUEST / 2) return -1;
    if (in.size() < end + 4 + length) return 0;
    out.body = in.substr(end + 4, length);
    return 1;
}

// Moves whatever can move right now.
void PageServer::serve(Visitor &v, int64_t now) {
    const int64_t waited = now - v.since;
    char part[1024];
    if (v.stage == Visitor::Reading) {
        while (v.in.size() < MAX_REQUEST) {
            const ssize_t n = recv(v.fd, part, sizeof part, 0);
            if (n > 0) { v.in.append(part, (size_t)n); continue; }
            if (n == 0 || (errno != EAGAIN && errno != EWOULDBLOCK) || waited > READ_MS) return close(v);
            break;
        }
    } else if (v.stage == Visitor::Sending) {
        const size_t total = v.out.size() + v.file_size;
        while (v.sent < total) {
            const bool head = v.sent < v.out.size();
            const size_t at = head ? v.sent : v.sent - v.out.size();
            const ssize_t n = head ? send(v.fd, v.out.data() + at, v.out.size() - at, 0)
                                   : send(v.fd, v.file + at, v.file_size - at, 0);
            if (n > 0) { v.sent += (size_t)n; continue; }
            if ((n < 0 && errno != EAGAIN && errno != EWOULDBLOCK) || waited > SEND_MS) return close(v);
            return;
        }
        shutdown(v.fd, SHUT_WR);
        v.stage = Visitor::Leaving;  // let the phone hang up first, or it may miss the end
        v.since = now;
    } else if (v.stage == Visitor::Leaving) {
        ssize_t n;
        while ((n = recv(v.fd, part, sizeof part, 0)) > 0) {}
        if (n == 0 || (errno != EAGAIN && errno != EWOULDBLOCK) || waited > LEAVE_MS) close(v);
    }
}

bool PageServer::request(WebRequest &out, int64_t now) {
    if (listener_ < 0 || asking_) return false;
    welcome(now);
    for (Visitor &v : visitors_) if (v.fd >= 0) serve(v, now);
    for (Visitor &v : visitors_) {
        if (v.fd < 0 || v.stage != Visitor::Reading) continue;
        const int result = parse(v.in, out);
        if (result < 0) close(v);
        if (result <= 0) continue;
        v.stage = Visitor::Asking;
        v.since = now;
        asking_ = &v;
        return true;
    }
    return false;
}

void PageServer::reply(const WebReply &r) {
    if (!asking_) return;
    Visitor &v = *asking_;
    asking_ = nullptr;
    const char *word = r.status == 200 ? "OK" : r.status == 302 ? "Found" : "Not Found";
    v.file = r.file;
    v.file_size = r.file ? r.file_size : 0;
    v.out = "HTTP/1.1 " + std::to_string(r.status) + " " + word + "\r\nConnection: close\r\nCache-Control: no-store\r\n" +
            "X-Content-Type-Options: nosniff\r\nX-Frame-Options: DENY\r\nContent-Type: " + r.type +
            "\r\nContent-Length: " + std::to_string(r.file ? r.file_size : r.body.size()) + "\r\n" +
            (r.file ? "Content-Encoding: gzip\r\n" : "") + (r.location.empty() ? "" : "Location: " + r.location + "\r\n") + "\r\n";
    if (!r.file) v.out += r.body;
    v.in.clear();
    v.stage = Visitor::Sending;
}
