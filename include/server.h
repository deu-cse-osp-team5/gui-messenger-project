#ifndef SERVER_H
#define SERVER_H

#include <pthread.h>
#include <stdbool.h>

#include "messenger.h"
#include "net.h"

#define MAX_ROOMS 32
#define MAX_FILES 256

typedef struct client {
    int fd;
    char addr[32];
    char name[MSG_NAME_MAX + 1];
    int room;
    pthread_mutex_t write_lock;
    struct client *next;
} client_t;

extern pthread_mutex_t state_lock;
extern client_t *clients;
extern char rooms[MAX_ROOMS][MSG_NAME_MAX + 1];
extern int room_count;

void log_msg(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
void send_to(client_t *c, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
void broadcast_locked(int room, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
bool valid_name(const char *s);

void rooms_init(void);
int find_room_locked(const char *name);
int create_room_locked(const char *name);
void move_to_room_locked(client_t *c, int room);
void leave_room_locked(client_t *c);
void broadcast_rooms_locked(void);
void broadcast_users_locked(int room);

void users_init(const char *data_dir);
const char *register_user(const char *name, const char *password);
bool check_password(const char *name, const char *password);

int files_init(const char *data_dir);
void send_room_files_locked(client_t *c, int room);
int receive_upload(client_t *c, line_reader_t *r, long size, const char *name);
void send_download(client_t *c, int id);

#endif
