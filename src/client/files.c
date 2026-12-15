#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "client.h"

static GMutex downloads_lock;
static GHashTable *downloads;

void files_init(void)
{
    g_mutex_init(&downloads_lock);
    downloads = g_hash_table_new_full(g_direct_hash, g_direct_equal, NULL, g_free);
}

void files_cleanup(void)
{
    g_hash_table_destroy(downloads);
    g_mutex_clear(&downloads_lock);
}

void files_reset(void)
{
    g_mutex_lock(&downloads_lock);
    g_hash_table_remove_all(downloads);
    g_mutex_unlock(&downloads_lock);
}

void clear_files(void)
{
    gtk_list_box_remove_all(A.files);
}

gboolean receive_download(int gen, line_reader_t *r, int id, long size, const char *name)
{
    char chunk[65536];
    char *path, *partial;
    long left = size;
    int fd = -1;

    g_mutex_lock(&downloads_lock);
    path = g_strdup(g_hash_table_lookup(downloads, GINT_TO_POINTER(id)));
    g_hash_table_remove(downloads, GINT_TO_POINTER(id));
    g_mutex_unlock(&downloads_lock);

    partial = path ? g_strconcat(path, ".part", NULL) : NULL;
    if (partial != NULL)
        fd = open(partial, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
    gboolean write_ok = fd >= 0;
    while (left > 0) {
        size_t n = left < (long)sizeof(chunk) ? (size_t)left : sizeof(chunk);
        if (reader_read_exact(r, chunk, n) < 0) {
            if (fd >= 0) {
                close(fd);
                unlink(partial);
            }
            g_free(path);
            g_free(partial);
            return FALSE;
        }
        if (write_ok && write_all(fd, chunk, n) < 0)
            write_ok = FALSE;
        left -= (long)n;
    }
    if (fd >= 0 && close(fd) < 0)
        write_ok = FALSE;
    if (write_ok && rename(partial, path) == 0) {
        post_event(gen, "#DOWNLOADED %s", path);
    } else {
        if (partial != NULL)
            unlink(partial);
        post_event(gen, "#ERROR '%s'을(를) 저장하지 못했습니다.", name);
    }
    g_free(path);
    g_free(partial);
    return TRUE;
}

gboolean upload_file(int gen, const char *path)
{
    char *name = g_path_get_basename(path), chunk[65536];
    struct stat st;
    int fd = open(path, O_RDONLY | O_CLOEXEC);
    gboolean ok = TRUE;

    if (fd < 0 || fstat(fd, &st) < 0 || !S_ISREG(st.st_mode) || st.st_size > MSG_FILE_MAX) {
        post_event(gen, "#ERROR '%s'은(는) 보낼 수 없습니다 (일반 파일, 최대 %ld MiB).", name,
                   MSG_FILE_MAX / (1024 * 1024));
        if (fd >= 0)
            close(fd);
        g_free(name);
        return TRUE;
    }
    for (char *p = name; *p; p++)
        if ((unsigned char)*p < 0x20 || *p == '\\')
            *p = '_';
    char *header = g_strdup_printf("SEND %ld %s\n", (long)st.st_size, name);
    post_event(gen, "#UPLOADING %s", name);
    ok = write_all(A.fd, header, strlen(header)) == 0;
    for (long left = st.st_size; ok && left > 0;) {
        ssize_t n = read(fd, chunk, left < (long)sizeof(chunk) ? (size_t)left : sizeof(chunk));
        if (n <= 0) {
            ok = FALSE;
            break;
        }
        ok = write_all(A.fd, chunk, (size_t)n) == 0;
        left -= n;
    }
    close(fd);
    g_free(header);
    g_free(name);
    return ok;
}

static void on_download_path(GObject *source, GAsyncResult *res, gpointer data)
{
    int id = GPOINTER_TO_INT(data);
    GFile *file = gtk_file_dialog_save_finish(GTK_FILE_DIALOG(source), res, NULL);
    char *path;

    if (file == NULL)
        return;
    path = g_file_get_path(file);
    g_object_unref(file);
    if (path == NULL)
        return;
    g_mutex_lock(&downloads_lock);
    g_hash_table_insert(downloads, GINT_TO_POINTER(id), path);
    g_mutex_unlock(&downloads_lock);
    send_command("GET %d", id);
    append_log("info", NULL, "파일을 받는 중…");
}

static void on_download_clicked(GtkButton *button, gpointer data)
{
    GtkFileDialog *dialog = gtk_file_dialog_new();
    const char *name = g_object_get_data(G_OBJECT(button), "file-name");

    (void)data;
    gtk_file_dialog_set_title(dialog, "받은 파일 저장");
    gtk_file_dialog_set_initial_name(dialog, name);
    gtk_file_dialog_save(dialog, A.window, NULL, on_download_path,
                         g_object_get_data(G_OBJECT(button), "file-id"));
    g_object_unref(dialog);
}

void add_file_row(int id, long size, const char *from, const char *name)
{
    GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    char *size_text = g_format_size((guint64)size);
    char *text = g_strdup_printf("%s  (%s, %s)", name, size_text, from);
    GtkWidget *label = gtk_label_new(text);
    GtkWidget *button = gtk_button_new_with_label("받기");

    gtk_label_set_xalign(GTK_LABEL(label), 0);
    gtk_label_set_ellipsize(GTK_LABEL(label), PANGO_ELLIPSIZE_MIDDLE);
    gtk_widget_set_hexpand(label, TRUE);
    gtk_widget_set_tooltip_text(label, name);
    g_object_set_data(G_OBJECT(button), "file-id", GINT_TO_POINTER(id));
    g_object_set_data_full(G_OBJECT(button), "file-name", g_strdup(name), g_free);
    gtk_accessible_update_property(GTK_ACCESSIBLE(button), GTK_ACCESSIBLE_PROPERTY_DESCRIPTION,
                                   text, -1);
    g_signal_connect(button, "clicked", G_CALLBACK(on_download_clicked), NULL);
    gtk_box_append(GTK_BOX(row), label);
    gtk_box_append(GTK_BOX(row), button);
    gtk_list_box_prepend(A.files, row);
    g_free(text);
    g_free(size_text);
}

GtkWidget *build_files_list(void)
{
    GtkWidget *w = gtk_list_box_new();
    GtkWidget *sw = gtk_scrolled_window_new();

    A.files = GTK_LIST_BOX(w);
    gtk_list_box_set_selection_mode(A.files, GTK_SELECTION_NONE);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(sw), w);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sw), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_widget_set_size_request(sw, -1, 90);
    gtk_widget_add_css_class(sw, "frame");
    return sw;
}

static void on_upload_chosen(GObject *source, GAsyncResult *res, gpointer data)
{
    GFile *file = gtk_file_dialog_open_finish(GTK_FILE_DIALOG(source), res, NULL);
    char *path;

    (void)data;
    if (file == NULL)
        return;
    path = g_file_get_path(file);
    g_object_unref(file);
    if (path != NULL && A.fd >= 0)
        queue_job(JOB_FILE, path);
    else
        g_free(path);
}

void on_send_file(GtkWidget *widget, gpointer data)
{
    GtkFileDialog *dialog = gtk_file_dialog_new();

    (void)widget, (void)data;
    gtk_file_dialog_set_title(dialog, "보낼 파일 선택");
    gtk_file_dialog_open(dialog, A.window, NULL, on_upload_chosen, NULL);
    g_object_unref(dialog);
}
