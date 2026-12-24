#include "relay_socket.h"
#include <arpa/inet.h>
#include <cerrno>
#include <csignal>
#include <cstdlib>
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>

static constexpr size_t MAX_LINE = 16 * 1024, MAX_OUT = 24 * 1024;

bool RelaySocket::open(const std::string &address) {
    close();
    const size_t colon = address.rfind(':');
    if (colon == std::string::npos) return false;
    struct sockaddr_in to = {};
    to.sin_family = AF_INET;
    to.sin_port = htons((uint16_t)atoi(address.c_str() + colon + 1));
    if (inet_pton(AF_INET, address.substr(0, colon).c_str(), &to.sin_addr) != 1) return false;
    fd_ = socket(AF_INET, SOCK_STREAM, 0);
    if (fd_ < 0) return false;
    fcntl(fd_, F_SETFL, fcntl(fd_, F_GETFL, 0) | O_NONBLOCK);
#ifndef ARDUINO
    fcntl(fd_, F_SETFD, FD_CLOEXEC);  // the simulator restarts by running itself again
#endif
    int on = 1;
    setsockopt(fd_, IPPROTO_TCP, TCP_NODELAY, &on, sizeof on);
#ifdef SO_NOSIGPIPE
    setsockopt(fd_, SOL_SOCKET, SO_NOSIGPIPE, &on, sizeof on);
#endif
    if (connect(fd_, (struct sockaddr *)&to, sizeof to) == 0) connected_ = true;
    else if (errno != EINPROGRESS) { close(); return false; }
    return true;
}

void RelaySocket::close() {
    if (fd_ >= 0) ::close(fd_);
    fd_ = -1;
    connected_ = failed_ = false;
    out_.clear();
    in_.clear();
}

Poll RelaySocket::status() {
    if (fd_ < 0 || failed_) return Poll::Failed;
    if (connected_) return Poll::Ok;
    fd_set writable;
    FD_ZERO(&writable);
    FD_SET(fd_, &writable);
    struct timeval none = {0, 0};
    if (select(fd_ + 1, nullptr, &writable, nullptr, &none) <= 0) return Poll::Pending;
    int error = 0;
    socklen_t size = sizeof error;
    getsockopt(fd_, SOL_SOCKET, SO_ERROR, &error, &size);
    if (error) { failed_ = true; return Poll::Failed; }
    connected_ = true;
    return Poll::Ok;
}

// Moves whatever can move right now.
void RelaySocket::pump() {
    if (status() != Poll::Ok) return;
    while (!out_.empty()) {
        const ssize_t n = ::send(fd_, out_.data(), out_.size(), 0);
        if (n > 0) { out_.erase(0, (size_t)n); continue; }
        if (n < 0 && errno != EAGAIN && errno != EWOULDBLOCK) failed_ = true;
        break;
    }
    char part[1024];
    while (!failed_ && in_.size() <= MAX_LINE) {
        const ssize_t n = recv(fd_, part, sizeof part, 0);
        if (n > 0) { in_.append(part, (size_t)n); continue; }
        if (n == 0 || (errno != EAGAIN && errno != EWOULDBLOCK)) failed_ = true;
        break;
    }
}

bool RelaySocket::send(const std::string &line) {
    if (status() != Poll::Ok || out_.size() + line.size() > MAX_OUT) return false;
    out_ += line;
    out_ += '\n';
    pump();
    return !failed_;
}

bool RelaySocket::receive(std::string &line) {
    pump();
    const size_t end = in_.find('\n');
    if (end == std::string::npos) {
        if (in_.size() > MAX_LINE) failed_ = true;  // not our relay
        return false;
    }
    line = in_.substr(0, end);
    in_.erase(0, end + 1);
    return true;
}
