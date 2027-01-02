/*
 * panel-properties-dialog.c:
 *
 * Copyright (C) 2003 Sun Microsystems, Inc.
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

 * Authors:
 *	Mark McLoughlin <mark@skynet.ie>
 */

#include <config.h>

#include "panel-properties-dialog.h"

#include <string.h>
#include <glib/gi18n.h>
#include <gio/gio.h>

#include <libpanel-util/panel-glib.h>
#include <libpanel-util/panel-gtk.h>
#include <libpanel-util/panel-icon-chooser.h>
#include <libpanel-util/panel-show.h>

#include "panel-profile.h"
#include "panel-schemas.h"
#include "panel-util.h"
#include "panel-globals.h"
#include "panel-icon-names.h"

typedef struct {
	PanelToplevel *toplevel;
	GSettings     *settings;
	GSettings     *background_settings;
	GListModel    *monitors;
	gulong         monitors_changed_handler;
	GSList        *monitor_handlers;

	GtkWidget     *properties_dialog;

	GtkWidget     *general_table;
	GtkWidget     *general_vbox;
	GtkWidget     *orientation_combo;
	GtkWidget     *orientation_label;
	GtkWidget     *size_widgets;
	GtkWidget     *size_spin;
	GtkWidget     *size_label;
	GtkWidget     *size_label_pixels;
	GtkWidget     *icon_align;
	GtkWidget     *icon_chooser;
	GtkWidget     *icon_label;
  	GtkWidget     *expand_toggle;
	GtkWidget     *autohide_toggle;
	GtkWidget     *hidebuttons_toggle;
	GtkWidget     *arrows_toggle;
	GtkWidget     *default_radio;
	GtkWidget     *color_radio;
	GtkWidget     *image_radio;
	GtkWidget     *color_widgets;
	GtkWidget     *image_widgets;
	GtkWidget     *color_button;
	GtkWidget     *color_label;
	GtkWidget     *image_chooser;
	GtkWidget     *image_clear;
	char          *image_filename;
	GtkWidget     *opacity_scale;
	GtkWidget     *opacity_label;
	GtkWidget     *opacity_legend;

	GtkWidget     *writability_warn_general;
	GtkWidget     *writability_warn_background;

	/* FIXME: This is a workaround for GTK+ bug #327243 */
	int            selection_emitted;
} PanelPropertiesDialog;

typedef struct {
	GdkMonitor *monitor;
	gulong      geometry_handler;
	gulong      scale_handler;
} PanelMonitorHandler;

static GQuark panel_properties_dialog_quark = 0;

static void panel_properties_dialog_opacity_changed (PanelPropertiesDialog *dialog);

static void
panel_properties_dialog_free (PanelPropertiesDialog *dialog)
{
	GSList *l;

	if (dialog->monitors_changed_handler && dialog->monitors) {
		g_signal_handler_disconnect (dialog->monitors,
					     dialog->monitors_changed_handler);
		dialog->monitors_changed_handler = 0;
	}

	for (l = dialog->monitor_handlers; l; l = l->next) {
		PanelMonitorHandler *handler = l->data;

		g_signal_handler_disconnect (handler->monitor, handler->geometry_handler);
		g_signal_handler_disconnect (handler->monitor, handler->scale_handler);
		g_object_unref (handler->monitor);
		g_free (handler);
	}
	g_slist_free (dialog->monitor_handlers);
	dialog->monitor_handlers = NULL;
	g_clear_object (&dialog->monitors);

	if (dialog->settings)
		g_object_unref (dialog->settings);
	dialog->settings = NULL;

	if (dialog->background_settings)
		g_object_unref (dialog->background_settings);
	dialog->background_settings = NULL;

	if (dialog->properties_dialog)
		gtk_window_destroy (GTK_WINDOW (dialog->properties_dialog));
	dialog->properties_dialog = NULL;

	g_free (dialog->image_filename);
	g_free (dialog);
}

static char *
file_chooser_get_filename (PanelPropertiesDialog *dialog)
{
	return g_strdup (dialog->image_filename);
}

static void
file_chooser_set_filename (PanelPropertiesDialog *dialog, const char *filename)
{
	char *label;

	g_free (dialog->image_filename);
	dialog->image_filename = filename ? g_strdup (filename) : NULL;

	label = dialog->image_filename ? g_path_get_basename (dialog->image_filename) : NULL;
	gtk_button_set_label (GTK_BUTTON (dialog->image_chooser),
	                      label ? label : _("No image"));
	gtk_widget_set_sensitive (dialog->image_clear,
				  dialog->image_filename != NULL);
	g_free (label);
}

typedef struct {
	const char       *name;
	PanelOrientation  orientation;
} OrientationComboItem;

static OrientationComboItem orientation_items [] = {
	{ NC_("Orientation", "Top"),    PANEL_ORIENTATION_TOP    },
	{ NC_("Orientation", "Bottom"), PANEL_ORIENTATION_BOTTOM },
	{ NC_("Orientation", "Left"),   PANEL_ORIENTATION_LEFT   },
	{ NC_("Orientation", "Right"),  PANEL_ORIENTATION_RIGHT  }
};

static void
panel_string_item_setup (GtkListItemFactory *factory,
			 GtkListItem        *item,
			 gpointer            user_data)
{
	GtkWidget *label = gtk_label_new (NULL);

	gtk_label_set_xalign (GTK_LABEL (label), 0.0);
	gtk_widget_set_hexpand (label, TRUE);
	gtk_list_item_set_child (item, label);
}

static void
panel_string_item_bind (GtkListItemFactory *factory,
			GtkListItem        *item,
			gpointer            user_data)
{
	const char *text = gtk_list_item_get_item (item);

	gtk_label_set_text (GTK_LABEL (gtk_list_item_get_child (item)), text);
}

