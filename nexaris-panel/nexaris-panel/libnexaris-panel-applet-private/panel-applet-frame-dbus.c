/* -*- Mode: C; tab-width: 8; indent-tabs-mode: t; c-basic-offset: 8 -*- */
/*
 * panel-applet-frame-dbus.c: panel side container for applets
 *
 * Copyright (C) 2001 - 2003 Sun Microsystems, Inc.
 * Copyright (C) 2010 Carlos Garcia Campos <carlosgc@gnome.org>
 * Copyright (C) 2010 Vincent Untz <vuntz@gnome.org>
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
 */

#include <config.h>

#include <string.h>

#include <panel-applet-frame.h>
#include <panel-applets-manager.h>

#include "panel-applet-container.h"
#include "panel-applet-frame-dbus.h"

struct _NexarisPanelAppletFrameDBusPrivate
{
	NexarisPanelAppletContainer *container;
	gconstpointer             bg_operation;
};

/* Keep in sync with nexaris-panel-applet.h. Uggh. */
typedef enum {
	APPLET_FLAGS_NONE   = 0,
	APPLET_EXPAND_MAJOR = 1 << 0,
	APPLET_EXPAND_MINOR = 1 << 1,
	APPLET_HAS_HANDLE   = 1 << 2
} NexarisPanelAppletFlags;

G_DEFINE_TYPE_WITH_PRIVATE (NexarisPanelAppletFrameDBus,
                            nexaris_panel_applet_frame_dbus,
                            PANEL_TYPE_APPLET_FRAME)

static guint
get_nexaris_panel_applet_orient (PanelOrientation orientation)
{
	/* For some reason libnexaris-panel-applet and panel use a different logic for
	 * orientation, so we need to convert it. We should fix this. */
	switch (orientation) {
	case PANEL_ORIENTATION_TOP:
		return 1;
	case PANEL_ORIENTATION_BOTTOM:
		return 0;
	case PANEL_ORIENTATION_LEFT:
		return 3;
	case PANEL_ORIENTATION_RIGHT:
		return 2;
	default:
		g_assert_not_reached ();
		return 0;
	}
}

static void
nexaris_panel_applet_frame_dbus_update_flags (NexarisPanelAppletFrame *frame,
				      GVariant         *value)
{
	guint32  flags;
	gboolean major;
	gboolean minor;
	gboolean has_handle;

	flags = g_variant_get_uint32 (value);

	major = (flags & APPLET_EXPAND_MAJOR) != 0;
	minor = (flags & APPLET_EXPAND_MINOR) != 0;
	has_handle = (flags & APPLET_HAS_HANDLE) != 0;

	_nexaris_panel_applet_frame_update_flags (frame, major, minor, has_handle);
}

static void
nexaris_panel_applet_frame_dbus_get_flags_cb (NexarisPanelAppletContainer *container,
				      GAsyncResult         *res,
				      NexarisPanelAppletFrame     *frame)
{
	GVariant *value;
	GError   *error = NULL;

	value = nexaris_panel_applet_container_child_get_finish (container, res, &error);
	if (!value) {
		g_warning ("%s\n", error->message);
		g_error_free (error);
		return;
	}

	nexaris_panel_applet_frame_dbus_update_flags (frame, value);
	g_variant_unref (value);
}

static void
nexaris_panel_applet_frame_dbus_get_size_hints_cb (NexarisPanelAppletContainer *container,
					   GAsyncResult         *res,
					   NexarisPanelAppletFrame     *frame)
{
	GVariant   *value;
	const gint *sz;
	gint       *size_hints = NULL;
	gsize       n_elements;
	GError     *error = NULL;

	value = nexaris_panel_applet_container_child_get_finish (container, res, &error);
	if (!value) {
		g_warning ("%s\n", error->message);
		g_error_free (error);
		return;
	}

	sz = g_variant_get_fixed_array (value, &n_elements, sizeof (gint32));
	if (n_elements > 0) {
		size_hints = g_new (gint32, n_elements);
		memcpy (size_hints, sz, n_elements * sizeof (gint32));
	}

	_nexaris_panel_applet_frame_update_size_hints (frame, size_hints, n_elements);
	g_variant_unref (value);
}

