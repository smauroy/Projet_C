#include "api/http_client.h"

#include <gio/gio.h>
#include <string.h>

typedef struct {
    GSocketListener *listener;
    guint16 port;
    const gchar *body;
    guint status;
} TestServer;

static gpointer
serve_one_request(gpointer data)
{
    TestServer *server = data;
    GError *error = NULL;
    GSocketConnection *connection = g_socket_listener_accept(server->listener,
                                                              NULL, NULL, &error);
    if (connection != NULL) {
        GOutputStream *output = g_io_stream_get_output_stream(G_IO_STREAM(connection));
        const gchar *reason = server->status == 200 ? "OK" : "Error";
        gchar *reply = g_strdup_printf("HTTP/1.1 %u %s\r\nContent-Type: application/json\r\nContent-Length: %zu\r\nConnection: close\r\n\r\n%s",
                                       server->status, reason, strlen(server->body), server->body);
        g_output_stream_write_all(output, reply, strlen(reply), NULL, NULL, NULL);
        g_output_stream_flush(output, NULL, NULL);
        g_free(reply);
        g_object_unref(connection);
    }
    g_clear_error(&error);
    return NULL;
}

static void
test_post_response(void)
{
    GError *error = NULL;
    TestServer server = { g_socket_listener_new(), 0, "{\"ok\":true}", 200 };
    GThread *thread;
    gchar *url;
    HttpResponse *response;

    server.port = g_socket_listener_add_any_inet_port(server.listener, NULL, &error);
    g_assert_no_error(error);
    g_assert_cmpuint(server.port, >, 0);
    thread = g_thread_new("http-test-server", serve_one_request, &server);
    url = g_strdup_printf("http://127.0.0.1:%u/test", server.port);
    response = http_client_post_json(url, "{\"q\":\"é\"}", &error);
    g_assert_no_error(error);
    g_assert_nonnull(response);
    g_assert_cmpint(response->status_code, ==, 200);
    g_assert_cmpstr(response->body, ==, server.body);
    http_response_free(response);
    g_thread_join(thread);
    g_socket_listener_close(server.listener);
    g_object_unref(server.listener);
    g_free(url);
}

static void
test_invalid_arguments(void)
{
    GError *error = NULL;
    g_assert_null(http_client_post_json(NULL, "{}", &error));
    g_assert_error(error, HTTP_CLIENT_ERROR, HTTP_CLIENT_ERROR_INVALID_ARGUMENT);
    g_clear_error(&error);
}

int
main(int argc, char **argv)
{
    g_test_init(&argc, &argv, NULL);
    g_test_add_func("/http/post-response", test_post_response);
    g_test_add_func("/http/invalid-arguments", test_invalid_arguments);
    return g_test_run();
}
