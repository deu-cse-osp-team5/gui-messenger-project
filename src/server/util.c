#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>

#include "server.h"

static pthread_mutex_t log_lock = PTHREAD_MUTEX_INITIALIZER;

void log_msg(const char *fmt, ...)
{
    va_list ap;

    pthread_mutex_lock(&log_lock);
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
    putchar('\n');
    pthread_mutex_unlock(&log_lock);
}

static void send_line_locked(client_t *c, const char *fmt, va_list ap)
{
    char line[MSG_LINE_MAX + 64];
    int n = vsnprintf(line, sizeof(line) - 1, fmt, ap);

    if (n < 0)
        return;
    if ((size_t)n > sizeof(line) - 2)
        n = (int)sizeof(line) - 2;
    line[n++] = '\n';
    if (write_all(c->fd, line, (size_t)n) < 0)
        shutdown(c->fd, SHUT_RDWR);
}

void send_to(client_t *c, const char *fmt, ...)
{
    va_list ap;

    pthread_mutex_lock(&c->write_lock);
    va_start(ap, fmt);
    send_line_locked(c, fmt, ap);
    va_end(ap);
    pthread_mutex_unlock(&c->write_lock);
}

void broadcast_locked(int room, const char *fmt, ...)
{
    for (client_t *c = clients; c != NULL; c = c->next) {
        va_list ap;
        if (c->name[0] == '\0' || (room >= 0 && c->room != room))
            continue;
        pthread_mutex_lock(&c->write_lock);
        va_start(ap, fmt);
        send_line_locked(c, fmt, ap);
        va_end(ap);
        pthread_mutex_unlock(&c->write_lock);
    }
}

bool valid_name(const char *s)
{
    size_t len = strlen(s);

    if (len == 0 || len > MSG_NAME_MAX)
        return false;
    for (size_t i = 0; i < len; i++)
        if (!isalnum((unsigned char)s[i]) && s[i] != '_' && s[i] != '-')
            return false;
    return true;
}