static void
nexaris_panel_applet_frame_dbus_init_properties (NexarisPanelAppletFrame *frame)
{
	NexarisPanelAppletFrameDBus *dbus_frame = Nexaris_PANEL_APPLET_FRAME_DBUS (frame);

	nexaris_panel_applet_container_child_get (dbus_frame->priv->container, "flags", NULL,
					  (GAsyncReadyCallback) nexaris_panel_applet_frame_dbus_get_flags_cb,
					  frame);
	nexaris_panel_applet_container_child_get (dbus_frame->priv->container, "size-hints", NULL,
					  (GAsyncReadyCallback) nexaris_panel_applet_frame_dbus_get_size_hints_cb,
					  frame);
}

static void
nexaris_panel_applet_frame_dbus_sync_menu_state (NexarisPanelAppletFrame *frame,
					 gboolean          movable,
					 gboolean          removable,
					 gboolean          lockable,
					 gboolean          locked,
					 gboolean          locked_down)
{
	NexarisPanelAppletFrameDBus *dbus_frame = Nexaris_PANEL_APPLET_FRAME_DBUS (frame);

	nexaris_panel_applet_container_child_set (dbus_frame->priv->container,
					  "locked", g_variant_new_boolean (lockable && locked),
					  NULL, NULL, NULL);
	nexaris_panel_applet_container_child_set (dbus_frame->priv->container,
					  "locked-down", g_variant_new_boolean (locked_down),
					  NULL, NULL, NULL);
}

static void
nexaris_panel_applet_frame_dbus_popup_menu (NexarisPanelAppletFrame *frame,
				    guint             button,
				    guint32           timestamp)
{
	NexarisPanelAppletFrameDBus *dbus_frame = Nexaris_PANEL_APPLET_FRAME_DBUS (frame);

	nexaris_panel_applet_container_child_popup_menu (dbus_frame->priv->container,
						 button, timestamp,
						 NULL, NULL, NULL);
}

static void
change_orientation_cb (NexarisPanelAppletContainer *container,
		       GAsyncResult         *res,
		       NexarisPanelAppletFrame     *frame)
{
	GError *error = NULL;

	if (!nexaris_panel_applet_container_child_set_finish (container, res, &error)) {
		g_warning ("%s\n", error->message);
		g_error_free (error);

		return;
	}

	gtk_widget_queue_resize (GTK_WIDGET (frame));
}

static void
nexaris_panel_applet_frame_dbus_change_orientation (NexarisPanelAppletFrame *frame,
					    PanelOrientation  orientation)
{
	NexarisPanelAppletFrameDBus *dbus_frame = Nexaris_PANEL_APPLET_FRAME_DBUS (frame);

	nexaris_panel_applet_container_child_set (dbus_frame->priv->container,
					  "orient",
					  g_variant_new_uint32 (get_nexaris_panel_applet_orient (orientation)),
					  NULL,
					  (GAsyncReadyCallback)change_orientation_cb,
					  frame);
}

static void
nexaris_panel_applet_frame_dbus_change_size (NexarisPanelAppletFrame *frame,
				     guint             size)
{
	NexarisPanelAppletFrameDBus *dbus_frame = Nexaris_PANEL_APPLET_FRAME_DBUS (frame);

	nexaris_panel_applet_container_child_set (dbus_frame->priv->container,
					  "size", g_variant_new_uint32 (size),
					  NULL, NULL, NULL);
}

#ifdef HAVE_X11
static void
container_child_background_set (GObject      *source_object,
				GAsyncResult *res,
				gpointer      user_data)
{
	NexarisPanelAppletContainer *container = Nexaris_PANEL_APPLET_CONTAINER (source_object);
	NexarisPanelAppletFrameDBus *frame = Nexaris_PANEL_APPLET_FRAME_DBUS (user_data);
	GError *error = NULL;

	nexaris_panel_applet_container_child_set_finish (container, res, &error);

	if (error) {
		g_error_free (error);
		return;
	}

	frame->priv->bg_operation = NULL;
}
#endif

#ifdef HAVE_X11
static void
nexaris_panel_applet_frame_dbus_change_background (NexarisPanelAppletFrame    *frame,
					   PanelBackgroundType  type)
{
	NexarisPanelAppletFrameDBus *dbus_frame = Nexaris_PANEL_APPLET_FRAME_DBUS (frame);
	NexarisPanelAppletFrameDBusPrivate *priv = dbus_frame->priv;
	char *bg_str;

	bg_str = _nexaris_panel_applet_frame_get_background_string (
			frame, PANEL_WIDGET (gtk_widget_get_parent (GTK_WIDGET (frame))), type);

	if (bg_str != NULL) {
		if (priv->bg_operation)
			nexaris_panel_applet_container_cancel_operation (priv->container, priv->bg_operation);

		priv->bg_operation = nexaris_panel_applet_container_child_set (priv->container,
						  "background",
						  g_variant_new_string (bg_str),
						  NULL,
						  container_child_background_set,
						  dbus_frame);

		g_free (bg_str);
	}
}
#else
static void
nexaris_panel_applet_frame_dbus_change_background (NexarisPanelAppletFrame    *frame,
					   PanelBackgroundType  type)
{
	/* No background change on Wayland */
	(void) frame;
	(void) type;
}
#endif

