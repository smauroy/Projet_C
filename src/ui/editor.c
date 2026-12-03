#include "editor.h"

#include "../api/translator.h"
#include "../core/sentence_parser.h"
#include "../storage/save.h"

typedef struct {
    gchar *text;
    gchar *source_language;
    gchar *target_language;
    gchar *source_name;
    gchar *target_name;
} TranslationRequest;

typedef struct {
    GtkWidget *root;
    GtkTextView *input;
    GtkTextView *result;
    GtkDropDown *source;
    GtkDropDown *target;
    GtkButton *translate_button;
    GtkSpinner *spinner;
    GtkLabel *translation_status;
    GtkLabel *sentence_status;
    gboolean request_in_flight;
    gboolean changing_languages;
} EditorState;

static const gchar *language_codes[] = {"fr", "vi", "en"};
static const gchar *language_names[] = {"Français", "Vietnamien", "Anglais"};

static gchar *
get_text(GtkTextView *view)
{
    GtkTextIter start;
    GtkTextIter end;
    GtkTextBuffer *buffer = gtk_text_view_get_buffer(view);

    gtk_text_buffer_get_bounds(buffer, &start, &end);
    return gtk_text_buffer_get_text(buffer, &start, &end, TRUE);
}

static void
on_source_changed(GtkTextBuffer *buffer, gpointer user_data)
{
    EditorState *state = user_data;
    GtkTextIter start;
    GtkTextIter end;
    gchar *text;
    GPtrArray *sentences;
    gchar *status;

    gtk_text_buffer_get_bounds(buffer, &start, &end);
    text = gtk_text_buffer_get_text(buffer, &start, &end, TRUE);
    sentences = sentence_parser_extract_completed(text);
    status = g_strdup_printf("%u phrase%s terminée%s",
                             sentences->len,
                             sentences->len == 1 ? "" : "s",
                             sentences->len == 1 ? "" : "s");
    gtk_label_set_text(state->sentence_status, status);

    g_free(status);
    g_ptr_array_unref(sentences);
    g_free(text);
}

static GtkWidget *
create_text_area(gboolean editable)
{
    GtkWidget *view = gtk_text_view_new();

    gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(view), GTK_WRAP_WORD_CHAR);
    gtk_text_view_set_editable(GTK_TEXT_VIEW(view), editable);
    gtk_text_view_set_cursor_visible(GTK_TEXT_VIEW(view), editable);
    gtk_text_view_set_left_margin(GTK_TEXT_VIEW(view), 12);
    gtk_text_view_set_right_margin(GTK_TEXT_VIEW(view), 12);
    gtk_text_view_set_top_margin(GTK_TEXT_VIEW(view), 12);
    gtk_text_view_set_bottom_margin(GTK_TEXT_VIEW(view), 12);
    return view;
}

static GtkWidget *
create_scrolled_text(GtkWidget *view)
{
    GtkWidget *scroll = gtk_scrolled_window_new();

    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll),
                                   GTK_POLICY_AUTOMATIC,
                                   GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroll), view);
    gtk_widget_set_hexpand(scroll, TRUE);
    gtk_widget_set_vexpand(scroll, TRUE);
    return scroll;
}

static guint
selected_language(GtkDropDown *dropdown)
{
    guint selected = gtk_drop_down_get_selected(dropdown);
    return selected < G_N_ELEMENTS(language_codes) ? selected : 0;
}

static void
on_language_changed(GObject *object, GParamSpec *pspec, gpointer user_data)
{
    EditorState *state = user_data;
    GtkDropDown *changed = GTK_DROP_DOWN(object);
    GtkDropDown *other;
    guint selected;

    (void)pspec;
    if (state->changing_languages)
        return;

    selected = selected_language(changed);
    other = changed == state->source ? state->target : state->source;
    if (gtk_drop_down_get_selected(other) == selected) {
        state->changing_languages = TRUE;
        gtk_drop_down_set_selected(other,
                                   (selected + 1) % G_N_ELEMENTS(language_codes));
        state->changing_languages = FALSE;
    }
}

