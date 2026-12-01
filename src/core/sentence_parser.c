#include "sentence_parser.h"

static gchar *
trim_sentence(const gchar *start, const gchar *end)
{
    while (start < end && g_unichar_isspace(g_utf8_get_char(start)))
        start = g_utf8_next_char(start);
    while (end > start) {
        const gchar *previous = g_utf8_find_prev_char(start, end);
        if (previous == NULL || !g_unichar_isspace(g_utf8_get_char(previous)))
            break;
        end = previous;
    }
    return g_strndup(start, (gsize)(end - start));
}

static gboolean
is_closing_character(gunichar ch)
{
    return ch == '"' || ch == '\'' || ch == ')' || ch == ']' || ch == '}' ||
        ch == 0x00BB || ch == 0x201D || ch == 0x2019 || ch == 0x300D ||
        ch == 0x300F;
}

static gboolean
is_abbreviation(const gchar *start, const gchar *dot)
{
    static const gchar *const abbreviations[] = {
        "M", "Mme", "Mlle", "Dr", "Pr", "Mr", "Mrs", "Ms", NULL};
    const gchar *word = dot;
    while (word > start && g_ascii_isalpha(word[-1]))
        word--;
    gchar *candidate = g_strndup(word, (gsize)(dot - word));
    gboolean found = FALSE;
    for (guint i = 0; abbreviations[i] != NULL; i++)
        if (g_ascii_strcasecmp(candidate, abbreviations[i]) == 0) {
            found = TRUE;
            break;
        }
    g_free(candidate);
    return found;
}

static gboolean
is_internal_period(const gchar *start, const gchar *dot)
{
    gchar before = dot > start ? dot[-1] : '\0';
    gchar after = dot[1];
    if (g_ascii_isdigit(before) && g_ascii_isdigit(after))
        return TRUE;

    /* Les abréviations ne terminent pas une phrase si un nom suit. */
    const gchar *next = dot + 1;
    while (*next != '\0' && g_ascii_isspace(*next))
        next++;
    if (is_abbreviation(start, dot) && g_unichar_isalpha(g_utf8_get_char(next)))
        return TRUE;

    /* Un point avant une minuscule au milieu d'un mot signale souvent un domaine
     * ou un email. Une majuscule après le point reste une frontière de phrase. */
    if (g_ascii_isalpha(before) && g_ascii_islower(after))
        return TRUE;
    return FALSE;
}

static gboolean
has_sentence_content(const gchar *start, const gchar *end)
{
    for (const gchar *p = start; p < end; p = g_utf8_next_char(p)) {
        gunichar ch = g_utf8_get_char(p);
        if (g_unichar_isalnum(ch))
            return TRUE;
    }
    return FALSE;
}

static void
append_sentence(GPtrArray *sentences, const gchar *start, const gchar *end)
{
    gchar *sentence = trim_sentence(start, end);
    if (has_sentence_content(sentence, sentence + strlen(sentence)))
        g_ptr_array_add(sentences, sentence);
    else
        g_free(sentence);
}

GPtrArray *
sentence_parser_extract_completed(const gchar *text)
{
    GPtrArray *sentences = g_ptr_array_new_with_free_func(g_free);
    if (text == NULL || *text == '\0' || !g_utf8_validate(text, -1, NULL))
        return sentences;

    const gchar *sentence_start = text;
    const gchar *cursor = text;
    while (*cursor != '\0') {
        if (*cursor == '.' && !is_internal_period(text, cursor)) {
            /* Regroupe ... sans créer trois phrases. */
            const gchar *end = cursor + 1;
            while (*end == '.')
                end++;
            cursor = end;
        } else if (*cursor == '?' || *cursor == '!') {
            const gchar *end = cursor + 1;
            while (*end == '?' || *end == '!')
                end++;
            cursor = end;
        } else if (g_utf8_get_char(cursor) == 0x2026) {
            cursor = g_utf8_next_char(cursor);
        } else {
            cursor = g_utf8_next_char(cursor);
            continue;
        }

        /* Inclut les fermetures attenantes, y compris l'espace français
         * avant » ou ”. */
        while (*cursor != '\0') {
            const gchar *after_space = cursor;
            while (*after_space != '\0' &&
                g_unichar_isspace(g_utf8_get_char(after_space)))
                after_space = g_utf8_next_char(after_space);
            if (*after_space == '\0' ||
                !is_closing_character(g_utf8_get_char(after_space)))
                break;
            cursor = g_utf8_next_char(after_space);
        }

        const gchar *next = cursor;
        while (*next != '\0' && g_unichar_isspace(g_utf8_get_char(next)))
            next = g_utf8_next_char(next);
        gboolean boundary = *cursor == '\0' || next != cursor ||
            g_unichar_isupper(g_utf8_get_char(cursor));
        if (boundary) {
            append_sentence(sentences, sentence_start, cursor);
            sentence_start = cursor;
        }
    }
    return sentences;
}
