#include <arpa/inet.h>
#include <errno.h>
#include <limits.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <unistd.h>

#include "server.h"

pthread_mutex_t state_lock = PTHREAD_MUTEX_INITIALIZER;
client_t *clients;

static char *split_arg(char *s, char **rest)
{
    char *space = strchr(s, ' ');

    if (space == NULL) {
        *rest = s + strlen(s);
        return s;
    }
    *space = '\0';
    *rest = space + 1;
    return s;
}

static void handle_login(client_t *c, const char *user, const char *password)
{
    bool online = false;

    if (!valid_name(user) || !check_password(user, password)) {
        send_to(c, "ERR LOGIN wrong user name or password");
        return;
    }
    pthread_mutex_lock(&state_lock);
    for (client_t *o = clients; o != NULL; o = o->next)
        online = online || strcmp(o->name, user) == 0;
    if (online) {
        send_to(c, "ERR LOGIN user is already online");
    } else {
        snprintf(c->name, sizeof(c->name), "%s", user);
        send_to(c, "OK LOGIN %s", user);
        log_msg("%s logged in from %s", user, c->addr);
        move_to_room_locked(c, find_room_locked(MSG_LOBBY));
    }
    pthread_mutex_unlock(&state_lock);
}

static void handle_room(client_t *c, const char *cmd, const char *name)
{
    pthread_mutex_lock(&state_lock);
    int room = find_room_locked(name);
    if (strcmp(cmd, "CREATE") == 0) {
        if (!valid_name(name))
            send_to(c, "ERR CREATE room name must be 1-16 letters, digits, _ or -");
        else if (room >= 0)
            send_to(c, "ERR CREATE room already exists");
        else if ((room = create_room_locked(name)) < 0)
            send_to(c, "ERR CREATE too many rooms");
        else {
            send_to(c, "OK CREATE %s", name);
            log_msg("%s created room %s", c->name, name);
            move_to_room_locked(c, room);
        }
    } else if (room < 0) {
        send_to(c, "ERR JOIN no such room");
    } else if (room != c->room) {
        move_to_room_locked(c, room);
    }
    pthread_mutex_unlock(&state_lock);
}

static bool handle_command(client_t *c, line_reader_t *r, char *line)
{
    char *args, *cmd = split_arg(line, &args);
    bool logged_in = c->name[0] != '\0';

    if (strcmp(cmd, "QUIT") == 0) {
        send_to(c, "OK QUIT");
        return false;
    }
    if (strcmp(cmd, "REGISTER") == 0 || strcmp(cmd, "LOGIN") == 0) {
        char *password, *user = split_arg(args, &password);
        if (logged_in) {
            send_to(c, "ERR %s already logged in", cmd);
        } else if (strcmp(cmd, "LOGIN") == 0) {
            handle_login(c, user, password);
        } else {
            const char *error = register_user(user, password);
            if (error != NULL) {
                send_to(c, "ERR REGISTER %s", error);
            } else {
                send_to(c, "OK REGISTER %s", user);
                log_msg("registered user %s from %s", user, c->addr);
            }
        }
        return true;
    }
    if (!logged_in) {
        send_to(c, "ERR %s login first", cmd);
        return true;
    }

    if (strcmp(cmd, "MSG") == 0) {
        if (args[0] == '\0')
            return true;
        pthread_mutex_lock(&state_lock);
        broadcast_locked(c->room, "MSG %s %s %s", rooms[c->room], c->name, args);
        pthread_mutex_unlock(&state_lock);
    } else if (strcmp(cmd, "WHO") == 0) {
        pthread_mutex_lock(&state_lock);
        broadcast_users_locked(c->room);
        pthread_mutex_unlock(&state_lock);
    } else if (strcmp(cmd, "ROOMS") == 0) {
        pthread_mutex_lock(&state_lock);
        broadcast_rooms_locked();
        pthread_mutex_unlock(&state_lock);
    } else if (strcmp(cmd, "CREATE") == 0 || strcmp(cmd, "JOIN") == 0) {
        handle_room(c, cmd, args);
    } else if (strcmp(cmd, "SEND") == 0) {
        char *name, *end;
        errno = 0;
        long size = strtol(split_arg(args, &name), &end, 10);
        if (errno != 0 || *end != '\0' || size < 0 || size > MSG_FILE_MAX) {
            send_to(c, "ERR SEND file size must be 0-%ld bytes", MSG_FILE_MAX);
            return false;
        }
        return receive_upload(c, r, size, name) == 0;
    } else if (strcmp(cmd, "GET") == 0) {
        send_download(c, atoi(args));
    } else {
        send_to(c, "ERR %s unknown command", cmd);
    }
    return true;
}