static void
panel_properties_dialog_orientation_changed (GtkDropDown           *combo_box,
					     GParamSpec            *pspec,
					     PanelPropertiesDialog *dialog)
{
	int selected = gtk_drop_down_get_selected (combo_box);

	g_assert (dialog->orientation_combo == GTK_WIDGET (combo_box));

	if (selected < 0 || selected >= (int) G_N_ELEMENTS (orientation_items))
		return;

	panel_profile_set_toplevel_orientation (dialog->toplevel,
						orientation_items[selected].orientation);
}

static void
panel_properties_dialog_setup_orientation_combo_sensitivty (PanelPropertiesDialog *dialog, GtkToggleButton *n)
{
	gboolean expand;
	expand = panel_profile_get_toplevel_expand (dialog->toplevel);

	if (! panel_profile_key_is_writable (dialog->toplevel, PANEL_TOPLEVEL_ORIENTATION_KEY)) {
		gtk_widget_set_sensitive (dialog->orientation_combo, FALSE);
		gtk_widget_set_sensitive (dialog->orientation_label, FALSE);
		gtk_widget_set_visible (dialog->writability_warn_general, TRUE);
	}
	else {
		/* enable orientation only for non-expanded panels */
		gtk_widget_set_sensitive (dialog->orientation_combo, expand);
		gtk_widget_set_sensitive (dialog->orientation_label, expand);
	}
}

static void
panel_properties_dialog_setup_orientation_combo (PanelPropertiesDialog *dialog,
						 GtkBuilder            *gui)
{
	PanelOrientation  orientation;
	GtkStringList    *model;
	gsize             i;

	dialog->orientation_combo = PANEL_GTK_BUILDER_GET (gui, "orientation_combo");
	g_return_if_fail (dialog->orientation_combo != NULL);
	dialog->orientation_label = PANEL_GTK_BUILDER_GET (gui, "orientation_label");
	g_return_if_fail (dialog->orientation_label != NULL);

	orientation = panel_profile_get_toplevel_orientation (dialog->toplevel);

	model = gtk_string_list_new (NULL);
	for (i = 0; i < G_N_ELEMENTS (orientation_items); i++)
		gtk_string_list_append (model,
		                        g_dpgettext2 (NULL, "Orientation", orientation_items [i].name));

	{
		GtkListItemFactory *factory = gtk_signal_list_item_factory_new ();

		g_signal_connect (factory, "setup",
		                  G_CALLBACK (panel_string_item_setup), NULL);
		g_signal_connect (factory, "bind",
		                  G_CALLBACK (panel_string_item_bind), NULL);
		gtk_drop_down_set_factory (GTK_DROP_DOWN (dialog->orientation_combo), factory);
		g_object_unref (factory);
	}

	gtk_drop_down_set_model (GTK_DROP_DOWN (dialog->orientation_combo),
	                         G_LIST_MODEL (model));
	g_object_unref (model);

	for (i = 0; i < G_N_ELEMENTS (orientation_items); i++) {
		if (orientation == orientation_items [i].orientation) {
			gtk_drop_down_set_selected (GTK_DROP_DOWN (dialog->orientation_combo), i);
			break;
		}
	}

	g_signal_connect (dialog->orientation_combo, "notify::selected",
	                  G_CALLBACK (panel_properties_dialog_orientation_changed),
	                  dialog);

	panel_properties_dialog_setup_orientation_combo_sensitivty (dialog, NULL);
}

static void
panel_properties_dialog_size_changed (PanelPropertiesDialog *dialog,
				      GtkSpinButton         *spin_button)
{
	panel_profile_set_toplevel_size (dialog->toplevel,
					 gtk_spin_button_get_value_as_int (spin_button));
}

static void
panel_properties_dialog_setup_size_spin (PanelPropertiesDialog *dialog,
					 GtkBuilder            *gui)
{
	dialog->size_widgets = PANEL_GTK_BUILDER_GET (gui, "size_widgets");
	g_return_if_fail (dialog->size_widgets != NULL);
	dialog->size_spin = PANEL_GTK_BUILDER_GET (gui, "size_spin");
	g_return_if_fail (dialog->size_spin != NULL);
	dialog->size_label = PANEL_GTK_BUILDER_GET (gui, "size_label");
	g_return_if_fail (dialog->size_label != NULL);
	dialog->size_label_pixels = PANEL_GTK_BUILDER_GET (gui, "size_label_pixels");
	g_return_if_fail (dialog->size_label_pixels != NULL);

	gtk_spin_button_set_range (GTK_SPIN_BUTTON (dialog->size_spin),
				   panel_toplevel_get_minimum_size (dialog->toplevel),
				   panel_toplevel_get_maximum_size (dialog->toplevel));

	gtk_spin_button_set_value (GTK_SPIN_BUTTON (dialog->size_spin),
				   panel_profile_get_toplevel_size (dialog->toplevel));

	g_signal_connect_swapped (dialog->size_spin, "value-changed",
				  G_CALLBACK (panel_properties_dialog_size_changed),
				  dialog);

	if ( ! panel_profile_key_is_writable (dialog->toplevel, PANEL_TOPLEVEL_SIZE_KEY)) {
		gtk_widget_set_sensitive (dialog->size_spin, FALSE);
		gtk_widget_set_sensitive (dialog->size_label, FALSE);
		gtk_widget_set_sensitive (dialog->size_label_pixels, FALSE);
		gtk_widget_set_visible (dialog->writability_warn_general, TRUE);
	}
}

static void
panel_properties_dialog_icon_changed (PanelIconChooser      *chooser,
				      const char            *icon,
				      PanelPropertiesDialog *dialog)
{
        panel_profile_set_attached_custom_icon (dialog->toplevel, icon);
}

