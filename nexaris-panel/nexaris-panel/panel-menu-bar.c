/*
 * panel-menu-bar.c: panel Applications/Places/Desktop menu bar
 *
 * Copyright (C) 2003 Sun Microsystems, Inc.
 * Copyright (C) 2004 Vincent Untz
 * Copyright (C) 2026 Nexaris Developer Andrew Power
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
 *	Vincent Untz <vincent@vuntz.net>
 */

#include <config.h>

#include "panel-menu-bar.h"
#include "nexaris-panel-compat.h"

#include <string.h>
#include <glib/gi18n.h>

#include <libnexaris-desktop/nexaris-image-menu-item.h>

#include <libpanel-util/panel-error.h>
#include <libpanel-util/panel-launch.h>
#include <libpanel-util/panel-show.h>

#include "panel-util.h"
#include "panel-background.h"
#include "panel-action-button.h"
#include "applet.h"
#include "menu.h"
#include "panel-menu-items.h"
#include "panel-globals.h"
#include "panel-profile.h"
#include "panel-lockdown.h"
#include "panel-stock-icons.h"
#include "panel-typebuiltins.h"
#include "panel-icon-names.h"
#include "panel-schemas.h"

struct _PanelMenuBarPrivate {
	AppletInfo* info;
	PanelWidget* panel;

	GtkWidget* applications_menu;
	GtkWidget* applications_item;
	GtkWidget* places_item;
	GtkWidget* desktop_item;

	GSettings* settings;

	PanelOrientation orientation;

	gboolean disabler_setup;
};

enum {
	PROP_0,
	PROP_ORIENTATION,
};

G_DEFINE_TYPE_WITH_PRIVATE (PanelMenuBar, panel_menu_bar, GTK_TYPE_BOX)

static void panel_menu_bar_update_text_gravity(PanelMenuBar* menubar);

static gboolean panel_menu_bar_reinit_tooltip(GtkWidget* widget, PanelMenuBar* menubar)
{
	g_object_set(menubar->priv->applications_item, "has-tooltip", TRUE, NULL);
	g_object_set(menubar->priv->places_item, "has-tooltip", TRUE, NULL);
	g_object_set(menubar->priv->desktop_item, "has-tooltip", TRUE, NULL);

	return FALSE;
}

static gboolean panel_menu_bar_hide_tooltip_and_focus(GtkWidget* widget, PanelMenuBar* menubar)
{
	/* remove focus that would be drawn on the currently focused child of
	 * the toplevel. See bug#308632. */
	gtk_window_set_focus(GTK_WINDOW(menubar->priv->panel->toplevel), NULL);

	g_object_set(widget, "has-tooltip", FALSE, NULL);

	return FALSE;
}

static void panel_menu_bar_setup_tooltip(PanelMenuBar* menubar)
{
	panel_util_set_tooltip_text(menubar->priv->applications_item, _("Browse and run installed applications"));
	panel_util_set_tooltip_text(menubar->priv->places_item, _("Access documents, folders and network places"));
	panel_util_set_tooltip_text(menubar->priv->desktop_item, _("Change desktop appearance and behavior, get help, or log out"));

	/* FIXME: this doesn't handle the right-click case. Sigh. */
	/* Hide tooltip if a menu is activated */
	g_signal_connect(menubar->priv->applications_item, "activate", G_CALLBACK (panel_menu_bar_hide_tooltip_and_focus), menubar);
	g_signal_connect(menubar->priv->places_item, "activate", G_CALLBACK (panel_menu_bar_hide_tooltip_and_focus), menubar);
	g_signal_connect(menubar->priv->desktop_item, "activate", G_CALLBACK (panel_menu_bar_hide_tooltip_and_focus), menubar);

	/* Reset tooltip when the menus are closed */
	{
		GtkWidget *menu;

		menu = menubar->priv->applications_menu;
		if (menu)
			g_signal_connect(menu, "closed",
			                 G_CALLBACK (panel_menu_bar_reinit_tooltip), menubar);

		menu = panel_menu_item_get_submenu(menubar->priv->places_item);
		if (menu)
			g_signal_connect(menu, "closed",
			                 G_CALLBACK (panel_menu_bar_reinit_tooltip), menubar);

		menu = panel_menu_item_get_submenu(menubar->priv->desktop_item);
		if (menu)
			g_signal_connect(menu, "closed",
			                 G_CALLBACK (panel_menu_bar_reinit_tooltip), menubar);
	}
}

