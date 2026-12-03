/* Inclut GTK pour créer et gérer l'application graphique */
#include <gtk/gtk.h>
#include <stdio.h>

#include "ui/editor.h"
#include "core/config.h"
#include "storage/save.h"

/* Construit la fenêtre principale quand GTK active l'application */
static void
activate(GtkApplication *app, gpointer user_data)
{
    /* Récupère la configuration transmise par main() */
    Config *config = user_data;

    /* Crée la fenêtre principale de l'application */
    GtkWidget *window = gtk_application_window_new(app);

    /* Définit le titre et les dimensions de la fenêtre */
    gtk_window_set_title(GTK_WINDOW(window), "AutoTranslate");
    gtk_window_set_default_size(GTK_WINDOW(window), 900, 700);

    /* L'interface de l'éditeur est définie dans le module ui/editor */
    gtk_window_set_child(GTK_WINDOW(window), editor_new(config));

    /* Affiche la fenêtre */
    gtk_window_present(GTK_WINDOW(window));
}

/* Point d'entrée du programme */
int main(int argc, char **argv) {

    /* Crée une structure destinée à recevoir les paramètres du fichier INI */
    Config config;

    /* Charge les paramètres depuis etc/config.ini */
    if (config_load(&config) != 0) {
        fprintf(stderr, "Erreur lors du chargement de config.ini\n");
        return 1;
    }

    /* Crée l'application GTK */
    if (save_initialize_history(config.historique) != 0) {
        fprintf(stderr, "Impossible d'initialiser le dossier d'historique '%s'\n",
                config.historique);
        return 1;
    }

    GtkApplication *app = gtk_application_new(
        "fr.autotranslate.editor",
        G_APPLICATION_DEFAULT_FLAGS | G_APPLICATION_NON_UNIQUE);
    g_signal_connect(app, "activate", G_CALLBACK(activate), &config);

    /* Lance la boucle d'événements de l'application */
    int status = g_application_run(G_APPLICATION(app), argc, argv);

    /* Libère la référence à l'application GTK */
    g_object_unref(app);

    /* Retourne le résultat de l'exécution */
    return status;
}
