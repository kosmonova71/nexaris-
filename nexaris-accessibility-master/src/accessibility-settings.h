#ifndef NEXARIS_ACCESSIBILITY_SETTINGS_H
#define NEXARIS_ACCESSIBILITY_SETTINGS_H

#include <glib.h>
#include <gio/gio.h>

#define NEXARIS_ACCESSIBILITY_SCHEMA_ID "org.Nexaris.accessibility"
#define NEXARIS_ACCESSIBILITY_SCHEMA_PATH "/org/Nexaris/desktop/accessibility/"

GSettings *nexaris_accessibility_settings_ref(void);

#endif
