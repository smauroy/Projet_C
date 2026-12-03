#ifndef AUTOTRANSLATE_HTTP_CLIENT_H
#define AUTOTRANSLATE_HTTP_CLIENT_H

#include <glib.h>

G_BEGIN_DECLS

typedef struct {
    glong status_code;
    gchar *body; /* Propriété transférée à l'appelant. */
    gsize body_length;
} HttpResponse;

typedef enum {
    HTTP_CLIENT_ERROR_NETWORK,
    HTTP_CLIENT_ERROR_TIMEOUT,
    HTTP_CLIENT_ERROR_RESPONSE_TOO_LARGE,
    HTTP_CLIENT_ERROR_INVALID_ARGUMENT
} HttpClientError;

#define HTTP_CLIENT_ERROR (http_client_error_quark())
GQuark http_client_error_quark(void);

/* Envoie un POST JSON et retourne une réponse à libérer avec
 * http_response_free(). Les certificats TLS restent vérifiés. */
HttpResponse *http_client_post_json(const gchar *url,
                                    const gchar *json_body,
                                    GError **error);
void http_response_free(HttpResponse *response);

G_END_DECLS

#endif
