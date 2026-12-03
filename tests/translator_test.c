#include "api/translator.h"

#include <json-glib/json-glib.h>
#include <string.h>

typedef struct {
    glong status;
    const gchar *body;
    const gchar *failure;
    gchar *url;
    gchar *json;
} FakeTransport;

static HttpResponse *
fake_transport(const gchar *url, const gchar *json, gpointer user_data,
              GError **error)
{
    FakeTransport *fake = user_data;
    g_free(fake->url);
    g_free(fake->json);
    fake->url = g_strdup(url);
    fake->json = g_strdup(json);
    if (fake->failure != NULL) {
        if (g_str_equal(fake->failure, "no-error"))
            return NULL;
        g_set_error_literal(error, HTTP_CLIENT_ERROR,
                            g_str_equal(fake->failure, "timeout")
                                ? HTTP_CLIENT_ERROR_TIMEOUT
                                : HTTP_CLIENT_ERROR_NETWORK,
                            fake->failure);
        return NULL;
    }
    HttpResponse *response = g_new0(HttpResponse, 1);
    response->status_code = fake->status;
    response->body = g_strdup(fake->body);
    response->body_length = strlen(fake->body);
    return response;
}

static Translator *
new_fake_translator(FakeTransport *fake)
{
    Translator *translator = translator_new("http://localhost:5000/", "test-key");
    translator_set_transport(translator, fake_transport, fake);
    return translator;
}

static void
fake_clear(FakeTransport *fake)
{
    g_free(fake->url);
    g_free(fake->json);
}

static void
test_request_json_and_unicode(void)
{
    FakeTransport fake = { 200, "{\"translatedText\":\"Xin chào.\"}", NULL, NULL, NULL };
    Translator *translator = new_fake_translator(&fake);
    const gchar *source = "Bonjour, \"monde\" !\nViệt Nam — café";
    GError *error = NULL;
    gchar *translated = translator_translate(translator, source, "fr", "vi", &error);
    JsonParser *parser = json_parser_new();
    JsonObject *object;

    g_assert_no_error(error);
    g_assert_cmpstr(translated, ==, "Xin chào.");
    g_assert_cmpstr(fake.url, ==, "http://localhost:5000/translate");
    g_assert_true(json_parser_load_from_data(parser, fake.json, -1, &error));
    object = json_node_get_object(json_parser_get_root(parser));
    g_assert_cmpstr(json_object_get_string_member(object, "q"), ==, source);
    g_assert_cmpstr(json_object_get_string_member(object, "source"), ==, "fr");
    g_assert_cmpstr(json_object_get_string_member(object, "target"), ==, "vi");
    g_assert_cmpstr(json_object_get_string_member(object, "format"), ==, "text");
    g_assert_cmpstr(json_object_get_string_member(object, "api_key"), ==, "test-key");

    g_free(translated);
    g_object_unref(parser);
    translator_free(translator);
    fake_clear(&fake);
}

static void
test_invalid_text_and_language(void)
{
    FakeTransport fake = { 200, "{}", NULL, NULL, NULL };
    Translator *translator = new_fake_translator(&fake);
    GError *error = NULL;
    const gchar invalid_utf8[] = { (gchar)0xff, '\0' };

    g_assert_null(translator_translate(translator, "", "fr", "en", &error));
    g_assert_error(error, TRANSLATOR_ERROR, TRANSLATOR_ERROR_INVALID_INPUT);
    g_clear_error(&error);
    g_assert_null(translator_translate(translator, invalid_utf8, "fr", "en", &error));
    g_assert_error(error, TRANSLATOR_ERROR, TRANSLATOR_ERROR_INVALID_INPUT);
    g_clear_error(&error);
    g_assert_null(translator_translate(translator, "Salut", "de", "en", &error));
    g_assert_error(error, TRANSLATOR_ERROR, TRANSLATOR_ERROR_INVALID_INPUT);
    g_clear_error(&error);
    g_assert_null(translator_translate(translator, "Salut", "fr", "fr", &error));
    g_assert_error(error, TRANSLATOR_ERROR, TRANSLATOR_ERROR_INVALID_INPUT);
    g_clear_error(&error);
    g_assert_null(fake.json);

    translator_free(translator);
    fake_clear(&fake);
}

static void
test_missing_configuration(void)
{
    Translator *translator = translator_new(NULL, NULL);
    GError *error = NULL;
    g_assert_null(translator_translate(translator, "Hello", "en", "fr", &error));
    g_assert_error(error, TRANSLATOR_ERROR, TRANSLATOR_ERROR_CONFIGURATION);
    g_clear_error(&error);
    translator_free(translator);
}

static void
test_remote_http_rejected(void)
{
    FakeTransport fake = { 200, "{\"translatedText\":\"bonjour\"}", NULL, NULL, NULL };
    Translator *translator = translator_new("http://translate.example.org", NULL);
    GError *error = NULL;
    translator_set_transport(translator, fake_transport, &fake);
    g_assert_null(translator_translate(translator, "Hello", "en", "fr", &error));
    g_assert_error(error, TRANSLATOR_ERROR, TRANSLATOR_ERROR_CONFIGURATION);
    g_assert_null(fake.json);
    g_clear_error(&error);
    translator_free(translator);
    fake_clear(&fake);
}

