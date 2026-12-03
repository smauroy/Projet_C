#include "translator.h"

#include <json-glib/json-glib.h>

struct _Translator {
    gchar *url;
    gchar *api_key;
    TranslatorTransport transport;
    gpointer transport_data;
};

G_DEFINE_QUARK(autotranslate-error-quark, translator_error)

static HttpResponse *
default_transport(const gchar *url, const gchar *json_body,
                 gpointer user_data, GError **error)
{
    (void)user_data;
    return http_client_post_json(url, json_body, error);
}

Translator *
translator_new(const gchar *url, const gchar *api_key)
{
    Translator *translator = g_new0(Translator, 1);
    translator->url = g_strdup(url);
    translator->api_key = g_strdup(api_key);
    translator->transport = default_transport;
    return translator;
}

Translator *
translator_new_from_environment(void)
{
    return translator_new(g_getenv("AUTOTRANSLATE_API_URL"),
                          g_getenv("AUTOTRANSLATE_API_KEY"));
}

void
translator_set_transport(Translator *translator, TranslatorTransport transport,
                         gpointer user_data)
{
    g_return_if_fail(translator != NULL);
    translator->transport = transport != NULL ? transport : default_transport;
    translator->transport_data = user_data;
}

void
translator_free(Translator *translator)
{
    if (translator == NULL)
        return;
    g_free(translator->url);
    g_free(translator->api_key);
    g_free(translator);
}

static gboolean
is_supported_language(const gchar *language)
{
    return language != NULL &&
           (g_str_equal(language, "fr") || g_str_equal(language, "vi") ||
            g_str_equal(language, "en"));
}

static gboolean
is_local_http_host(const gchar *host)
{
    return host != NULL &&
           (g_ascii_strcasecmp(host, "localhost") == 0 ||
            g_ascii_strcasecmp(host, "127.0.0.1") == 0 ||
            g_ascii_strcasecmp(host, "::1") == 0);
}

static gboolean
validate_service_url(const gchar *url, GError **error)
{
    GUri *uri;
    GError *parse_error = NULL;
    const gchar *scheme, *host;
    gboolean valid;

    uri = g_uri_parse(url, G_URI_FLAGS_NONE, &parse_error);
    if (uri == NULL) {
        g_set_error(error, TRANSLATOR_ERROR, TRANSLATOR_ERROR_CONFIGURATION,
                    "AUTOTRANSLATE_API_URL est invalide : %s", parse_error->message);
        g_clear_error(&parse_error);
        return FALSE;
    }
    scheme = g_uri_get_scheme(uri);
    host = g_uri_get_host(uri);
    valid = host != NULL && scheme != NULL &&
            g_uri_get_userinfo(uri) == NULL &&
            (g_uri_get_query(uri) == NULL || *g_uri_get_query(uri) == '\0') &&
            (g_uri_get_fragment(uri) == NULL || *g_uri_get_fragment(uri) == '\0') &&
            (g_ascii_strcasecmp(scheme, "https") == 0 ||
             (g_ascii_strcasecmp(scheme, "http") == 0 && is_local_http_host(host)));
    g_uri_unref(uri);
    if (!valid) {
        g_set_error_literal(error, TRANSLATOR_ERROR, TRANSLATOR_ERROR_CONFIGURATION,
                            "Utilisez HTTPS pour un serveur distant ; HTTP est réservé à localhost et à la boucle locale.");
    }
    return valid;
}

static gchar *
build_translate_url(const gchar *base_url)
{
    gchar *trimmed = g_strdup(base_url);
    gsize length = strlen(trimmed);
    while (length > 0 && trimmed[length - 1] == '/')
        trimmed[--length] = '\0';
    if (g_str_has_suffix(trimmed, "/translate"))
        return trimmed;
    {
        gchar *url = g_strconcat(trimmed, "/translate", NULL);
        g_free(trimmed);
        return url;
    }
}

static gchar *
build_request_json(const Translator *translator, const gchar *text,
                    const gchar *source, const gchar *target)
{
    JsonBuilder *builder = json_builder_new();
    JsonGenerator *generator;
    JsonNode *root;
    gchar *json;

    json_builder_begin_object(builder);
    json_builder_set_member_name(builder, "q");
    json_builder_add_string_value(builder, text);
    json_builder_set_member_name(builder, "source");
    json_builder_add_string_value(builder, source);
    json_builder_set_member_name(builder, "target");
    json_builder_add_string_value(builder, target);
    json_builder_set_member_name(builder, "format");
    json_builder_add_string_value(builder, "text");
    if (translator->api_key != NULL && *translator->api_key != '\0') {
        json_builder_set_member_name(builder, "api_key");
        json_builder_add_string_value(builder, translator->api_key);
    }
    json_builder_end_object(builder);

    root = json_builder_get_root(builder);
    generator = json_generator_new();
    json_generator_set_root(generator, root);
    json = json_generator_to_data(generator, NULL);
    json_node_free(root);
    g_object_unref(generator);
    g_object_unref(builder);
    return json;
}

