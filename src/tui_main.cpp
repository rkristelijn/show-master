// show-master-tui — TUI client for show-master event stream
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include <csignal>
#include <cstring>
#include <string>
#include <thread>

#include "tui/TuiClient.hpp"

static volatile bool running = true;
static void sig(int) { running = false; }

int main() {
  signal(SIGINT, sig);

  int fd = socket(AF_UNIX, SOCK_STREAM, 0);
  if (fd < 0) {
    perror("socket");
    return 1;
  }

  sockaddr_un addr{};
  addr.sun_family = AF_UNIX;
  std::strncpy(addr.sun_path, "/tmp/show-master.sock", sizeof(addr.sun_path) - 1);

  if (connect(fd, (sockaddr*)&addr, sizeof(addr)) < 0) {
    perror("connect — is show-master running?");
    close(fd);
    return 1;
  }

  printf("\033[?25l");  // hide cursor

  show_master::TuiRenderer tui;
  std::string buf;
  char chunk[4096];
  int frame = 0;

  while (running) {
    ssize_t n = recv(fd, chunk, sizeof(chunk) - 1, 0);
    if (n <= 0) break;
    chunk[n] = '\0';
    buf += chunk;

    // Process complete lines
    size_t pos;
    while ((pos = buf.find('\n')) != std::string::npos) {
      std::string line = buf.substr(0, pos);
      buf.erase(0, pos + 1);
      if (!line.empty()) tui.parse_event(line);
    }

    // Render at ~30fps (every 3rd event since server sends at ~100Hz)
    if (++frame % 3 == 0) tui.render();
  }

  printf("\033[?25h\n");  // show cursor
  close(fd);
  return 0;
}
