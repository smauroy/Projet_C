#include "api/translator.h"

#include <stdio.h>

int
main(int argc, char **argv)
{
    Translator *translator;
    GError *error = NULL;
    gchar *translated;

    if (argc != 4) {
        g_printerr("Usage : %s <langue-source> <langue-cible> <texte>\n", argv[0]);
        return 2;
    }

    translator = translator_new_from_environment();
    translated = translator_translate(translator, argv[3], argv[1], argv[2], &error);
    translator_free(translator);
    if (translated == NULL) {
        g_printerr("Erreur de traduction : %s\n",
                   error != NULL ? error->message : "erreur inconnue");
        g_clear_error(&error);
        return 1;
    }

    puts(translated);
    g_free(translated);
    return 0;
}