static void
nexaris_panel_applet_frame_dbus_flags_changed (NexarisPanelAppletContainer *container,
				       const gchar          *prop_name,
				       GVariant             *value,
				       NexarisPanelAppletFrame     *frame)
{
	nexaris_panel_applet_frame_dbus_update_flags (frame, value);
}

static void
nexaris_panel_applet_frame_dbus_size_hints_changed (NexarisPanelAppletContainer *container,
					    const gchar          *prop_name,
					    GVariant             *value,
					    NexarisPanelAppletFrame     *frame)
{
	const gint *sz;
	gint       *size_hints = NULL;
	gsize       n_elements;

	sz = g_variant_get_fixed_array (value, &n_elements, sizeof (gint32));
	if (n_elements > 0) {
		size_hints = g_new (gint32, n_elements);
		memcpy (size_hints, sz, n_elements * sizeof (gint32));
	}

	_nexaris_panel_applet_frame_update_size_hints (frame, size_hints, n_elements);
}

static void
nexaris_panel_applet_frame_dbus_applet_broken (NexarisPanelAppletContainer *container,
				       NexarisPanelAppletFrame     *frame)
{
	_nexaris_panel_applet_frame_applet_broken (frame);
}

static void
nexaris_panel_applet_frame_dbus_applet_remove (NexarisPanelAppletContainer *container,
				       NexarisPanelAppletFrame     *frame)
{
	_nexaris_panel_applet_frame_applet_remove (frame);
}

static void
nexaris_panel_applet_frame_dbus_applet_move (NexarisPanelAppletContainer *container,
				     NexarisPanelAppletFrame     *frame)
{
	_nexaris_panel_applet_frame_applet_move (frame);
}

static void
nexaris_panel_applet_frame_dbus_applet_lock (NexarisPanelAppletContainer *container,
				     gboolean              locked,
				     NexarisPanelAppletFrame     *frame)
{
	_nexaris_panel_applet_frame_applet_lock (frame, locked);
}

static void
nexaris_panel_applet_frame_dbus_finalize (GObject *object)
{
	NexarisPanelAppletFrameDBus *frame = Nexaris_PANEL_APPLET_FRAME_DBUS (object);

	if (frame->priv->bg_operation)
		nexaris_panel_applet_container_cancel_operation (frame->priv->container, frame->priv->bg_operation);
	frame->priv->bg_operation = NULL;

	G_OBJECT_CLASS (nexaris_panel_applet_frame_dbus_parent_class)->finalize (object);
}

static void
nexaris_panel_applet_frame_dbus_init (NexarisPanelAppletFrameDBus *frame)
{
	GtkWidget *container;

	frame->priv = nexaris_panel_applet_frame_dbus_get_instance_private (frame);

	container = nexaris_panel_applet_container_new ();
	gtk_widget_set_visible (container, TRUE);
	gtk_box_append (GTK_BOX (frame), container);
	frame->priv->container = Nexaris_PANEL_APPLET_CONTAINER (container);
	frame->priv->bg_operation = NULL;

	g_signal_connect (container, "child-property-changed::flags",
			  G_CALLBACK (nexaris_panel_applet_frame_dbus_flags_changed),
			  frame);
	g_signal_connect (container, "child-property-changed::size-hints",
			  G_CALLBACK (nexaris_panel_applet_frame_dbus_size_hints_changed),
			  frame);
	g_signal_connect (container, "applet-broken",
			  G_CALLBACK (nexaris_panel_applet_frame_dbus_applet_broken),
			  frame);
	g_signal_connect (container, "applet-remove",
			  G_CALLBACK (nexaris_panel_applet_frame_dbus_applet_remove),
			  frame);
	g_signal_connect (container, "applet-move",
			  G_CALLBACK (nexaris_panel_applet_frame_dbus_applet_move),
			  frame);
	g_signal_connect (container, "applet-lock",
			  G_CALLBACK (nexaris_panel_applet_frame_dbus_applet_lock),
			  frame);
}

