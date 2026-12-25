#ifndef DISPLAY_BACKEND_H
#define DISPLAY_BACKEND_H

#include <glib.h>

#include "display-head.h"

G_BEGIN_DECLS

typedef enum
{
    DISPLAY_BACKEND_PRIMARY      = 1 << 0,
    DISPLAY_BACKEND_IDENTITY     = 1 << 1,
    DISPLAY_BACKEND_MIRROR       = 1 << 2,
    DISPLAY_BACKEND_TEMPORARY    = 1 << 3,
    DISPLAY_BACKEND_READONLY     = 1 << 4,
} DisplayBackendFeatures;

typedef struct DisplayBackend DisplayBackend;

typedef void (*DisplayBackendChangedFunc) (GArray        *heads,
                                           const char    *error,
                                           gpointer       data);
typedef void (*DisplayBackendAppliedFunc) (const char    *error,
                                           gpointer       data);

DisplayBackend *display_backend_new          (DisplayBackendChangedFunc  changed,
                                              gpointer                   data,
                                              GError                   **error);
guint           display_backend_get_features (DisplayBackend            *backend);
const char     *display_backend_get_name     (DisplayBackend            *backend);
void            display_backend_refresh      (DisplayBackend            *backend);
void            display_backend_apply        (DisplayBackend            *backend,
                                              GArray                    *heads,
                                              gboolean                   temporary,
                                              DisplayBackendAppliedFunc  done,
                                              gpointer                   data);
void            display_backend_save         (DisplayBackend            *backend,
                                              DisplayBackendAppliedFunc  done,
                                              gpointer                   data);
void            display_backend_free         (DisplayBackend            *backend);

G_END_DECLS

#endif