static void
translation_request_free(gpointer data)
{
    TranslationRequest *request = data;
    g_free(request->text);
    g_free(request->source_language);
    g_free(request->target_language);
    g_free(request->source_name);
    g_free(request->target_name);
    g_free(request);
}

static void
translate_in_worker(GTask *task, gpointer source_object, gpointer task_data,
                    GCancellable *cancellable)
{
    TranslationRequest *request = task_data;
    Translator *translator;
    GError *error = NULL;
    gchar *translated;

    (void)source_object;
    if (g_task_return_error_if_cancelled(task))
        return;

    translator = translator_new_from_environment();
    translated = translator_translate(translator, request->text,
                                      request->source_language,
                                      request->target_language, &error);
    translator_free(translator);

    if (translated == NULL)
        g_task_return_error(task, error);
    else
        g_task_return_pointer(task, translated, g_free);
    (void)cancellable;
}

static void
translation_finished(GObject *source_object, GAsyncResult *result,
                     gpointer user_data)
{
    EditorState *state = user_data;
    GTask *task = G_TASK(result);
    TranslationRequest *request = g_task_get_task_data(task);
    GError *error = NULL;
    gchar *translated = g_task_propagate_pointer(task, &error);

    state->request_in_flight = FALSE;
    gtk_widget_set_sensitive(GTK_WIDGET(state->translate_button), TRUE);
    gtk_spinner_stop(state->spinner);
    gtk_widget_set_visible(GTK_WIDGET(state->spinner), FALSE);

    if (translated == NULL) {
        gchar *message = g_strdup_printf("Échec de la traduction : %s",
                                         error != NULL ? error->message : "erreur inconnue");
        gtk_label_set_text(state->translation_status, message);
        g_free(message);
        g_clear_error(&error);
        return;
    }

    gtk_text_buffer_set_text(
        gtk_text_view_get_buffer(state->result), translated, -1);
    if (save_translation(request->text, translated,
                         request->source_name,
                         request->target_name) == 0) {
        gtk_label_set_text(state->translation_status,
                           "Traduction terminée et ajoutée à l'historique.");
    } else {
        gtk_label_set_text(state->translation_status,
                           "Traduction terminée, mais l'enregistrement de l'historique a échoué.");
    }

    g_free(translated);
    (void)source_object;
}

static void
on_translate_clicked(GtkButton *button, gpointer user_data)
{
    EditorState *state = user_data;
    TranslationRequest *request;
    GTask *task;
    guint source_index;
    guint target_index;
    gchar *text;

    (void)button;
    if (state->request_in_flight)
        return;

    text = get_text(state->input);
    if (text[0] == '\0' || !g_utf8_validate(text, -1, NULL)) {
        gtk_label_set_text(state->translation_status,
                           "Saisissez un texte UTF-8 avant de traduire.");
        g_free(text);
        return;
    }

    source_index = selected_language(state->source);
    target_index = selected_language(state->target);
    if (source_index == target_index) {
        gtk_label_set_text(state->translation_status,
                           "Choisissez deux langues différentes.");
        g_free(text);
        return;
    }

    request = g_new0(TranslationRequest, 1);
    request->text = text;
    request->source_language = g_strdup(language_codes[source_index]);
    request->target_language = g_strdup(language_codes[target_index]);
    request->source_name = g_strdup(language_names[source_index]);
    request->target_name = g_strdup(language_names[target_index]);

    state->request_in_flight = TRUE;
    gtk_widget_set_sensitive(GTK_WIDGET(state->translate_button), FALSE);
    gtk_widget_set_visible(GTK_WIDGET(state->spinner), TRUE);
    gtk_spinner_start(state->spinner);
    gtk_label_set_text(state->translation_status, "Traduction en cours…");

    /* The task keeps the root widget alive until its main-thread callback runs. */
    task = g_task_new(G_OBJECT(state->root), NULL, translation_finished, state);
    g_task_set_task_data(task, request, translation_request_free);
    g_task_run_in_thread(task, translate_in_worker);
    g_object_unref(task);
}

