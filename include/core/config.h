#ifndef AUTOTRANSLATE_CONFIG_H
#define AUTOTRANSLATE_CONFIG_H

#define CONFIG_FILE "etc/config.ini"

typedef struct {
    char historique[256];
} Config;

/* Load the configured history directory from CONFIG_FILE. */
int config_load(Config *config);

/* Load a specific config file; exposed so callers and tests can choose a path. */
int config_load_from_file(Config *config, const char *path);

#endif
