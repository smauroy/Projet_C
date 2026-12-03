#include "core/sentence_parser.h"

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
has_content(const gchar *text)
{
    for (const gchar *p = text; *p != '\0'; p = g_utf8_next_char(p))
        if (g_unichar_isalnum(g_utf8_get_char(p)))
            return TRUE;
    return FALSE;
}

static gboolean
is_closing(gunichar ch)
{
    return ch == ')' || ch == ']' || ch == '}' || ch == '"' || ch == '\'' ||
        ch == 0x00BB || ch == 0x2019 || ch == 0x201D || ch == 0x300D ||
        ch == 0x300F;
}

static gboolean
known_abbreviation(const gchar *begin, const gchar *dot)
{
    static const gchar *const words[] = {
        "M", "Mme", "Mlle", "Dr", "Pr", "Mr", "Mrs", "Ms", "etc", NULL
    };
    const gchar *word = dot;
    while (word > begin && g_ascii_isalpha(word[-1]))
        word--;
    gchar *candidate = g_strndup(word, (gsize)(dot - word));
    gboolean found = FALSE;
    for (guint i = 0; words[i] != NULL; i++)
        if (g_ascii_strcasecmp(candidate, words[i]) == 0) {
            found = TRUE;
            break;
        }
    g_free(candidate);
    return found;
}

/* A period between digits is decimal; a period before a lowercase character
 * is treated as part of an initial, email, or host name. This intentionally
 * favors avoiding premature splits; it is a lightweight heuristic, not NLP. */
static gboolean
period_is_internal(const gchar *begin, const gchar *dot)
{
    gchar before = dot > begin ? dot[-1] : '\0';
    gchar after = dot[1];
    if (g_ascii_isdigit(before) && g_ascii_isdigit(after))
        return TRUE;

    /* A trailing dot after a digit may be the first half of a decimal typed
     * character by character (for example, 3.14). */
    if (g_ascii_isdigit(before) && after == '\0') {
        const gchar *number = dot;
        while (number > begin && g_ascii_isdigit(number[-1]))
            number--;
        if (number == begin || number[-1] != '.' || number - begin < 2 ||
            !g_ascii_isdigit(number[-2]))
            return TRUE;
    }

    if (g_ascii_isalpha(before) && g_ascii_islower(after))
        return TRUE;

    if (known_abbreviation(begin, dot)) {
        const gchar *next = dot + 1;
        while (*next != '\0' && g_unichar_isspace(g_utf8_get_char(next)))
            next = g_utf8_next_char(next);
        if (*next != '\0' && g_unichar_isupper(g_utf8_get_char(next)))
            return TRUE;
    }
    const gchar *last = g_utf8_find_prev_char(begin, dot);
    const gchar *prior = last != NULL ? g_utf8_find_prev_char(begin, last) : NULL;
    if (last != NULL && dot - last == 1 && g_ascii_isalpha(*last) &&
        (last == begin || (prior != NULL && g_unichar_isspace(g_utf8_get_char(prior))))) {
        const gchar *next = dot + 1;
        while (*next != '\0' && g_unichar_isspace(g_utf8_get_char(next)))
            next = g_utf8_next_char(next);
        if (*next != '\0' && g_unichar_isupper(g_utf8_get_char(next)))
            return TRUE;
    }
    return FALSE;
}

GPtrArray *
sentence_parser_extract_completed(const gchar *text)
{
    GPtrArray *sentences = g_ptr_array_new_with_free_func(g_free);
    if (text == NULL || *text == '\0' || !g_utf8_validate(text, -1, NULL))
        return sentences;

    const gchar *start = text;
    const gchar *p = text;
    while (*p != '\0') {
        const gchar *end = NULL;
        if (*p == '.' && !period_is_internal(start, p)) {
            end = p + 1;
            if (end[0] == '.' && end[1] == '.') {
                while (*end == '.')
                    end++;
            } else if (end[0] == '.' || end[0] == '?') {
                /* A decimal point typed immediately before another period is
                 * not finalized as a sentence until the burst settles. */
                p++;
                continue;
            }
        } else if (*p == '?' || *p == '!') {
            end = p + 1;
            while (*end == '?' || *end == '!')
                end++;
        } else if (g_utf8_get_char(p) == 0x2026) {
            end = g_utf8_next_char(p);
        }

        if (end == NULL) {
            p = g_utf8_next_char(p);
            continue;
        }

        /* Keep closing quotes/brackets attached, including French « ... ».
         * Whitespace before a closing quote is retained as originally typed. */
        p = end;
        while (*p != '\0') {
            const gchar *q = p;
            while (*q != '\0' && g_unichar_isspace(g_utf8_get_char(q)))
                q = g_utf8_next_char(q);
            if (*q == '\0' || !is_closing(g_utf8_get_char(q)))
                break;
            p = g_utf8_next_char(q);
        }

        gboolean boundary = *p == '\0' || g_unichar_isspace(g_utf8_get_char(p)) ||
            g_unichar_isupper(g_utf8_get_char(p));
        if (boundary) {
            gchar *sentence = trim_sentence(start, p);
            if (has_content(sentence))
                g_ptr_array_add(sentences, sentence);
            else
                g_free(sentence);
            start = p;
        }
    }
    return sentences;
}
