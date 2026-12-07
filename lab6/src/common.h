#ifndef LAB6_COMMON_H
#define LAB6_COMMON_H

#include <stddef.h>
#include <stdint.h>

uint64_t MultModulo(uint64_t a, uint64_t b, uint64_t mod);

void SplitRange(uint64_t begin, uint64_t end, uint32_t parts, uint32_t index,
                uint64_t *out_begin, uint64_t *out_end);

int send_all(int fd, const void *buf, size_t len);
int recv_all(int fd, void *buf, size_t len);
int recv_exact(int fd, void *buf, size_t len);

#endif