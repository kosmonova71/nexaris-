/*
 * panel-icon-chooser.c: An icon chooser widget
 *
 * Copyright (C) 2010 Novell, Inc.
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
 *	Vincent Untz <vuntz@gnome.org>
 */

#include <glib/gi18n.h>
#include <gtk/gtk.h>
#include "nexaris-panel-compat.h"

#include "panel-gtk.h"
#include "panel-xdg.h"

#include "panel-icon-chooser.h"

#define PANEL_ICON_CHOOSER_ICON_SIZE 48

struct _PanelIconChooserPrivate
{
	char *fallback_icon_name;
	char *icon;

	char *icon_theme_dir;

	GtkWidget *image;

	/* GtkWidget * under GTK3, GtkFileDialog * under GTK4 */
	gpointer filechooser;
};

enum {
	CHANGED,
	LAST_SIGNAL
};

enum {
	PROP_0,
	PROP_FALLBACK_ICON,
	PROP_ICON
};

static guint panel_icon_chooser_signals[LAST_SIGNAL] = { 0 };

G_DEFINE_TYPE_WITH_PRIVATE (PanelIconChooser, panel_icon_chooser, GTK_TYPE_BUTTON)

static void _panel_icon_chooser_clicked (GtkButton *button);
static void _panel_icon_chooser_css_changed (GtkWidget           *widget,
					     GtkCssStyleChange *change);

/* gobject stuff */

static GObject *
panel_icon_chooser_constructor (GType                  type,
				guint                  n_construct_properties,
				GObjectConstructParam *construct_properties)
{
	GObject          *obj;
	PanelIconChooser *chooser;

	obj = G_OBJECT_CLASS (panel_icon_chooser_parent_class)->constructor (type,
									     n_construct_properties,
									     construct_properties);

	chooser = PANEL_ICON_CHOOSER (obj);
	gtk_button_set_child (GTK_BUTTON (chooser), chooser->priv->image);
	gtk_widget_set_visible (chooser->priv->image, TRUE);

	return obj;
}

static void
panel_icon_chooser_get_property (GObject    *object,
				 guint	     prop_id,
				 GValue	    *value,
				 GParamSpec *pspec)
{
	PanelIconChooser *chooser;

	g_return_if_fail (PANEL_IS_ICON_CHOOSER (object));

	chooser = PANEL_ICON_CHOOSER (object);

	switch (prop_id) {
	case PROP_FALLBACK_ICON:
		g_value_set_string (value, panel_icon_chooser_get_fallback_icon_name (chooser));
		break;
	case PROP_ICON:
		g_value_set_string (value, panel_icon_chooser_get_icon (chooser));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
		break;
	}
}

