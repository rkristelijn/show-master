// EventServer — streams JSON events over a Unix domain socket
#pragma once
#include <algorithm>
#include <cstring>
#include <string>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#include <fcntl.h>
#include <vector>

namespace show_master {

class EventServer {
 public:
  static constexpr const char* SOCK_PATH = "/tmp/show-master.sock";

  bool start() {
    unlink(SOCK_PATH);
    fd_ = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd_ < 0) return false;

    sockaddr_un addr{};
    addr.sun_family = AF_UNIX;
    std::strncpy(addr.sun_path, SOCK_PATH, sizeof(addr.sun_path) - 1);

    if (bind(fd_, (sockaddr*)&addr, sizeof(addr)) < 0) { close(fd_); fd_ = -1; return false; }
    if (listen(fd_, 4) < 0) { close(fd_); fd_ = -1; return false; }

    // Non-blocking accept
    fcntl(fd_, F_SETFL, O_NONBLOCK);
    return true;
  }

  void stop() {
    for (int c : clients_) close(c);
    clients_.clear();
    if (fd_ >= 0) { close(fd_); fd_ = -1; }
    unlink(SOCK_PATH);
  }

  ~EventServer() { stop(); }

  /** @brief Accept new clients (non-blocking), call from main loop */
  void poll_accept() {
    if (fd_ < 0) return;
    int c = accept(fd_, nullptr, nullptr);
    while (c >= 0) {
      fcntl(c, F_SETFL, O_NONBLOCK);
      int flag = 1;
      setsockopt(c, SOL_SOCKET, SO_NOSIGPIPE, &flag, sizeof(flag));
      clients_.push_back(c);
      c = accept(fd_, nullptr, nullptr);
    }
  }

  /** @brief Send a JSON event to all connected clients */
  void emit(const std::string& json) {
    std::string msg = json + "\n";
    auto it = clients_.begin();
    while (it != clients_.end()) {
      ssize_t n = send(*it, msg.data(), msg.size(), 0);
      if (n < 0) { close(*it); it = clients_.erase(it); }
      else ++it;
    }
  }

  bool has_clients() const { return !clients_.empty(); }

 private:
  int fd_ = -1;
  std::vector<int> clients_;
};

}  // namespace show_master