static void
panel_properties_dialog_setup_icon_chooser (PanelPropertiesDialog *dialog,
					    GtkBuilder            *gui)
{
	char *custom_icon;

	dialog->icon_align = PANEL_GTK_BUILDER_GET (gui, "icon_align");
	g_return_if_fail (dialog->icon_align != NULL);

	dialog->icon_chooser = panel_icon_chooser_new (NULL);
	panel_icon_chooser_set_fallback_icon_name (PANEL_ICON_CHOOSER (dialog->icon_chooser),
						   PANEL_ICON_DRAWER);
	gtk_widget_set_visible (dialog->icon_chooser, TRUE);
	gtk_widget_set_parent (dialog->icon_chooser,
			      GTK_WIDGET (dialog->icon_align));

	dialog->icon_label = PANEL_GTK_BUILDER_GET (gui, "icon_label");
	g_return_if_fail (dialog->icon_label != NULL);

	custom_icon = panel_profile_get_attached_custom_icon (dialog->toplevel);
	panel_icon_chooser_set_icon (PANEL_ICON_CHOOSER (dialog->icon_chooser),
				     custom_icon);
	g_free (custom_icon);

	g_signal_connect (dialog->icon_chooser, "changed",
			  G_CALLBACK (panel_properties_dialog_icon_changed), dialog);

	if (!panel_profile_is_writable_attached_custom_icon (dialog->toplevel)) {
		gtk_widget_set_sensitive (dialog->icon_chooser, FALSE);
		gtk_widget_set_sensitive (dialog->icon_label, FALSE);
		if (panel_toplevel_get_is_attached (dialog->toplevel))
			gtk_widget_set_visible (dialog->writability_warn_general, TRUE);
	}
}

/* Note: this is only for toggle buttons on the general page, if needed for togglebuttons
   elsewhere you must make this respect the writability warning thing for the right page */
