#include "storage/save.h"

#include <errno.h>
#include <glib.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Les limites historiques sont conservées pour lire les fichiers existants. */
#define HISTORY_TEXT_LIMIT 10000
#define HISTORY_LANGUAGE_LIMIT 100

static gboolean
history_paths(const char *history_dir, gchar **binary_path, gchar **text_path)
{
    if (history_dir == NULL || *history_dir == '\0' ||
        g_mkdir_with_parents(history_dir, 0700) != 0)
        return FALSE;

    *binary_path = g_build_filename(history_dir, "history.bin", NULL);
    *text_path = g_build_filename(history_dir, "history.txt", NULL);
    return *binary_path != NULL && *text_path != NULL;
}

int
save_initialize_history(const char *history_dir)
{
    return export_history_to_txt(history_dir);
}

int
save_translation(const char *original, const char *translated,
                 const char *source_language, const char *target_language,
                 const char *history_dir)
{
    gchar *binary_path = NULL;
    gchar *text_path = NULL;
    FILE *file;
    int lengths[4];
    gboolean success;

    if (original == NULL || translated == NULL || source_language == NULL ||
        target_language == NULL || !g_utf8_validate(original, -1, NULL) ||
        !g_utf8_validate(translated, -1, NULL) ||
        !g_utf8_validate(source_language, -1, NULL) ||
        !g_utf8_validate(target_language, -1, NULL))
        return 1;

    lengths[0] = (int)strlen(original);
    lengths[1] = (int)strlen(translated);
    lengths[2] = (int)strlen(source_language);
    lengths[3] = (int)strlen(target_language);
    if (lengths[0] >= HISTORY_TEXT_LIMIT ||
        lengths[1] >= HISTORY_TEXT_LIMIT ||
        lengths[2] >= HISTORY_LANGUAGE_LIMIT ||
        lengths[3] >= HISTORY_LANGUAGE_LIMIT ||
        !history_paths(history_dir, &binary_path, &text_path)) {
        g_free(binary_path);
        g_free(text_path);
        return 1;
    }
    g_free(text_path);

    file = fopen(binary_path, "ab");
    g_free(binary_path);
    if (file == NULL)
        return 1;

    /* The length-prefixed record layout remains compatible with existing files. */
    success = fwrite(lengths, sizeof(lengths[0]), G_N_ELEMENTS(lengths), file) ==
        G_N_ELEMENTS(lengths);
    if (success) {
        const char *values[4] = {
            original, translated, source_language, target_language
        };
        for (guint i = 0; i < G_N_ELEMENTS(values); i++) {
            if (fwrite(values[i], 1, (size_t)lengths[i], file) !=
                (size_t)lengths[i]) {
                success = FALSE;
                break;
            }
        }
    }
    if (fclose(file) != 0)
        success = FALSE;
    if (!success)
        return 1;

    return export_history_to_txt(history_dir);
}

/* Rebuild the readable export only after the complete binary file validates. */
int
export_history_to_txt(const char *history_dir)
{
    gchar *binary_path = NULL;
    gchar *text_path = NULL;
    FILE *binary = NULL;
    GString *rendered = NULL;
    gboolean success = TRUE;

    if (!history_paths(history_dir, &binary_path, &text_path)) {
        g_free(binary_path);
        g_free(text_path);
        return 1;
    }

    binary = fopen(binary_path, "rb");
    if (binary == NULL && errno != ENOENT)
        success = FALSE;
    rendered = g_string_new(NULL);

    while (success && binary != NULL) {
        int lengths[4];
        size_t first_bytes = fread(&lengths[0], 1, sizeof(lengths[0]), binary);
        if (first_bytes == 0) {
            if (ferror(binary))
                success = FALSE;
            break;
        }
        if (first_bytes != sizeof(lengths[0])) {
            success = FALSE;
            break;
        }
        if (fread(&lengths[1], sizeof(lengths[1]), 3, binary) != 3) {
            success = FALSE;
            break;
        }
        if (lengths[0] < 0 || lengths[0] >= HISTORY_TEXT_LIMIT ||
            lengths[1] < 0 || lengths[1] >= HISTORY_TEXT_LIMIT ||
            lengths[2] < 0 || lengths[2] >= HISTORY_LANGUAGE_LIMIT ||
            lengths[3] < 0 || lengths[3] >= HISTORY_LANGUAGE_LIMIT) {
            success = FALSE;
            break;
        }

        char *values[4] = {NULL, NULL, NULL, NULL};
        for (guint i = 0; i < G_N_ELEMENTS(values); i++) {
            values[i] = malloc((size_t)lengths[i] + 1);
            if (values[i] == NULL) {
                success = FALSE;
                break;
            }
            if (fread(values[i], 1, (size_t)lengths[i], binary) !=
                (size_t)lengths[i]) {
                success = FALSE;
                break;
            }
            values[i][lengths[i]] = '\0';
            if (!g_utf8_validate(values[i], lengths[i], NULL)) {
                success = FALSE;
                break;
            }
        }

        if (success) {
            g_string_append_printf(rendered,
                "Original : %s\nTraduction : %s\n"
                "Langue source : %s\nLangue cible : %s\n\n",
                values[0], values[1], values[2], values[3]);
        }
        for (guint i = 0; i < G_N_ELEMENTS(values); i++)
            free(values[i]);
    }

    if (binary != NULL && fclose(binary) != 0)
        success = FALSE;
    if (success && !g_file_set_contents(text_path, rendered->str,
                                       (gssize)rendered->len, NULL))
        success = FALSE;

    g_string_free(rendered, TRUE);
    g_free(binary_path);
    g_free(text_path);
    return success ? 0 : 1;
}