static void remove_client(client_t *c)
{
    pthread_mutex_lock(&state_lock);
    for (client_t **p = &clients; *p != NULL; p = &(*p)->next) {
        if (*p == c) {
            *p = c->next;
            break;
        }
    }
    if (c->name[0] != '\0') {
        leave_room_locked(c);
        broadcast_rooms_locked();
    }
    pthread_mutex_unlock(&state_lock);
}

static void *client_thread(void *arg)
{
    client_t *c = arg;
    line_reader_t reader;
    char line[MSG_LINE_MAX];

    line_reader_init(&reader, c->fd);
    send_to(c, "HELLO " MSG_SERVER_NAME);
    for (;;) {
        ssize_t n = read_line(&reader, line, sizeof(line));
        if (n == -2) {
            send_to(c, "ERR LINE too long");
            continue;
        }
        if (n < 0 || !handle_command(c, &reader, line))
            break;
    }

    remove_client(c);
    log_msg("disconnected: %s (%s)", c->name[0] ? c->name : "-", c->addr);
    close(c->fd);
    pthread_mutex_destroy(&c->write_lock);
    free(c);
    return NULL;
}

static void accept_loop(int listen_fd)
{
    pthread_attr_t attr;

    pthread_attr_init(&attr);
    pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
    for (;;) {
        struct sockaddr_in addr;
        socklen_t len = sizeof(addr);
        struct timeval timeout = { 15, 0 };
        int fd = accept(listen_fd, (struct sockaddr *)&addr, &len);
        client_t *c;
        pthread_t tid;

        if (fd < 0) {
            if (errno != EINTR)
                perror("accept");
            continue;
        }
        setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout));
        if ((c = calloc(1, sizeof(*c))) == NULL) {
            close(fd);
            continue;
        }
        c->fd = fd;
        c->room = -1;
        snprintf(c->addr, sizeof(c->addr), "%s:%u", inet_ntoa(addr.sin_addr), ntohs(addr.sin_port));
        pthread_mutex_init(&c->write_lock, NULL);

        pthread_mutex_lock(&state_lock);
        c->next = clients;
        clients = c;
        pthread_mutex_unlock(&state_lock);
        log_msg("connected: %s", c->addr);

        if (pthread_create(&tid, &attr, client_thread, c) != 0) {
            remove_client(c);
            close(fd);
            pthread_mutex_destroy(&c->write_lock);
            free(c);
        }
    }
}

int main(int argc, char *argv[])
{
    unsigned short port = (unsigned short)atoi(argc > 1 ? argv[1] : MSG_DEFAULT_PORT);
    const char *data_dir = argc > 2 ? argv[2] : "data";
    int listen_fd;

    if (mkdir(data_dir, 0700) < 0 && errno != EEXIST) {
        fprintf(stderr, "messenger_server: cannot create %s: %s\n", data_dir, strerror(errno));
        return EXIT_FAILURE;
    }
    users_init(data_dir);
    if (files_init(data_dir) < 0) {
        fprintf(stderr, "messenger_server: cannot create %s/files: %s\n", data_dir, strerror(errno));
        return EXIT_FAILURE;
    }
    rooms_init();
    setvbuf(stdout, NULL, _IOLBF, 0);
    signal(SIGPIPE, SIG_IGN);

    if ((listen_fd = tcp_listen(port, 32)) < 0) {
        perror("tcp_listen");
        return EXIT_FAILURE;
    }
    log_msg("messenger server listening on port %u, data in %s/", port, data_dir);
    accept_loop(listen_fd);
    return EXIT_SUCCESS;
}
