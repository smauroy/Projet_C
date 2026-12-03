#ifndef AUTOTRANSLATE_TRANSLATOR_H
#define AUTOTRANSLATE_TRANSLATOR_H

#include "http_client.h"

G_BEGIN_DECLS

typedef struct _Translator Translator;

typedef enum {
    TRANSLATOR_ERROR_INVALID_INPUT,
    TRANSLATOR_ERROR_CONFIGURATION,
    TRANSLATOR_ERROR_HTTP,
    TRANSLATOR_ERROR_AUTHENTICATION,
    TRANSLATOR_ERROR_RATE_LIMIT,
    TRANSLATOR_ERROR_SERVER,
    TRANSLATOR_ERROR_INVALID_RESPONSE
} TranslatorError;

#define TRANSLATOR_ERROR (translator_error_quark())
GQuark translator_error_quark(void);

/* Le callback retourne une réponse nouvellement allouée. Le moteur la libère. */
typedef HttpResponse *(*TranslatorTransport)(const gchar *url,
                                             const gchar *json_body,
                                             gpointer user_data,
                                             GError **error);

/* url est l'URL de base du service ; /translate y est ajouté si nécessaire.
 * Les valeurs sont copiées. La clé peut être NULL. */
Translator *translator_new(const gchar *url, const gchar *api_key);
/* Lit AUTOTRANSLATE_API_URL et AUTOTRANSLATE_API_KEY. Aucun serveur distant
 * implicite n'est utilisé lorsque l'URL est absente. */
Translator *translator_new_from_environment(void);
/* Le callback et user_data restent empruntés pendant la vie du Translator. */
void translator_set_transport(Translator *translator,
                              TranslatorTransport transport,
                              gpointer user_data);
void translator_free(Translator *translator);

/* Retourne une chaîne nouvellement allouée à libérer avec g_free(), ou NULL
 * avec error renseignée. Les langues prises en charge côté client sont fr,
 * vi et en ; le serveur peut proposer un sous-ensemble seulement. */
gchar *translator_translate(Translator *translator,
                            const gchar *text,
                            const gchar *source_language,
                            const gchar *target_language,
                            GError **error);

G_END_DECLS

#endif
