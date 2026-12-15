CC ?= cc
CFLAGS ?= -O2 -g
CPPFLAGS += -D_GNU_SOURCE -Iinclude
CFLAGS += -std=c17 -Wall -Wextra -Wpedantic

common_objects := build/common/net.o
server_objects := $(patsubst src/%.c,build/%.o,$(wildcard src/server/*.c)) $(common_objects)

.PHONY: all clean
all: messenger_server

messenger_server: $(server_objects)
	$(CC) $(LDFLAGS) -pthread $^ -lcrypt -o $@

build/common/%.o: src/common/%.c include/net.h
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

build/server/%.o: src/server/%.c include/server.h include/messenger.h include/net.h
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) -pthread -c $< -o $@

clean:
	rm -rf build messenger_server