static void
test_invalid_and_missing_response(void)
{
    FakeTransport fake = { 200, "not-json", NULL, NULL, NULL };
    Translator *translator = new_fake_translator(&fake);
    GError *error = NULL;
    gchar *translated = translator_translate(translator, "Hello", "en", "fr", &error);
    g_assert_null(translated);
    g_assert_nonnull(error);
    g_clear_error(&error);

    fake.body = "{\"other\":\"value\"}";
    translated = translator_translate(translator, "Hello", "en", "fr", &error);
    g_assert_null(translated);
    g_assert_error(error, TRANSLATOR_ERROR, TRANSLATOR_ERROR_INVALID_RESPONSE);
    g_clear_error(&error);

    fake.body = "{\"translatedText\":42}";
    translated = translator_translate(translator, "Hello", "en", "fr", &error);
    g_assert_null(translated);
    g_assert_error(error, TRANSLATOR_ERROR, TRANSLATOR_ERROR_INVALID_RESPONSE);
    g_clear_error(&error);

    fake.body = "";
    translated = translator_translate(translator, "Hello", "en", "fr", &error);
    g_assert_null(translated);
    g_assert_error(error, TRANSLATOR_ERROR, TRANSLATOR_ERROR_INVALID_RESPONSE);
    g_clear_error(&error);
    translator_free(translator);
    fake_clear(&fake);
}

static void
test_invalid_service_url(void)
{
    FakeTransport fake = { 200, "{\"translatedText\":\"bonjour\"}", NULL, NULL, NULL };
    Translator *translator = translator_new("https://translate.example.org/api?token=x", NULL);
    GError *error = NULL;
    translator_set_transport(translator, fake_transport, &fake);
    g_assert_null(translator_translate(translator, "Hello", "en", "fr", &error));
    g_assert_error(error, TRANSLATOR_ERROR, TRANSLATOR_ERROR_CONFIGURATION);
    g_assert_null(fake.json);
    g_clear_error(&error);
    translator_free(translator);
    fake_clear(&fake);
}

static void
test_http_errors_and_transport_error(void)
{
    FakeTransport fake = { 401, "{}", NULL, NULL, NULL };
    Translator *translator = new_fake_translator(&fake);
    GError *error = NULL;
    g_assert_null(translator_translate(translator, "Hello", "en", "fr", &error));
    g_assert_error(error, TRANSLATOR_ERROR, TRANSLATOR_ERROR_AUTHENTICATION);
    g_clear_error(&error);

    fake.status = 429;
    g_assert_null(translator_translate(translator, "Hello", "en", "fr", &error));
    g_assert_error(error, TRANSLATOR_ERROR, TRANSLATOR_ERROR_RATE_LIMIT);
    g_clear_error(&error);

    fake.status = 503;
    g_assert_null(translator_translate(translator, "Hello", "en", "fr", &error));
    g_assert_error(error, TRANSLATOR_ERROR, TRANSLATOR_ERROR_SERVER);
    g_clear_error(&error);

    fake.failure = "connexion simulée impossible";
    g_assert_null(translator_translate(translator, "Hello", "en", "fr", &error));
    g_assert_error(error, HTTP_CLIENT_ERROR, HTTP_CLIENT_ERROR_NETWORK);
    g_clear_error(&error);

    fake.failure = "timeout";
    g_assert_null(translator_translate(translator, "Hello", "en", "fr", &error));
    g_assert_error(error, HTTP_CLIENT_ERROR, HTTP_CLIENT_ERROR_TIMEOUT);
    g_clear_error(&error);

    fake.failure = "no-error";
    g_assert_null(translator_translate(translator, "Hello", "en", "fr", &error));
    g_assert_error(error, HTTP_CLIENT_ERROR, HTTP_CLIENT_ERROR_NETWORK);
    g_clear_error(&error);
    translator_free(translator);
    fake_clear(&fake);
}

static void
test_invalid_utf8_response(void)
{
    const gchar invalid_body[] = { '{', '"', 'x', '"', ':', '"', (gchar)0xff, '"', '}', '\0' };
    FakeTransport fake = { 200, invalid_body, NULL, NULL, NULL };
    Translator *translator = new_fake_translator(&fake);
    GError *error = NULL;
    gchar *translated = translator_translate(translator, "Hello", "en", "fr", &error);
    g_assert_null(translated);
    g_assert_error(error, TRANSLATOR_ERROR, TRANSLATOR_ERROR_INVALID_RESPONSE);
    g_clear_error(&error);
    translator_free(translator);
    fake_clear(&fake);
}

static void
test_http_bad_request(void)
{
    FakeTransport fake = { 400, "{}", NULL, NULL, NULL };
    Translator *translator = new_fake_translator(&fake);
    GError *error = NULL;
    g_assert_null(translator_translate(translator, "Hello", "en", "fr", &error));
    g_assert_error(error, TRANSLATOR_ERROR, TRANSLATOR_ERROR_HTTP);
    g_clear_error(&error);
    translator_free(translator);
    fake_clear(&fake);
}

int
main(int argc, char **argv)
{
    g_test_init(&argc, &argv, NULL);
    g_test_add_func("/translator/request-json-unicode", test_request_json_and_unicode);
    g_test_add_func("/translator/invalid-input", test_invalid_text_and_language);
    g_test_add_func("/translator/missing-configuration", test_missing_configuration);
    g_test_add_func("/translator/remote-http-rejected", test_remote_http_rejected);
    g_test_add_func("/translator/invalid-service-url", test_invalid_service_url);
    g_test_add_func("/translator/invalid-response", test_invalid_and_missing_response);
    g_test_add_func("/translator/http-errors", test_http_errors_and_transport_error);
    g_test_add_func("/translator/http-400", test_http_bad_request);
    g_test_add_func("/translator/invalid-utf8-response", test_invalid_utf8_response);
    return g_test_run();
}
