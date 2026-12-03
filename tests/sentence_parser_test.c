#include <glib.h>

#include "../src/core/sentence_parser.h"

static void
assert_sentences(const gchar *input, const gchar *const *expected,
    guint expected_count)
{
    GPtrArray *sentences = sentence_parser_extract_completed(input);
    g_assert_cmpuint(sentences->len, ==, expected_count);
    for (guint i = 0; i < expected_count; i++)
        g_assert_cmpstr(g_ptr_array_index(sentences, i), ==, expected[i]);
    for (guint i = 0; i < sentences->len; i++) {
        const gchar *sentence = g_ptr_array_index(sentences, i);
        g_assert_true(g_utf8_validate(sentence, -1, NULL));
        g_assert_true(*sentence != '\0');
    }
    g_ptr_array_unref(sentences);
}

static void
test_empty_input(void)
{
    const gchar *expected[] = {NULL};
    assert_sentences("", expected, 0);
}

static void
test_unfinished_sentence(void)
{
    const gchar *expected[] = {NULL};
    assert_sentences("Je suis étudiant", expected, 0);
}

static void
test_completed_and_multiple_sentences(void)
{
    const gchar *one[] = {"Bonjour."};
    const gchar *many[] = {"Bonjour.", "Je suis étudiant."};
    assert_sentences("Bonjour.", one, G_N_ELEMENTS(one));
    assert_sentences("Bonjour. Je suis étudiant.", many, G_N_ELEMENTS(many));
}

static void
test_edit_and_delete_period(void)
{
    const gchar *completed[] = {"Bonjour."};
    const gchar *unfinished[] = {NULL};
    assert_sentences("Bonjour.", completed, G_N_ELEMENTS(completed));
    assert_sentences("Bonjour", unfinished, 0);
}

static void
test_pasted_sentences(void)
{
    const gchar *expected[] = {"Bonjour.", "Xin chào.", "Tôi đang học C."};
    assert_sentences("Bonjour. Xin chào. Tôi đang học C.", expected,
        G_N_ELEMENTS(expected));
}

static void
test_utf8(void)
{
    const gchar *expected[] = {
        "Je suis étudiant à ESGI.", "Xin chào, tôi là sinh viên."};
    assert_sentences("Je suis étudiant à ESGI. Xin chào, tôi là sinh viên.",
        expected, G_N_ELEMENTS(expected));
}

static void
test_decimal_number(void)
{
    const gchar *expected[] = {"La valeur est 3.14."};
    assert_sentences("La valeur est 3.14.", expected, G_N_ELEMENTS(expected));
}

static void
test_punctuation_regressions(void)
{
    const struct { const gchar *input; const gchar *const *expected; guint n; } cases[] = {
        {"Bonjour", NULL, 0},
        {"Bonjour!", (const gchar *const[]){"Bonjour!"}, 1},
        {"Comment ça va ?", (const gchar *const[]){"Comment ça va ?"}, 1},
        {"Bonjour. Comment ça va ?", (const gchar *const[]){"Bonjour.", "Comment ça va ?"}, 2},
        {"Bonjour. Je suis", (const gchar *const[]){"Bonjour."}, 1},
        {"Le prix est de 3.14 euros.", (const gchar *const[]){"Le prix est de 3.14 euros."}, 1},
        {"Le prix est de 3,14 euros.", (const gchar *const[]){"Le prix est de 3,14 euros."}, 1},
        {"M. Dupont travaille à Nantes.", (const gchar *const[]){"M. Dupont travaille à Nantes."}, 1},
        {"Bonjour...", (const gchar *const[]){"Bonjour..."}, 1},
        {"Bonjour…", (const gchar *const[]){"Bonjour…"}, 1},
        {"Vraiment ?!", (const gchar *const[]){"Vraiment ?!"}, 1},
        {"Attention !!!", (const gchar *const[]){"Attention !!!"}, 1},
        {"Bonjour, comment ça va ?", (const gchar *const[]){"Bonjour, comment ça va ?"}, 1},
        {"Il a dit : « Bonjour ! »", (const gchar *const[]){"Il a dit : « Bonjour ! »"}, 1},
        {"Xin chào! Bạn khỏe không?", (const gchar *const[]){"Xin chào!", "Bạn khỏe không?"}, 2},
        {"Hello. How are you?", (const gchar *const[]){"Hello.", "How are you?"}, 2},
        {"...", NULL, 0}, {"!!!", NULL, 0},
        {"Contact user@example.com. Visit https://example.com/path.",
         (const gchar *const[]){"Contact user@example.com.", "Visit https://example.com/path."}, 2},
        {"Dr. Nguyen, puis M. Dupont.", (const gchar *const[]){"Dr. Nguyen, puis M. Dupont."}, 1},
        {"Xin chào\nBạn khỏe không?", (const gchar *const[]){"Xin chào\nBạn khỏe không?"}, 1},
    };
    for (guint i = 0; i < G_N_ELEMENTS(cases); i++)
        assert_sentences(cases[i].input, cases[i].expected, cases[i].n);
}

int
main(int argc, char **argv)
{
    g_test_init(&argc, &argv, NULL);
    g_test_add_func("/parser/empty", test_empty_input);
    g_test_add_func("/parser/unfinished", test_unfinished_sentence);
    g_test_add_func("/parser/completed-and-multiple",
        test_completed_and_multiple_sentences);
    g_test_add_func("/parser/edit-delete", test_edit_and_delete_period);
    g_test_add_func("/parser/paste", test_pasted_sentences);
    g_test_add_func("/parser/utf8", test_utf8);
    g_test_add_func("/parser/decimal", test_decimal_number);
    g_test_add_func("/parser/punctuation-regressions", test_punctuation_regressions);
    return g_test_run();
}
