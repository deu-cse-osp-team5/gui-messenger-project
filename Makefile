CC ?= cc
CFLAGS ?= -O2 -g
CPPFLAGS += -D_GNU_SOURCE -Iinclude
CFLAGS += -std=c17 -Wall -Wextra
PKG_CONFIG ?= pkg-config
GTK_CFLAGS := $(shell $(PKG_CONFIG) --cflags gtk4)
GTK_LIBS := $(shell $(PKG_CONFIG) --libs gtk4)

common_objects := build/common/net.o
server_objects := $(patsubst src/%.c,build/%.o,$(wildcard src/server/*.c)) $(common_objects)
client_objects := $(patsubst src/%.c,build/%.o,$(wildcard src/client/*.c)) $(common_objects)

.PHONY: all clean
all: messenger_server messenger_client

messenger_server: $(server_objects)
	$(CC) $(LDFLAGS) -pthread $^ -lcrypt -o $@

messenger_client: $(client_objects)
	$(CC) $(LDFLAGS) $^ $(GTK_LIBS) -o $@

build/common/%.o: src/common/%.c include/net.h
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) -Wpedantic -c $< -o $@

build/server/%.o: src/server/%.c include/server.h include/messenger.h include/net.h
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) -Wpedantic -pthread -c $< -o $@

build/client/%.o: src/client/%.c include/client.h include/messenger.h include/net.h
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(GTK_CFLAGS) -c $< -o $@

clean:
	rm -rf build messenger_server messenger_client
