#ifndef AUTOTRANSLATE_SENTENCE_PARSER_H
#define AUTOTRANSLATE_SENTENCE_PARSER_H

#include <glib.h>

/*
 * Renvoie les phrases complètes terminées par ., ? ou ! (y compris les
 * points de suspension) dans un tableau possédant ses chaînes. Les espaces
 * périphériques sont retirés. Une entrée NULL, vide ou UTF-8 invalide renvoie
 * un tableau vide. Libérer le résultat avec g_ptr_array_unref().
 */
GPtrArray *sentence_parser_extract_completed(const gchar *text);

#endif