#define SETUP_TOGGLE_BUTTON(wid, n, p, key)                                                            \
	static void                                                                               \
	panel_properties_dialog_##n (PanelPropertiesDialog *dialog,                               \
				     GtkToggleButton       *n)                                    \
	{                                                                                         \
		panel_profile_set_toplevel_##p (dialog->toplevel,                                 \
						gtk_toggle_button_get_active (n));                \
	}                                                                                         \
	static void                                                                               \
	panel_properties_dialog_setup_##n (PanelPropertiesDialog *dialog,                         \
					   GtkBuilder            *gui)                            \
	{                                                                                         \
		dialog->n = PANEL_GTK_BUILDER_GET (gui, wid);                                      \
		gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (dialog->n),                      \
					      panel_profile_get_toplevel_##p (dialog->toplevel)); \
		g_signal_connect_swapped (dialog->n, "toggled",                                   \
					  G_CALLBACK (panel_properties_dialog_##n), dialog);      \
		if ( ! panel_profile_key_is_writable (dialog->toplevel, key)) {               \
			gtk_widget_set_sensitive (dialog->n, FALSE);                              \
			gtk_widget_set_visible (dialog->writability_warn_general, TRUE);			  \
		}										  \
	}

SETUP_TOGGLE_BUTTON ("expand_toggle",      expand_toggle,      expand,           PANEL_TOPLEVEL_EXPAND_KEY)
SETUP_TOGGLE_BUTTON ("autohide_toggle",    autohide_toggle,    auto_hide,        PANEL_TOPLEVEL_AUTO_HIDE_KEY)
SETUP_TOGGLE_BUTTON ("hidebuttons_toggle", hidebuttons_toggle, enable_buttons,   PANEL_TOPLEVEL_ENABLE_BUTTONS_KEY)
SETUP_TOGGLE_BUTTON ("arrows_toggle",      arrows_toggle,      enable_arrows,    PANEL_TOPLEVEL_ENABLE_ARROWS_KEY)

static void
panel_properties_dialog_color_changed (GtkColorDialogButton  *color_button,
				       GParamSpec            *pspec,
				       PanelPropertiesDialog *dialog)
{
	GdkRGBA color;
	const GdkRGBA *rgba;

	g_assert (dialog->color_button == GTK_WIDGET (color_button));

	rgba = gtk_color_dialog_button_get_rgba (color_button);
	color = *rgba;
	panel_profile_set_background_color (dialog->toplevel, &color);
	panel_properties_dialog_opacity_changed (dialog);
}

static void
panel_properties_dialog_setup_color_button (PanelPropertiesDialog *dialog,
					    GtkBuilder            *gui)
{
	GdkRGBA color;

	dialog->color_button = PANEL_GTK_BUILDER_GET (gui, "color_button");
	g_return_if_fail (dialog->color_button != NULL);
	dialog->color_label = PANEL_GTK_BUILDER_GET (gui, "color_label");
	g_return_if_fail (dialog->color_label != NULL);

	panel_profile_get_background_color (dialog->toplevel, &color);

	gtk_color_dialog_button_set_rgba (GTK_COLOR_DIALOG_BUTTON (dialog->color_button),
	                                  &color);

	g_signal_connect (dialog->color_button, "notify::rgba",
	                  G_CALLBACK (panel_properties_dialog_color_changed),
	                  dialog);

	if ( ! panel_profile_background_key_is_writable (dialog->toplevel, "color")) {
		gtk_widget_set_sensitive (dialog->color_button, FALSE);
		gtk_widget_set_sensitive (dialog->color_label, FALSE);
		gtk_widget_set_visible (dialog->writability_warn_background, TRUE);
	}
}

static void
panel_properties_dialog_image_changed (PanelPropertiesDialog *dialog)
{
	char *image;

	image = file_chooser_get_filename (dialog);

	/* FIXME: This is an ugly workaround for GTK+ bug #327243.
	 * FIXME: Note that GTK+ 2.12 and file-set signal might help. */
	if (! (dialog->selection_emitted < 2) && !image) {
		dialog->selection_emitted++;
		return;
	}
	panel_profile_set_background_image (dialog->toplevel, image);

	g_free (image);
}

static void panel_properties_dialog_image_browse (GtkButton             *button,
					      PanelPropertiesDialog *dialog);
static void panel_properties_dialog_image_clear_clicked (GtkButton             *button,
							 PanelPropertiesDialog *dialog);

static void
panel_properties_dialog_setup_image_chooser (PanelPropertiesDialog *dialog,
					     GtkBuilder            *gui)
{
	char *image;

	dialog->image_chooser = PANEL_GTK_BUILDER_GET (gui, "image_chooser");
	dialog->image_clear = PANEL_GTK_BUILDER_GET (gui, "image_clear");
	g_return_if_fail (dialog->image_chooser != NULL);
	g_return_if_fail (dialog->image_clear != NULL);

	image = panel_profile_get_background_image (dialog->toplevel);
	file_chooser_set_filename (dialog,
	                           PANEL_GLIB_STR_EMPTY (image) ? NULL : image);

	if (image)
		g_free (image);

	dialog->selection_emitted = 0;
	g_signal_connect_swapped (dialog->image_chooser, "clicked",
				  G_CALLBACK (panel_properties_dialog_image_browse),
				  dialog);
	g_signal_connect_swapped (dialog->image_clear, "clicked",
				  G_CALLBACK (panel_properties_dialog_image_clear_clicked),
				  dialog);

	if ( ! panel_profile_background_key_is_writable (dialog->toplevel, "image")) {
		gtk_widget_set_sensitive (dialog->image_chooser, FALSE);
		gtk_widget_set_sensitive (dialog->image_clear, FALSE);
		gtk_widget_set_visible (dialog->writability_warn_background, TRUE);
	}
}

static void
panel_properties_dialog_image_browse_response (GObject      *source_object,
                                               GAsyncResult *result,
                                               gpointer      user_data)
{
	PanelPropertiesDialog *dialog = user_data;
	GFile *file;
	char *path;

	file = gtk_file_dialog_open_finish (GTK_FILE_DIALOG (source_object),
	                                    result, NULL);
	if (file == NULL)
		return;

	path = g_file_get_path (file);
	g_object_unref (file);

	if (path) {
		file_chooser_set_filename (dialog, path);
		g_free (path);
		panel_properties_dialog_image_changed (dialog);
	}
}

static void
panel_properties_dialog_image_browse (GtkButton             *button,
                                      PanelPropertiesDialog *dialog)
{
	GtkFileDialog *file_dialog;
	GFile         *initial;

	file_dialog = gtk_file_dialog_new ();
	gtk_file_dialog_set_title (file_dialog, _("Select background"));
	gtk_file_dialog_set_accept_label (file_dialog, _("Open"));

	if (dialog->image_filename != NULL) {
		initial = g_file_new_for_path (dialog->image_filename);
		gtk_file_dialog_set_initial_file (file_dialog, initial);
		g_object_unref (initial);
	}

	gtk_file_dialog_open (file_dialog,
	                      GTK_WINDOW (dialog->properties_dialog),
	                      NULL,
	                      panel_properties_dialog_image_browse_response,
	                      dialog);

	g_object_unref (file_dialog);
}

static void
panel_properties_dialog_image_clear_clicked (GtkButton             *button,
					     PanelPropertiesDialog *dialog)
{
	file_chooser_set_filename (dialog, NULL);
	panel_properties_dialog_image_changed (dialog);
}

static void
panel_properties_dialog_opacity_changed (PanelPropertiesDialog *dialog)
{
	gdouble percentage;

	percentage = gtk_range_get_value (GTK_RANGE (dialog->opacity_scale));

	if (percentage >= 98)
		percentage = 100;
	else if (percentage <= 2)
		percentage = 0;

	panel_profile_set_background_opacity (dialog->toplevel, percentage);
}

static void
panel_properties_dialog_setup_opacity_scale (PanelPropertiesDialog *dialog,
					     GtkBuilder            *gui)
{
	gboolean slider_active;
	gdouble percentage;

	dialog->opacity_scale = PANEL_GTK_BUILDER_GET (gui, "opacity_scale");
	g_return_if_fail (dialog->opacity_scale != NULL);
	dialog->opacity_label = PANEL_GTK_BUILDER_GET (gui, "opacity_label");
	g_return_if_fail (dialog->opacity_label != NULL);
	dialog->opacity_legend = PANEL_GTK_BUILDER_GET (gui, "opacity_legend");
	g_return_if_fail (dialog->opacity_legend != NULL);

	slider_active = gdk_display_is_composited (gtk_widget_get_display (GTK_WIDGET (dialog->toplevel)));

	if (slider_active) {
		percentage = panel_profile_get_background_opacity (dialog->toplevel);
	} else {
		percentage = 100.0;
	}

	gtk_range_set_value (GTK_RANGE (dialog->opacity_scale), percentage);

	if (!panel_profile_background_key_is_writable (dialog->toplevel, "opacity")) {
		slider_active = FALSE;
		gtk_widget_set_visible (dialog->writability_warn_background, TRUE);
	}

	if (!slider_active) {
		gtk_widget_set_sensitive (dialog->opacity_scale, FALSE);
		gtk_widget_set_sensitive (dialog->opacity_label, FALSE);
		gtk_widget_set_sensitive (dialog->opacity_legend, FALSE);
	}

	g_signal_connect_swapped (dialog->opacity_scale, "value-changed",
				  G_CALLBACK (panel_properties_dialog_opacity_changed),
				  dialog);
}

static void
panel_properties_dialog_upd_sensitivity (PanelPropertiesDialog *dialog,
					 PanelBackgroundType    background_type)
{
	gtk_widget_set_sensitive (dialog->color_widgets,
				  background_type == PANEL_BACK_COLOR);
	gtk_widget_set_sensitive (dialog->image_widgets,
				  background_type == PANEL_BACK_IMAGE);
}

static void
panel_properties_dialog_background_toggled (PanelPropertiesDialog *dialog,
					    GtkWidget             *radio)
{
	PanelBackgroundType background_type = PANEL_BACK_NONE;

	if (!gtk_toggle_button_get_active (GTK_TOGGLE_BUTTON (radio)))
		return;

	if (radio == dialog->default_radio)
		background_type = PANEL_BACK_NONE;

	else if (radio == dialog->color_radio)
		background_type = PANEL_BACK_COLOR;

	else if (radio == dialog->image_radio)
		background_type = PANEL_BACK_IMAGE;

	panel_properties_dialog_upd_sensitivity (dialog, background_type);

	panel_profile_set_background_type (dialog->toplevel, background_type);
}

static void
panel_properties_dialog_setup_background_radios (PanelPropertiesDialog *dialog,
						 GtkBuilder            *gui)
{
	PanelBackgroundType  background_type;
	GtkWidget           *active_radio;

	dialog->default_radio     = PANEL_GTK_BUILDER_GET (gui, "default_radio");
	dialog->color_radio       = PANEL_GTK_BUILDER_GET (gui, "color_radio");
	dialog->image_radio       = PANEL_GTK_BUILDER_GET (gui, "image_radio");
	dialog->color_widgets     = PANEL_GTK_BUILDER_GET (gui, "color_widgets");
	dialog->image_widgets     = PANEL_GTK_BUILDER_GET (gui, "image_widgets");

	background_type = panel_profile_get_background_type (dialog->toplevel);
	switch (background_type) {
	case PANEL_BACK_NONE:
		active_radio = dialog->default_radio;
		break;
	case PANEL_BACK_COLOR:
		active_radio = dialog->color_radio;
		break;
	case PANEL_BACK_IMAGE:
		active_radio = dialog->image_radio;
		break;
	default:
		active_radio = NULL;
		g_assert_not_reached ();
	}

	gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (active_radio), TRUE);

	panel_properties_dialog_upd_sensitivity (dialog, background_type);

	g_signal_connect_swapped (dialog->default_radio, "toggled",
				  G_CALLBACK (panel_properties_dialog_background_toggled),
				  dialog);
	g_signal_connect_swapped (dialog->color_radio, "toggled",
				  G_CALLBACK (panel_properties_dialog_background_toggled),
				  dialog);
	g_signal_connect_swapped (dialog->image_radio, "toggled",
				  G_CALLBACK (panel_properties_dialog_background_toggled),
				  dialog);

	if ( ! panel_profile_background_key_is_writable (dialog->toplevel, "type")) {
		gtk_widget_set_sensitive (dialog->default_radio, FALSE);
		gtk_widget_set_sensitive (dialog->color_radio, FALSE);
		gtk_widget_set_sensitive (dialog->image_radio, FALSE);
		gtk_widget_set_visible (dialog->writability_warn_background, TRUE);
	}
}

static void
panel_properties_update_arrows_toggle_visible (PanelPropertiesDialog *dialog,
					       GtkToggleButton       *toggle)
{
	if (gtk_toggle_button_get_active (toggle))
		gtk_widget_set_sensitive (dialog->arrows_toggle,
					  panel_profile_key_is_writable (dialog->toplevel, PANEL_TOPLEVEL_ENABLE_ARROWS_KEY));
	else
		gtk_widget_set_sensitive (dialog->arrows_toggle, FALSE);
}

static void panel_properties_dialog_response (PanelPropertiesDialog *dialog,
					      int                    response,
					      GtkWidget             *properties_dialog);
static void panel_properties_dialog_destroy (PanelPropertiesDialog *dialog);

static gboolean
panel_properties_dialog_close_request (GtkWindow            *window,
				       PanelPropertiesDialog *dialog)
{
	panel_properties_dialog_destroy (dialog);
	return FALSE;
}

static void
panel_properties_dialog_help_clicked (GtkButton            *button,
				      PanelPropertiesDialog *dialog)
{
	panel_properties_dialog_response (dialog, GTK_RESPONSE_HELP,
					  GTK_WIDGET (dialog->properties_dialog));
}

static void
panel_properties_dialog_close_clicked (GtkButton            *button,
				       PanelPropertiesDialog *dialog)
{
	gtk_window_destroy (GTK_WINDOW (dialog->properties_dialog));
}

static void
panel_properties_dialog_response (PanelPropertiesDialog *dialog,
				  int                    response,
				  GtkWidget             *properties_dialog)
{
	char *help_id;

	switch (response) {
	case GTK_RESPONSE_CLOSE:
		gtk_window_destroy (GTK_WINDOW (properties_dialog));
		break;
	case GTK_RESPONSE_HELP:
		if (panel_toplevel_get_is_attached (dialog->toplevel)) {
			help_id = "gospanel-550";
		} else {
			help_id = "gospanel-28";
		}
		panel_show_help (gtk_widget_get_display (GTK_WIDGET (properties_dialog)),
				 "nexaris-user-guide", help_id, NULL);
		break;
	default:
		break;
	}
}

static void
panel_properties_dialog_destroy (PanelPropertiesDialog *dialog)
{
	panel_toplevel_pop_autohide_disabler (PANEL_TOPLEVEL (dialog->toplevel));
	g_object_set_qdata (G_OBJECT (dialog->toplevel),
			    panel_properties_dialog_quark,
			    NULL);
}

static void
panel_properties_dialog_update_size_range (PanelPropertiesDialog *dialog)
{
	int max_size = panel_toplevel_get_maximum_size (dialog->toplevel);
	int spin_size = gtk_spin_button_get_value_as_int (GTK_SPIN_BUTTON (dialog->size_spin));
	int profile_size = panel_profile_get_toplevel_size (dialog->toplevel);

	gtk_spin_button_set_range (GTK_SPIN_BUTTON (dialog->size_spin),
				   panel_toplevel_get_minimum_size (dialog->toplevel),
				   max_size);

	if (spin_size > max_size)
		gtk_spin_button_set_value (GTK_SPIN_BUTTON (dialog->size_spin),
					   max_size);
	else if (spin_size != profile_size)
		gtk_spin_button_set_value (GTK_SPIN_BUTTON (dialog->size_spin),
					   MIN (profile_size, max_size));
}

static void
panel_properties_dialog_monitor_changed (GObject *monitor,
					 GParamSpec *pspec,
					 PanelPropertiesDialog *dialog)
{
	panel_properties_dialog_update_size_range (dialog);
}

static void
panel_properties_dialog_update_monitor_handlers (PanelPropertiesDialog *dialog)
{
	GSList *l;
	guint i;

	for (l = dialog->monitor_handlers; l; l = l->next) {
		PanelMonitorHandler *handler = l->data;

		g_signal_handler_disconnect (handler->monitor, handler->geometry_handler);
		g_signal_handler_disconnect (handler->monitor, handler->scale_handler);
		g_object_unref (handler->monitor);
		g_free (handler);
	}
	g_slist_free (dialog->monitor_handlers);
	dialog->monitor_handlers = NULL;

	if (!dialog->monitors)
		return;

	for (i = 0; i < g_list_model_get_n_items (dialog->monitors); i++) {
		GdkMonitor *monitor = g_list_model_get_item (dialog->monitors, i);
		PanelMonitorHandler *handler = g_new0 (PanelMonitorHandler, 1);

		if (!monitor) {
			g_free (handler);
			continue;
		}

		handler->monitor = g_object_ref (monitor);
		handler->geometry_handler =
			g_signal_connect (monitor, "notify::geometry",
					  G_CALLBACK (panel_properties_dialog_monitor_changed),
					  dialog);
		handler->scale_handler =
			g_signal_connect (monitor, "notify::scale-factor",
					  G_CALLBACK (panel_properties_dialog_monitor_changed),
					  dialog);
		dialog->monitor_handlers =
			g_slist_prepend (dialog->monitor_handlers, handler);
		g_object_unref (monitor);
	}

	panel_properties_dialog_update_size_range (dialog);
}

static void
panel_properties_dialog_monitors_changed (GListModel *monitors,
					  guint position,
					  guint removed,
					  guint added,
					  PanelPropertiesDialog *dialog)
{
	panel_properties_dialog_update_monitor_handlers (dialog);
}

static void
panel_properties_dialog_update_orientation (PanelPropertiesDialog *dialog,
					    PanelOrientation       orientation)
{
	gsize                 i;

	panel_properties_dialog_update_size_range (dialog);

	/* update the orientation combo box */
	for (i = 0; i < G_N_ELEMENTS (orientation_items); i++) {
		if (orientation_items[i].orientation == orientation) {
			gtk_drop_down_set_selected (GTK_DROP_DOWN (dialog->orientation_combo), i);
			return;
		}
	}
}

static void
panel_properties_dialog_update_size (PanelPropertiesDialog *dialog,
				     int size)
{
	gtk_spin_button_set_value (GTK_SPIN_BUTTON (dialog->size_spin), size);
}

static void
panel_properties_dialog_toplevel_notify (GSettings             *settings,
					 gchar                 *key,
					 PanelPropertiesDialog *dialog)
{

#define UPDATE_TOGGLE(p, n)                                                                \
	if (!strcmp (key, p)) {                                                            \
		gboolean val = g_settings_get_boolean (settings, key);                     \
		if (gtk_toggle_button_get_active (GTK_TOGGLE_BUTTON (dialog->n)) != val)   \
			gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (dialog->n), val); \
	}

	if (!strcmp (key, "orientation"))
		panel_properties_dialog_update_orientation (dialog, g_settings_get_enum (settings, key));
	else if (!strcmp (key, "size"))
		panel_properties_dialog_update_size (dialog, g_settings_get_int (settings, key));
	else UPDATE_TOGGLE ("expand",         expand_toggle)
	else UPDATE_TOGGLE ("auto-hide",      autohide_toggle)
	else UPDATE_TOGGLE ("enable-buttons", hidebuttons_toggle)
	else UPDATE_TOGGLE ("enable-arrows",  arrows_toggle)
}