static void
panel_menu_bar_update_visibility (GSettings    *settings,
                                  gchar        *key,
                                  PanelMenuBar *menubar)
{
	if (!GTK_IS_WIDGET (menubar))
		return;

	gtk_widget_set_visible (GTK_WIDGET (menubar->priv->applications_item),
	                        g_settings_get_boolean (settings, PANEL_MENU_BAR_SHOW_APPLICATIONS_KEY));
	gtk_widget_set_visible (GTK_WIDGET (menubar->priv->places_item),
	                        g_settings_get_boolean (settings, PANEL_MENU_BAR_SHOW_PLACES_KEY));
	gtk_widget_set_visible (GTK_WIDGET (menubar->priv->desktop_item),
	                        g_settings_get_boolean (settings, PANEL_MENU_BAR_SHOW_DESKTOP_KEY));

	if (g_settings_get_boolean (settings, PANEL_MENU_BAR_SHOW_ICON_KEY)) {
		GtkWidget   *image;
		gchar       *str = g_settings_get_string (settings, PANEL_MENU_BAR_ICON_NAME_KEY);

		if (str != NULL && str[0] != 0)
			image = gtk_image_new_from_icon_name(str);
		else
			image = gtk_image_new_from_icon_name(PANEL_ICON_MAIN_MENU);
		gtk_image_set_pixel_size (GTK_IMAGE (image), 16);
		panel_menu_item_set_image (menubar->priv->applications_item, image);
		g_free (str);
	}
	else
		panel_menu_item_set_image (menubar->priv->applications_item, NULL);
}

