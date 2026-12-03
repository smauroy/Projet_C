#include "core/config.h"

#include <glib.h>
#include <string.h>

int
config_load_from_file(Config *config, const char *path)
{
    GKeyFile *key_file;
    GError *error = NULL;
    gchar *history_dir;
    gsize length;

    if (config == NULL || path == NULL || *path == '\0')
        return -1;

    config->historique[0] = '\0';
    key_file = g_key_file_new();
    if (!g_key_file_load_from_file(key_file, path, G_KEY_FILE_NONE, &error)) {
        g_clear_error(&error);
        g_key_file_unref(key_file);
        return -1;
    }

    history_dir = g_key_file_get_string(key_file, "fichiers", "historique",
                                        &error);
    g_key_file_unref(key_file);
    if (history_dir == NULL) {
        g_clear_error(&error);
        return -1;
    }

    g_strstrip(history_dir);
    length = strlen(history_dir);
    if (length == 0 || length >= sizeof(config->historique)) {
        g_free(history_dir);
        return -1;
    }

    g_strlcpy(config->historique, history_dir, sizeof(config->historique));
    g_free(history_dir);
    return 0;
}

int
config_load(Config *config)
{
    return config_load_from_file(config, CONFIG_FILE);
}
