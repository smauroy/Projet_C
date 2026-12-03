#ifndef AUTOTRANSLATE_EDITOR_H
#define AUTOTRANSLATE_EDITOR_H

#include <gtk/gtk.h>
#include "core/config.h"

/* Crée l'interface. Le widget retourné sera libéré avec son parent GTK. */
GtkWidget *editor_new(const Config *config);

#endif