GtkWidget *
editor_new(void)
{
    static const gchar * const languages[] = {
        "Français", "Vietnamien", "Anglais", NULL
    };
    GtkWidget *root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    GtkWidget *language_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    GtkWidget *source;
    GtkWidget *target;
    GtkWidget *source_view;
    GtkWidget *result_view;
    GtkWidget *controls;
    GtkWidget *button;
    GtkWidget *spinner;
    GtkWidget *translation_status;
    GtkWidget *sentence_status;
    EditorState *state;

    gtk_widget_set_margin_top(root, 20);
    gtk_widget_set_margin_bottom(root, 16);
    gtk_widget_set_margin_start(root, 20);
    gtk_widget_set_margin_end(root, 20);

    GtkWidget *heading = gtk_label_new("AutoTranslate — Français / Vietnamien / Anglais");
    gtk_widget_add_css_class(heading, "title-2");
    gtk_widget_set_halign(heading, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(root), heading);

    source = gtk_drop_down_new_from_strings(languages);
    target = gtk_drop_down_new_from_strings(languages);
    gtk_drop_down_set_selected(GTK_DROP_DOWN(target), 1);
    gtk_widget_set_hexpand(source, TRUE);
    gtk_widget_set_hexpand(target, TRUE);
    gtk_box_append(GTK_BOX(language_row), source);
    gtk_box_append(GTK_BOX(language_row), gtk_label_new("→"));
    gtk_box_append(GTK_BOX(language_row), target);
    gtk_box_append(GTK_BOX(root), language_row);

    GtkWidget *source_label = gtk_label_new("Texte original");
    gtk_widget_set_halign(source_label, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(root), source_label);

    source_view = create_text_area(TRUE);
    gtk_box_append(GTK_BOX(root), create_scrolled_text(source_view));

    controls = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    button = gtk_button_new_with_label("Traduire");
    spinner = gtk_spinner_new();
    gtk_widget_set_visible(spinner, FALSE);
    translation_status = gtk_label_new("Prêt.");
    gtk_label_set_wrap(GTK_LABEL(translation_status), TRUE);
    gtk_widget_set_hexpand(translation_status, TRUE);
    gtk_widget_set_halign(translation_status, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(controls), button);
    gtk_box_append(GTK_BOX(controls), spinner);
    gtk_box_append(GTK_BOX(controls), translation_status);
    gtk_box_append(GTK_BOX(root), controls);

    GtkWidget *result_label = gtk_label_new("Traduction");
    gtk_widget_set_halign(result_label, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(root), result_label);

    result_view = create_text_area(FALSE);
    gtk_box_append(GTK_BOX(root), create_scrolled_text(result_view));

    sentence_status = gtk_label_new("0 phrase terminée");
    gtk_widget_set_halign(sentence_status, GTK_ALIGN_END);
    gtk_box_append(GTK_BOX(root), sentence_status);

    state = g_new0(EditorState, 1);
    state->root = root;
    state->input = GTK_TEXT_VIEW(source_view);
    state->result = GTK_TEXT_VIEW(result_view);
    state->source = GTK_DROP_DOWN(source);
    state->target = GTK_DROP_DOWN(target);
    state->translate_button = GTK_BUTTON(button);
    state->spinner = GTK_SPINNER(spinner);
    state->translation_status = GTK_LABEL(translation_status);
    state->sentence_status = GTK_LABEL(sentence_status);

    g_object_set_data_full(G_OBJECT(root), "autotranslate-editor-state",
                           state, g_free);
    g_signal_connect(gtk_text_view_get_buffer(GTK_TEXT_VIEW(source_view)),
                     "changed", G_CALLBACK(on_source_changed), state);
    g_signal_connect(source, "notify::selected",
                     G_CALLBACK(on_language_changed), state);
    g_signal_connect(target, "notify::selected",
                     G_CALLBACK(on_language_changed), state);
    g_signal_connect(button, "clicked",
                     G_CALLBACK(on_translate_clicked), state);

    return root;
}
