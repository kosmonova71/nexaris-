/*
 * panel-menu-button.c: panel menu button
 *
 * Copyright (C) 2003 Sun Microsystems, Inc.
 * Copyright (C) 2012-2021 MATE Developers
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License as
 * published by the Free Software Foundation; either version 2 of the
 * License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA
 * 02110-1301, USA.
 *
 * Authors:
 *	Mark McLoughlin <mark@skynet.ie>
 */

#include <config.h>

#include "panel-menu-button.h"

#include <string.h>
#include <glib/gi18n.h>
#include <gio/gio.h>

#include <matemenu-tree.h>

#include <libpanel-util/panel-error.h>
#include <libpanel-util/panel-launch.h>
#include <libpanel-util/panel-show.h>

#include "applet.h"
#include "panel.h"
#include "panel-widget.h"
#include "panel-util.h"
#include "panel-profile.h"
#include "panel-globals.h"
#include "menu.h"
#include "panel-lockdown.h"
#include "panel-a11y.h"
#include "panel-icon-names.h"
#include "panel-schemas.h"

enum {
	PROP_0,
	PROP_MENU_PATH,
	PROP_CUSTOM_ICON,
	PROP_TOOLTIP,
	PROP_USE_MENU_PATH,
	PROP_USE_CUSTOM_ICON,
	PROP_HAS_ARROW,
	PROP_DND_ENABLED
};

typedef enum {
	FIRST_MENU,
	APPLICATIONS_MENU,
#define DEFAULT_MENU      APPLICATIONS_MENU
	SETTINGS_MENU,
	LAST_MENU
} MenuPathRoot;

typedef struct {
	MenuPathRoot root_id;
	char* scheme;
	char* filename;
} MenuPathRootItem;

static MenuPathRootItem root_items[] = {
	{APPLICATIONS_MENU, "mate-applications", "mate-applications.menu"},
	{SETTINGS_MENU, "mate-settings", "mate-settings.menu"}
};

struct _PanelMenuButtonPrivate {
	PanelToplevel         *toplevel;
	GSettings             *settings;
	char                  *applet_id;

	GtkWidget             *menu;

	char                  *menu_path;
	char                  *custom_icon;
	char                  *tooltip;

	MenuPathRoot           path_root;
	guint                  use_menu_path : 1;
	guint                  use_custom_icon : 1;
	guint                  has_arrow : 1;
	guint                  dnd_enabled : 1;
};

G_DEFINE_TYPE_WITH_PRIVATE (PanelMenuButton, panel_menu_button, BUTTON_TYPE_WIDGET)

static void panel_menu_button_disconnect_from_gsettings (PanelMenuButton *button);
static void panel_menu_button_recreate_menu         (PanelMenuButton *button);
static void panel_menu_button_set_icon              (PanelMenuButton *button);

static PanelToplevel *panel_menu_button_get_toplevel (PanelMenuButton *button);

static const char *
panel_menu_path_root_to_filename (MenuPathRoot path_root)
{
	const char *retval;
	gsize       i;

	retval = NULL;

	for (i = 0; i < G_N_ELEMENTS (root_items); i++) {
		if (root_items [i].root_id == path_root) {
			retval = root_items [i].filename;
			break;
		}
	}

	return retval;
}

static const char *
panel_menu_filename_to_scheme (const char *filename)
{
	const char *retval;
	gsize       i;
	gchar *basename;

	retval = NULL;

	if (!filename)
		return retval;

	/* Note:
	 * filename in root_items dose not have the parent directory,
	 * if filename passed is absolute path, this function will return NULL.
	 * so here use the basename for compare.
	 */
	if (g_path_is_absolute (filename)) {
		basename = g_path_get_basename (filename);
	} else {
		basename = g_strdup(filename);
	}

	for (i = 0; i < G_N_ELEMENTS (root_items); i++) {
		if (root_items [i].filename &&
		    !strncmp (basename, root_items [i].filename,
			      strlen (root_items [i].filename))) {
			retval = root_items [i].scheme;
			break;
		}
	}
	g_free(basename);

	return retval;
}

