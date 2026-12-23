#ifndef NEXARIS_ACCESSIBILITY_MANAGER_H
#define NEXARIS_ACCESSIBILITY_MANAGER_H

#include <glib.h>
#include <gdk/gdk.h>

#define NEXARIS_ACCESSIBILITY_SERVICE "org.nexaris.Accessibility"
#define NEXARIS_ACCESSIBILITY_PATH "/org/nexaris/Accessibility"
/* Magnifier integration hooks for Wayfire compositor.
 * These functions provide entry points for Wayfire to apply
 * screen magnification based on the accessibility settings.
 * The actual implementation of magnification is left to the Wayfire plugin.
 */

typedef struct {
  gboolean enabled;
  gdouble factor;
  GdkRectangle workarea;
} NexarisMagnifierState;

/* Apply screen magnification to the compositor output.
 * @workarea: the workarea rectangle of the primary monitor
 * @factor: magnification factor (1.0 = no magnification, 2.0 = 2x, etc.)
 * @enabled: whether magnification is enabled
 */
void nexaris_accessibility_magnifier_apply(GdkRectangle *workarea,
                                            gdouble factor,
                                            gboolean enabled);

/* Set the screen magnifier enabled state.
 * @enabled: TRUE to enable, FALSE to disable
 *
 * Wayfire plugin should implement the actual magnification logic.
 * This function is called when the D-Bus ScreenMagnifier property changes.
 */
void nexaris_accessibility_magnifier_set_enabled(gboolean enabled);

/* Get the current magnifier factor.
 * @returns: the current magnifier-factor setting (1.0 to 8.0, default 1.5)
 *
 * Wayfire plugin can use this to synchronize its internal state.
 * This function is called when needed by the Wayfire extension.
 * @returns: current magnifier factor
 */
gdouble nexaris_accessibility_magnifier_get_factor(void);

/* Register the magnifier integration functions for external use.
 * Wayfire plugins should call this during initialization to set up
 * the magnifier hooks.
 */
void nexaris_accessibility_magnifier_register_hooks(void);

/* Get the current magnifier state.
 * @returns: copy of the current magnifier state (caller frees with g_free)
 */
NexarisMagnifierState nexaris_accessibility_magnifier_get_state(void);

/* Set the magnifier state from external source (Wayfire plugin).
 * @state: the magnifier state to set
 */
void nexaris_accessibility_magnifier_set_state(const NexarisMagnifierState *state);

/* Wayfire screen magnifier integration hooks.
 * These functions provide entry points for the Wayfire compositor
 * to apply screen magnification based on the accessibility settings.
 * The actual implementation would be in a Wayfire plugin or extension.
 */
#define NEXARIS_ACCESSIBILITY_INTERFACE "org.nexaris.Accessibility"

typedef struct _NexarisAccessibilityManager NexarisAccessibilityManager;

NexarisAccessibilityManager *nexaris_accessibility_manager_new(void);
void nexaris_accessibility_manager_run(NexarisAccessibilityManager *manager);
void nexaris_accessibility_manager_free(NexarisAccessibilityManager *manager);

#endif
