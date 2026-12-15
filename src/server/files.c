#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>

#include "server.h"

typedef struct {
    int id, room;
    long size;
    char from[MSG_NAME_MAX + 1];
    char name[MSG_FILENAME_MAX + 1];
} shared_file_t;

static shared_file_t files[MAX_FILES];
static int file_count, next_file_id = 1;
static char files_dir[PATH_MAX + 16];

int files_init(const char *data_dir)
{
    snprintf(files_dir, sizeof(files_dir), "%s/files", data_dir);
    if (mkdir(files_dir, 0700) < 0 && errno != EEXIST)
        return -1;
    return 0;
}

void send_room_files_locked(client_t *c, int room)
{
    for (int i = 0; i < file_count; i++)
        if (files[i].room == room)
            send_to(c, "FILE %d %ld %s %s", files[i].id, files[i].size, files[i].from,
                files[i].name);
}

static bool valid_filename(const char *s)
{
    size_t len = strlen(s);

    if (len == 0 || len > MSG_FILENAME_MAX || strcmp(s, ".") == 0 || strcmp(s, "..") == 0)
        return false;
    for (size_t i = 0; i < len; i++)
        if ((unsigned char)s[i] < 0x20 || s[i] == '/' || s[i] == '\\' || s[i] == 0x7f)
            return false;
    return true;
}

int receive_upload(client_t *c, line_reader_t *r, long size, const char *name)
{
    char path[PATH_MAX + 64], chunk[65536];
    const char *error = NULL;
    long left = size;
    int id, fd = -1;

    pthread_mutex_lock(&state_lock);
    id = next_file_id++;
    if (file_count >= MAX_FILES)
        error = "too many files on server";
    pthread_mutex_unlock(&state_lock);

    if (!valid_filename(name))
        error = "invalid file name";
    snprintf(path, sizeof(path), "%s/%d", files_dir, id);
    if (error == NULL && (fd = open(path, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600)) < 0)
        error = "cannot store file";

    while (left > 0) {
        size_t n = left < (long)sizeof(chunk) ? (size_t)left : sizeof(chunk);
        if (reader_read_exact(r, chunk, n) < 0) {
            if (fd >= 0) {
                close(fd);
                unlink(path);
            }
            return -1;
        }
        if (fd >= 0 && error == NULL && write_all(fd, chunk, n) < 0)
            error = "cannot store file";
        left -= (long)n;
    }
    if (fd >= 0 && close(fd) < 0 && error == NULL)
        error = "cannot store file";
    if (error != NULL) {
        if (fd >= 0)
            unlink(path);
        send_to(c, "ERR SEND %s", error);
        return 0;
    }

    pthread_mutex_lock(&state_lock);
    if (file_count < MAX_FILES && c->room >= 0) {
        shared_file_t *f = &files[file_count++];
        f->id = id;
        f->room = c->room;
        f->size = size;
        snprintf(f->from, sizeof(f->from), "%s", c->name);
        snprintf(f->name, sizeof(f->name), "%s", name);
        send_to(c, "OK SEND %d", id);
        broadcast_locked(c->room, "FILE %d %ld %s %s", id, size, c->name, name);
        log_msg("%s uploaded #%d %s (%ld bytes) to %s", c->name, id, name, size, rooms[c->room]);
    } else {
        unlink(path);
        send_to(c, "ERR SEND too many files on server");
    }
    pthread_mutex_unlock(&state_lock);
    return 0;
}

void send_download(client_t *c, int id)
{
    shared_file_t f;
    bool found = false;
    char path[PATH_MAX + 64], header[MSG_LINE_MAX], chunk[65536];
    int fd;

    pthread_mutex_lock(&state_lock);
    for (int i = 0; i < file_count && !found; i++) {
        if (files[i].id == id && files[i].room == c->room) {
            f = files[i];
            found = true;
        }
    }
    pthread_mutex_unlock(&state_lock);
    if (!found) {
        send_to(c, "ERR GET no such file in this room");
        return;
    }
    snprintf(path, sizeof(path), "%s/%d", files_dir, id);
    if ((fd = open(path, O_RDONLY | O_CLOEXEC)) < 0) {
        send_to(c, "ERR GET file is missing on server");
        return;
    }
    pthread_mutex_lock(&c->write_lock);
    int n = snprintf(header, sizeof(header), "DATA %d %ld %s\n", f.id, f.size, f.name);
    bool ok = write_all(c->fd, header, (size_t)n) == 0;
    long left = f.size;
    while (ok && left > 0) {
        ssize_t got = read(fd, chunk, left < (long)sizeof(chunk) ? (size_t)left : sizeof(chunk));
        if (got <= 0) {
            ok = false;
            break;
        }
        ok = write_all(c->fd, chunk, (size_t)got) == 0;
        left -= got;
    }
    pthread_mutex_unlock(&c->write_lock);
    close(fd);
    if (!ok)
        shutdown(c->fd, SHUT_RDWR);
    else
        log_msg("%s downloaded #%d %s", c->name, f.id, f.name);
}
