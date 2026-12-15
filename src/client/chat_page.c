#include <string.h>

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
    clear_files();
    text = g_strdup_printf("── %s 방에 들어왔습니다 ──", A.room);
    append_log("info", NULL, text);
    g_free(text);
}

void update_rooms(char *args)
{
    char **items = g_strsplit(args, " ", -1);

    gtk_list_box_remove_all(A.rooms);
    for (char **it = items; *it != NULL; it++) {
        char *colon = strrchr(*it, ':');
        if (colon == NULL)
            continue;
        *colon = '\0';
        char *text = g_strdup_printf("%s  (%s명)", *it, colon + 1);
        GtkWidget *label = gtk_label_new(text);
        gtk_label_set_xalign(GTK_LABEL(label), 0);
        g_object_set_data_full(G_OBJECT(label), "room", g_strdup(*it), g_free);
        gtk_list_box_append(A.rooms, label);
        if (g_strcmp0(*it, A.room) == 0)
            gtk_list_box_select_row(A.rooms, GTK_LIST_BOX_ROW(gtk_widget_get_parent(label)));
        g_free(text);
    }
    g_strfreev(items);
}

void update_users(char **names)
{
    gtk_list_box_remove_all(A.users);
    for (char **it = names; *it != NULL; it++) {
        char *text = g_strcmp0(*it, A.me) == 0 ? g_strdup_printf("%s (나)", *it) : g_strdup(*it);
        GtkWidget *label = gtk_label_new(text);
        gtk_label_set_xalign(GTK_LABEL(label), 0);
        gtk_list_box_append(A.users, label);
        g_free(text);
    }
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

static void on_create_room(GtkWidget *widget, gpointer data)
{
    const char *name = gtk_editable_get_text(A.new_room);

    (void)widget, (void)data;
    if (name[0] == '\0')
        return;
    send_command("CREATE %s", name);
    gtk_editable_set_text(A.new_room, "");
}

static void on_room_activated(GtkListBox *box, GtkListBoxRow *row, gpointer data)
{
    const char *room = g_object_get_data(G_OBJECT(gtk_list_box_row_get_child(row)), "room");

    (void)box, (void)data;
    if (room != NULL && g_strcmp0(room, A.room) != 0)
        send_command("JOIN %s", room);
}

static void on_logout(GtkWidget *widget, gpointer data)
{
    (void)widget, (void)data;
    disconnect();
    show_login_page("로그아웃했습니다.", FALSE);
}

static GtkWidget *section_label(const char *text)
{
    GtkWidget *label = gtk_label_new(text);

    gtk_label_set_xalign(GTK_LABEL(label), 0);
    gtk_widget_add_css_class(label, "heading");
    return label;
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

static GtkWidget *build_side_panel(void)
{
    GtkWidget *side = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    GtkWidget *row, *button, *w;

    set_margins(side, 10, 10, 10, 6);
    gtk_box_append(GTK_BOX(side), section_label("채팅방 (눌러서 이동)"));
    w = gtk_list_box_new();
    A.rooms = GTK_LIST_BOX(w);
    gtk_list_box_set_activate_on_single_click(A.rooms, TRUE);
    g_signal_connect(w, "row-activated", G_CALLBACK(on_room_activated), NULL);
    gtk_widget_add_css_class(w, "boxed-list");
    gtk_box_append(GTK_BOX(side), scrolled(w, 140));

    row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
    w = gtk_entry_new();
    A.new_room = GTK_EDITABLE(w);
    gtk_entry_set_placeholder_text(GTK_ENTRY(w), "새 방 이름");
    gtk_accessible_update_property(GTK_ACCESSIBLE(w), GTK_ACCESSIBLE_PROPERTY_LABEL, "새 방 이름", -1);
    gtk_widget_set_hexpand(w, TRUE);
    g_signal_connect(w, "activate", G_CALLBACK(on_create_room), NULL);
    button = gtk_button_new_with_label("만들기");
    g_signal_connect(button, "clicked", G_CALLBACK(on_create_room), NULL);
    gtk_box_append(GTK_BOX(row), w);
    gtk_box_append(GTK_BOX(row), button);
    gtk_box_append(GTK_BOX(side), row);

    gtk_box_append(GTK_BOX(side), section_label("참여자"));
    w = gtk_list_box_new();
    A.users = GTK_LIST_BOX(w);
    gtk_list_box_set_selection_mode(A.users, GTK_SELECTION_NONE);
    GtkWidget *users_scroll = scrolled(w, 120);
    gtk_widget_set_vexpand(users_scroll, TRUE);
    gtk_box_append(GTK_BOX(side), users_scroll);

    button = gtk_button_new_with_label("로그아웃");
    g_signal_connect(button, "clicked", G_CALLBACK(on_logout), NULL);
    gtk_box_append(GTK_BOX(side), button);
    return side;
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
    GtkWidget *paned = gtk_paned_new(GTK_ORIENTATION_HORIZONTAL);
    GtkWidget *main = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    GtkWidget *row, *button, *w;

    set_margins(main, 10, 10, 6, 10);
    w = gtk_label_new("#");
    A.room_title = GTK_LABEL(w);
    gtk_label_set_xalign(A.room_title, 0);
    gtk_widget_add_css_class(w, "title-3");
    gtk_box_append(GTK_BOX(main), w);
    gtk_box_append(GTK_BOX(main), build_log_view());
    gtk_box_append(GTK_BOX(main), section_label("이 방의 파일"));
    gtk_box_append(GTK_BOX(main), build_files_list());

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
    button = gtk_button_new_with_label("파일 보내기…");
    g_signal_connect(button, "clicked", G_CALLBACK(on_send_file), NULL);
    gtk_box_append(GTK_BOX(row), button);
    gtk_box_append(GTK_BOX(main), row);

    gtk_paned_set_start_child(GTK_PANED(paned), build_side_panel());
    gtk_paned_set_end_child(GTK_PANED(paned), main);
    gtk_paned_set_resize_start_child(GTK_PANED(paned), FALSE);
    gtk_paned_set_shrink_start_child(GTK_PANED(paned), FALSE);
    gtk_paned_set_position(GTK_PANED(paned), 230);
    return paned;
}
