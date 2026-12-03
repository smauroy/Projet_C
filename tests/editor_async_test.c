#include "ui/editor.h"

#include <gio/gio.h>
#include <glib/gstdio.h>
#include <string.h>

typedef struct {
    GSocketListener *listener;
    guint16 port;
    guint status;
    const gchar *body;
    guint delay_ms;
    guint request_count;
    guint accepted_requests;
} MockServer;

typedef struct {
    GtkWidget *input;
    GtkWidget *result;
    GtkWidget *button;
    GtkWidget *status;
} EditorWidgets;

static gboolean ui_timer_ran;

static gpointer
serve_translation(gpointer data)
{
    MockServer *server = data;
    GError *error = NULL;
    guint count = server->request_count > 0 ? server->request_count : 1;
    for (guint i = 0; i < count; i++) {
        GSocketConnection *connection = g_socket_listener_accept(
            server->listener, NULL, NULL, &error);
        if (connection == NULL)
            break;
        GOutputStream *output = g_io_stream_get_output_stream(G_IO_STREAM(connection));
        const gchar *reason = server->status == 200 ? "OK" : "Service Unavailable";
        gchar *reply;
        if (server->delay_ms > 0)
            g_usleep((gulong)server->delay_ms * 1000);
        reply = g_strdup_printf(
            "HTTP/1.1 %u %s\r\nContent-Type: application/json\r\nContent-Length: %zu\r\nConnection: close\r\n\r\n%s",
            server->status, reason, strlen(server->body), server->body);
        g_output_stream_write_all(output, reply, strlen(reply), NULL, NULL, &error);
        g_output_stream_flush(output, NULL, &error);
        server->accepted_requests++;
        g_free(reply);
        g_object_unref(connection);
        if (error != NULL)
            break;
    }
    g_clear_error(&error);
    return NULL;
}

static gchar *
read_text(GtkWidget *view)
{
    GtkTextIter start, end;
    GtkTextBuffer *buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(view));
    gtk_text_buffer_get_bounds(buffer, &start, &end);
    return gtk_text_buffer_get_text(buffer, &start, &end, TRUE);
}

static void
type_character_by_character(GtkWidget *view, const gchar *text)
{
    GtkTextBuffer *buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(view));
    gtk_text_buffer_set_text(buffer, "", 0);
    for (const gchar *p = text; *p != '\0'; p = g_utf8_next_char(p)) {
        GtkTextIter end;
        gtk_text_buffer_get_end_iter(buffer, &end);
        gtk_text_buffer_insert(buffer, &end, p, (gint)(g_utf8_next_char(p) - p));
    }
}

static void
run_automatic_translation(EditorWidgets *widgets, MockServer *server,
                          const gchar *input, const gchar *expected_output)
{
    GThread *server_thread = g_thread_new("mock-automatic", serve_translation, server);
    gint64 deadline = g_get_monotonic_time() + 8 * G_TIME_SPAN_SECOND;
    type_character_by_character(widgets->input, input);
    while (g_get_monotonic_time() < deadline) {
        gchar *output = read_text(widgets->result);
        gboolean done = g_str_equal(output, expected_output) &&
            !g_str_equal(gtk_label_get_text(GTK_LABEL(widgets->status)),
                         "Traduction en cours…");
        g_free(output);
        if (done)
            break;
        while (g_main_context_iteration(NULL, FALSE))
            ;
        g_usleep(1000);
    }
    g_thread_join(server_thread);
    gchar *output = read_text(widgets->result);
    g_assert_cmpstr(output, ==, expected_output);
    g_assert_cmpuint(server->accepted_requests, ==, server->request_count);
    g_free(output);
}

static void
find_widgets(GtkWidget *widget, EditorWidgets *widgets)
{
    if (GTK_IS_TEXT_VIEW(widget)) {
        if (gtk_text_view_get_editable(GTK_TEXT_VIEW(widget)))
            widgets->input = widget;
        else
            widgets->result = widget;
    } else if (GTK_IS_BUTTON(widget) &&
               g_strcmp0(gtk_button_get_label(GTK_BUTTON(widget)), "Traduire") == 0) {
        widgets->button = widget;
    } else if (GTK_IS_LABEL(widget) &&
               g_strcmp0(gtk_label_get_text(GTK_LABEL(widget)), "Prêt.") == 0) {
        widgets->status = widget;
    }

    for (GtkWidget *child = gtk_widget_get_first_child(widget);
         child != NULL;
         child = gtk_widget_get_next_sibling(child))
        find_widgets(child, widgets);
}

static gboolean
mark_ui_responsive(gpointer data)
{
    (void)data;
    ui_timer_ran = TRUE;
    return G_SOURCE_REMOVE;
}

