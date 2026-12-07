#include "common.h"

#include <errno.h>
#include <sys/socket.h>
#include <unistd.h>

uint64_t MultModulo(uint64_t a, uint64_t b, uint64_t mod) {
  return (uint64_t)(((__int128)a * b) % mod);
}

void SplitRange(uint64_t begin, uint64_t end, uint32_t parts, uint32_t index,
                uint64_t *out_begin, uint64_t *out_end) {
  if (parts == 0) {
    *out_begin = begin;
    *out_end = end;
    return;
  }

  if (end < begin) {
    *out_begin = begin;
    *out_end = end;
    return;
  }

  uint64_t total = end - begin + 1;
  uint64_t chunk = total / parts;
  uint64_t rem = total % parts;
  uint64_t offset =
      (uint64_t)index * chunk + ((uint64_t)index < rem ? (uint64_t)index : rem);
  uint64_t size = chunk + ((uint64_t)index < rem ? 1 : 0);

  *out_begin = begin + offset;
  if (size == 0) {
    *out_end = *out_begin - 1;
  } else {
    *out_end = *out_begin + size - 1;
  }
}

int send_all(int fd, const void *buf, size_t len) {
  const char *p = (const char *)buf;
  size_t sent = 0;

  while (sent < len) {
    ssize_t n = send(fd, p + sent, len - sent, 0);
    if (n < 0) {
      if (errno == EINTR) continue;
      return -1;
    }
    if (n == 0) return -1;
    sent += (size_t)n;
  }

  return 0;
}

int recv_all(int fd, void *buf, size_t len) {
  char *p = (char *)buf;
  size_t got = 0;

  while (got < len) {
    ssize_t n = recv(fd, p + got, len - got, 0);
    if (n < 0) {
      if (errno == EINTR) continue;
      return -1;
    }
    if (n == 0) return -1;
    got += (size_t)n;
  }

  return 0;
}

int recv_exact(int fd, void *buf, size_t len) {
  char *p = (char *)buf;
  size_t got = 0;

  while (got < len) {
    ssize_t n = recv(fd, p + got, len - got, 0);
    if (n < 0) {
      if (errno == EINTR) continue;
      return -1;
    }
    if (n == 0) return got == 0 ? 0 : -1;
    got += (size_t)n;
  }

  return 1;
}