static void
nexaris_panel_applet_frame_dbus_class_init (NexarisPanelAppletFrameDBusClass *class)
{
	GObjectClass *gobject_class = G_OBJECT_CLASS (class);
	NexarisPanelAppletFrameClass *frame_class = Nexaris_PANEL_APPLET_FRAME_CLASS (class);

	gobject_class->finalize = nexaris_panel_applet_frame_dbus_finalize;

	frame_class->init_properties = nexaris_panel_applet_frame_dbus_init_properties;
	frame_class->sync_menu_state = nexaris_panel_applet_frame_dbus_sync_menu_state;
	frame_class->popup_menu = nexaris_panel_applet_frame_dbus_popup_menu;
	frame_class->change_orientation = nexaris_panel_applet_frame_dbus_change_orientation;
	frame_class->change_size = nexaris_panel_applet_frame_dbus_change_size;
	frame_class->change_background = nexaris_panel_applet_frame_dbus_change_background;

	GtkWidgetClass *widget_class  = GTK_WIDGET_CLASS (class);
	gtk_widget_class_set_css_name (widget_class, "NexarisPanelAppletFrameDBus");
}

static void
nexaris_panel_applet_frame_dbus_activated (NexarisPanelAppletContainer *container,
				   GAsyncResult         *res,
				   NexarisPanelAppletFrame     *frame)
{
	NexarisPanelAppletFrameActivating *frame_act;
	GError *error = NULL;

	if (!nexaris_panel_applet_container_add_finish (container, res, &error))
		g_assert (error != NULL);

	frame_act = g_object_get_data (G_OBJECT (frame), "nexaris-panel-applet-frame-activating");
	g_object_set_data (G_OBJECT (frame), "nexaris-panel-applet-frame-activating", NULL);

	_nexaris_panel_applet_frame_activated (frame, frame_act, error);
}

gboolean
nexaris_panel_applet_frame_dbus_load (const gchar                 *iid,
			      NexarisPanelAppletFrameActivating  *frame_act)
{
	NexarisPanelAppletFrameDBus *dbus_frame;
	NexarisPanelAppletFrame     *frame;
	GVariantBuilder       builder;
	GdkDisplay            *display;
	gchar                *conf_path;
	/*gchar                *background; unused */
	guint                 orient;

	g_return_val_if_fail (iid != NULL, FALSE);
	g_return_val_if_fail (frame_act != NULL, FALSE);

	if (!nexaris_panel_applets_manager_factory_activate (iid))
		return FALSE;

	dbus_frame = g_object_new (PANEL_TYPE_APPLET_FRAME_DBUS, NULL);
	frame = Nexaris_PANEL_APPLET_FRAME (dbus_frame);
	_nexaris_panel_applet_frame_set_iid (frame, iid);

	display = panel_applet_frame_activating_get_display (frame_act);
	orient = get_nexaris_panel_applet_orient (nexaris_panel_applet_frame_activating_get_orientation (frame_act));
	conf_path = nexaris_panel_applet_frame_activating_get_conf_path (frame_act);
	/* we can't really get a background string at this point since we don't
	 * know the position of the applet */
	/*background = NULL;               */

	g_variant_builder_init (&builder, G_VARIANT_TYPE ("a{sv}"));
	g_variant_builder_add (&builder, "{sv}",
			       "prefs-path",
			       g_variant_new_string (conf_path));
	g_variant_builder_add (&builder, "{sv}",
			       "orient",
			       g_variant_new_uint32 (orient));
	g_variant_builder_add (&builder, "{sv}",
			       "size",
			       g_variant_new_uint32 (nexaris_panel_applet_frame_activating_get_size (frame_act)));
	g_variant_builder_add (&builder, "{sv}",
			       "locked",
			       g_variant_new_boolean (nexaris_panel_applet_frame_activating_get_locked (frame_act)));
	g_variant_builder_add (&builder, "{sv}",
			       "locked-down",
			       g_variant_new_boolean (nexaris_panel_applet_frame_activating_get_locked_down (frame_act)));
	/*since background has just been set to NULL, this block never executes
	if (background) {
		g_variant_builder_add (&builder, "{sv}",
				       "background",
				       g_variant_new_string (background));
	}
	*/

	g_object_set_data (G_OBJECT (frame), "nexaris-panel-applet-frame-activating", frame_act);

	nexaris_panel_applet_container_add (dbus_frame->priv->container,
				    display, iid, NULL,
				    (GAsyncReadyCallback) nexaris_panel_applet_frame_dbus_activated,
				    frame,
				    g_variant_builder_end (&builder));

	g_free (conf_path);
	/*g_free (background); */

	return TRUE;
}