static void
panel_properties_dialog_update_background_type (PanelPropertiesDialog *dialog,
						PanelBackgroundType    background_type)
{
	GtkWidget           *active_radio;

	switch (background_type) {
	case PANEL_BACK_NONE:
		active_radio = dialog->default_radio;
		break;
	case PANEL_BACK_COLOR:
		active_radio = dialog->color_radio;
		break;
	case PANEL_BACK_IMAGE:
		active_radio = dialog->image_radio;
		break;
	default:
		active_radio = NULL;
		g_assert_not_reached ();
		break;
	}

	gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (active_radio), TRUE);
}

static void
panel_properties_dialog_update_background_color (PanelPropertiesDialog *dialog,
						 gchar                 *str_color)
{
	GdkRGBA new_color;
	GdkRGBA old_color;

	if (!gdk_rgba_parse (&new_color, str_color))
		return;

	{
		const GdkRGBA *old = gtk_color_dialog_button_get_rgba (
			GTK_COLOR_DIALOG_BUTTON (dialog->color_button));
		old_color = *old;
	}

	if (!gdk_rgba_equal (&old_color, &new_color))
		gtk_color_dialog_button_set_rgba (GTK_COLOR_DIALOG_BUTTON (dialog->color_button),
		                                  &new_color);
}

