#include <arpa/inet.h>
#include <errno.h>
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

struct Server {
  char ip[255];
  int port;
};

struct ClientTask {
  struct Server server;
  uint64_t begin;
  uint64_t end;
  uint64_t mod;
  uint64_t result;
  int ok;
};

bool ConvertStringToUI64(const char *str, uint64_t *val) {
  char *end = NULL;
  errno = 0;
  unsigned long long i = strtoull(str, &end, 10);

  if (errno == ERANGE) {
    fprintf(stderr, "Out of uint64_t range: %s\n", str);
    return false;
  }

  if (errno != 0 || end == str || *end != '\0')
    return false;

  *val = (uint64_t)i;
  return true;
}

static void *ClientThread(void *arg) {
  struct ClientTask *task = (struct ClientTask *)arg;
  task->ok = 0;

  int sck = socket(AF_INET, SOCK_STREAM, 0);
  if (sck < 0) {
    fprintf(stderr, "Socket creation failed!\n");
    return NULL;
  }

  struct sockaddr_in server;
  memset(&server, 0, sizeof(server));
  server.sin_family = AF_INET;
  server.sin_port = htons((uint16_t)task->server.port);

  if (inet_pton(AF_INET, task->server.ip, &server.sin_addr) != 1) {
    fprintf(stderr, "Invalid server address: %s\n", task->server.ip);
    close(sck);
    return NULL;
  }

  if (connect(sck, (struct sockaddr *)&server, sizeof(server)) < 0) {
    fprintf(stderr, "Connection failed to %s:%d\n", task->server.ip, task->server.port);
    close(sck);
    return NULL;
  }

  char request[sizeof(uint64_t) * 3];
  memcpy(request, &task->begin, sizeof(uint64_t));
  memcpy(request + sizeof(uint64_t), &task->end, sizeof(uint64_t));
  memcpy(request + 2 * sizeof(uint64_t), &task->mod, sizeof(uint64_t));

  if (send_all(sck, request, sizeof(request)) < 0) {
    fprintf(stderr, "Send failed to %s:%d\n", task->server.ip, task->server.port);
    close(sck);
    return NULL;
  }

  char response[sizeof(uint64_t)];
  if (recv_all(sck, response, sizeof(response)) < 0) {
    fprintf(stderr, "Recieve failed from %s:%d\n", task->server.ip, task->server.port);
    close(sck);
    return NULL;
  }

  memcpy(&task->result, response, sizeof(uint64_t));
  task->ok = 1;

  close(sck);
  return NULL;
}

int main(int argc, char **argv) {
  uint64_t k = 0;
  uint64_t mod = 0;
  bool k_set = false;
  bool mod_set = false;
  char servers[255] = {'\0'};

  while (true) {
    static struct option options[] = {{"k", required_argument, 0, 0},
                                      {"mod", required_argument, 0, 0},
                                      {"servers", required_argument, 0, 0},
                                      {0, 0, 0, 0}};

    int option_index = 0;
    int c = getopt_long(argc, argv, "", options, &option_index);

    if (c == -1) break;

    switch (c) {
    case 0: {
      switch (option_index) {
      case 0:
        if (ConvertStringToUI64(optarg, &k)) k_set = true;
        else fprintf(stderr, "Invalid k\n");
        break;
      case 1:
        if (ConvertStringToUI64(optarg, &mod)) mod_set = true;
        else fprintf(stderr, "Invalid mod\n");
        break;
      case 2:
        strncpy(servers, optarg, sizeof(servers) - 1);
        servers[sizeof(servers) - 1] = '\0';
        break;
      default:
        printf("Index %d is out of options\n", option_index);
      }
    } break;

    case '?':
      printf("Arguments error\n");
      break;
    default:
      fprintf(stderr, "getopt returned character code 0%o?\n", c);
    }
  }

  if (!k_set || !mod_set || !strlen(servers)) {
    fprintf(stderr, "Using: %s --k 1000 --mod 5 --servers /path/to/file\n", argv[0]);
    return 1;
  }

  if (mod == 0) {
    fprintf(stderr, "mod must be greater than 0\n");
    return 1;
  }

  FILE *f = fopen(servers, "r");
  if (!f) {
    fprintf(stderr, "Can not open servers file: %s\n", servers);
    return 1;
  }

  struct Server *to = NULL;
  size_t servers_num = 0;
  size_t capacity = 0;
  char line[512];

  while (fgets(line, sizeof(line), f)) {
    line[strcspn(line, "\r\n")] = '\0';
    if (line[0] == '\0') continue;

    char *colon = strchr(line, ':');
    if (!colon) continue;

    *colon = '\0';
    int port = atoi(colon + 1);
    if (port <= 0 || port > 65535) continue;

    if (servers_num == capacity) {
      capacity = capacity ? capacity * 2 : 4;
      struct Server *tmp = realloc(to, capacity * sizeof(struct Server));
      if (!tmp) {
        fprintf(stderr, "Memory allocation failed\n");
        fclose(f); free(to); return 1;
      }
      to = tmp;
    }

    strncpy(to[servers_num].ip, line, sizeof(to[servers_num].ip) - 1);
    to[servers_num].ip[sizeof(to[servers_num].ip) - 1] = '\0';
    to[servers_num].port = port;
    servers_num++;
  }
  fclose(f);

  if (servers_num == 0) {
    fprintf(stderr, "No servers found in file: %s\n", servers);
    free(to); return 1;
  }

  if (k == 0) {
    printf("answer: %llu\n", (unsigned long long)(1 % mod));
    free(to); return 0;
  }

  pthread_t *threads = malloc(sizeof(pthread_t) * servers_num);
  struct ClientTask *tasks = malloc(sizeof(struct ClientTask) * servers_num);
  if (!threads || !tasks) {
    fprintf(stderr, "Memory allocation failed\n");
    free(threads); free(tasks); free(to); return 1;
  }

  for (size_t i = 0; i < servers_num; i++) {
    tasks[i].server = to[i];
    SplitRange(1, k, (uint32_t)servers_num, (uint32_t)i, &tasks[i].begin, &tasks[i].end);
    tasks[i].mod = mod;
    tasks[i].result = 0;
    tasks[i].ok = 0;

    if (pthread_create(&threads[i], NULL, ClientThread, &tasks[i]) != 0) {
      fprintf(stderr, "Error: pthread_create failed!\n");
      free(threads); free(tasks); free(to); return 1;
    }
  }

  for (size_t i = 0; i < servers_num; i++) {
    pthread_join(threads[i], NULL);
  }

  uint64_t total = 1 % mod;
  for (size_t i = 0; i < servers_num; i++) {
    if (!tasks[i].ok) {
      fprintf(stderr, "Server %s:%d failed\n", tasks[i].server.ip, tasks[i].server.port);
      free(threads); free(tasks); free(to); return 1;
    }
    total = MultModulo(total, tasks[i].result, mod);
  }

  printf("answer: %llu\n", (unsigned long long)total);

  free(threads); free(tasks); free(to);
  return 0;
}