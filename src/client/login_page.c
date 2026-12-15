#include "client.h"

void set_login_status(const char *text, gboolean error)
{
    gtk_label_set_text(A.login_status, text);
    if (error)
        gtk_widget_add_css_class(GTK_WIDGET(A.login_status), "error");
    else
        gtk_widget_remove_css_class(GTK_WIDGET(A.login_status), "error");
}

void show_login_page(const char *text, gboolean error)
{
    gtk_stack_set_visible_child_name(A.stack, "login");
    gtk_window_set_title(A.window, APP_TITLE);
    if (text != NULL)
        set_login_status(text, error);
}

static void on_login_or_register(GtkWidget *widget, gpointer data)
{
    gboolean is_register = GPOINTER_TO_INT(data);
    const char *user = gtk_editable_get_text(A.user);
    const char *password = gtk_editable_get_text(A.password);

    (void)widget;
    if (user[0] == '\0' || password[0] == '\0') {
        set_login_status("사용자 이름과 비밀번호를 입력하세요.", TRUE);
        return;
    }
    if (!ensure_connected())
        return;
    set_login_status(is_register ? "가입 요청 중…" : "로그인 중…", FALSE);
    send_command("%s %s %s", is_register ? "REGISTER" : "LOGIN", user, password);
}

static GtkEditable *labeled_entry(GtkGrid *grid, int row, const char *label_text, const char *value,
                                  gboolean password)
{
    GtkWidget *label = gtk_label_new(label_text);
    GtkWidget *entry = password ? gtk_password_entry_new() : gtk_entry_new();

    gtk_label_set_xalign(GTK_LABEL(label), 1);
    gtk_widget_set_hexpand(entry, TRUE);
    gtk_editable_set_text(GTK_EDITABLE(entry), value);
    if (password)
        gtk_password_entry_set_show_peek_icon(GTK_PASSWORD_ENTRY(entry), TRUE);
    gtk_accessible_update_property(GTK_ACCESSIBLE(entry), GTK_ACCESSIBLE_PROPERTY_LABEL, label_text, -1);
    gtk_grid_attach(grid, label, 0, row, 1, 1);
    gtk_grid_attach(grid, entry, 1, row, 1, 1);
    return GTK_EDITABLE(entry);
}

GtkWidget *build_login_page(const char *host, const char *port)
{
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    GtkWidget *title = gtk_label_new(APP_TITLE);
    GtkWidget *grid = gtk_grid_new();
    GtkWidget *buttons = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *login = gtk_button_new_with_label("로그인");
    GtkWidget *join = gtk_button_new_with_label("회원가입");
    GtkWidget *status = gtk_label_new("서버에 로그인하거나 새 사용자로 가입하세요.");

    gtk_widget_set_halign(box, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(box, GTK_ALIGN_CENTER);
    gtk_widget_set_size_request(box, 360, -1);
    gtk_widget_add_css_class(title, "title-1");
    gtk_grid_set_row_spacing(GTK_GRID(grid), 8);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 8);
    A.host = labeled_entry(GTK_GRID(grid), 0, "서버", host, FALSE);
    A.port = labeled_entry(GTK_GRID(grid), 1, "포트", port, FALSE);
    A.user = labeled_entry(GTK_GRID(grid), 2, "사용자", "", FALSE);
    A.password = labeled_entry(GTK_GRID(grid), 3, "비밀번호", "", TRUE);
    g_signal_connect(A.password, "activate", G_CALLBACK(on_login_or_register), GINT_TO_POINTER(FALSE));

    gtk_widget_add_css_class(login, "suggested-action");
    g_signal_connect(login, "clicked", G_CALLBACK(on_login_or_register), GINT_TO_POINTER(FALSE));
    g_signal_connect(join, "clicked", G_CALLBACK(on_login_or_register), GINT_TO_POINTER(TRUE));
    gtk_widget_set_hexpand(login, TRUE);
    gtk_widget_set_hexpand(join, TRUE);
    gtk_box_append(GTK_BOX(buttons), join);
    gtk_box_append(GTK_BOX(buttons), login);

    A.login_status = GTK_LABEL(status);
    gtk_label_set_wrap(A.login_status, TRUE);
    gtk_box_append(GTK_BOX(box), title);
    gtk_box_append(GTK_BOX(box), grid);
    gtk_box_append(GTK_BOX(box), buttons);
    gtk_box_append(GTK_BOX(box), status);
    return box;
}