static void
panel_properties_dialog_update_background_image (PanelPropertiesDialog *dialog,
						 gchar                 *text)
{
	char *old_text = file_chooser_get_filename (dialog);
	char *new_text = PANEL_GLIB_STR_EMPTY (text) ? NULL : g_strdup (text);

	if (g_strcmp0 (old_text, new_text) != 0)
		file_chooser_set_filename (dialog, new_text);

	g_free (new_text);
	g_free (old_text);
}

static void
panel_properties_dialog_update_opacity (PanelPropertiesDialog *dialog,
                                        gdouble                percentage)
{
	gboolean slider_active;

	slider_active = gdk_display_is_composited (gtk_widget_get_display (GTK_WIDGET (dialog->toplevel)));

	if (!slider_active) {
		percentage = 100.0;
	}

	gtk_range_set_value (GTK_RANGE (dialog->opacity_scale), percentage);
}

static void
panel_properties_dialog_background_notify (GSettings             *settings,
					   gchar                 *key,
					   PanelPropertiesDialog *dialog)
{
	if (!strcmp (key, "type"))
	{
		PanelBackgroundType type = g_settings_get_enum (settings, key);
		panel_properties_dialog_update_background_type (dialog, type);
	}
	else if (!strcmp (key, "color"))
	{
		char *color = g_settings_get_string (settings, key);
		panel_properties_dialog_update_background_color (dialog, color);
		gdouble percentage = panel_profile_get_background_opacity (dialog->toplevel);
		panel_properties_dialog_update_opacity (dialog, percentage);
		g_free (color);
	}
	else if (!strcmp (key, "image"))
	{
		char *image = g_settings_get_string (settings, key);
		panel_properties_dialog_update_background_image (dialog, image);
		g_free (image);
	}
}

