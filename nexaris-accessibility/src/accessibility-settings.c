#include "accessibility-settings.h"

static GSettings *settings = NULL;

GSettings *nexaris_accessibility_settings_ref(void) {
  if (settings == NULL)
    settings = g_settings_new(NEXARIS_ACCESSIBILITY_SCHEMA_ID);
  return settings;
}
