#include "accessibility-manager.h"

#include <glib.h>

int main(int argc, char **argv) {
  g_set_application_name("Nexaris Accessibility Manager");

  NexarisAccessibilityManager *manager = nexaris_accessibility_manager_new();
  if (manager == NULL)
    return 1;

  nexaris_accessibility_manager_run(manager);
  nexaris_accessibility_manager_free(manager);

  return 0;
}
