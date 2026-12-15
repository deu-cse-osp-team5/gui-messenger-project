#ifndef CLIENT_H
#define CLIENT_H

#include <gtk/gtk.h>

#include "messenger.h"
#include "net.h"

#define APP_TITLE "Team5 Messenger"

typedef enum { JOB_LINE, JOB_FILE, JOB_STOP } job_kind_t;

typedef struct {
    int generation;
    char *line;
} event_t;

typedef struct {
    GtkWindow *window;
    GtkStack *stack;
    GtkEditable *host, *port, *user, *password;
    GtkLabel *login_status;
    GtkListBox *rooms, *users, *files;
    GtkEditable *new_room, *message;
    GtkLabel *room_title;
    GtkTextView *log_view;
    GtkTextBuffer *log;

    int fd;
    GThread *reader, *writer;
    GAsyncQueue *jobs;
    char *me, *room;
    int generation;
    gboolean shutting_down;
} app_t;

extern app_t A;

void post_event(int generation, const char *fmt, ...) G_GNUC_PRINTF(2, 3);
void queue_job(job_kind_t kind, char *text);
void send_command(const char *fmt, ...) G_GNUC_PRINTF(1, 2);
gboolean ensure_connected(void);
void disconnect(void);

gboolean handle_event(gpointer data);

GtkWidget *build_login_page(const char *host, const char *port);
void set_login_status(const char *text, gboolean error);
void show_login_page(const char *text, gboolean error);

GtkWidget *build_chat_page(void);
void show_chat_page(const char *me);
void append_log(const char *tag, const char *who, const char *text);
void set_room(const char *room);
void update_rooms(char *args);
void update_users(char **names);

void files_init(void);
void files_cleanup(void);
void files_reset(void);
void clear_files(void);
GtkWidget *build_files_list(void);
void add_file_row(int id, long size, const char *from, const char *name);
void on_send_file(GtkWidget *widget, gpointer data);
gboolean receive_download(int gen, line_reader_t *r, int id, long size, const char *name);
gboolean upload_file(int gen, const char *path);

#endif