static void
panel_properties_dialog_remove_orientation_combo (PanelPropertiesDialog *dialog)
{
	GtkGrid      *grid      = GTK_GRID (dialog->general_table);

	g_object_ref (dialog->size_label);
	g_object_ref (dialog->size_widgets);
	g_object_ref (dialog->icon_label);
	g_object_ref (dialog->icon_align);

	gtk_widget_unparent ( dialog->orientation_label);
	gtk_widget_unparent ( dialog->orientation_combo);
	gtk_widget_unparent ( dialog->size_label);
	gtk_widget_unparent ( dialog->size_widgets);
	gtk_widget_unparent ( dialog->icon_label);
	gtk_widget_unparent ( dialog->icon_align);

	gtk_grid_attach (grid, dialog->size_label,   0, 1, 1, 1);
	gtk_grid_attach (grid, dialog->size_widgets, 1, 1, 1, 1);
	gtk_grid_attach (grid, dialog->icon_label,   0, 2, 1, 1);
	gtk_grid_attach (grid, dialog->icon_align,   1, 2, 1, 1);

	dialog->orientation_label = NULL;
	dialog->orientation_combo = NULL;
	g_object_unref (dialog->size_label);
	g_object_unref (dialog->size_widgets);
	g_object_unref (dialog->icon_label);
	g_object_unref (dialog->icon_align);
}

static void
panel_properties_dialog_remove_icon_chooser (PanelPropertiesDialog *dialog)
{
	gtk_widget_unparent (dialog->icon_label);
	gtk_widget_unparent ( dialog->icon_align);

	dialog->icon_label = NULL;
	dialog->icon_align = NULL;
	dialog->icon_chooser = NULL;
}

static void
panel_properties_dialog_remove_toggles (PanelPropertiesDialog *dialog)
{
	gtk_widget_unparent ( dialog->autohide_toggle);
	gtk_widget_unparent ( dialog->expand_toggle);

	dialog->autohide_toggle = NULL;
	dialog->expand_toggle   = NULL;
}

static void
panel_properties_dialog_update_for_attached (PanelPropertiesDialog *dialog,
					     gboolean               attached)
{
	if (!attached)
		panel_properties_dialog_remove_icon_chooser (dialog);
	else {
		gtk_window_set_title (GTK_WINDOW (dialog->properties_dialog),
				      _("Drawer Properties"));
		panel_properties_dialog_remove_toggles (dialog);
		panel_properties_dialog_remove_orientation_combo (dialog);
	}
}

