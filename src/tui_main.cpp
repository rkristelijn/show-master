// show-master-tui — TUI client for show-master event stream
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <termios.h>
#include <unistd.h>

#include <csignal>
#include <cstring>
#include <string>

#include "tui/TuiClient.hpp"

static volatile bool running = true;
static void sig(int) { running = false; }

struct RawTerminal {
  termios orig{};
  void enable() {
    tcgetattr(STDIN_FILENO, &orig);
    termios raw = orig;
    raw.c_lflag &= ~(ICANON | ECHO);
    raw.c_cc[VMIN] = 0;
    raw.c_cc[VTIME] = 0;
    tcsetattr(STDIN_FILENO, TCSANOW, &raw);
  }
  ~RawTerminal() { tcsetattr(STDIN_FILENO, TCSANOW, &orig); }
};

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
  RawTerminal term;
  term.enable();

  show_master::TuiRenderer tui;
  std::string buf;
  char chunk[4096];
  int frame = 0;

  while (running) {
    fd_set fds;
    FD_ZERO(&fds);
    FD_SET(fd, &fds);
    FD_SET(STDIN_FILENO, &fds);
    int maxfd = fd > STDIN_FILENO ? fd : STDIN_FILENO;

    timeval tv{0, 10000};  // 10ms timeout
    int ready = select(maxfd + 1, &fds, nullptr, nullptr, &tv);
    if (ready < 0) break;

    // Keyboard input
    if (FD_ISSET(STDIN_FILENO, &fds)) {
      char c;
      if (read(STDIN_FILENO, &c, 1) == 1) {
        if (c == 'v' || c == 'V') tui.toggle_view();
      }
    }

    // Socket data
    if (FD_ISSET(fd, &fds)) {
      ssize_t n = recv(fd, chunk, sizeof(chunk) - 1, 0);
      if (n <= 0) break;
      chunk[n] = '\0';
      buf += chunk;

      size_t pos;
      while ((pos = buf.find('\n')) != std::string::npos) {
        std::string line = buf.substr(0, pos);
        buf.erase(0, pos + 1);
        if (!line.empty()) tui.parse_event(line);
      }
    }

    if (++frame % 3 == 0) tui.render();
  }

  printf("\033[?25h\n");  // show cursor
  close(fd);
  return 0;
}
