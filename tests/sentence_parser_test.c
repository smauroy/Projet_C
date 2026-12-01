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
test_heuristic_examples(void)
{
    const gchar *one[] = {"Bonjour."};
    const gchar *question[] = {"Comment ça va ?"};
    const gchar *exclamation[] = {"Attention !"};
    const gchar *abbr[] = {"M. Dupont est ici."};
    const gchar *doctor[] = {"Dr. Martin travaille."};
    const gchar *ellipsis_ascii[] = {"Je ne sais pas..."};
    const gchar *ellipsis_unicode[] = {"Peut-être…"};
    const gchar *email[] = {"Mon email est test@gmail.com."};
    const gchar *domain[] = {"Visitez exemple.fr."};
    const gchar *vietnamese[] = {"Xin chào!", "Bạn khỏe không?"};
    const gchar *partial[] = {"Bonjour."};
    const gchar *mixed[] = {"Vraiment ?!", "Oui !"};
    const gchar *quoted[] = {"Il dit : « Bonjour ! »", "Puis il part."};
    const gchar *adjacent[] = {"Bonjour.", "Ça va ?"};
    const gchar *empty[] = {NULL};
    assert_sentences("Bonjour.", one, 1);
    assert_sentences("Comment ça va ?", question, 1);
    assert_sentences("Attention !", exclamation, 1);
    assert_sentences("M. Dupont est ici.", abbr, 1);
    assert_sentences("Dr. Martin travaille.", doctor, 1);
    assert_sentences("Je ne sais pas...", ellipsis_ascii, 1);
    assert_sentences("Peut-être…", ellipsis_unicode, 1);
    assert_sentences("Mon email est test@gmail.com.", email, 1);
    assert_sentences("Visitez exemple.fr.", domain, 1);
    assert_sentences("Xin chào! Bạn khỏe không?", vietnamese, 2);
    assert_sentences("Bonjour. Je suis", partial, 1);
    assert_sentences("Vraiment ?! Oui !", mixed, 2);
    assert_sentences("Il dit : « Bonjour ! » Puis il part.", quoted, 2);
    assert_sentences("Bonjour.Ça va ?", adjacent, 2);
    assert_sentences("...", empty, 0);
    assert_sentences("   ", empty, 0);
    assert_sentences("", empty, 0);
    assert_sentences(NULL, empty, 0);
}

static void
test_edge_cases(void)
{
    const gchar *abbreviations[] = {"M. Dupont arrive.", "Mme. Lan est là.",
        "Mlle. Huong écrit.", "Pr. Martin enseigne.", "Mr. Smith is here.",
        "Mrs. Smith is here.", "Ms. Smith is here."};
    const gchar *multi[] = {"Pourquoi???", "Oui!!!", "Vraiment?!"};
    const gchar *empty[] = {NULL};
    for (guint i = 0; i < G_N_ELEMENTS(abbreviations); i++)
        assert_sentences(abbreviations[i], &abbreviations[i], 1);
    assert_sentences("Pourquoi??? Oui!!! Vraiment?!", multi, 3);
    const gchar invalid[] = {(gchar)0xFF, '\0'};
    assert_sentences(invalid, empty, 0);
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
    g_test_add_func("/parser/heuristic-examples", test_heuristic_examples);
    g_test_add_func("/parser/edge-cases", test_edge_cases);
    return g_test_run();
}
