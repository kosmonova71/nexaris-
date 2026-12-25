#ifndef UI_H
#define UI_H

#include <gtk/gtk.h>

#include "display-backend.h"
#include "display-profiles.h"

G_BEGIN_DECLS

typedef struct Ui Ui;

Ui *ui_new                (DisplayProfiles *profiles);
void  ui_set_backend      (Ui *ui, DisplayBackend *backend);
void  ui_show             (Ui *ui);
void  ui_free             (Ui *ui);

void  ui_on_heads_changed (GArray           *heads,
                           const char       *error,
                           gpointer          data);
void  ui_activate         (GtkApplication   *app,
                           gpointer          data);

G_END_DECLS

#endif
