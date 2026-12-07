#include <getopt.h>
#include <netinet/in.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "common.h"

struct FactorialArgs {
  uint64_t begin;
  uint64_t end;
  uint64_t mod;
  uint32_t id;
  uint32_t pnum;
};

uint64_t Factorial(const struct FactorialArgs *args) {
  uint64_t ans = 1 % args->mod;
  if (args->begin > args->end) return ans;

  uint64_t total = args->end - args->begin + 1;
  if ((uint64_t)args->id >= total) return ans;

  uint64_t count = (total - args->id + args->pnum - 1) / args->pnum;
  uint64_t val = args->begin + args->id;

  for (uint64_t n = 0; n < count; n++) {
    ans = MultModulo(ans, val % args->mod, args->mod);
    val += args->pnum;
  }
  return ans;
}

void *ThreadFactorial(void *args) {
  struct FactorialArgs *fargs = (struct FactorialArgs *)args;
  uint64_t *result = malloc(sizeof(uint64_t));
  if (!result) return NULL;
  *result = Factorial(fargs);
  return result;
}

int main(int argc, char **argv) {
  int tnum = -1;
  int port = -1;

  while (true) {
    static struct option options[] = {{"port", required_argument, 0, 0},
                                      {"tnum", required_argument, 0, 0},
                                      {0, 0, 0, 0}};
    int option_index = 0;
    int c = getopt_long(argc, argv, "", options, &option_index);
    if (c == -1) break;

    switch (c) {
    case 0: {
      switch (option_index) {
      case 0: port = atoi(optarg); break;
      case 1: tnum = atoi(optarg); break;
      default: printf("Index %d is out of options\n", option_index);
      }
    } break;
    case '?': printf("Unknown argument\n"); break;
    default: fprintf(stderr, "getopt returned character code 0%o?\n", c);
    }
  }

  if (port <= 0 || port > 65535 || tnum <= 0) {
    fprintf(stderr, "Using: %s --port 20001 --tnum 4\n", argv[0]);
    return 1;
  }

  int server_fd = socket(AF_INET, SOCK_STREAM, 0);
  if (server_fd < 0) {
    fprintf(stderr, "Can not create server socket!\n");
    return 1;
  }

  struct sockaddr_in server;
  memset(&server, 0, sizeof(server));
  server.sin_family = AF_INET;
  server.sin_port = htons((uint16_t)port);
  server.sin_addr.s_addr = htonl(INADDR_ANY);

  int opt_val = 1;
  setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt_val, sizeof(opt_val));

  if (bind(server_fd, (struct sockaddr *)&server, sizeof(server)) < 0) {
    fprintf(stderr, "Can not bind to socket!\n"); close(server_fd); return 1;
  }

  if (listen(server_fd, 128) < 0) {
    fprintf(stderr, "Could not listen on socket\n"); close(server_fd); return 1;
  }

  printf("Server listening at %d\n", port);

  while (true) {
    struct sockaddr_in client;
    socklen_t client_len = sizeof(client);
    int client_fd = accept(server_fd, (struct sockaddr *)&client, &client_len);

    if (client_fd < 0) {
      fprintf(stderr, "Could not establish new connection\n");
      continue;
    }

    while (true) {
      char from_client[sizeof(uint64_t) * 3];
      int r = recv_exact(client_fd, from_client, sizeof(from_client));

      if (r == 0) break;
      if (r < 0) {
        fprintf(stderr, "Client read failed\n"); break;
      }

      uint64_t begin = 0, end = 0, mod = 0;
      memcpy(&begin, from_client, sizeof(uint64_t));
      memcpy(&end, from_client + sizeof(uint64_t), sizeof(uint64_t));
      memcpy(&mod, from_client + 2 * sizeof(uint64_t), sizeof(uint64_t));

      if (mod == 0) {
        fprintf(stderr, "mod must be greater than 0\n"); break;
      }

      printf("Receive: %llu %llu %llu\n", (unsigned long long)begin, (unsigned long long)end, (unsigned long long)mod);

      pthread_t *threads = malloc(sizeof(pthread_t) * (size_t)tnum);
      struct FactorialArgs *args = malloc(sizeof(struct FactorialArgs) * (size_t)tnum);

      if (!threads || !args) {
        fprintf(stderr, "Memory allocation failed\n");
        free(threads); free(args); break;
      }

      for (int i = 0; i < tnum; i++) {
        args[i].begin = begin;
        args[i].end = end;
        args[i].mod = mod;
        args[i].id = (uint32_t)i;
        args[i].pnum = (uint32_t)tnum;

        if (pthread_create(&threads[i], NULL, ThreadFactorial, (void *)&args[i])) {
          printf("Error: pthread_create failed!\n");
          free(threads); free(args); close(client_fd); close(server_fd); return 1;
        }
      }

      uint64_t total = 1 % mod;
      bool ok = true;

      for (int i = 0; i < tnum; i++) {
        void *thread_result = NULL;
        pthread_join(threads[i], &thread_result);

        if (!thread_result) { ok = false; continue; }

        uint64_t result = *(uint64_t *)thread_result;
        free(thread_result);
        total = MultModulo(total, result, mod);
      }

      free(threads);
      free(args);

      if (!ok) {
        fprintf(stderr, "Thread failed\n"); break;
      }

      printf("Total: %llu\n", (unsigned long long)total);

      if (send_all(client_fd, &total, sizeof(total)) < 0) {
        fprintf(stderr, "Can't send data to client\n"); break;
      }
    }

    shutdown(client_fd, SHUT_RDWR);
    close(client_fd);
  }

  close(server_fd);
  return 0;
}