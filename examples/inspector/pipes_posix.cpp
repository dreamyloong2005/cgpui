#include "pipes_io.hpp"

#if !defined(_WIN32)
#include <cerrno>
#include <climits>
#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <sys/stat.h>
#include <unistd.h>

namespace inspector {
namespace {
bool endpoint(int fd, int access, struct stat& info) {
  const int flags = fcntl(fd, F_GETFL);
  return flags >= 0 && (flags & O_ACCMODE) == access &&
         fstat(fd, &info) == 0 && S_ISFIFO(info.st_mode);
}

bool configure(int fd) {
  const int flags = fcntl(fd, F_GETFL);
  return flags >= 0 && fcntl(fd, F_SETFD, FD_CLOEXEC) == 0 &&
         fcntl(fd, F_SETFL, flags | O_NONBLOCK) == 0;
}
} // namespace

bool PipeIO::open(std::uintptr_t input, std::uintptr_t output) {
  if (input > INT_MAX || output > INT_MAX) return false;
  const int in = static_cast<int>(input), out = static_cast<int>(output);
  struct stat a{}, b{};
  if (!endpoint(in, O_RDONLY, a) || !endpoint(out, O_WRONLY, b)) return false;
  if (a.st_ino && a.st_dev == b.st_dev && a.st_ino == b.st_ino) return false;
  if (!configure(in) || !configure(out)) return false;
#ifdef F_SETNOSIGPIPE
  if (fcntl(out, F_SETNOSIGPIPE, 1) < 0) return false;
#endif
  input_ = input;
  output_ = output;
  return true;
}

PipeIO::~PipeIO() {
  if (input_) ::close(static_cast<int>(input_));
  if (output_) ::close(static_cast<int>(output_));
}

int PipeIO::read(char* buffer, std::size_t capacity) const {
  const auto n = ::read(static_cast<int>(input_), buffer, capacity);
  if (n < 0 && (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK)) return 0;
  return n > 0 ? static_cast<int>(n) : n == 0 ? -1 : -2;
}

bool PipeIO::write(const void* data, std::size_t size, const std::atomic_bool& active) const {
  // Only this dedicated writer masks SIGPIPE; don't change the application's signal handlers.
  sigset_t signals{};
  sigemptyset(&signals);
  sigaddset(&signals, SIGPIPE);
  if (pthread_sigmask(SIG_BLOCK, &signals, nullptr) != 0) return false;
  pollfd sink{static_cast<int>(output_), POLLOUT, 0};
  auto* next = static_cast<const char*>(data);
  while (size && active) {
    const auto n = ::write(sink.fd, next, size);
    if (n > 0) {
      next += n;
      size -= static_cast<std::size_t>(n);
      continue;
    }
    if (n == 0) return false;
    if (errno == EINTR) continue;
    if (errno != EAGAIN && errno != EWOULDBLOCK) return false;
    if (::poll(&sink, 1, 10) < 0 && errno != EINTR) return false;
  }
  return !size;
}

} // namespace inspector
#endif
