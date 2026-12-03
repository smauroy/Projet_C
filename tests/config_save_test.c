#include "core/config.h"
#include "storage/save.h"

#include <glib.h>
#include <glib/gstdio.h>
#include <string.h>

static gchar *test_root;
static gchar *project_config_path;

static void
test_shipped_config(void)
{
    Config config = {{0}};
    g_assert_cmpint(config_load_from_file(&config, project_config_path), ==, 0);
    g_assert_cmpstr(config.historique, ==, "data/");
}

static void
test_config_load_cases(void)
{
    Config config = {{0}};
    gchar *path = g_build_filename(test_root, "config with spaces.ini", NULL);
    const gchar valid[] = "[fichiers]\r\nhistorique=relative data/\r\n";
    const gchar invalid[] = "[fichiers]\nhistory=missing key\n";
    GError *error = NULL;

    g_assert_true(g_file_set_contents(path, valid, -1, &error));
    g_assert_no_error(error);
    g_assert_cmpint(config_load_from_file(&config, path), ==, 0);
    g_assert_cmpstr(config.historique, ==, "relative data/");

    g_assert_true(g_file_set_contents(path, invalid, -1, &error));
    g_assert_no_error(error);
    g_assert_cmpint(config_load_from_file(&config, path), ==, -1);
    g_assert_cmpint(config.historique[0], ==, '\0');
    g_assert_cmpint(config_load_from_file(&config, "/file/does/not/exist"), ==, -1);
    g_assert_cmpint(config_load_from_file(NULL, path), ==, -1);
    g_free(path);
}

static void
test_history_round_trip_and_corruption(void)
{
    const gchar *history_dir = "relative history with spaces";
    gchar *binary = g_build_filename(test_root, history_dir, "history.bin", NULL);
    gchar *text = g_build_filename(test_root, history_dir, "history.txt", NULL);
    gchar *contents = NULL;
    gsize length = 0;
    GError *error = NULL;

    g_assert_cmpint(save_initialize_history(history_dir), ==, 0);
    g_assert_true(g_file_test(binary, G_FILE_TEST_IS_REGULAR) == FALSE);
    g_assert_true(g_file_get_contents(text, &contents, &length, &error));
    g_assert_no_error(error);
    g_assert_cmpuint(length, ==, 0);
    g_free(contents);

    g_assert_cmpint(save_translation("Bonjour 世界", "Xin chào.",
                                    "Français", "Vietnamien", history_dir), ==, 0);
    g_assert_true(g_file_get_contents(text, &contents, &length, &error));
    g_assert_no_error(error);
    g_assert_true(g_utf8_validate(contents, (gssize)length, NULL));
    g_assert_nonnull(strstr(contents, "Bonjour 世界"));
    g_assert_nonnull(strstr(contents, "Xin chào."));
    g_assert_nonnull(strstr(contents, "Vietnamien"));
    g_free(contents);

    /* Reopening/re-exporting the persisted binary data retains the record. */
    g_assert_cmpint(export_history_to_txt(history_dir), ==, 0);
    g_assert_true(g_file_get_contents(text, &contents, &length, &error));
    g_assert_no_error(error);
    g_assert_nonnull(strstr(contents, "Bonjour 世界"));
    g_free(contents);

    g_assert_true(g_file_set_contents(binary, "bad", 3, &error));
    g_assert_no_error(error);
    g_assert_cmpint(export_history_to_txt(history_dir), ==, 1);
    g_assert_true(g_file_get_contents(text, &contents, &length, &error));
    g_assert_no_error(error);
    g_assert_nonnull(strstr(contents, "Bonjour 世界"));
    g_free(contents);

    g_free(binary);
    g_free(text);
}

static void
test_history_directory_error(void)
{
    gchar *blocker = g_build_filename(test_root, "regular-file", NULL);
    gchar *child = g_build_filename(blocker, "child", NULL);
    GError *error = NULL;

    g_assert_true(g_file_set_contents(blocker, "x", 1, &error));
    g_assert_no_error(error);
    g_assert_cmpint(save_initialize_history(child), ==, 1);
    g_free(blocker);
    g_free(child);
}

int
main(int argc, char **argv)
{
    GError *error = NULL;
    gchar *old_cwd = g_get_current_dir();
    test_root = g_dir_make_tmp("autotranslate-config-save-XXXXXX", &error);
    g_assert_no_error(error);
    g_assert_nonnull(test_root);
    gchar *project_root = g_get_current_dir();
    project_config_path = g_build_filename(project_root, CONFIG_FILE, NULL);
    g_free(project_root);
    g_assert_cmpint(g_chdir(test_root), ==, 0);
    g_test_init(&argc, &argv, NULL);
    g_test_add_func("/config/shipped-file", test_shipped_config);
    g_test_add_func("/config/load-cases", test_config_load_cases);
    g_test_add_func("/history/round-trip-corruption", test_history_round_trip_and_corruption);
    g_test_add_func("/history/directory-error", test_history_directory_error);
    int result = g_test_run();
    g_assert_cmpint(g_chdir(old_cwd), ==, 0);
    g_free(old_cwd);
    g_free(project_config_path);
    g_free(test_root);
    return result;
}
