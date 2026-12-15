#include "client.h"

void append_log(const char *tag, const char *who, const char *text)
{
    GtkTextIter end;
    GDateTime *now = g_date_time_new_now_local();
    char *stamp = g_date_time_format(now, "%H:%M ");

    gtk_text_buffer_get_end_iter(A.log, &end);
    gtk_text_buffer_insert_with_tags_by_name(A.log, &end, stamp, -1, "time", NULL);
    if (who != NULL) {
        gtk_text_buffer_insert_with_tags_by_name(A.log, &end, who, -1,
                                                 g_strcmp0(who, A.me) == 0 ? "me" : "name", NULL);
        gtk_text_buffer_insert(A.log, &end, "  ", -1);
    }
    gtk_text_buffer_insert_with_tags_by_name(A.log, &end, text, -1, tag, NULL);
    gtk_text_buffer_insert(A.log, &end, "\n", -1);
    gtk_text_buffer_get_end_iter(A.log, &end);
    GtkTextMark *mark = gtk_text_buffer_create_mark(A.log, NULL, &end, FALSE);
    gtk_text_view_scroll_mark_onscreen(A.log_view, mark);
    gtk_text_buffer_delete_mark(A.log, mark);
    g_free(stamp);
    g_date_time_unref(now);
}

void show_chat_page(const char *me)
{
    char *title;

    g_free(A.me);
    A.me = g_strdup(me);
    title = g_strdup_printf(APP_TITLE " — %s", A.me);
    gtk_window_set_title(A.window, title);
    g_free(title);
    gtk_text_buffer_set_text(A.log, "", 0);
    gtk_editable_set_text(A.password, "");
    gtk_stack_set_visible_child_name(A.stack, "chat");
    gtk_widget_grab_focus(GTK_WIDGET(A.message));
}

void set_room(const char *room)
{
    char *text;

    g_free(A.room);
    A.room = g_strdup(room);
    text = g_strdup_printf("# %s", A.room);
    gtk_label_set_text(A.room_title, text);
    g_free(text);
    text = g_strdup_printf("── %s 방에 들어왔습니다 ──", A.room);
    append_log("info", NULL, text);
    g_free(text);
}

static void on_send_message(GtkWidget *widget, gpointer data)
{
    const char *text = gtk_editable_get_text(A.message);

    (void)widget, (void)data;
    if (text[0] == '\0')
        return;
    send_command("MSG %s", text);
    gtk_editable_set_text(A.message, "");
}

static void on_logout(GtkWidget *widget, gpointer data)
{
    (void)widget, (void)data;
    disconnect();
    show_login_page("로그아웃했습니다.", FALSE);
}

static GtkWidget *scrolled(GtkWidget *child, int min_height)
{
    GtkWidget *sw = gtk_scrolled_window_new();

    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(sw), child);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sw), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_widget_set_size_request(sw, -1, min_height);
    return sw;
}

static void set_margins(GtkWidget *w, int top, int bottom, int start, int end)
{
    gtk_widget_set_margin_top(w, top);
    gtk_widget_set_margin_bottom(w, bottom);
    gtk_widget_set_margin_start(w, start);
    gtk_widget_set_margin_end(w, end);
}

static GtkWidget *build_log_view(void)
{
    GtkWidget *w = gtk_text_view_new();

    A.log_view = GTK_TEXT_VIEW(w);
    A.log = gtk_text_view_get_buffer(A.log_view);
    gtk_text_view_set_editable(A.log_view, FALSE);
    gtk_text_view_set_cursor_visible(A.log_view, FALSE);
    gtk_text_view_set_wrap_mode(A.log_view, GTK_WRAP_WORD_CHAR);
    gtk_text_view_set_left_margin(A.log_view, 6);
    gtk_text_view_set_top_margin(A.log_view, 4);
    gtk_text_buffer_create_tag(A.log, "time", "foreground", "#888888", NULL);
    gtk_text_buffer_create_tag(A.log, "name", "weight", PANGO_WEIGHT_BOLD, "foreground", "#1a5fb4", NULL);
    gtk_text_buffer_create_tag(A.log, "me", "weight", PANGO_WEIGHT_BOLD, "foreground", "#26a269", NULL);
    gtk_text_buffer_create_tag(A.log, "text", NULL);
    gtk_text_buffer_create_tag(A.log, "info", "foreground", "#777777", "style", PANGO_STYLE_ITALIC, NULL);
    gtk_text_buffer_create_tag(A.log, "file", "foreground", "#9141ac", NULL);
    gtk_text_buffer_create_tag(A.log, "error", "foreground", "#c01c28", NULL);

    GtkWidget *sw = scrolled(w, 200);
    gtk_widget_set_vexpand(sw, TRUE);
    gtk_widget_add_css_class(sw, "frame");
    return sw;
}

GtkWidget *build_chat_page(void)
{
    GtkWidget *main = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    GtkWidget *row, *button, *w;

    set_margins(main, 10, 10, 10, 10);
    w = gtk_label_new("#");
    A.room_title = GTK_LABEL(w);
    gtk_label_set_xalign(A.room_title, 0);
    gtk_widget_add_css_class(w, "title-3");
    gtk_box_append(GTK_BOX(main), w);
    gtk_box_append(GTK_BOX(main), build_log_view());

    row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    w = gtk_entry_new();
    A.message = GTK_EDITABLE(w);
    gtk_entry_set_placeholder_text(GTK_ENTRY(w), "메시지 입력 후 Enter");
    gtk_accessible_update_property(GTK_ACCESSIBLE(w), GTK_ACCESSIBLE_PROPERTY_LABEL, "메시지", -1);
    gtk_widget_set_hexpand(w, TRUE);
    g_signal_connect(w, "activate", G_CALLBACK(on_send_message), NULL);
    gtk_box_append(GTK_BOX(row), w);
    button = gtk_button_new_with_label("보내기");
    gtk_widget_add_css_class(button, "suggested-action");
    g_signal_connect(button, "clicked", G_CALLBACK(on_send_message), NULL);
    gtk_box_append(GTK_BOX(row), button);
    button = gtk_button_new_with_label("로그아웃");
    g_signal_connect(button, "clicked", G_CALLBACK(on_logout), NULL);
    gtk_box_append(GTK_BOX(row), button);
    gtk_box_append(GTK_BOX(main), row);
    return main;
}
