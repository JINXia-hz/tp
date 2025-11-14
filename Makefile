CC = gcc
CFLAGS = -Wall -pthread -O2
TARGETS = awale_server awale_client

all: $(TARGETS)

awale_server: socket_server.c user_manager.c game_manager.c game_logic.c
	$(CC) $(CFLAGS) -o $@ $^ -lsqlite3 -lm

awale_client: socket_client.c
	$(CC) $(CFLAGS) -o $@ $^

clean:
	rm -f $(TARGETS) awale.db

.PHONY: all clean run_server run_client