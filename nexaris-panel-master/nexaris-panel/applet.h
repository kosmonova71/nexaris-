#ifndef APPLET_H
#define APPLET_H

#include <glib.h>
#include <gdk/gdk.h>
#include <gio/gio.h>
#include "panel-widget.h"
#include "panel-enums.h"

#ifdef __cplusplus
extern "C" {
#endif

/* GTK4: event masks are handled by event controllers, no mask needed */
#define APPLET_EVENT_MASK 0
typedef struct {
	PanelObjectType  type;
	GtkWidget       *widget;

	GtkWidget       *menu;
	GtkWidget       *move_item;
	GList           *user_menu;

	gpointer         data;
	GDestroyNotify   data_destroy;

	GSettings       *settings;

	char            *id;
} AppletInfo;

typedef gboolean (* CallbackEnabledFunc) (void);

typedef struct {
	char                *name;
	GIcon               *gicon;
	char                *text;

	CallbackEnabledFunc  is_enabled_func;

	int                  sensitive;
	AppletInfo          *info;

	GtkWidget           *menuitem;
	GtkWidget           *submenu;
} AppletUserMenu;

AppletInfo *nexaris_panel_applet_register (GtkWidget           *applet,
					gpointer             data,
					GDestroyNotify       data_destroy,
					PanelWidget         *panel,
					gboolean             locked,
					gint                 pos,
					PanelObjectPackType  pack_type,
					int                  pack_index,
					gboolean             exactpos,
					PanelObjectType      type,
					const char          *id);
void nexaris_panel_applet_stop_loading (const char *id);

const char *nexaris_panel_applet_get_id           (AppletInfo      *info);
const char *nexaris_panel_applet_get_id_by_widget (GtkWidget       *widget);
AppletInfo *nexaris_panel_applet_get_by_id        (const char      *id);
AppletInfo *nexaris_panel_applet_get_by_type      (PanelObjectType  object_type, GdkDisplay *display);

GSList     *nexaris_panel_applet_list_applets (void);

void        nexaris_panel_applet_clean        (AppletInfo    *info);

void nexaris_panel_applet_queue_applet_to_load (const char          *id,
					     PanelObjectType      type,
					     const char          *toplevel_id,
					     int                  position,
					     PanelObjectPackType  pack_type,
					     int                  pack_index,
					     gboolean             locked);
void nexaris_panel_applet_load_queued_applets  (gboolean initial_load);
gboolean nexaris_panel_applet_on_load_queue    (const char *id);

void            nexaris_panel_applet_add_callback    (AppletInfo          *info,
					      const gchar         *callback_name,
					      const gchar         *stock_item,
					      const gchar         *menuitem_text,
					      CallbackEnabledFunc  is_enabled_func);

void nexaris_panel_applet_clear_user_menu (AppletInfo *info);

AppletUserMenu *nexaris_panel_applet_get_callback    (GList       *user_menu,
					      const gchar *name);

void        nexaris_panel_applet_save_position           (AppletInfo *applet_info,
						  const char *id,
						  gboolean    immediate);

int         nexaris_panel_applet_get_position    (AppletInfo *applet);

/* True if all the keys relevant to moving are writable
   (pack_type, pack_index, toplevel_id) */
gboolean    nexaris_panel_applet_can_freely_move (AppletInfo *applet);

/* True if the locked flag is writable */
gboolean    nexaris_panel_applet_lockable (AppletInfo *applet);

GtkWidget  *nexaris_panel_applet_create_menu (AppletInfo *info);

void        nexaris_panel_applet_menu_set_recurse (GtkWidget     *menu,
					   const gchar *key,
					   gpointer     data);

gboolean    nexaris_panel_applet_toggle_locked  (AppletInfo *info);

#ifdef __cplusplus
}
#endif

#endif