static PanelPropertiesDialog *
panel_properties_dialog_new (PanelToplevel *toplevel)
{
	PanelPropertiesDialog *dialog;
	char                  *toplevel_settings_path;
	GtkBuilder            *gui;

	dialog = g_new0 (PanelPropertiesDialog, 1);

	g_object_set_qdata_full (G_OBJECT (toplevel),
				 panel_properties_dialog_quark,
				 dialog,
				 (GDestroyNotify) panel_properties_dialog_free);

	dialog->toplevel = toplevel;

	gui = gtk_builder_new_from_resource (PANEL_RESOURCE_PATH "panel-properties-dialog.ui");
	gtk_builder_set_translation_domain (gui, GETTEXT_PACKAGE);

	dialog->properties_dialog = PANEL_GTK_BUILDER_GET (gui, "panel_properties_dialog");
	gtk_window_set_default_size (GTK_WINDOW (dialog->properties_dialog), 460, -1);
	g_signal_connect (dialog->properties_dialog, "close-request",
			  G_CALLBACK (panel_properties_dialog_close_request), dialog);

	{
		GtkWidget *btn;
		btn = PANEL_GTK_BUILDER_GET (gui, "helpbutton1");
		g_signal_connect_swapped (btn, "clicked",
					  G_CALLBACK (panel_properties_dialog_help_clicked), dialog);
		btn = PANEL_GTK_BUILDER_GET (gui, "closebutton1");
		gtk_widget_add_css_class (btn, "suggested-action");
		g_signal_connect_swapped (btn, "clicked",
					  G_CALLBACK (panel_properties_dialog_close_clicked), dialog);
	}

	gtk_window_set_transient_for (GTK_WINDOW (dialog->properties_dialog),
				      GTK_WINDOW (toplevel));

	dialog->writability_warn_general = PANEL_GTK_BUILDER_GET (gui, "writability_warn_general");
	dialog->writability_warn_background = PANEL_GTK_BUILDER_GET (gui, "writability_warn_background");
	gtk_widget_add_css_class (dialog->writability_warn_general, "warning");
	gtk_widget_add_css_class (dialog->writability_warn_background, "warning");

	dialog->general_vbox  = PANEL_GTK_BUILDER_GET (gui, "general_vbox");
	dialog->general_table = PANEL_GTK_BUILDER_GET (gui, "general_table");
	gtk_widget_set_margin_start (dialog->general_vbox, 12);
	gtk_widget_set_margin_end (dialog->general_vbox, 12);
	gtk_widget_set_margin_top (dialog->general_vbox, 12);
	gtk_widget_set_margin_bottom (dialog->general_vbox, 12);

	GtkWidget *background_vbox = PANEL_GTK_BUILDER_GET (gui, "vbox5");
	gtk_widget_set_margin_start (background_vbox, 12);
	gtk_widget_set_margin_end (background_vbox, 12);
	gtk_widget_set_margin_top (background_vbox, 12);
	gtk_widget_set_margin_bottom (background_vbox, 12);

	GtkWidget *notebook = PANEL_GTK_BUILDER_GET (gui, "notebook");
	gtk_notebook_set_scrollable (GTK_NOTEBOOK (notebook), TRUE);

	panel_properties_dialog_setup_orientation_combo  (dialog, gui);
	panel_properties_dialog_setup_size_spin          (dialog, gui);
	panel_properties_dialog_setup_icon_chooser       (dialog, gui);
	panel_properties_dialog_setup_expand_toggle      (dialog, gui);
	panel_properties_dialog_setup_autohide_toggle    (dialog, gui);
	panel_properties_dialog_setup_hidebuttons_toggle (dialog, gui);
	panel_properties_dialog_setup_arrows_toggle      (dialog, gui);

	g_signal_connect_swapped (dialog->expand_toggle, "toggled",
				  G_CALLBACK (panel_properties_dialog_setup_orientation_combo_sensitivty), dialog);

	dialog->monitors = gdk_display_get_monitors (
		gtk_widget_get_display (dialog->properties_dialog));
	g_object_ref (dialog->monitors);
	dialog->monitors_changed_handler =
		g_signal_connect (dialog->monitors, "items-changed",
				  G_CALLBACK (panel_properties_dialog_monitors_changed),
				  dialog);
	panel_properties_dialog_update_monitor_handlers (dialog);

	panel_properties_update_arrows_toggle_visible (
		dialog, GTK_TOGGLE_BUTTON (dialog->hidebuttons_toggle));
	g_signal_connect_swapped (dialog->hidebuttons_toggle, "toggled",
				  G_CALLBACK (panel_properties_update_arrows_toggle_visible),
				  dialog);

	g_object_get (toplevel, "settings-path", &toplevel_settings_path, NULL);
	dialog->settings = g_settings_new_with_path (PANEL_TOPLEVEL_SCHEMA,
						     toplevel_settings_path);
	gchar *toplevel_background_path;
	toplevel_background_path = g_strdup_printf ("%sbackground/", toplevel_settings_path);
	dialog->background_settings = g_settings_new_with_path (PANEL_TOPLEVEL_BACKGROUND_SCHEMA,
								toplevel_background_path);
	g_free (toplevel_background_path);
	g_free (toplevel_settings_path);

	g_signal_connect (dialog->settings,
			  "changed",
			  G_CALLBACK (panel_properties_dialog_toplevel_notify),
			  dialog);

	panel_properties_dialog_setup_color_button      (dialog, gui);
	panel_properties_dialog_setup_image_chooser     (dialog, gui);
	panel_properties_dialog_setup_opacity_scale     (dialog, gui);
	panel_properties_dialog_setup_background_radios (dialog, gui);

	g_signal_connect (dialog->background_settings,
			  "changed",
			  G_CALLBACK (panel_properties_dialog_background_notify),
			  dialog);

	panel_properties_dialog_update_for_attached (dialog,
						     panel_toplevel_get_is_attached (dialog->toplevel));

	panel_toplevel_push_autohide_disabler (dialog->toplevel);
	panel_widget_register_open_dialog (panel_toplevel_get_panel_widget (dialog->toplevel),
					   dialog->properties_dialog);
	g_object_unref (gui);
	return dialog;
}

void
panel_properties_dialog_present (PanelToplevel *toplevel)
{
	PanelPropertiesDialog *dialog;

	if (!panel_properties_dialog_quark)
		panel_properties_dialog_quark =
			g_quark_from_static_string ("panel-properties-dialog");

	dialog = g_object_get_qdata (G_OBJECT (toplevel), panel_properties_dialog_quark);
	if (dialog) {
		gtk_window_set_transient_for (GTK_WINDOW (dialog->properties_dialog),
					      GTK_WINDOW (toplevel));
		gtk_window_present (GTK_WINDOW (dialog->properties_dialog));
	} else {
		dialog = panel_properties_dialog_new (toplevel);
		gtk_widget_set_visible (dialog->properties_dialog, TRUE);
	}
}
