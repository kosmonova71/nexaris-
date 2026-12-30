#ifndef OSK_APPLET_H
#define OSK_APPLET_H

#include <nexaris-panel-applet.h>

G_BEGIN_DECLS

#define OSK_TYPE_APPLET \
  (osk_applet_get_type ())

#define OSK_APPLET(klass) \
  (G_TYPE_CHECK_INSTANCE_CAST ((klass), OSK_TYPE_APPLET, OskApplet))

#define OSK_APPLET_CLASS(klass) \
  (G_TYPE_CHECK_INSTANCE_CAST ((klass), OSK_TYPE_APPLET, OskAppletClass))

#define OSK_GET_CLASS(klass) \
  (G_TYPE_CHECK_GET_CLASS ((klass), OSK_TYPE_APPLET, OskAppletClass))

typedef struct _OskApplet OskApplet;
typedef struct _OskAppletClass OskAppletClass;

struct _OskApplet {
  NexarisPanelApplet parent_instance;

  /* widgets */
  GtkWidget *button;
  GtkWidget *icon;

  /* TRUE while the toggle state is being set programmatically from a
   * query of the running nexaris-osk, so "toggled" does not re-issue
   * a show/hide command. */
  gboolean updating;

  /* Session bus connection used for the org.nexaris.OSK.Status
   * interface (visibility query/control + PropertiesChanged). */
  GDBusConnection *bus;
  gulong signal_id;
};

struct _OskAppletClass {
  NexarisPanelAppletClass parent_class;

  /* Padding for future extension */
  gpointer padding[8];
};

GType           osk_applet_get_type (void);

G_END_DECLS

#endif /* OSK_APPLET_H */