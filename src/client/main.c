#include "client.h"

app_t A = { .fd = -1 };

static gboolean on_close_request(GtkWindow *window, gpointer data)
{
    (void)window, (void)data;
    disconnect();
    A.shutting_down = TRUE;
    return FALSE;
}

static void activate(GtkApplication *app, gpointer data)
{
    char **conn = data;
    GtkWidget *window = gtk_application_window_new(app);
    GtkWidget *stack = gtk_stack_new();
    GtkCssProvider *css = gtk_css_provider_new();

    A.window = GTK_WINDOW(window);
    A.stack = GTK_STACK(stack);
    gtk_window_set_title(A.window, APP_TITLE);
    gtk_window_set_default_size(A.window, 860, 600);
    gtk_css_provider_load_from_string(css, ".error { color: #c01c28; }");
    gtk_style_context_add_provider_for_display(gdk_display_get_default(), GTK_STYLE_PROVIDER(css),
                                               GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(css);

    gtk_stack_set_transition_type(A.stack, GTK_STACK_TRANSITION_TYPE_CROSSFADE);
    gtk_stack_add_named(A.stack, build_login_page(conn[0], conn[1]), "login");
    gtk_stack_add_named(A.stack, build_chat_page(), "chat");
    gtk_window_set_child(A.window, stack);
    g_signal_connect(window, "close-request", G_CALLBACK(on_close_request), NULL);
    gtk_window_present(A.window);
    gtk_widget_grab_focus(GTK_WIDGET(A.user));
}

int main(int argc, char *argv[])
{
    char *conn[2] = { argc > 1 ? argv[1] : "127.0.0.1", argc > 2 ? argv[2] : MSG_DEFAULT_PORT };
    GtkApplication *app = gtk_application_new("kr.ac.deu.osp.Team5Messenger", G_APPLICATION_NON_UNIQUE);
    int status;

    files_init();
    g_signal_connect(app, "activate", G_CALLBACK(activate), conn);
    status = g_application_run(G_APPLICATION(app), 1, argv);
    disconnect();
    files_cleanup();
    g_object_unref(app);
    return status;
}