static void
run_translation(EditorWidgets *widgets, MockServer *server,
                const gchar *expected_status_prefix)
{
    GThread *server_thread;
    gint64 deadline;

    server_thread = g_thread_new("mock-translation", serve_translation, server);

    ui_timer_ran = FALSE;
    g_timeout_add(1, mark_ui_responsive, NULL);
    g_signal_emit_by_name(widgets->button, "clicked");
    g_assert_false(gtk_widget_get_sensitive(widgets->button));

    deadline = g_get_monotonic_time() + 8 * G_TIME_SPAN_SECOND;
    while (g_get_monotonic_time() < deadline) {
        const gchar *status = gtk_label_get_text(GTK_LABEL(widgets->status));
        if (g_str_has_prefix(status, expected_status_prefix) &&
            gtk_widget_get_sensitive(widgets->button))
            break;
        while (g_main_context_iteration(NULL, FALSE))
            ;
        g_usleep(1000);
    }

    g_assert_true(ui_timer_ran);
    g_assert_true(gtk_widget_get_sensitive(widgets->button));
    g_assert_true(g_str_has_prefix(gtk_label_get_text(GTK_LABEL(widgets->status)),
                                   expected_status_prefix));
    g_thread_join(server_thread);
}

static void
test_async_success_and_api_failure(void)
{
    GError *error = NULL;
    gchar *old_cwd;
    gchar *temporary_directory;
    gchar *history_path;
    gchar *api_url;
    GSocketListener *listener;
    guint16 port;
    GtkWidget *window;
    GtkWidget *editor;
    Config config = { .historique = "src/storage" };
    EditorWidgets widgets = {0};
    MockServer success = { .status = 200,
        .body = "{\"translatedText\":\"Xin chào\"}", .delay_ms = 300 };
    MockServer failure = { .status = 503, .body = "{}", .delay_ms = 300 };
    MockServer automatic = { .status = 200,
        .body = "{\"translatedText\":\"Xin chào\"}", .delay_ms = 100,
        .request_count = 2 };
    MockServer edited = { .status = 200,
        .body = "{\"translatedText\":\"Bonsoir traduit\"}", .delay_ms = 100,
        .request_count = 1 };
    MockServer deleted = { .status = 200,
        .body = "{\"translatedText\":\"Ne doit pas apparaître\"}",
        .delay_ms = 400, .request_count = 1 };
    MockServer burst = { .status = 200,
        .body = "{\"translatedText\":\"Vraiment ?!\"}", .delay_ms = 100,
        .request_count = 1 };
    MockServer replaced = { .status = 200,
        .body = "{\"translatedText\":\"Vraiment ?\"}", .delay_ms = 100,
        .request_count = 1 };

    old_cwd = g_get_current_dir();
    temporary_directory = g_dir_make_tmp("autotranslate-ui-test-XXXXXX", &error);
    g_assert_no_error(error);
    g_assert_nonnull(temporary_directory);
    g_assert_cmpint(g_chdir(temporary_directory), ==, 0);
    g_assert_cmpint(g_mkdir_with_parents("src/storage", 0700), ==, 0);

    listener = g_socket_listener_new();
    port = g_socket_listener_add_any_inet_port(listener, NULL, &error);
    g_assert_no_error(error);
    g_assert_cmpuint(port, >, 0);
    api_url = g_strdup_printf("http://127.0.0.1:%u", port);
    g_setenv("AUTOTRANSLATE_API_URL", api_url, TRUE);
    g_unsetenv("AUTOTRANSLATE_API_KEY");
    success.listener = listener;
    failure.listener = listener;
    automatic.listener = listener;
    edited.listener = listener;
    deleted.listener = listener;
    burst.listener = listener;
    replaced.listener = listener;

    if (!gtk_init_check()) {
        g_test_skip("A GTK display is not available in this environment.");
        g_socket_listener_close(listener);
        g_object_unref(listener);
        g_chdir(old_cwd);
        g_rmdir("src/storage");
        g_rmdir("src");
        g_rmdir(temporary_directory);
        g_free(api_url);
        g_free(temporary_directory);
        g_free(old_cwd);
        return;
    }

    window = gtk_window_new();
    editor = editor_new(&config);
    gtk_window_set_child(GTK_WINDOW(window), editor);
    find_widgets(editor, &widgets);
    g_assert_nonnull(widgets.input);
    g_assert_nonnull(widgets.result);
    g_assert_nonnull(widgets.button);
    g_assert_nonnull(widgets.status);

    gtk_text_buffer_set_text(
        gtk_text_view_get_buffer(GTK_TEXT_VIEW(widgets.input)), "Bonjour", -1);
    run_translation(&widgets, &success, "Traduction terminée");
    GtkTextIter start;
    GtkTextIter end;
    GtkTextBuffer *result_buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(widgets.result));
    gtk_text_buffer_get_bounds(result_buffer, &start, &end);
    gchar *result_text = gtk_text_buffer_get_text(result_buffer, &start, &end, TRUE);
    g_assert_cmpstr(result_text, ==, "Xin chào");
    g_free(result_text);
    history_path = g_build_filename(temporary_directory, "src/storage/history.txt", NULL);
    gchar *history = NULL;
    gsize history_length = 0;
    g_assert_true(g_file_get_contents(history_path, &history, &history_length, &error));
    g_assert_no_error(error);
    g_assert_nonnull(strstr(history, "Xin chào"));
    g_free(history);

    run_translation(&widgets, &failure, "Échec de la traduction");
    gtk_text_buffer_get_bounds(result_buffer, &start, &end);
    result_text = gtk_text_buffer_get_text(result_buffer, &start, &end, TRUE);
    g_assert_cmpstr(result_text, ==, "Xin chào");
    g_free(result_text);
    /* A punctuation burst typed one code point at a time yields one request. */
    run_automatic_translation(&widgets, &burst, "Vraiment?!", "Vraiment ?!");
    /* Replacing a final mark invalidates that cached translation. */
    run_automatic_translation(&widgets, &replaced, "Vraiment?", "Vraiment ?");
    type_character_by_character(widgets.input, "Vraiment");
    gint64 punctuation_deadline = g_get_monotonic_time() + 300 * G_TIME_SPAN_MILLISECOND;
    while (g_get_monotonic_time() < punctuation_deadline) {
        while (g_main_context_iteration(NULL, FALSE))
            ;
        g_usleep(1000);
    }
    result_text = read_text(widgets.result);
    g_assert_cmpstr(result_text, ==, "");
    g_free(result_text);

    /* A sentence without a final period stays untranslated. */
    gtk_text_buffer_set_text(gtk_text_view_get_buffer(GTK_TEXT_VIEW(widgets.input)),
                             "Texte incomplet", -1);
    gint64 incomplete_deadline = g_get_monotonic_time() + 300 * G_TIME_SPAN_MILLISECOND;
    while (g_get_monotonic_time() < incomplete_deadline) {
        while (g_main_context_iteration(NULL, FALSE))
            ;
        g_usleep(1000);
    }
    result_text = read_text(widgets.result);
    g_assert_cmpstr(result_text, ==, "");
    g_free(result_text);
    run_automatic_translation(&widgets, &automatic, "Bonjour. Salut.",
                              "Xin chào Xin chào");
    /* Editing only the second phrase retains the first cached translation. */
    run_automatic_translation(&widgets, &edited, "Bonjour. Bonsoir.",
                              "Xin chào Bonsoir traduit");

    GThread *deleted_thread = g_thread_new("mock-deleted", serve_translation, &deleted);
    gtk_text_buffer_set_text(gtk_text_view_get_buffer(GTK_TEXT_VIEW(widgets.input)),
                             "Phrase supprimée.", -1);
    gint64 delete_deadline = g_get_monotonic_time() + 220 * G_TIME_SPAN_MILLISECOND;
    while (g_get_monotonic_time() < delete_deadline) {
        while (g_main_context_iteration(NULL, FALSE))
            ;
        g_usleep(1000);
    }
    gtk_text_buffer_set_text(gtk_text_view_get_buffer(GTK_TEXT_VIEW(widgets.input)),
                             "", -1);
    g_thread_join(deleted_thread);
    gint64 callback_deadline = g_get_monotonic_time() + G_TIME_SPAN_SECOND;
    while (g_get_monotonic_time() < callback_deadline) {
        while (g_main_context_iteration(NULL, FALSE))
            ;
        g_usleep(1000);
    }
    result_text = read_text(widgets.result);
    g_assert_cmpstr(result_text, ==, "");
    g_assert_cmpuint(deleted.accepted_requests, ==, 1);
    g_free(result_text);

    gtk_window_destroy(GTK_WINDOW(window));
    g_socket_listener_close(listener);
    g_object_unref(listener);
    g_chdir(old_cwd);
    g_remove(history_path);
    gchar *binary_history_path = g_build_filename(temporary_directory,
                                                  "src/storage/history.bin", NULL);
    g_remove(binary_history_path);
    gchar *storage_directory = g_build_filename(temporary_directory,
                                                "src/storage", NULL);
    g_rmdir(storage_directory);
    gchar *src_directory = g_build_filename(temporary_directory, "src", NULL);
    g_rmdir(src_directory);
    g_rmdir(temporary_directory);
    g_free(storage_directory);
    g_free(src_directory);
    g_free(binary_history_path);
    g_free(history_path);
    g_free(api_url);
    g_free(temporary_directory);
    g_free(old_cwd);
}

int
main(int argc, char **argv)
{
    g_test_init(&argc, &argv, NULL);
    g_test_add_func("/editor/async-success-and-api-failure",
                    test_async_success_and_api_failure);
    return g_test_run();
}
