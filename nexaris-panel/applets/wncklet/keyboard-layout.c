#include <config.h>

#include <gtk/gtk.h>
#include <glib/gi18n.h>
#include <nexaris-panel-applet.h>

#include "keyboard-layout.h"

#ifdef WNCKLET_HAVE_WAYLAND
#include "xfw-lite/libxfce4windowing/libxfce4windowing.h"

typedef struct {
	GtkWidget *button;
	GtkWidget *label;
	XfwScreen *screen;
} KeyboardLayoutAppletData;

static void
keyboard_layout_data_free (KeyboardLayoutAppletData *data)
{
	g_clear_object (&data->screen);
	g_free (data);
}

static void
set_layout_done (GObject *source, GAsyncResult *result, gpointer user_data)
{
	GError *error = NULL;

	(void) source;
	(void) user_data;
	if (!xfw_screen_set_keyboard_layout_async_finish (result, &error))
	{
		g_warning ("Unable to switch keyboard layout: %s",
		           error ? error->message : "unknown error");
		g_clear_error (&error);
	}
}

static void
set_layout_action (GSimpleAction *action, GVariant *parameter, gpointer user_data)
{
	KeyboardLayoutAppletData *data = user_data;
	guint index = g_variant_get_uint32 (parameter);

	(void) action;
	xfw_screen_set_keyboard_layout_async (data->screen, index, NULL,
	                                      set_layout_done, NULL);
}

static void
update_keyboard_layout (XfwScreen *screen, gpointer user_data)
{
	NexarisPanelApplet *applet = user_data;
	KeyboardLayoutAppletData *data =
		g_object_get_data (G_OBJECT (applet), "keyboard-layout-data");
	const gchar *active_layout;
	g_autofree gchar *tooltip = NULL;
	g_autofree gchar *accessible_label = NULL;
	guint n_layouts;
	GMenu *menu;
	guint i;

	active_layout = xfw_screen_get_keyboard_layout (screen);
	n_layouts = xfw_screen_get_keyboard_layout_count (screen);
	gtk_label_set_text (GTK_LABEL (data->label),
	                    active_layout && *active_layout ? active_layout : "?");
	tooltip = active_layout && *active_layout ?
	          g_strdup_printf (_("Keyboard layout: %s"), active_layout) :
	          g_strdup (_("Keyboard layout unavailable"));
	gtk_widget_set_tooltip_text (data->button, tooltip);
	gtk_widget_set_sensitive (data->button, n_layouts > 1);
	accessible_label = active_layout && *active_layout ?
	                   g_strdup_printf (_("Keyboard layout %s"), active_layout) :
	                   g_strdup (_("Keyboard layout unavailable"));
	gtk_accessible_update_property (GTK_ACCESSIBLE (data->button),
	                                GTK_ACCESSIBLE_PROPERTY_LABEL,
	                                accessible_label, -1);

	menu = g_menu_new ();
	for (i = 0; i < n_layouts; i++)
	{
		const gchar *layout = xfw_screen_get_keyboard_layout_at (screen, i);
		GMenuItem *item;

		if (!layout || !*layout)
			continue;
		item = g_menu_item_new (layout, NULL);
		g_menu_item_set_action_and_target_value (
			item, "keyboard.set-layout", g_variant_new_uint32 (i));
		g_menu_append_item (menu, item);
		g_object_unref (item);
	}
	gtk_menu_button_set_menu_model (GTK_MENU_BUTTON (data->button),
	                                G_MENU_MODEL (menu));
	g_object_unref (menu);
}
#endif

gboolean
keyboard_layout_applet_fill (NexarisPanelApplet *applet)
{
#ifdef WNCKLET_HAVE_WAYLAND
	KeyboardLayoutAppletData *data;

	data = g_new0 (KeyboardLayoutAppletData, 1);
	data->screen = xfw_screen_get_default ();
	if (!data->screen)
	{
		g_free (data);
		return FALSE;
	}

	data->button = gtk_menu_button_new ();
	data->label = gtk_label_new ("?");
	gtk_menu_button_set_child (GTK_MENU_BUTTON (data->button), data->label);
	gtk_widget_set_tooltip_text (data->button, _("Keyboard layout unavailable"));
	gtk_widget_set_parent (data->button, GTK_WIDGET (applet));

	g_object_set_data_full (G_OBJECT (applet), "keyboard-layout-data", data,
	                        (GDestroyNotify) keyboard_layout_data_free);
	{
		GSimpleActionGroup *actions = g_simple_action_group_new ();
		GSimpleAction *action = g_simple_action_new (
			"set-layout", G_VARIANT_TYPE_UINT32);

		g_signal_connect (action, "activate",
		                  G_CALLBACK (set_layout_action), data);
		g_action_map_add_action (G_ACTION_MAP (actions), G_ACTION (action));
		gtk_widget_insert_action_group (GTK_WIDGET (applet), "keyboard",
		                                G_ACTION_GROUP (actions));
		g_object_unref (action);
		g_object_unref (actions);
	}
	g_signal_connect_object (data->screen, "keyboard-layout-changed",
	                         G_CALLBACK (update_keyboard_layout), applet, 0);
	update_keyboard_layout (data->screen, applet);
	return TRUE;
#else
	(void) applet;
	return FALSE;
#endif
}
