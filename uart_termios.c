/* uart_termios.c -- open a serial port, send a line, print whatever comes back.
 */

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <termios.h>
#include <unistd.h>

static int fd = -1;
static struct termios saved_tio;
static int have_saved = 0;

static speed_t baud_const(int b) {
  switch (b) {
  case 9600:
    return B9600;
  case 19200:
    return B19200;
  case 38400:
    return B38400;
  case 57600:
    return B57600;
  case 115200:
    return B115200;
  case 230400:
    return B230400;
  }
  return 0;
}

static int configure(int fd, int baud) {
  speed_t s = baud_const(baud);
  if (!s) {
    fprintf(stderr, "baud %d not supported\n", baud);
    return -1;
  }

  struct termios t;
  if (tcgetattr(fd, &t) < 0) {
    perror("tcgetattr");
    return -1;
  }
  saved_tio = t;
  have_saved = 1;

  cfmakeraw(&t);
  t.c_cflag &= ~(CSIZE | PARENB | CSTOPB);
  t.c_cflag |= CS8 | CLOCAL | CREAD; /* 8N1, ignore modem ctrl */
#ifdef CRTSCTS
  t.c_cflag &= ~CRTSCTS;
#endif
  t.c_iflag &= ~(IXON | IXOFF | IXANY);
  t.c_cc[VMIN] = 0;
  t.c_cc[VTIME] = 0;

  cfsetispeed(&t, s);
  cfsetospeed(&t, s);
  tcflush(fd, TCIOFLUSH);
  if (tcsetattr(fd, TCSANOW, &t) < 0) {
    perror("tcsetattr");
    return -1;
  }
  return 0;
}

static void cleanup(void) {
  if (fd >= 0) {
    if (have_saved)
      tcsetattr(fd, TCSANOW, &saved_tio);
    close(fd);
    fd = -1;
  }
}

static void on_sigint(int s) {
  (void)s;
  cleanup();
  _exit(130);
}

int main(int argc, char **argv) {
  const char *dev = (argc > 1) ? argv[1] : "/dev/ttyUSB0";
  int baud = (argc > 2) ? atoi(argv[2]) : 115200;
  int timeout_ms = (argc > 3) ? atoi(argv[3]) : 2000;

  if (baud <= 0 || timeout_ms < 0) {
    fprintf(stderr, "usage: %s [device] [baud] [timeout_ms]\n", argv[0]);
    return 2;
  }

  fd = open(dev, O_RDWR | O_NOCTTY | O_NONBLOCK);
  if (fd < 0) {
    fprintf(stderr, "open %s: %s\n", dev, strerror(errno));
    return 1;
  }
  if (!isatty(fd)) {
    fprintf(stderr, "%s: not a serial device\n", dev);
    close(fd);
    return 1;
  }

  atexit(cleanup);
  signal(SIGINT, on_sigint);

  if (configure(fd, baud) < 0)
    return 1;

  const char *msg = "PING from uart-termios\r\n";
  size_t left = strlen(msg);
  while (left) {
    ssize_t n = write(fd, msg + strlen(msg) - left, left);
    if (n > 0) {
      left -= n;
      continue;
    }
    if (errno == EAGAIN || errno == EINTR) {
      usleep(2000);
      continue;
    }
    perror("write");
    return 1;
  }

  printf("listening on %s @ %d (timeout %d ms)\n", dev, baud, timeout_ms);

  struct pollfd p = {.fd = fd, .events = POLLIN};
  char buf[256];
  for (;;) {
    int r = poll(&p, 1, timeout_ms);
    if (r < 0) {
      if (errno == EINTR)
        continue;
      perror("poll");
      return 1;
    }
    if (r == 0) { /* idle for timeout_ms -- done */
      printf("(no more data)\n");
      return 0;
    }
    ssize_t n = read(fd, buf, sizeof buf);
    if (n > 0) {
      fwrite(buf, 1, n, stdout);
      fflush(stdout);
    } else if (n < 0 && errno != EAGAIN && errno != EINTR) {
      perror("read");
      return 1;
    }
  }
}
