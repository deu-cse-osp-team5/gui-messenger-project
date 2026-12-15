#include <stdio.h>
#include <string.h>

#include "server.h"

char rooms[MAX_ROOMS][MSG_NAME_MAX + 1];
int room_count;

void rooms_init(void)
{
    snprintf(rooms[room_count++], sizeof(rooms[0]), "%s", MSG_LOBBY);
}

int find_room_locked(const char *name)
{
    for (int r = 0; r < room_count; r++)
        if (strcmp(rooms[r], name) == 0)
            return r;
    return -1;
}

int create_room_locked(const char *name)
{
    if (room_count == MAX_ROOMS)
        return -1;
    snprintf(rooms[room_count], sizeof(rooms[0]), "%s", name);
    return room_count++;
}

void broadcast_rooms_locked(void)
{
    char line[MSG_LINE_MAX] = "ROOMS";
    size_t used = strlen(line);

    for (int r = 0; r < room_count; r++) {
        int count = 0;
        for (client_t *c = clients; c != NULL; c = c->next)
            count += (c->name[0] != '\0' && c->room == r);
        used += (size_t)snprintf(line + used, sizeof(line) - used, " %s:%d", rooms[r], count);
    }
    broadcast_locked(-1, "%s", line);
}

void broadcast_users_locked(int room)
{
    char line[MSG_LINE_MAX];
    size_t used = (size_t)snprintf(line, sizeof(line), "USERS %s", rooms[room]);

    for (client_t *c = clients; c != NULL; c = c->next)
        if (c->name[0] != '\0' && c->room == room && used + MSG_NAME_MAX + 2 < sizeof(line))
            used += (size_t)snprintf(line + used, sizeof(line) - used, " %s", c->name);
    broadcast_locked(room, "%s", line);
}

void leave_room_locked(client_t *c)
{
    int old = c->room;

    if (old < 0)
        return;
    c->room = -1;
    broadcast_locked(old, "INFO %s %s left the room", rooms[old], c->name);
    broadcast_users_locked(old);
}

void move_to_room_locked(client_t *c, int room)
{
    leave_room_locked(c);
    c->room = room;
    send_to(c, "JOINED %s", rooms[room]);
    send_room_files_locked(c, room);
    broadcast_locked(room, "INFO %s %s joined the room", rooms[room], c->name);
    broadcast_users_locked(room);
    broadcast_rooms_locked();
}
