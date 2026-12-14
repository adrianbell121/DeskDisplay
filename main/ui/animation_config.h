#pragma once
#include "esp_err.h"
void animation_config_defaults(void);
void animation_config_init(void);
unsigned animation_config_revision(void);
char *animation_config_json(void);
esp_err_t animation_config_save(const char *json);