static MenuPathRoot
panel_menu_scheme_to_path_root (const char *scheme)
{
	MenuPathRoot retval;
	gsize        i;

	retval = LAST_MENU;

	if (!scheme)
		return retval;

	for (i = 0; i < G_N_ELEMENTS (root_items); i++) {
		if (root_items [i].scheme &&
		    !strncmp (scheme, root_items [i].scheme,
			      strlen (root_items [i].scheme))) {
			retval = root_items [i].root_id;
			break;
		}
	}

	return retval;
}

static void panel_menu_button_pressed (GtkGestureClick *gesture,
					int            n_press,
					double         x,
					double         y,
					PanelMenuButton *button);

static void
panel_menu_button_init (PanelMenuButton *button)
{
	button->priv = panel_menu_button_get_instance_private (button);

	button->priv->applet_id    = NULL;
	button->priv->toplevel     = NULL;

	button->priv->menu_path   = NULL;
	button->priv->custom_icon = NULL;
	button->priv->tooltip     = NULL;

	button->priv->path_root       = LAST_MENU;
	button->priv->use_menu_path   = FALSE;
	button->priv->use_custom_icon = FALSE;
	button->priv->has_arrow       = FALSE;

	{
		GtkEventController *gesture = GTK_EVENT_CONTROLLER (gtk_gesture_click_new ());

		g_signal_connect (gesture, "pressed",
				  G_CALLBACK (panel_menu_button_pressed), button);
		gtk_widget_add_controller (GTK_WIDGET (button), gesture);
	}
}

static void
panel_menu_button_finalize (GObject *object)
{
	PanelMenuButton *button = PANEL_MENU_BUTTON (object);

	panel_lockdown_notify_remove (G_CALLBACK (panel_menu_button_recreate_menu),
				      button);

	panel_menu_button_disconnect_from_gsettings (button);

	if (button->priv->menu) {
		panel_menu_popdown (button->priv->menu);
		if (gtk_widget_get_parent (button->priv->menu))
			gtk_widget_unparent (button->priv->menu);
		button->priv->menu = NULL;
	}

	g_clear_pointer (&button->priv->applet_id, g_free);
	g_clear_pointer (&button->priv->menu_path, g_free);
	g_clear_pointer (&button->priv->custom_icon, g_free);
	g_clear_pointer (&button->priv->tooltip, g_free);

	G_OBJECT_CLASS (panel_menu_button_parent_class)->finalize (object);
}

static void
panel_menu_button_get_property (GObject    *object,
				guint       prop_id,
				GValue     *value,
				GParamSpec *pspec)
{
	PanelMenuButton *button;

	g_return_if_fail (PANEL_IS_MENU_BUTTON (object));

	button = PANEL_MENU_BUTTON (object);

	switch (prop_id) {
	case PROP_MENU_PATH:
		g_value_set_string (value, button->priv->menu_path);
		break;
	case PROP_CUSTOM_ICON:
		g_value_set_string (value, button->priv->custom_icon);
		break;
	case PROP_TOOLTIP:
		g_value_set_string (value, button->priv->tooltip);
		break;
	case PROP_USE_MENU_PATH:
		g_value_set_boolean (value, button->priv->use_menu_path);
		break;
	case PROP_USE_CUSTOM_ICON:
		g_value_set_boolean (value, button->priv->use_custom_icon);
		break;
	case PROP_HAS_ARROW:
		g_value_set_boolean (value, button->priv->has_arrow);
		break;
	case PROP_DND_ENABLED:
		g_value_set_boolean (value, button->priv->dnd_enabled);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
		break;
	}
}