static void panel_menu_bar_init(PanelMenuBar* menubar)
{
	GtkCssProvider *provider;

	menubar->priv = panel_menu_bar_get_instance_private(menubar);

	provider = gtk_css_provider_new ();
	gtk_css_provider_load_from_string (provider,
		"PanelMenuBar {\n"
		" border-width: 0px;\n"
		"}");
	gtk_style_context_add_provider_for_display (gtk_widget_get_display (GTK_WIDGET (menubar)),
		GTK_STYLE_PROVIDER (provider),
		GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
	g_object_unref (provider);

	menubar->priv->info = NULL;

	menubar->priv->settings = g_settings_new (PANEL_MENU_BAR_SCHEMA);

	menubar->priv->applications_menu = create_applications_menu("nexaris-applications.menu", NULL, TRUE);

	menubar->priv->applications_item = panel_menu_item_new();
	panel_menu_item_set_label(menubar->priv->applications_item, _("Applications"));

	panel_menu_item_set_submenu(menubar->priv->applications_item, menubar->priv->applications_menu);
	gtk_box_append(GTK_BOX(menubar), menubar->priv->applications_item);

	menubar->priv->places_item = panel_place_menu_item_new(FALSE);
	gtk_box_append(GTK_BOX(menubar), menubar->priv->places_item);

	menubar->priv->desktop_item = panel_desktop_menu_item_new(FALSE, TRUE);
	gtk_box_append(GTK_BOX(menubar), menubar->priv->desktop_item);

	panel_menu_bar_setup_tooltip(menubar);

	panel_menu_bar_update_visibility(menubar->priv->settings, NULL, menubar);
	g_signal_connect(menubar->priv->settings, "changed", G_CALLBACK (panel_menu_bar_update_visibility), menubar);

	panel_menu_bar_update_text_gravity(menubar);
	/* text gravity is static in GTK4; updated in init and on orientation change */
}

static void panel_menu_bar_get_property(GObject* object, guint prop_id, GValue* value, GParamSpec* pspec)
{
	PanelMenuBar* menubar;

	g_return_if_fail(PANEL_IS_MENU_BAR(object));

	menubar = PANEL_MENU_BAR (object);

	switch (prop_id)
	{
		case PROP_ORIENTATION:
			g_value_set_enum(value, menubar->priv->orientation);
			break;
		default:
			G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
			break;
	}
}

static void panel_menu_bar_set_property(GObject* object, guint prop_id, const GValue* value, GParamSpec* pspec)
{
	PanelMenuBar* menubar;

	g_return_if_fail (PANEL_IS_MENU_BAR (object));

	menubar = PANEL_MENU_BAR(object);

	switch (prop_id)
	{
		case PROP_ORIENTATION:
			panel_menu_bar_set_orientation(menubar, g_value_get_enum(value));
			break;
		default:
			G_OBJECT_WARN_INVALID_PROPERTY_ID(object, prop_id, pspec);
			break;
	}
}

static void panel_menu_bar_menu_shown (GtkWidget *menu, PanelMenuBar *menubar)
{
	(void) menu;

	panel_toplevel_push_autohide_disabler (menubar->priv->panel->toplevel);
}

static void panel_menu_bar_menu_deactivated (GtkWidget *menu, PanelMenuBar *menubar)
{
	(void) menu;

	panel_toplevel_pop_autohide_disabler (menubar->priv->panel->toplevel);
}

static void panel_menu_bar_setup_parent(PanelMenuBar* menubar)
{
	GtkWidget* parent;

	parent = gtk_widget_get_parent(GTK_WIDGET(menubar));

	g_return_if_fail(!parent || PANEL_IS_WIDGET(parent));
	if (!parent)
		return;

	menubar->priv->panel = (PanelWidget*) parent;

	if (menubar->priv->applications_menu)
	{
		nexaris_panel_applet_menu_set_recurse(menubar->priv->applications_menu, "menu_panel", menubar->priv->panel);
	}

	if (menubar->priv->places_item)
	{
		panel_place_menu_item_set_panel(menubar->priv->places_item, menubar->priv->panel);
	}

	if (menubar->priv->desktop_item)
	{
		panel_desktop_menu_item_set_panel(menubar->priv->desktop_item, menubar->priv->panel);
	}

	if (!menubar->priv->disabler_setup)
	{
		GtkWidget *menu;

		menubar->priv->disabler_setup = TRUE;

		menu = menubar->priv->applications_menu;
		if (menu) {
			g_signal_connect(menu, "map",
			                 G_CALLBACK (panel_menu_bar_menu_shown), menubar);
			g_signal_connect(menu, "unmap",
			                 G_CALLBACK (panel_menu_bar_menu_deactivated), menubar);
		}

		menu = panel_menu_item_get_submenu(menubar->priv->places_item);
		if (menu) {
			g_signal_connect(menu, "map",
			                 G_CALLBACK (panel_menu_bar_menu_shown), menubar);
			g_signal_connect(menu, "unmap",
			                 G_CALLBACK (panel_menu_bar_menu_deactivated), menubar);
		}

		menu = panel_menu_item_get_submenu(menubar->priv->desktop_item);
		if (menu) {
			g_signal_connect(menu, "map",
			                 G_CALLBACK (panel_menu_bar_menu_shown), menubar);
			g_signal_connect(menu, "unmap",
			                 G_CALLBACK (panel_menu_bar_menu_deactivated), menubar);
		}
	}
}

static void panel_menu_bar_size_allocate(GtkWidget* widget, int width, int height, int baseline)
{
	PanelBackground* background;
	GtkWidgetClass *widget_class = GTK_WIDGET_GET_CLASS (widget);
	PanelMenuBar *menubar = PANEL_MENU_BAR (widget);

	if (widget_class->size_allocate)
		widget_class->size_allocate (widget, width, height, baseline);

	if (!menubar->priv->panel)
		return;

	background = &menubar->priv->panel->toplevel->background;
	if (background->type == PANEL_BACK_NONE || (background->type == PANEL_BACK_COLOR && !background->has_alpha))
	{
		return;
	}

	panel_menu_bar_change_background(menubar);
}

static void panel_menu_bar_finalize (GObject* object)
{
	PanelMenuBar* menubar;

	menubar = PANEL_MENU_BAR (object);

	if (menubar->priv->settings != NULL)
	{
		g_signal_handlers_disconnect_by_func (menubar->priv->settings,
		                                      panel_menu_bar_update_visibility,
		                                      menubar);
		g_object_unref (menubar->priv->settings);
		menubar->priv->settings = NULL;
	}

	G_OBJECT_CLASS (panel_menu_bar_parent_class)->finalize (object);
}

static void panel_menu_bar_class_init(PanelMenuBarClass* klass)
{
	GObjectClass* gobject_class = (GObjectClass*) klass;
	GtkWidgetClass* widget_class  = (GtkWidgetClass*) klass;

	gobject_class->get_property = panel_menu_bar_get_property;
	gobject_class->set_property = panel_menu_bar_set_property;
	gobject_class->finalize = panel_menu_bar_finalize;

	widget_class->size_allocate = panel_menu_bar_size_allocate;

	g_object_class_install_property(gobject_class, PROP_ORIENTATION, g_param_spec_enum("orientation", "Orientation", "The PanelMenuBar orientation", PANEL_TYPE_ORIENTATION, PANEL_ORIENTATION_TOP, G_PARAM_READWRITE));
}

static void panel_menu_bar_load(PanelWidget* panel, gboolean locked, int position, PanelObjectPackType pack_type, int pack_index, gboolean exactpos, const char* id)
{
	PanelMenuBar* menubar;
	GtkSettings* settings;

	g_return_if_fail (panel != NULL);

	menubar = g_object_new(PANEL_TYPE_MENU_BAR, NULL);

	menubar->priv->info = nexaris_panel_applet_register(GTK_WIDGET(menubar), NULL, NULL, panel, locked, position, pack_type, pack_index, exactpos, PANEL_OBJECT_MENU_BAR, id);

	if (!menubar->priv->info)
	{
		gtk_widget_unparent (GTK_WIDGET (menubar));
		return;
	}

	settings = gtk_settings_get_for_display (gtk_widget_get_display (GTK_WIDGET (panel)));
	g_object_set (settings, "gtk-shell-shows-app-menu", FALSE, "gtk-shell-shows-menubar", FALSE, NULL);

	nexaris_panel_applet_add_callback(menubar->priv->info, "help", "help-browser", _("_Help"), NULL);

	/* Menu editors */
	if (!panel_lockdown_get_locked_down () && (panel_is_program_in_path("mozo") || panel_is_program_in_path("menulibre")))
	{
		nexaris_panel_applet_add_callback (menubar->priv->info, "edit", "document-properties", _("_Edit Menus"), NULL);
	}

	g_signal_connect (menubar, "map", G_CALLBACK (panel_menu_bar_setup_parent), menubar);

	gtk_widget_set_can_focus(GTK_WIDGET(menubar), TRUE);

	panel_widget_set_applet_expandable(panel, GTK_WIDGET(menubar), FALSE, TRUE);
	panel_menu_bar_update_visibility(menubar->priv->settings, NULL, menubar);
}

void panel_menu_bar_load_from_gsettings (PanelWidget* panel, gboolean locked, int position, PanelObjectPackType pack_type, int pack_index, gboolean exactpos, const char* id)
{
	panel_menu_bar_load(panel, locked, position, pack_type, pack_index, exactpos, id);
}

void panel_menu_bar_create(PanelToplevel* toplevel, int position)
{
	char* id;
	PanelObjectPackType pack_type = PANEL_OBJECT_PACK_START;
	int pack_index = 0;

	panel_widget_get_insert_at_pos(panel_toplevel_get_panel_widget(toplevel),
				     &pack_type, &pack_index, position);

	id = panel_profile_prepare_object(PANEL_OBJECT_MENU_BAR, toplevel, position,
					  pack_type, pack_index);
	panel_profile_add_to_list(PANEL_GSETTINGS_OBJECTS, id);
	g_free(id);
}

void panel_menu_bar_invoke_menu(PanelMenuBar* menubar, const char* callback_name)
{
	GdkDisplay* display;

	g_return_if_fail(PANEL_IS_MENU_BAR(menubar));
	g_return_if_fail(callback_name != NULL);

	display = gtk_widget_get_display(GTK_WIDGET(menubar));

	if (!strcmp(callback_name, "help"))
	{
		panel_show_help(display, "nexaris-user-guide", "menubar", NULL);

	}
	else if (!strcmp(callback_name, "edit"))
	{
		if (panel_is_program_in_path("menulibre"))
			panel_launch_desktop_file_with_fallback("menulibre.desktop", "menulibre", display, NULL);
		else
			panel_launch_desktop_file_with_fallback("mozo.desktop", "mozo", display, NULL);
	}
}

void panel_menu_bar_popup_menu(PanelMenuBar* menubar, guint32 activate_time)
{
	GtkWidget *menu;
	GtkWidget *attach;

	g_return_if_fail(PANEL_IS_MENU_BAR(menubar));

	menu = menubar->priv->applications_menu;
	attach = panel_menu_get_attach_widget (menu);

	if (attach)
		panel_menu_popup_at_widget (menu, attach,
					    GDK_GRAVITY_SOUTH_WEST,
					    GDK_GRAVITY_NORTH_WEST,
					    NULL);
	else
		panel_menu_popup_at_widget (menu, GTK_WIDGET (menubar->priv->applications_item),
					    GDK_GRAVITY_SOUTH_WEST,
					    GDK_GRAVITY_NORTH_WEST,
					    NULL);
}

void panel_menu_bar_change_background(PanelMenuBar* menubar)
{
	if (!menubar->priv->panel)
		return;
	panel_background_apply_css(&menubar->priv->panel->toplevel->background, GTK_WIDGET(menubar));
}

static GtkWidget *
panel_menu_bar_find_label (GtkWidget *widget)
{
	GtkWidget *child;

	if (GTK_IS_LABEL (widget))
		return widget;

	child = gtk_widget_get_first_child (widget);
	while (child) {
		GtkWidget *found = panel_menu_bar_find_label (child);
		if (found)
			return found;
		child = gtk_widget_get_next_sibling (child);
	}

	return NULL;
}

static void set_item_text_gravity(GtkWidget* item)
{
	GtkWidget* label = panel_menu_bar_find_label (item);
	PangoLayout* layout;
	PangoContext* context;

	if (!label)
		return;

	layout = gtk_label_get_layout(GTK_LABEL(label));
	context = pango_layout_get_context(layout);
	pango_context_set_base_gravity(context, PANGO_GRAVITY_AUTO);
}

static void panel_menu_bar_update_text_gravity(PanelMenuBar* menubar)
{
	set_item_text_gravity(menubar->priv->applications_item);
	set_item_text_gravity(menubar->priv->places_item);
	set_item_text_gravity(menubar->priv->desktop_item);
}

static void set_item_text_angle_and_alignment(GtkWidget* item, double text_angle, float xalign, float yalign)
{
	GtkWidget *label = panel_menu_bar_find_label (item);

	if (!label)
		return;

	gtk_label_set_xalign (GTK_LABEL (label), xalign);
	gtk_label_set_yalign (GTK_LABEL (label), yalign);
}

static void panel_menu_bar_update_orientation(PanelMenuBar* menubar)
{
	double text_angle;
	float text_xalign;
	float text_yalign;
	GtkOrientation box_orientation = GTK_ORIENTATION_HORIZONTAL;

	text_angle = 0.0;
	text_xalign = 0.0;
	text_yalign = 0.5;

	switch (menubar->priv->orientation)
	{
		case PANEL_ORIENTATION_TOP:
		case PANEL_ORIENTATION_BOTTOM:
			break;
		case PANEL_ORIENTATION_LEFT:
			box_orientation = GTK_ORIENTATION_VERTICAL;
			text_angle = 90.0;
			text_xalign = 0.5;
			text_yalign = 0.0;
			break;
		case PANEL_ORIENTATION_RIGHT:
			box_orientation = GTK_ORIENTATION_VERTICAL;
			text_angle = 270.0;
			text_xalign = 0.5;
			text_yalign = 0.0;
			break;
		default:
			g_assert_not_reached();
			break;
	}

	gtk_orientable_set_orientation(GTK_ORIENTABLE(menubar), box_orientation);

	set_item_text_angle_and_alignment(menubar->priv->applications_item, text_angle, text_xalign, text_yalign);
	set_item_text_angle_and_alignment(menubar->priv->places_item, text_angle, text_xalign, text_yalign);
	set_item_text_angle_and_alignment(menubar->priv->desktop_item, text_angle, text_xalign, text_yalign);
}

void panel_menu_bar_set_orientation(PanelMenuBar* menubar, PanelOrientation orientation)
{
	g_return_if_fail(PANEL_IS_MENU_BAR(menubar));

	if (menubar->priv->orientation == orientation)
	{
		return;
	}

	menubar->priv->orientation = orientation;

	panel_menu_bar_update_orientation(menubar);
	panel_menu_bar_update_text_gravity(menubar);

	g_object_notify(G_OBJECT(menubar), "orientation");
}

PanelOrientation panel_menu_bar_get_orientation(PanelMenuBar* menubar)
{
	g_return_val_if_fail(PANEL_IS_MENU_BAR(menubar), 0);

	return menubar->priv->orientation;
}
