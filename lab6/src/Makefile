CC = gcc
CFLAGS = -Wall -Wextra -O2 -pthread
AR = ar

all: client server

common.o: common.c common.h
	$(CC) $(CFLAGS) -c common.c -o common.o

libcommon.a: common.o
	$(AR) rcs libcommon.a common.o

client.o: client.c common.h
	$(CC) $(CFLAGS) -c client.c -o client.o

server.o: server.c common.h
	$(CC) $(CFLAGS) -c server.c -o server.o

client: client.o libcommon.a
	$(CC) $(CFLAGS) client.o libcommon.a -o client

server: server.o libcommon.a
	$(CC) $(CFLAGS) server.o libcommon.a -o server

clean:
	rm -f *.o *.a client server

.PHONY: all clean