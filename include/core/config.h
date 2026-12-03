/* Vérifie si CONFIG_H n'a pas déjà été défini */ 
/* Cela évite d'inclure plusieurs fois le même fichier (erreur de compilation) */
#ifndef CONFIG_H

/* Définit CONFIG_H pour signaler que ce fichier a déjà été inclus */
#define CONFIG_H 

/* Définit et centralise le nom du fichier de configuration */
#define CONFIG_FILE "etc/config.ini"

typedef struct {
    char historique[256];
    /* Réserve un tableau de 256 caractères */
    /* Stocke le chemin du dossier contenant l'historique */
} Config;

/* Fonction qui charge les paramètres depuis le fichier config.ini */
/* Pointeur vers Config → permet d'en modifier la structure */
/* 0 = chargement réussi, -1 = erreur */
int config_load(Config *config);

/* Termine la protection contre les inclusions multiples */
#endif