static void
panel_icon_chooser_set_property (GObject      *object,
				 guint	       prop_id,
				 const GValue *value,
				 GParamSpec   *pspec)
{
	PanelIconChooser *chooser;

	g_return_if_fail (PANEL_IS_ICON_CHOOSER (object));

	chooser = PANEL_ICON_CHOOSER (object);

	switch (prop_id) {
	case PROP_FALLBACK_ICON:
		panel_icon_chooser_set_fallback_icon_name (chooser,
							   g_value_get_string (value));
		break;
	case PROP_ICON:
		panel_icon_chooser_set_icon (chooser,
					     g_value_get_string (value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
		break;
	}
}

static void
panel_icon_chooser_dispose (GObject *object)
{
	PanelIconChooser *chooser;

	chooser = PANEL_ICON_CHOOSER (object);

	if (chooser->priv->filechooser) {
		g_object_unref (chooser->priv->filechooser);
		chooser->priv->filechooser = NULL;
	}

	/* remember, destroy can be run multiple times! */

	g_clear_pointer (&chooser->priv->fallback_icon_name, g_free);
	g_clear_pointer (&chooser->priv->icon, g_free);
	g_clear_pointer (&chooser->priv->icon_theme_dir, g_free);

	G_OBJECT_CLASS (panel_icon_chooser_parent_class)->dispose (object);
}

static void
panel_icon_chooser_class_init (PanelIconChooserClass *class)
{
	GObjectClass *gobject_class = G_OBJECT_CLASS (class);
	GtkWidgetClass *gtkwidget_class = GTK_WIDGET_CLASS (class);

	gobject_class->constructor = panel_icon_chooser_constructor;
	gobject_class->get_property = panel_icon_chooser_get_property;
	gobject_class->set_property = panel_icon_chooser_set_property;

	gobject_class->dispose = panel_icon_chooser_dispose;

	gtkwidget_class->css_changed = _panel_icon_chooser_css_changed;


	panel_icon_chooser_signals[CHANGED] =
		g_signal_new ("changed",
			      G_TYPE_FROM_CLASS (gobject_class),
			      G_SIGNAL_RUN_LAST,
			      G_STRUCT_OFFSET (PanelIconChooserClass,
					       changed),
			      NULL,
			      NULL,
			      g_cclosure_marshal_VOID__STRING,
			      G_TYPE_NONE, 1,
			      G_TYPE_STRING);

	g_object_class_install_property (
		gobject_class,
		PROP_FALLBACK_ICON,
		g_param_spec_string ("fallback-icon-name",
				     "Fallback Icon Name",
				     "Icon name of the icon displayed (but not returned) if the current icon does not exist",
				     NULL,
				     G_PARAM_READWRITE | G_PARAM_CONSTRUCT));

	g_object_class_install_property (
		gobject_class,
		PROP_ICON,
		g_param_spec_string ("icon",
				     "Icon",
				     "Icon name or path",
				     NULL,
				     G_PARAM_READWRITE | G_PARAM_CONSTRUCT));
}

static void
panel_icon_chooser_init (PanelIconChooser *chooser)
{
	PanelIconChooserPrivate *priv;

	priv = panel_icon_chooser_get_instance_private (chooser);

	chooser->priv = priv;

	priv->fallback_icon_name = g_strdup ("image-missing");
	priv->icon = NULL;
	priv->icon_theme_dir = NULL;

	g_signal_connect (chooser, "clicked",
			  G_CALLBACK (_panel_icon_chooser_clicked), NULL);

	priv->image = gtk_image_new_from_icon_name (priv->fallback_icon_name);
	gtk_image_set_pixel_size (GTK_IMAGE (priv->image),
				  PANEL_ICON_CHOOSER_ICON_SIZE);

	priv->filechooser = NULL;
}

/* internal code */

static void
_panel_icon_chooser_update (PanelIconChooser *chooser)
{
	if (!chooser->priv->icon) {
		gtk_image_set_from_icon_name (GTK_IMAGE (chooser->priv->image),
					      chooser->priv->fallback_icon_name);

	} else if (g_path_is_absolute (chooser->priv->icon)) {
		gboolean fallback;

		fallback = TRUE;

		if (g_file_test (chooser->priv->icon, G_FILE_TEST_EXISTS)) {
			/* we pass via a pixbuf to force the size we want */
			GdkPixbuf *pixbuf;
			int        width = PANEL_ICON_CHOOSER_ICON_SIZE;
			int        height = PANEL_ICON_CHOOSER_ICON_SIZE;
			pixbuf = gdk_pixbuf_new_from_file_at_size (chooser->priv->icon,
								   width, height,
								   NULL);

			if (pixbuf) {
				GdkTexture *texture;

				texture = panel_gdk_texture_new_for_pixbuf (pixbuf);
				gtk_image_set_from_paintable (GTK_IMAGE (chooser->priv->image),
							       GDK_PAINTABLE (texture));
				g_object_unref (texture);
				g_object_unref (pixbuf);
				fallback = FALSE;
			}
		}

		if (fallback) {
			gtk_image_set_from_icon_name (GTK_IMAGE (chooser->priv->image),
						      chooser->priv->fallback_icon_name);
		}

	} else {
		/* Note: using GThemedIcon doesn't work well, see bug #606752.
		 * When we'll remove the alternative code, we won't need the
		 * style_set/screen_changed handlers anymore.
		 */
#if 0
		GIcon *icon;
		char  *names[2];

		names[0] = panel_xdg_icon_remove_extension (chooser->priv->icon);
		names[1] = chooser->priv->fallback_icon_name;
		icon = g_themed_icon_new_from_names (names, 2);

		gtk_image_set_from_gicon (GTK_IMAGE (chooser->priv->image),
					  icon,
					  PANEL_ICON_CHOOSER_ICON_SIZE);

		g_free (names[0]);
#endif
		GtkIconTheme *icon_theme;
		const char   *icon;
		char         *no_ext;

		no_ext = panel_xdg_icon_remove_extension (chooser->priv->icon);

		icon_theme = gtk_icon_theme_get_for_display (
			gtk_widget_get_display (GTK_WIDGET (chooser)));
		if (gtk_icon_theme_has_icon (icon_theme, no_ext))
			icon = no_ext;
		else
			icon = chooser->priv->fallback_icon_name;

		gtk_image_set_from_icon_name (GTK_IMAGE (chooser->priv->image),
					      icon);

		g_free (no_ext);
	}
}

static char *
_panel_icon_chooser_find_icon_from_path (PanelIconChooser *chooser,
					 const char       *path)
{
	PANEL_UTIL_SCREEN *screen;
	char      *icon;

	screen = gtk_widget_get_display (GTK_WIDGET (chooser));

	icon = panel_xdg_icon_name_from_icon_path (path, screen);
	if (!icon)
		icon = g_strdup (path);

	return icon;
}

static void
_panel_icon_chooser_file_dialog_open_cb (GObject      *source_object,
					 GAsyncResult *result,
					 gpointer      user_data)
{
	PanelIconChooser *chooser = PANEL_ICON_CHOOSER (user_data);
	GFile            *file;
	GError           *error = NULL;

	file = gtk_file_dialog_open_finish (GTK_FILE_DIALOG (source_object),
					    result, &error);
	if (file != NULL) {
		char *path = g_file_get_path (file);
		char *icon;

		if (path != NULL) {
			icon = _panel_icon_chooser_find_icon_from_path (chooser, path);
			g_free (path);

			panel_icon_chooser_set_icon (chooser, icon);
			g_free (icon);
		}

		g_object_unref (file);
	} else if (error != NULL && !g_error_matches (error, G_IO_ERROR, G_IO_ERROR_CANCELLED)) {
		g_warning ("Failed to choose icon: %s", error->message);
		g_error_free (error);
	}

	g_clear_object (&chooser->priv->filechooser);
}

static void
_panel_icon_chooser_clicked (GtkButton *button)
{
	PanelIconChooser *chooser = PANEL_ICON_CHOOSER (button);
	GtkFileDialog    *filedialog;
	GtkWindow        *parent;
	GtkFileFilter    *filter;
	GListStore       *filters;
	gboolean          filedialog_path_set;

	if (chooser->priv->filechooser != NULL)
		return;

	parent = GTK_WINDOW (gtk_widget_get_ancestor (GTK_WIDGET (button),
						       GTK_TYPE_WINDOW));

	filedialog = gtk_file_dialog_new ();
	gtk_file_dialog_set_title (filedialog, _("Choose an icon"));
	gtk_file_dialog_set_accept_label (filedialog, _("Open"));

	filter = gtk_file_filter_new ();
	gtk_file_filter_set_name (filter, _("Image files"));
	gtk_file_filter_add_mime_type (filter, "image/*");

	filters = g_list_store_new (GTK_TYPE_FILE_FILTER);
	g_list_store_append (filters, filter);
	gtk_file_dialog_set_filters (filedialog, G_LIST_MODEL (filters));
	gtk_file_dialog_set_default_filter (filedialog, filter);
	g_object_unref (filters);

	filedialog_path_set = FALSE;

	if (chooser->priv->icon != NULL) {
		if (g_path_is_absolute (chooser->priv->icon)) {
			g_autoptr (GFile) file = g_file_new_for_path (chooser->priv->icon);

			if (g_file_query_exists (file, NULL)) {
				gtk_file_dialog_set_initial_file (filedialog, file);
				filedialog_path_set = TRUE;
			}
		} else {
			GtkIconTheme *icon_theme;
			char         *no_ext;

			no_ext = panel_xdg_icon_remove_extension (chooser->priv->icon);

			icon_theme = gtk_icon_theme_get_for_display (
				gtk_widget_get_display (GTK_WIDGET (chooser)));
			{
				GtkIconPaintable *paintable;

				paintable = gtk_icon_theme_lookup_icon (icon_theme, no_ext,
								       NULL,
								       PANEL_ICON_CHOOSER_ICON_SIZE,
								       1,
								       GTK_TEXT_DIR_NONE,
								       GTK_ICON_LOOKUP_NONE);
				if (paintable != NULL) {
					gtk_file_dialog_set_initial_file (filedialog,
								    gtk_icon_paintable_get_file (paintable));
					filedialog_path_set = TRUE;
					g_object_unref (paintable);
				}
			}

			g_free (no_ext);
		}
	}

	if (!filedialog_path_set) {
		g_autoptr (GFile) folder = g_file_new_for_path (DATADIR "/icons");

		gtk_file_dialog_set_initial_folder (filedialog, folder);
	}

	chooser->priv->filechooser = G_OBJECT (filedialog);
	gtk_file_dialog_open (filedialog, parent, NULL,
			      _panel_icon_chooser_file_dialog_open_cb,
			      chooser);
}

static void
_panel_icon_chooser_css_changed (GtkWidget           *widget,
				 GtkCssStyleChange *change)
{
	PanelIconChooser *chooser = PANEL_ICON_CHOOSER (widget);

	_panel_icon_chooser_update (chooser);
}

/* public methods */

GtkWidget  *
panel_icon_chooser_new (const char  *icon)
{
	GtkWidget *chooser;

	chooser = g_object_new (PANEL_TYPE_ICON_CHOOSER,
			       "icon", icon,
			       NULL);

	return chooser;
}

const char *
panel_icon_chooser_get_fallback_icon_name (PanelIconChooser *chooser)
{
	g_return_val_if_fail (PANEL_IS_ICON_CHOOSER (chooser), NULL);

	return chooser->priv->fallback_icon_name;
}

void
panel_icon_chooser_set_fallback_icon_name (PanelIconChooser *chooser,
					   const char       *fallback_icon_name)
{
	g_return_if_fail (PANEL_IS_ICON_CHOOSER (chooser));

	if (g_strcmp0 (chooser->priv->fallback_icon_name, fallback_icon_name) == 0)
		return;

	g_free (chooser->priv->fallback_icon_name);
	chooser->priv->fallback_icon_name = g_strdup (fallback_icon_name);

	_panel_icon_chooser_update (chooser);

	g_object_notify (G_OBJECT (chooser), "fallback-icon-name");
}

const char *
panel_icon_chooser_get_icon (PanelIconChooser *chooser)
{
	g_return_val_if_fail (PANEL_IS_ICON_CHOOSER (chooser), NULL);

	return chooser->priv->icon;
}

void
panel_icon_chooser_set_icon (PanelIconChooser *chooser,
			     const char       *icon)
{
	g_return_if_fail (PANEL_IS_ICON_CHOOSER (chooser));

	if (g_strcmp0 (chooser->priv->icon, icon) == 0)
		return;

	g_free (chooser->priv->icon);
	chooser->priv->icon = g_strdup (icon);

	_panel_icon_chooser_update (chooser);

	g_object_notify (G_OBJECT (chooser), "icon");

	g_signal_emit (G_OBJECT (chooser),
		       panel_icon_chooser_signals[CHANGED], 0, icon);
}
