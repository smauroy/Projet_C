
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#include "core/config.h"

/* Charge les paramètres depuis config.ini et les stocke dans la structure Config */
int config_load(Config *config)
{
    /* Vérifie que le pointeur reçu est valide */
    if (config == NULL) {
        return -1;
    }

    /* Ouvre le fichier de configuration en lecture */
    FILE *fichier = fopen(CONFIG_FILE, "r");

    /* Vérifie si le fichier a pu être ouvert */
    if (fichier == NULL) {
        return -1;
    }

    char ligne[512];
    char section[64] = "";
    int historique_trouve = 0;

    /* Lit le fichier ligne par ligne */
    while (fgets(ligne, sizeof(ligne), fichier) != NULL) {

        /* Détecte une nouvelle section dans le fichier INI */
        if (ligne[0] == '[') {

            /* Recherche le caractère ']' qui termine le nom de la section */
            char *fin = strchr(ligne, ']');

            /* Vérifie que la section possède bien un caractère de fermeture */
            if (fin == NULL) {
                fclose(fichier);
                return -1;
            }

            /* Remplace ']' par '\0' pour isoler le nom de la section */
            *fin = '\0';

            /* Vérifie que le nom de section ne dépasse pas 63 caractères */
            if (strlen(ligne + 1) >= sizeof(section)) {
                fclose(fichier);
                return -1;
            }

            /* Copie le nom de la section dans la variable section */
            strcpy(section, ligne + 1);

            /* Passe directement à la ligne suivante */
            continue;
        }

        /* Cherche le caractère '=' */
        char *separateur = strchr(ligne, '=');

        /* Ignore les lignes sans '=' */
        if (separateur == NULL) {
            continue;
        }

        /* Sépare la clé de sa valeur */
        *separateur = '\0';

        char *cle = ligne;
        char *valeur = separateur + 1;

        /* Supprime le retour à la ligne éventuel */
        valeur[strcspn(valeur, "\r\n")] = '\0';

        /* Recherche historique uniquement dans la section fichiers */
        if (strcmp(section, "fichiers") == 0 &&
            strcmp(cle, "historique") == 0) {

            /* Vérifie que le chemin tient dans le tableau */
            if (strlen(valeur) >= sizeof(config->historique)) {
                fclose(fichier);
                return -1;
            }

            /* Copie le chemin dans la structure Config */
            strcpy(config->historique, valeur);

            historique_trouve = 1;
        }
    }

    /* Ferme le fichier après lecture */
    fclose(fichier);

    /* Vérifie que le paramètre a été trouvé */
    if (!historique_trouve) {
        return -1;
    }

    return 0;
}
