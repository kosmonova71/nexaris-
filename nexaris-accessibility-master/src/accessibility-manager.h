#ifndef NEXARIS_ACCESSIBILITY_MANAGER_H
#define NEXARIS_ACCESSIBILITY_MANAGER_H

#include <glib.h>

#define NEXARIS_ACCESSIBILITY_SERVICE "org.nexaris.Accessibility"
#define NEXARIS_ACCESSIBILITY_PATH "/org/nexaris/Accessibility"
#define NEXARIS_ACCESSIBILITY_INTERFACE "org.nexaris.Accessibility"

typedef struct _NexarisAccessibilityManager NexarisAccessibilityManager;

NexarisAccessibilityManager *nexaris_accessibility_manager_new(void);
void nexaris_accessibility_manager_run(NexarisAccessibilityManager *manager);
void nexaris_accessibility_manager_free(NexarisAccessibilityManager *manager);

#endif
