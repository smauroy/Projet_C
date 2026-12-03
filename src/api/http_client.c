#include "http_client.h"

#include <curl/curl.h>
#include <string.h>

#define HTTP_CONNECT_TIMEOUT_SECONDS 5L
#define HTTP_TOTAL_TIMEOUT_SECONDS 30L
#define HTTP_MAX_RESPONSE_BYTES (1024U * 1024U)

typedef struct {
    GString *body;
    gboolean too_large;
} ResponseBuffer;

G_DEFINE_QUARK(http-client-error-quark, http_client_error)

static gsize curl_initialized;

static gboolean
ensure_curl_initialized(GError **error)
{
    if (g_once_init_enter(&curl_initialized)) {
        CURLcode result = curl_global_init(CURL_GLOBAL_DEFAULT);
        g_once_init_leave(&curl_initialized, result == CURLE_OK ? 1U : 2U);
    }

    if (curl_initialized != 1U) {
        g_set_error_literal(error, HTTP_CLIENT_ERROR, HTTP_CLIENT_ERROR_NETWORK,
                            "Impossible d'initialiser libcurl.");
        return FALSE;
    }
    return TRUE;
}

static size_t
receive_body(char *data, size_t size, size_t count, void *user_data)
{
    ResponseBuffer *buffer = user_data;
    if (size != 0 && count > G_MAXSIZE / size) {
        buffer->too_large = TRUE;
        return 0;
    }
    size_t bytes = size * count;

    if (bytes > HTTP_MAX_RESPONSE_BYTES - buffer->body->len) {
        buffer->too_large = TRUE;
        return 0;
    }
    g_string_append_len(buffer->body, data, (gssize)bytes);
    return bytes;
}

HttpResponse *
http_client_post_json(const gchar *url, const gchar *json_body, GError **error)
{
    CURL *curl;
    struct curl_slist *headers = NULL;
    CURLcode result;
    ResponseBuffer buffer = { g_string_new(NULL), FALSE };
    HttpResponse *response = NULL;
    long status_code = 0;

    if (url == NULL || *url == '\0' || json_body == NULL) {
        g_set_error_literal(error, HTTP_CLIENT_ERROR,
                            HTTP_CLIENT_ERROR_INVALID_ARGUMENT,
                            "L'URL et le corps JSON sont obligatoires.");
        g_string_free(buffer.body, TRUE);
        return NULL;
    }
    if (!ensure_curl_initialized(error)) {
        g_string_free(buffer.body, TRUE);
        return NULL;
    }

    curl = curl_easy_init();
    if (curl == NULL) {
        g_set_error_literal(error, HTTP_CLIENT_ERROR, HTTP_CLIENT_ERROR_NETWORK,
                            "Impossible de créer une requête HTTP.");
        g_string_free(buffer.body, TRUE);
        return NULL;
    }

    headers = curl_slist_append(headers, "Content-Type: application/json; charset=utf-8");
    if (headers == NULL) {
        g_set_error_literal(error, HTTP_CLIENT_ERROR, HTTP_CLIENT_ERROR_NETWORK,
                            "Impossible d'allouer les en-têtes HTTP.");
        curl_easy_cleanup(curl);
        g_string_free(buffer.body, TRUE);
        return NULL;
    }
    {
        struct curl_slist *with_accept = curl_slist_append(headers, "Accept: application/json");
        if (with_accept == NULL) {
            g_set_error_literal(error, HTTP_CLIENT_ERROR, HTTP_CLIENT_ERROR_NETWORK,
                                "Impossible d'allouer les en-têtes HTTP.");
            curl_slist_free_all(headers);
            curl_easy_cleanup(curl);
            g_string_free(buffer.body, TRUE);
            return NULL;
        }
        headers = with_accept;
    }
    curl_easy_setopt(curl, CURLOPT_URL, url);
    curl_easy_setopt(curl, CURLOPT_POST, 1L);
    curl_easy_setopt(curl, CURLOPT_POSTFIELDS, json_body);
    curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE_LARGE, (curl_off_t)strlen(json_body));
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, receive_body);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &buffer);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, HTTP_CONNECT_TIMEOUT_SECONDS);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, HTTP_TOTAL_TIMEOUT_SECONDS);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);

    result = curl_easy_perform(curl);
    if (result == CURLE_OK)
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status_code);

    if (result != CURLE_OK) {
        if (buffer.too_large) {
            g_set_error_literal(error, HTTP_CLIENT_ERROR,
                                HTTP_CLIENT_ERROR_RESPONSE_TOO_LARGE,
                                "La réponse HTTP dépasse la limite de 1 Mio.");
        } else if (result == CURLE_OPERATION_TIMEDOUT) {
            g_set_error_literal(error, HTTP_CLIENT_ERROR, HTTP_CLIENT_ERROR_TIMEOUT,
                                "La requête HTTP a expiré.");
        } else {
            g_set_error(error, HTTP_CLIENT_ERROR, HTTP_CLIENT_ERROR_NETWORK,
                        "Échec de la requête HTTP : %s", curl_easy_strerror(result));
        }
    } else {
        response = g_new0(HttpResponse, 1);
        response->status_code = status_code;
        response->body_length = buffer.body->len;
        response->body = g_string_free(buffer.body, FALSE);
        buffer.body = NULL;
    }

    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);
    if (buffer.body != NULL)
        g_string_free(buffer.body, TRUE);
    return response;
}

void
http_response_free(HttpResponse *response)
{
    if (response == NULL)
        return;
    g_free(response->body);
    g_free(response);
}
