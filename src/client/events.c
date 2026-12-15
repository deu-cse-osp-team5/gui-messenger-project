#include <string.h>

#include "client.h"

static void handle_file_line(const char *line)
{
    int id = 0, offset = 0;
    long size = 0;
    char from[MSG_NAME_MAX + 1] = "";

    if (sscanf(line, "%d %ld %16s %n", &id, &size, from, &offset) < 3 || offset == 0)
        return;
    const char *name = line + offset;
    char *size_text = g_format_size((guint64)size);
    char *text = g_strdup_printf("파일을 올렸습니다: %s (%s)", name, size_text);
    add_file_row(id, size, from, name);
    append_log("file", from, text);
    g_free(text);
    g_free(size_text);
}

static void handle_error_line(const char *line)
{
    char **f = g_strsplit(line, " ", 2);
    const char *reason = f[0] && f[1] ? f[1] : line;

    if (A.me == NULL) {
        set_login_status(reason, TRUE);
    } else {
        char *text = g_strdup_printf("오류 (%s): %s", f[0] ? f[0] : "?", reason);
        append_log("error", NULL, text);
        g_free(text);
    }
    g_strfreev(f);
}

static void handle_server_line(char *line)
{
    char **f;

    if (g_str_has_prefix(line, "MSG ")) {
        f = g_strsplit(line + 4, " ", 3);
        if (g_strv_length(f) == 3 && g_strcmp0(f[0], A.room) == 0)
            append_log("text", f[1], f[2]);
        g_strfreev(f);
    } else if (g_str_has_prefix(line, "INFO ")) {
        f = g_strsplit(line + 5, " ", 2);
        if (g_strv_length(f) == 2 && g_strcmp0(f[0], A.room) == 0)
            append_log("info", NULL, f[1]);
        g_strfreev(f);
    } else if (g_str_has_prefix(line, "ROOMS")) {
        update_rooms(line[5] == ' ' ? line + 6 : line + 5);
    } else if (g_str_has_prefix(line, "USERS ")) {
        f = g_strsplit(line + 6, " ", -1);
        if (f[0] != NULL && g_strcmp0(f[0], A.room) == 0)
            update_users(f + 1);
        g_strfreev(f);
    } else if (g_str_has_prefix(line, "JOINED ")) {
        set_room(line + 7);
    } else if (g_str_has_prefix(line, "FILE ")) {
        handle_file_line(line + 5);
    } else if (g_str_has_prefix(line, "OK LOGIN ")) {
        show_chat_page(line + 9);
    } else if (g_str_has_prefix(line, "OK REGISTER ")) {
        char *text = g_strdup_printf("'%s' 가입 완료. 로그인하세요.", line + 12);
        set_login_status(text, FALSE);
        g_free(text);
    } else if (g_str_has_prefix(line, "OK SEND ")) {
        append_log("info", NULL, "파일을 올렸습니다.");
    } else if (g_str_has_prefix(line, "ERR ")) {
        handle_error_line(line + 4);
    }
}

gboolean handle_event(gpointer data)
{
    event_t *ev = data;
    char *line = ev->line;

    if (A.shutting_down || ev->generation != A.generation || A.fd < 0) {
        g_free(line);
        g_free(ev);
        return G_SOURCE_REMOVE;
    }
    if (line[0] != '#') {
        handle_server_line(line);
    } else if (g_str_has_prefix(line, "#DISCONNECTED")) {
        gboolean was_logged_in = A.me != NULL;
        disconnect();
        show_login_page(was_logged_in ? "서버와의 연결이 끊어졌습니다." : NULL, TRUE);
    } else if (g_str_has_prefix(line, "#DOWNLOADED ")) {
        char *text = g_strdup_printf("저장했습니다: %s", line + 12);
        append_log("info", NULL, text);
        g_free(text);
    } else if (g_str_has_prefix(line, "#UPLOADING ")) {
        char *text = g_strdup_printf("올리는 중: %s", line + 11);
        append_log("info", NULL, text);
        g_free(text);
    } else if (g_str_has_prefix(line, "#ERROR ")) {
        append_log("error", NULL, line + 7);
    }
    g_free(line);
    g_free(ev);
    return G_SOURCE_REMOVE;
}