static gboolean
check_http_status(glong status, GError **error)
{
    if (status >= 200 && status < 300)
        return TRUE;
    if (status == 401 || status == 403) {
        g_set_error(error, TRANSLATOR_ERROR, TRANSLATOR_ERROR_AUTHENTICATION,
                    "Le service a refusé l'authentification (HTTP %ld).", status);
    } else if (status == 429) {
        g_set_error_literal(error, TRANSLATOR_ERROR, TRANSLATOR_ERROR_RATE_LIMIT,
                            "Le service limite les requêtes (HTTP 429).");
    } else if (status >= 500) {
        g_set_error(error, TRANSLATOR_ERROR, TRANSLATOR_ERROR_SERVER,
                    "Erreur du serveur de traduction (HTTP %ld).", status);
    } else {
        g_set_error(error, TRANSLATOR_ERROR, TRANSLATOR_ERROR_HTTP,
                    "La requête a été refusée (HTTP %ld) ; vérifiez les langues et la configuration du service.", status);
    }
    return FALSE;
}

gchar *
translator_translate(Translator *translator, const gchar *text,
                     const gchar *source_language, const gchar *target_language,
                     GError **error)
{
    gchar *url = NULL, *request_json = NULL, *translated = NULL;
    HttpResponse *response = NULL;
    JsonParser *parser = NULL;
    JsonNode *root;
    JsonObject *object;

    if (translator == NULL || text == NULL || *text == '\0' ||
        !g_utf8_validate(text, -1, NULL)) {
        g_set_error_literal(error, TRANSLATOR_ERROR, TRANSLATOR_ERROR_INVALID_INPUT,
                            "Le texte doit être non vide et encodé en UTF-8 valide.");
        return NULL;
    }
    if (!is_supported_language(source_language) ||
        !is_supported_language(target_language)) {
        g_set_error_literal(error, TRANSLATOR_ERROR, TRANSLATOR_ERROR_INVALID_INPUT,
                            "Les langues doivent utiliser l'un des codes fr, vi ou en.");
        return NULL;
    }
    if (g_str_equal(source_language, target_language)) {
        g_set_error_literal(error, TRANSLATOR_ERROR, TRANSLATOR_ERROR_INVALID_INPUT,
                            "Les langues source et cible doivent être différentes.");
        return NULL;
    }
    if (translator->url == NULL || *translator->url == '\0') {
        g_set_error_literal(error, TRANSLATOR_ERROR, TRANSLATOR_ERROR_CONFIGURATION,
                            "Configurez AUTOTRANSLATE_API_URL avant de traduire.");
        return NULL;
    }
    if (!validate_service_url(translator->url, error))
        return NULL;

    url = build_translate_url(translator->url);
    request_json = build_request_json(translator, text, source_language, target_language);
    response = translator->transport(url, request_json, translator->transport_data, error);
    if (response == NULL) {
        if (error == NULL || *error == NULL)
            g_set_error_literal(error, HTTP_CLIENT_ERROR, HTTP_CLIENT_ERROR_NETWORK,
                                "Le transport HTTP n'a retourné aucune réponse.");
        goto cleanup;
    }
    if (!check_http_status(response->status_code, error))
        goto cleanup;

    if (response->body == NULL || response->body_length == 0 ||
        !g_utf8_validate(response->body, (gssize)response->body_length, NULL)) {
        g_set_error_literal(error, TRANSLATOR_ERROR, TRANSLATOR_ERROR_INVALID_RESPONSE,
                            "Le corps de la réponse est absent ou n'est pas en UTF-8 valide.");
        goto cleanup;
    }

    parser = json_parser_new();
    if (!json_parser_load_from_data(parser, response->body,
                                    (gssize)response->body_length, error)) {
        if (error != NULL && *error != NULL)
            g_clear_error(error);
        g_set_error_literal(error, TRANSLATOR_ERROR, TRANSLATOR_ERROR_INVALID_RESPONSE,
                            "La réponse du service contient un JSON invalide.");
        goto cleanup;
    }
    root = json_parser_get_root(parser);
    if (!JSON_NODE_HOLDS_OBJECT(root)) {
        g_set_error_literal(error, TRANSLATOR_ERROR, TRANSLATOR_ERROR_INVALID_RESPONSE,
                            "La réponse JSON ne contient pas un objet.");
        goto cleanup;
    }
    object = json_node_get_object(root);
    if (!json_object_has_member(object, "translatedText") ||
        !JSON_NODE_HOLDS_VALUE(json_object_get_member(object, "translatedText")) ||
        json_node_get_value_type(json_object_get_member(object, "translatedText")) != G_TYPE_STRING) {
        g_set_error_literal(error, TRANSLATOR_ERROR, TRANSLATOR_ERROR_INVALID_RESPONSE,
                            "Le champ translatedText est absent ou invalide.");
        goto cleanup;
    }
    translated = g_strdup(json_object_get_string_member(object, "translatedText"));

cleanup:
    if (parser != NULL)
        g_object_unref(parser);
    http_response_free(response);
    g_free(request_json);
    g_free(url);
    return translated;
}