static void
panel_menu_button_set_property (GObject      *object,
				guint         prop_id,
				const GValue *value,
				GParamSpec   *pspec)
{
	PanelMenuButton *button;

	g_return_if_fail (PANEL_IS_MENU_BUTTON (object));

	button = PANEL_MENU_BUTTON (object);

	switch (prop_id) {
	case PROP_MENU_PATH:
		panel_menu_button_set_menu_path (button, g_value_get_string (value));
		break;
	case PROP_CUSTOM_ICON:
		panel_menu_button_set_custom_icon (button, g_value_get_string (value));
		break;
	case PROP_TOOLTIP:
		panel_menu_button_set_tooltip (button, g_value_get_string (value));
		break;
	case PROP_USE_MENU_PATH:
		panel_menu_button_set_use_menu_path (button, g_value_get_boolean (value));
		break;
	case PROP_USE_CUSTOM_ICON:
		panel_menu_button_set_use_custom_icon (button, g_value_get_boolean (value));
		break;
	case PROP_HAS_ARROW:
		panel_menu_button_set_has_arrow (button, g_value_get_boolean (value));
		break;
	case PROP_DND_ENABLED:
		panel_menu_button_set_dnd_enabled (button, g_value_get_boolean (value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
		break;
	}
}

static void
panel_menu_button_associate_panel (PanelMenuButton *button)
{
	PanelWidget *panel_widget = NULL;

	if (!button->priv->menu)
		return;

	if (panel_menu_button_get_toplevel (button))
		panel_widget = panel_toplevel_get_panel_widget (panel_menu_button_get_toplevel (button));

	mate_panel_applet_menu_set_recurse (button->priv->menu, "menu_panel", panel_widget);
}

static PanelToplevel *
panel_menu_button_get_toplevel (PanelMenuButton *button)
{
	GtkWidget *panel_widget;

	if (button->priv->toplevel)
		return button->priv->toplevel;

	panel_widget = gtk_widget_get_ancestor (GTK_WIDGET (button), PANEL_TYPE_WIDGET);
	if (panel_widget)
		button->priv->toplevel = PANEL_WIDGET (panel_widget)->toplevel;

	return button->priv->toplevel;
}

static void
panel_menu_button_menu_deactivated (PanelMenuButton *button)
{
	panel_toplevel_pop_autohide_disabler (panel_menu_button_get_toplevel (button));

	gtk_widget_unset_state_flags (GTK_WIDGET (button),
				      GTK_STATE_FLAG_PRELIGHT);
	button_widget_set_ignore_leave (BUTTON_WIDGET (button), FALSE);
}

static GtkWidget *
panel_menu_button_create_menu (PanelMenuButton *button)
{
	PanelWidget *panel_widget;

	if (button->priv->menu)
		return button->priv->menu;

	if (!panel_menu_button_get_toplevel (button))
		return NULL;

	panel_widget = panel_toplevel_get_panel_widget (panel_menu_button_get_toplevel (button));

	if (button->priv->use_menu_path          &&
	    button->priv->path_root > FIRST_MENU &&
	    button->priv->path_root < LAST_MENU) {
		const char *filename;

		filename = panel_menu_path_root_to_filename (button->priv->path_root);
		button->priv->menu = create_applications_menu (filename,
							       button->priv->menu_path,
							       TRUE);
	} else
		button->priv->menu = create_main_menu (panel_widget);

	panel_menu_attach_to_widget (button->priv->menu, GTK_WIDGET (button));

	panel_menu_button_associate_panel (button);

	g_signal_connect_swapped (button->priv->menu, "unmap",
				  G_CALLBACK (panel_menu_button_menu_deactivated),
				  button);

	return button->priv->menu;
}

static void
panel_menu_button_recreate_menu (PanelMenuButton *button)
{
	if (button->priv->menu) {
		panel_menu_popdown (button->priv->menu);
		if (gtk_widget_get_parent (button->priv->menu))
			gtk_widget_unparent (button->priv->menu);
	}
	button->priv->menu = NULL;
}

void
panel_menu_button_popup_menu (PanelMenuButton *button,
			      guint            n_button,
			      guint32          activate_time)
{
	GdkDisplay *display;
	GdkGravity widget_anchor = GDK_GRAVITY_NORTH_WEST;
	GdkGravity menu_anchor = GDK_GRAVITY_NORTH_WEST;

	g_return_if_fail (PANEL_IS_MENU_BUTTON (button));

	panel_menu_button_create_menu (button);

	panel_toplevel_push_autohide_disabler (panel_menu_button_get_toplevel (button));

	button_widget_set_ignore_leave (BUTTON_WIDGET (button), TRUE);

	display = gtk_widget_get_display (GTK_WIDGET (button));
	panel_menu_set_screen (button->priv->menu, display);

	switch (panel_toplevel_get_orientation (panel_menu_button_get_toplevel (button))) {
	case PANEL_ORIENTATION_TOP:
		widget_anchor = GDK_GRAVITY_SOUTH_WEST;
		break;
	case PANEL_ORIENTATION_BOTTOM:
		menu_anchor = GDK_GRAVITY_SOUTH_WEST;
		break;
	case PANEL_ORIENTATION_LEFT:
		widget_anchor = GDK_GRAVITY_NORTH_EAST;
		break;
	case PANEL_ORIENTATION_RIGHT:
		menu_anchor = GDK_GRAVITY_NORTH_EAST;
		break;
	}

	panel_menu_popup_at_widget (button->priv->menu,
				    GTK_WIDGET (button),
				    widget_anchor,
				    menu_anchor,
				    NULL);
}

static void
panel_menu_button_pressed (GtkGestureClick *gesture,
			   int              n_press,
			   double           x,
			   double           y,
			   PanelMenuButton *button)
{
	panel_menu_button_popup_menu (button, n_press, 0);
}

static void
panel_menu_button_class_init (PanelMenuButtonClass *klass)
{
	GObjectClass   *gobject_class = (GObjectClass   *) klass;
	GtkWidgetClass *widget_class  = (GtkWidgetClass *) klass;
	GtkButtonClass *button_class  = (GtkButtonClass *) klass;

	gobject_class->finalize     = panel_menu_button_finalize;
	gobject_class->get_property = panel_menu_button_get_property;
	gobject_class->set_property = panel_menu_button_set_property;


	g_object_class_install_property (
			gobject_class,
			PROP_MENU_PATH,
                        g_param_spec_string ("menu-path",
					     "Menu Path",
					     "The path from which to construct the menu",
					     NULL,
					     G_PARAM_READWRITE));

	g_object_class_install_property (
			gobject_class,
			PROP_CUSTOM_ICON,
                        g_param_spec_string ("custom-icon",
					     "Custom Icon",
					     "The custom icon for the menu",
					     NULL,
					     G_PARAM_READWRITE));

	g_object_class_install_property (
			gobject_class,
			PROP_TOOLTIP,
			g_param_spec_string ("tooltip",
					     "Tooltip",
					     "Tooltip displayed for the menu",
					     NULL,
					     G_PARAM_READWRITE));

	g_object_class_install_property (
			gobject_class,
			PROP_USE_MENU_PATH,
                        g_param_spec_boolean ("use-menu-path",
					      "Use Menu Path",
					      "Use the path specified by the menu-path property",
					      FALSE,
					      G_PARAM_READWRITE));

	g_object_class_install_property (
			gobject_class,
			PROP_USE_CUSTOM_ICON,
                        g_param_spec_boolean ("use-custom-icon",
					      "Use Custom Icon",
					      "Use the icon specified by the custom-icon property",
					      FALSE,
					      G_PARAM_READWRITE));

	g_object_class_install_property (
			gobject_class,
			PROP_HAS_ARROW,
                        g_param_spec_boolean ("has-arrow",
					      "Has Arrow",
					      "Determine if an arrow is drawn over the menu button icon",
					      FALSE,
					      G_PARAM_READWRITE));

	g_object_class_install_property (
			gobject_class,
			PROP_DND_ENABLED,
                        g_param_spec_boolean ("dnd-enabled",
					      "Drag and drop enabled",
					      "Whether or not drag and drop is enabled on the widget",
					      FALSE,
					      G_PARAM_READWRITE));
}

static void
panel_menu_button_gsettings_notify (GSettings     *settings,
									gchar         *key,
									PanelMenuButton *button)
{
	if (!strcmp (key, PANEL_OBJECT_MENU_PATH_KEY)) {
		gchar *value = g_settings_get_string (settings, key);
		panel_menu_button_set_menu_path (button, value);
		g_free (value);
	} else if (!strcmp (key, PANEL_OBJECT_CUSTOM_ICON_KEY)) {
		gchar *value = g_settings_get_string (settings, key);
		panel_menu_button_set_custom_icon (button, value);
		g_free (value);
	} else if (!strcmp (key, PANEL_OBJECT_TOOLTIP_KEY)) {
		gchar *value = g_settings_get_string (settings, key);
		panel_menu_button_set_tooltip (button, value);
		g_free (value);
	} else if (!strcmp (key, PANEL_OBJECT_USE_MENU_PATH_KEY)) {
		panel_menu_button_set_use_menu_path (button,
							 g_settings_get_boolean (settings, key));
	} else if (!strcmp (key, PANEL_OBJECT_USE_CUSTOM_ICON_KEY)) {
		panel_menu_button_set_use_custom_icon (button,
							 g_settings_get_boolean (settings, key));
	} else if (!strcmp (key, PANEL_OBJECT_HAS_ARROW_KEY)) {
		panel_menu_button_set_has_arrow (button,
							 g_settings_get_boolean (settings, key));
	}
}

static void
panel_menu_button_connect_to_gsettings (PanelMenuButton *button)
{
	gchar *path;
	path = g_strdup_printf (PANEL_OBJECT_PATH "%s/", button->priv->applet_id);
	button->priv->settings = g_settings_new_with_path (PANEL_OBJECT_SCHEMA, path);
	g_signal_connect (button->priv->settings,
					  "changed",
					  G_CALLBACK (panel_menu_button_gsettings_notify),
					  button);
	g_free (path);
}

static void
panel_menu_button_disconnect_from_gsettings (PanelMenuButton *button)
{
	if (button->priv->settings)
	{
		g_signal_handlers_disconnect_by_func (button->priv->settings,
		                                      G_CALLBACK (panel_menu_button_gsettings_notify),
		                                      button);
		g_object_unref (button->priv->settings);
		button->priv->settings = NULL;
	}
}

static void
panel_menu_button_load (const char  *menu_path,
			gboolean     use_menu_path,
			const char  *custom_icon,
			gboolean     use_custom_icon,
			const char  *tooltip,
			PanelWidget *panel,
			gboolean     locked,
			int          position,
			PanelObjectPackType pack_type,
			int          pack_index,
			gboolean     exactpos,
			gboolean     has_arrow,
			const char  *id)
{
	PanelMenuButton *button;
	AppletInfo      *info;

	g_return_if_fail (panel != NULL);

	button = g_object_new (PANEL_TYPE_MENU_BUTTON,
			       "menu-path", menu_path,
			       "custom-icon", custom_icon,
			       "tooltip", tooltip,
			       "use-menu-path", use_menu_path,
			       "use-custom-icon", use_custom_icon,
			       "has-arrow", has_arrow,
			       NULL);

	info = mate_panel_applet_register (GTK_WIDGET (button), NULL, NULL,
				      panel, locked, position, pack_type, pack_index, exactpos,
				      PANEL_OBJECT_MENU, id);
	if (!info) {
		gtk_widget_unparent (GTK_WIDGET (button));
		return;
	}

	gtk_widget_set_name (GTK_WIDGET (button), "mate-panel-main-menu-button");

	button->priv->applet_id = g_strdup (info->id);

	mate_panel_applet_add_callback (info, "help", "help-browser", _("_Help"), NULL);

        if (!panel_lockdown_get_locked_down () &&
            (panel_is_program_in_path ("mozo") ||
	    panel_is_program_in_path ("menulibre")))
		mate_panel_applet_add_callback (info, "edit", "document-properties",
					   _("_Edit Menus"), NULL);

	panel_widget_set_applet_expandable (panel, GTK_WIDGET (button), FALSE, TRUE);
	panel_widget_set_applet_size_constrained (panel, GTK_WIDGET (button), TRUE);

	panel_menu_button_connect_to_gsettings (button);

	panel_lockdown_notify_add (G_CALLBACK (panel_menu_button_recreate_menu),
				   button);
}

static char *
panel_menu_button_get_icon (PanelMenuButton *button)
{
        char *retval = NULL;

	if (button->priv->use_custom_icon &&
	    button->priv->custom_icon)
		retval = g_strdup (button->priv->custom_icon);

	if (!retval                     &&
	    button->priv->use_menu_path &&
	    button->priv->menu_path     &&
	    panel_menu_button_create_menu (button)) {
		MateMenuTreeDirectory *directory =
			g_object_get_data (G_OBJECT (button->priv->menu),
					   "panel-menu-tree-directory");
		if (!directory) {
			MateMenuTree *tree;

			if ((tree = g_object_get_data (G_OBJECT (button->priv->menu),
						       "panel-menu-tree"))) {
				directory = matemenu_tree_get_directory_from_path (tree,
										button->priv->menu_path);
				g_object_set_data_full (G_OBJECT (button->priv->menu),
							"panel-menu-tree-directory",
							directory,
							(GDestroyNotify) matemenu_tree_item_unref);
			}
		}

		if (directory) {
			GIcon  *gicon;
			gicon = matemenu_tree_directory_get_icon (directory);
			if (gicon != NULL)
				retval = g_icon_to_string(gicon);
		}
	}

	if (!retval)
		retval = g_strdup (PANEL_ICON_MAIN_MENU);

	return retval;
}

static void
panel_menu_button_set_icon (PanelMenuButton *button)
{
	char *icon_path;

	icon_path = panel_menu_button_get_icon (button);
	button_widget_set_icon_name (BUTTON_WIDGET (button), icon_path);

	g_free (icon_path);
}

static const char *
split_menu_uri (const char  *menu_uri,
		char       **menu_scheme)
{
	char *p;

	if (!menu_uri)
		return NULL;

	p = strchr (menu_uri, ':');

	if (!p || p == menu_uri)
		return NULL;

	if (menu_scheme)
		*menu_scheme = g_strndup (menu_uri, p - menu_uri);

	if (*(++p) != '/')
		return NULL;

	while (*p != '\0' && *(p + 1) == '/') p++;

	return p;
}

void
panel_menu_button_set_menu_path (PanelMenuButton *button,
				 const char      *menu_uri)
{
	const char *menu_path;
	char       *scheme;

	g_return_if_fail (PANEL_IS_MENU_BUTTON (button));

	scheme    = NULL;
	menu_path = split_menu_uri (menu_uri, &scheme);

	if (!scheme)
		return;

	button->priv->path_root = panel_menu_scheme_to_path_root (scheme);
	g_free (scheme);

	if (!button->priv->menu_path && (!menu_path || !menu_path [0]))
		return;

	if (button->priv->menu_path && menu_path &&
	    !strcmp (button->priv->menu_path, menu_path))
		return;

	g_free (button->priv->menu_path);
	button->priv->menu_path = g_strdup (menu_path);

	if (button->priv->menu) {
		panel_menu_popdown (button->priv->menu);
		if (gtk_widget_get_parent (button->priv->menu))
			gtk_widget_unparent (button->priv->menu);
	}
	button->priv->menu = NULL;

	panel_menu_button_set_icon (button);
}

void
panel_menu_button_set_custom_icon (PanelMenuButton *button,
				   const char      *custom_icon)
{
	g_return_if_fail (PANEL_IS_MENU_BUTTON (button));

	g_free (button->priv->custom_icon);
	if (custom_icon && custom_icon [0])
		button->priv->custom_icon = g_strdup (custom_icon);
	else
		button->priv->custom_icon = NULL;

	panel_menu_button_set_icon (button);
}

void
panel_menu_button_set_tooltip (PanelMenuButton *button,
			       const char      *tooltip)
{
	g_return_if_fail (PANEL_IS_MENU_BUTTON (button));

	g_free (button->priv->tooltip);
	if (tooltip && tooltip [0]) {
		button->priv->tooltip = g_strdup (tooltip);
		panel_util_set_tooltip_text (GTK_WIDGET (button), tooltip);
	} else {
		button->priv->tooltip = NULL;
	}
}

void
panel_menu_button_set_use_menu_path (PanelMenuButton *button,
				     gboolean         use_menu_path)
{
	g_return_if_fail (PANEL_IS_MENU_BUTTON (button));

	use_menu_path = use_menu_path != FALSE;

	if (button->priv->use_menu_path == use_menu_path)
		return;

	button->priv->use_menu_path = (use_menu_path != FALSE);

	if (button->priv->menu) {
		panel_menu_popdown (button->priv->menu);
		if (gtk_widget_get_parent (button->priv->menu))
			gtk_widget_unparent (button->priv->menu);
		button->priv->menu = NULL;
	}

	panel_menu_button_set_icon (button);
}

gboolean
panel_menu_button_get_use_menu_path (PanelMenuButton *button)
{
	g_return_val_if_fail (PANEL_IS_MENU_BUTTON (button), FALSE);

	return button->priv->use_menu_path;
}

void
panel_menu_button_set_use_custom_icon (PanelMenuButton *button,
				       gboolean         use_custom_icon)
{
	g_return_if_fail (PANEL_IS_MENU_BUTTON (button));

	button->priv->use_custom_icon = use_custom_icon != FALSE;

	panel_menu_button_set_icon (button);
}

void
panel_menu_button_set_has_arrow (PanelMenuButton *button,
				       gboolean         has_arrow)
{
	g_return_if_fail (PANEL_IS_MENU_BUTTON (button));

	button->priv->has_arrow = has_arrow != FALSE;

	button_widget_set_has_arrow (BUTTON_WIDGET (button), has_arrow);
}

void
panel_menu_button_load_from_gsettings (PanelWidget *panel,
				   gboolean     locked,
				   int          position,
				   PanelObjectPackType pack_type,
				   int          pack_index,
				   gboolean     exactpos,
				   const char  *id)
{
	GSettings   *settings;
	gchar       *path;
	char        *menu_path;
	char        *custom_icon;
	char        *tooltip;
	gboolean     use_menu_path;
	gboolean     use_custom_icon;
	gboolean     has_arrow;

	path = g_strdup_printf (PANEL_OBJECT_PATH "%s/", id);
	settings = g_settings_new_with_path (PANEL_OBJECT_SCHEMA, path);

	menu_path = g_settings_get_string (settings, PANEL_OBJECT_MENU_PATH_KEY);
	custom_icon = g_settings_get_string (settings, PANEL_OBJECT_CUSTOM_ICON_KEY);
	tooltip = g_settings_get_string (settings, PANEL_OBJECT_TOOLTIP_KEY);
	use_menu_path = g_settings_get_boolean (settings, PANEL_OBJECT_USE_MENU_PATH_KEY);
	use_custom_icon = g_settings_get_boolean (settings, PANEL_OBJECT_USE_CUSTOM_ICON_KEY);
	has_arrow = g_settings_get_boolean (settings, PANEL_OBJECT_HAS_ARROW_KEY);

	panel_menu_button_load (menu_path,
				use_menu_path,
				custom_icon,
				use_custom_icon,
				tooltip,
				panel,
				locked,
				position,
				pack_type,
				pack_index,
				exactpos,
				has_arrow,
				id);

	g_free (menu_path);
	g_free (custom_icon);
	g_free (tooltip);
	g_free (path);
	g_object_unref (settings);
}

gboolean
panel_menu_button_create (PanelToplevel *toplevel,
			  int            position,
			  const char    *filename,
			  const char    *menu_path,
			  gboolean       use_menu_path,
			  const char    *tooltip)
{
	GSettings   *settings;
	gchar       *path;
	const char  *scheme;
	char        *id;
	PanelObjectPackType pack_type = PANEL_OBJECT_PACK_START;
	int pack_index = 0;

	panel_widget_get_insert_at_pos (panel_toplevel_get_panel_widget (toplevel),
				      &pack_type, &pack_index, position);

	id = panel_profile_prepare_object (PANEL_OBJECT_MENU, toplevel, position,
					   pack_type, pack_index);

	path = g_strdup_printf (PANEL_OBJECT_PATH "%s/", id);
	settings = g_settings_new_with_path (PANEL_OBJECT_SCHEMA, path);

	g_settings_set_boolean (settings, PANEL_OBJECT_USE_MENU_PATH_KEY, use_menu_path);

	scheme = panel_menu_filename_to_scheme (filename);

	if (filename && !scheme) {
		g_warning ("Failed to find menu scheme for %s\n", filename);
		g_free (id);
		g_free (path);
		g_object_unref (settings);
		return FALSE;
	}

	if (use_menu_path && menu_path && menu_path [0] && scheme) {
		char *menu_uri;
		menu_uri = g_strconcat (scheme, ":", menu_path, NULL);
		g_settings_set_string (settings, PANEL_OBJECT_MENU_PATH_KEY, menu_uri);
		g_free (menu_uri);
	}

	if (tooltip && tooltip [0]) {
		g_settings_set_string (settings, PANEL_OBJECT_TOOLTIP_KEY, tooltip);
	}

	panel_profile_add_to_list (PANEL_GSETTINGS_OBJECTS, id);
	g_free (id);
	g_free (path);
	g_object_unref (settings);

	return TRUE;
}

void
panel_menu_button_invoke_menu (PanelMenuButton *button,
			       const char   *callback_name)
{
	GdkDisplay *display;

	g_return_if_fail (PANEL_IS_MENU_BUTTON (button));
	g_return_if_fail (callback_name != NULL);

	display = gtk_widget_get_display (GTK_WIDGET (button));

	if (!strcmp (callback_name, "help")) {
		panel_show_help (display, "mate-user-guide", "gospanel-37", NULL);

	} else if (!strcmp (callback_name, "edit")) {

		if (panel_is_program_in_path ("menulibre"))
			panel_launch_desktop_file_with_fallback ("menulibre.desktop",
								 "menulibre",
								 display, NULL);
		else
			panel_launch_desktop_file_with_fallback ("mozo.desktop",
								 "mozo",
								 display, NULL);
	}
}

static GdkContentProvider *
panel_menu_button_drag_prepare (GtkDragSource *source,
				int            x,
				int            y,
				gpointer       user_data)
{
	PanelMenuButton *button = PANEL_MENU_BUTTON (user_data);
	char            *drag_data;
	char            *payload;
	GValue           value = G_VALUE_INIT;

	drag_data = g_strdup_printf ("MENU:%d", panel_find_applet_index (GTK_WIDGET (button)));
	payload = panel_dnd_pack_internal ("applet-internal", drag_data);
	g_free (drag_data);

	g_value_init (&value, G_TYPE_STRING);
	g_value_set_string (&value, payload);
	g_free (payload);
	return gdk_content_provider_new_for_value (&value);
}

static void
panel_menu_button_drag_begin (GtkDragSource *source,
			      GtkDragIcon   *icon,
			      gpointer       user_data)
{
	PanelMenuButton *button = PANEL_MENU_BUTTON (user_data);
	char            *icon_name;
	GdkDrag         *drag;

	/* let the panel know which widget started the drag */
	drag = gtk_drag_source_get_drag (source);
	if (drag)
		g_object_set_data (G_OBJECT (drag),
				   "panel-source-widget",
				   GTK_WIDGET (button));

	icon_name = panel_menu_button_get_icon (button);
	if (icon_name) {
		GdkPaintable *paintable;
		GtkIconTheme *theme;
		GIcon        *gicon;

		theme = gtk_icon_theme_get_for_display
			(gtk_widget_get_display (GTK_WIDGET (button)));
		gicon = panel_gicon_from_icon_name (icon_name);
		paintable = GDK_PAINTABLE (gtk_icon_theme_lookup_by_gicon
			(theme, gicon, 24, 1, GTK_TEXT_DIR_LTR,
			 GTK_ICON_LOOKUP_NONE));
		if (paintable) {
			drag = gtk_drag_source_get_drag (source);
			if (drag)
				gtk_drag_icon_set_from_paintable (drag, paintable, 12, 12);
		}
		g_clear_object (&gicon);
		g_free (icon_name);
	}
}

void
panel_menu_button_set_dnd_enabled (PanelMenuButton *button,
				   gboolean         dnd_enabled)
{
	g_return_if_fail (PANEL_IS_MENU_BUTTON (button));

	dnd_enabled = dnd_enabled != FALSE;

	if (button->priv->dnd_enabled == dnd_enabled)
		return;

	button->priv->dnd_enabled = dnd_enabled;

	if (dnd_enabled) {
		GtkDragSource *source = gtk_drag_source_new ();

		gtk_drag_source_set_actions (source,
					     GDK_ACTION_COPY | GDK_ACTION_MOVE);
		gtk_widget_add_controller (GTK_WIDGET (button),
					   GTK_EVENT_CONTROLLER (source));

		g_signal_connect_data (source, "prepare",
				       G_CALLBACK (panel_menu_button_drag_prepare),
				       button, NULL, 0);
		g_signal_connect (source, "drag-begin",
				  G_CALLBACK (panel_menu_button_drag_begin),
				  button);
	}
}


