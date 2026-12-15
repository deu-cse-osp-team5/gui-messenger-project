#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "client.h"

typedef struct {
    job_kind_t kind;
    char *text;
} job_t;

void post_event(int generation, const char *fmt, ...)
{
    event_t *ev = g_new(event_t, 1);
    va_list ap;

    ev->generation = generation;
    va_start(ap, fmt);
    ev->line = g_strdup_vprintf(fmt, ap);
    va_end(ap);
    g_idle_add(handle_event, ev);
}

static gpointer reader_main(gpointer data)
{
    int gen = GPOINTER_TO_INT(data);
    line_reader_t reader;
    char line[MSG_LINE_MAX + 64];

    line_reader_init(&reader, A.fd);
    for (;;) {
        ssize_t n = read_line(&reader, line, sizeof(line));
        if (n == -2)
            continue;
        if (n < 0)
            break;
        if (strncmp(line, "DATA ", 5) == 0) {
            int id = 0, offset = 0;
            long size = -1;
            if (sscanf(line + 5, "%d %ld %n", &id, &size, &offset) < 2 || size < 0 || offset == 0)
                break;
            if (!receive_download(gen, &reader, id, size, line + 5 + offset))
                break;
            continue;
        }
        post_event(gen, "%s", line);
    }
    post_event(gen, "#DISCONNECTED");
    return NULL;
}

static gpointer writer_main(gpointer data)
{
    int gen = GPOINTER_TO_INT(data);

    for (;;) {
        job_t *job = g_async_queue_pop(A.jobs);
        gboolean ok = TRUE;
        job_kind_t kind = job->kind;

        if (kind == JOB_LINE)
            ok = write_all(A.fd, job->text, strlen(job->text)) == 0;
        else if (kind == JOB_FILE)
            ok = upload_file(gen, job->text);
        g_free(job->text);
        g_free(job);
        if (kind == JOB_STOP)
            break;
        if (!ok)
            shutdown(A.fd, SHUT_RDWR);
    }
    return NULL;
}

void queue_job(job_kind_t kind, char *text)
{
    job_t *job = g_new0(job_t, 1);

    job->kind = kind;
    job->text = text;
    g_async_queue_push(A.jobs, job);
}

void send_command(const char *fmt, ...)
{
    va_list ap;
    char *line;

    if (A.fd < 0)
        return;
    va_start(ap, fmt);
    line = g_strdup_vprintf(fmt, ap);
    va_end(ap);
    g_strdelimit(line, "\r\n", ' ');
    queue_job(JOB_LINE, g_strconcat(line, "\n", NULL));
    g_free(line);
}

gboolean ensure_connected(void)
{
    const char *host = gtk_editable_get_text(A.host);
    const char *port = gtk_editable_get_text(A.port);

    if (A.fd >= 0)
        return TRUE;
    set_login_status("연결 중…", FALSE);
    A.fd = tcp_connect(host, port);
    if (A.fd < 0) {
        char *text = g_strdup_printf("%s:%s에 연결할 수 없습니다: %s", host, port, g_strerror(errno));
        set_login_status(text, TRUE);
        g_free(text);
        return FALSE;
    }
    fcntl(A.fd, F_SETFD, FD_CLOEXEC);
    A.jobs = g_async_queue_new();
    A.generation++;
    A.reader = g_thread_new("reader", reader_main, GINT_TO_POINTER(A.generation));
    A.writer = g_thread_new("writer", writer_main, GINT_TO_POINTER(A.generation));
    return TRUE;
}

void disconnect(void)
{
    if (A.fd < 0)
        return;
    shutdown(A.fd, SHUT_RDWR);
    queue_job(JOB_STOP, NULL);
    g_thread_join(A.writer);
    g_thread_join(A.reader);
    close(A.fd);
    A.fd = -1;
    A.reader = A.writer = NULL;
    g_async_queue_unref(A.jobs);
    A.jobs = NULL;
    files_reset();
    g_clear_pointer(&A.me, g_free);
    g_clear_pointer(&A.room, g_free);
}
