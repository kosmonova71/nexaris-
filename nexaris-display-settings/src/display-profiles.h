#ifndef DISPLAY_PROFILES_H
#define DISPLAY_PROFILES_H

#include <glib.h>

#include "display-head.h"

G_BEGIN_DECLS

typedef struct DisplayProfiles DisplayProfiles;

DisplayProfiles *display_profiles_new             (void);
void             display_profiles_free            (DisplayProfiles *profiles);

/* Save the current head layout as a named profile. Replaces any existing
 * profile with the same name. */
void             display_profiles_save            (DisplayProfiles *profiles,
                                                    const char       *name,
                                                    GArray           *heads);

/* Restore a named profile into @heads (replacing its contents). Returns
 * FALSE if the profile does not exist. */
gboolean         display_profiles_restore         (DisplayProfiles *profiles,
                                                    const char       *name,
                                                    GArray           *heads);

/* Delete a named profile. */
void             display_profiles_delete          (DisplayProfiles *profiles,
                                                    const char       *name);

/* Return the list of profile names (newly allocated strv; free with
 * g_strfreev). */
char           **display_profiles_list_names      (DisplayProfiles *profiles);

/* Return TRUE if a profile with @name exists. */
gboolean         display_profiles_has             (DisplayProfiles *profiles,
                                                    const char       *name);

/* Restore the last-applied configuration into @heads. Returns FALSE if none
 * has been saved yet. */
gboolean         display_profiles_restore_last    (DisplayProfiles *profiles,
                                                    GArray           *heads);

/* Save the current head layout as the last-applied configuration. */
void             display_profiles_save_last       (DisplayProfiles *profiles,
                                                    GArray           *heads);

G_END_DECLS

#endif
