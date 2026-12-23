#ifndef NEXARIS_ACCESSIBILITY_SETTINGS_H
#define NEXARIS_ACCESSIBILITY_SETTINGS_H

#include <glib.h>
#include <gio/gio.h>

#define NEXARIS_ACCESSIBILITY_SCHEMA_ID "org.nexaris.accessibility"
#define NEXARIS_ACCESSIBILITY_SCHEMA_PATH "/org/nexaris/desktop/accessibility/"

GSettings *nexaris_accessibility_settings_ref(void);

#endif
