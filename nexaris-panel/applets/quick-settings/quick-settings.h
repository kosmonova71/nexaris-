#ifndef QUICK_SETTINGS_H
#define QUICK_SETTINGS_H

#include <nexaris-panel-applet.h>

G_BEGIN_DECLS

#define QUICK_SETTINGS_TYPE_APLET \
  (quick_settings_applet_get_type ())

#define QUICK_SETTINGS_APLET(klass) \
  (G_TYPE_CHECK_INSTANCE_CAST ((klass), QUICK_SETTINGS_TYPE_APLET, QuickSettingsAplet))

#define QUICK_SETTINGS_APLET_CLASS(klass) \
  (G_TYPE_CHECK_INSTANCE_CAST ((klass), QUICK_SETTINGS_TYPE_APLET, QuickSettingsApletClass))

#define QUICK_SETTINGS_GET_CLASS(klass) \
  (G_TYPE_CHECK_GET_CLASS ((klass), QUICK_SETTINGS_TYPE_APLET, QuickSettingsApletClass))

typedef struct _QuickSettingsAplet QuickSettingsAplet;
typedef struct _QuickSettingsApletClass QuickSettingsApletClass;

struct _QuickSettingsAplet {
  NexarisPanelApplet parent_instance;

  /* widgets */
  GtkWidget *box;

  /* private */
  gpointer padding[4];
};

struct _QuickSettingsApletClass {
  NexarisPanelAppletClass parent_class;

  /* Padding for future extension */
  gpointer padding[8];
};

GType           quick_settings_applet_get_type (void);

G_END_DECLS

#endif /* QUICK_SETTINGS_H */
