/* -*- Mode: C; tab-width: 8; indent-tabs-mode: t; c-basic-offset: 8 -*-
 *
 * nexaris-rr-labeler.c - Utility to label monitors to identify them
 * while they are being configured.
 *
 * Copyright 2008, Novell, Inc.
 *
 * This file is part of the Nexaris Library.
 *
 * The Nexaris Library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Library General Public License as
 * published by the Free Software Foundation; either version 2 of the
 * License, or (at your option) any later version.
 *
 * The Nexaris Library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Library General Public License for more details.
 *
 * You should have received a copy of the GNU Library General Public
 * License along with the Nexaris Library; see the file COPYING.LIB.  If not,
 * write to the Free Software Foundation, Inc., 51 Franklin St, Fifth Floor,
 * Boston, MA 02110-1301, USA.
 *
 * Author: Federico Mena-Quintero <federico@novell.com>
 */

#define Nexaris_DESKTOP_USE_UNSTABLE_API

#include <config.h>
#include <glib/gi18n-lib.h>
#include <gtk/gtk.h>
#include "nexaris-rr-labeler.h"

#ifdef HAVE_GTK_LAYER_SHELL
#include <gtk4-layer-shell/gtk4-layer-shell.h>
#endif

struct _NexarisRRLabelerPrivate {
	NexarisRRConfig *config;

	int num_outputs;

	GdkRGBA *palette;
	GtkWidget **windows;

	GdkDisplay *display;
};

enum {
	PROP_0,
	PROP_CONFIG,
	PROP_LAST
};

G_DEFINE_TYPE_WITH_PRIVATE (NexarisRRLabeler, nexaris_rr_labeler, G_TYPE_OBJECT);

static void nexaris_rr_labeler_finalize (GObject *object);
static void create_label_windows (NexarisRRLabeler *labeler);
static void setup_from_config (NexarisRRLabeler *labeler);

static int
count_outputs (NexarisRRConfig *config)
{
	int i;
	NexarisRROutputInfo **outputs = nexaris_rr_config_get_outputs (config);

	for (i = 0; outputs[i] != NULL; i++)
		;

	return i;
}

static void
make_palette (NexarisRRLabeler *labeler)
{
	/* The idea is that we go around an hue color wheel.  We want to start
	 * at red, go around to green/etc. and stop at blue --- because magenta
	 * is evil.  Eeeeek, no magenta, please!
	 *
	 * Purple would be nice, though.  Remember that we are watered down
	 * (i.e. low saturation), so that would be like Like berries with cream.
	 * Mmmmm, berries.
	 */
	double start_hue;
	double end_hue;
	int i;

	g_assert (labeler->priv->num_outputs > 0);

	labeler->priv->palette = g_new (GdkRGBA, labeler->priv->num_outputs);

	start_hue = 0.0; /* red */
	end_hue   = 2.0/3; /* blue */

	for (i = 0; i < labeler->priv->num_outputs; i++) {
		float h, s, v;
		float r, g, b;

		h = start_hue + (end_hue - start_hue) / labeler->priv->num_outputs * i;
		s = 1.0f / 3.0f;
		v = 1.0f;

		gtk_hsv_to_rgb (h, s, v, &r, &g, &b);

		labeler->priv->palette[i].red   = r;
		labeler->priv->palette[i].green = g;
		labeler->priv->palette[i].blue  = b;
		labeler->priv->palette[i].alpha  = 1.0;
	}
}

#define LABEL_WINDOW_EDGE_THICKNESS 2
#define LABEL_WINDOW_PADDING 12

static gboolean
label_window_draw_event_cb (GtkWidget *widget, cairo_t *cr, gpointer data)
{
	GdkRGBA *color;
	int width, height;

	color = g_object_get_data (G_OBJECT (widget), "color");
	width = gtk_widget_get_width (widget);
	height = gtk_widget_get_height (widget);

	/* edge outline */
	cairo_set_source_rgb (cr, 0, 0, 0);
	cairo_rectangle (cr,
			 LABEL_WINDOW_EDGE_THICKNESS / 2.0,
			 LABEL_WINDOW_EDGE_THICKNESS / 2.0,
			 width - LABEL_WINDOW_EDGE_THICKNESS,
			 height - LABEL_WINDOW_EDGE_THICKNESS);
	cairo_set_line_width (cr, LABEL_WINDOW_EDGE_THICKNESS);
	cairo_stroke (cr);

	/* fill */
	gdk_cairo_set_source_rgba (cr, color);
	cairo_rectangle (cr,
			 LABEL_WINDOW_EDGE_THICKNESS,
			 LABEL_WINDOW_EDGE_THICKNESS,
			 width - LABEL_WINDOW_EDGE_THICKNESS * 2,
			 height - LABEL_WINDOW_EDGE_THICKNESS * 2);
	cairo_fill (cr);

	return FALSE;
}

static void
set_override_color (GtkWidget *widget,
                    GdkRGBA   *rgba)
{
  PangoAttribute *attr;
  PangoAttrList *attrs;

  /* GTK4: per-widget CSS providers are gone; set the text color with
   * a Pango foreground attribute instead. */
  attr = pango_attr_foreground_new ((guint16) (rgba->red * 65535.0),
                                    (guint16) (rgba->green * 65535.0),
                                    (guint16) (rgba->blue * 65535.0));
  attrs = pango_attr_list_new ();
  pango_attr_list_insert (attrs, attr);
  gtk_label_set_attributes (GTK_LABEL (widget), attrs);
  pango_attr_list_unref (attrs);
}

static GtkWidget *
create_label_window (NexarisRRLabeler *labeler, NexarisRROutputInfo *output, GdkRGBA *color, GdkMonitor *monitor)
{
	GtkWidget *window;
	GtkWidget *widget;
	GtkWidget *overlay;
	GtkWidget *draw_area;
	char *str;
	char *display_name;
	GdkRGBA black = { 0, 0, 0, 1.0 };
	int x, y;
	GdkRectangle geometry;

	window = gtk_window_new ();
	gtk_window_set_decorated (GTK_WINDOW (window), FALSE);
	gtk_window_set_resizable (GTK_WINDOW (window), FALSE);
	gtk_widget_set_hexpand (window, FALSE);
	gtk_widget_set_vexpand (window, FALSE);

	/* This is semi-dangerous.  The color is part of the labeler->palette
	 * array.  Note that in nexaris_rr_labeler_finalize(), we are careful to
	 * free the palette only after we free the windows.
	 *
	 * GTK4 only emits "draw" on GtkDrawingArea, so the colored
	 * background is painted by an underlay drawing area inside an
	 * overlay; the label sits on top of it.
	 */

	if (nexaris_rr_config_get_clone (labeler->priv->config)) {
		/* Keep this string in sync with nexaris-control-center/capplets/display/xrandr-capplet.c:get_display_name() */

		/* Translators:  this is the feature where what you see on your laptop's
		 * screen is the same as your external monitor.  Here, "Mirror" is being
		 * used as an adjective, not as a verb.  For example, the Spanish
		 * translation could be "Pantallas en Espejo", *not* "Espejar Pantallas".
		 */
		display_name = g_strdup_printf (_("Mirror Screens"));
		str = g_strdup_printf ("<b>%s</b>", display_name);
	} else {
		display_name = g_strdup_printf ("<b>%s</b>\n<small>%s</small>", nexaris_rr_output_info_get_display_name (output), nexaris_rr_output_info_get_name (output));
		str = g_strdup_printf ("%s", display_name);
	}
	g_free (display_name);

	widget = gtk_label_new (NULL);
	gtk_label_set_markup (GTK_LABEL (widget), str);
	g_free (str);

	/* Make the label explicitly black.  We don't want it to follow the
	 * theme's colors, since the label is always shown against a light
	 * pastel background.  See bgo#556050
	 */
	set_override_color (widget, &black);

	/* Paint the colored frame/fill behind the label. */
	draw_area = gtk_drawing_area_new ();
	gtk_widget_set_hexpand (draw_area, TRUE);
	gtk_widget_set_vexpand (draw_area, TRUE);
	g_object_set_data (G_OBJECT (draw_area), "color", color);
	g_signal_connect (draw_area, "draw",
			  G_CALLBACK (label_window_draw_event_cb), labeler);

	overlay = gtk_overlay_new ();
	gtk_overlay_set_child (GTK_OVERLAY (overlay), draw_area);
	gtk_widget_set_halign (widget, GTK_ALIGN_CENTER);
	gtk_widget_set_valign (widget, GTK_ALIGN_CENTER);
	gtk_overlay_add_overlay (GTK_OVERLAY (overlay), widget);

	gtk_window_set_child (GTK_WINDOW (window), overlay);

	nexaris_rr_output_info_get_geometry (output, &x, &y, NULL, NULL);
	gdk_monitor_get_geometry (monitor, &geometry);

#ifdef HAVE_GTK_LAYER_SHELL
	gtk_layer_init_for_window (GTK_WINDOW (window));
	gtk_layer_set_layer (GTK_WINDOW (window), GTK_LAYER_SHELL_LAYER_OVERLAY);
	gtk_layer_set_keyboard_mode (GTK_WINDOW (window), GTK_LAYER_SHELL_KEYBOARD_MODE_NONE);
	gtk_layer_set_anchor (GTK_WINDOW (window), GTK_LAYER_SHELL_EDGE_TOP, TRUE);
	gtk_layer_set_anchor (GTK_WINDOW (window), GTK_LAYER_SHELL_EDGE_LEFT, TRUE);
	gtk_layer_set_margin (GTK_WINDOW (window), GTK_LAYER_SHELL_EDGE_TOP, geometry.y + LABEL_WINDOW_PADDING + LABEL_WINDOW_EDGE_THICKNESS);
	gtk_layer_set_margin (GTK_WINDOW (window), GTK_LAYER_SHELL_EDGE_LEFT, geometry.x + LABEL_WINDOW_PADDING + LABEL_WINDOW_EDGE_THICKNESS);
	gtk_layer_set_namespace (GTK_WINDOW (window), "nexaris-rr-label");
	gtk_layer_auto_exclusive_zone_enable (GTK_WINDOW (window));
#else
	/* X11 fallback: position window manually */
	gtk_window_move (GTK_WINDOW (window), geometry.x + LABEL_WINDOW_PADDING + LABEL_WINDOW_EDGE_THICKNESS, geometry.y + LABEL_WINDOW_PADDING + LABEL_WINDOW_EDGE_THICKNESS);
#endif

	gtk_widget_set_visible (window, TRUE);

	return window;
}

static void
create_label_windows (NexarisRRLabeler *labeler)
{
	int i;
	gboolean created_window_for_clone;
	NexarisRROutputInfo **outputs;
	GListModel *monitors;
	GdkMonitor *monitor;

	labeler->priv->windows = g_new (GtkWidget *, labeler->priv->num_outputs);

	created_window_for_clone = FALSE;

	outputs = nexaris_rr_config_get_outputs (labeler->priv->config);
	monitors = gdk_display_get_monitors (labeler->priv->display);

	for (i = 0; i < labeler->priv->num_outputs; i++) {
		if (!created_window_for_clone && nexaris_rr_output_info_is_active (outputs[i])) {
			monitor = g_list_model_get_item (monitors, i);
			if (monitor != NULL) {
				labeler->priv->windows[i] = create_label_window (labeler, outputs[i], labeler->priv->palette + i, monitor);
				g_object_unref (monitor);
			} else {
				labeler->priv->windows[i] = NULL;
			}

			if (nexaris_rr_config_get_clone (labeler->priv->config))
				created_window_for_clone = TRUE;
		} else
			labeler->priv->windows[i] = NULL;
	}
}

static void
setup_from_config (NexarisRRLabeler *labeler)
{
	labeler->priv->num_outputs = count_outputs (labeler->priv->config);

	if (labeler->priv->num_outputs == 0)
		return;

	make_palette (labeler);

	create_label_windows (labeler);
}

static void
nexaris_rr_labeler_init (NexarisRRLabeler *labeler)
{
	labeler->priv = nexaris_rr_labeler_get_instance_private (labeler);

	labeler->priv->display = gdk_display_get_default ();
}

static void
nexaris_rr_labeler_set_property (GObject *gobject, guint property_id, const GValue *value, GParamSpec *param_spec)
{
	NexarisRRLabeler *self = Nexaris_RR_LABELER (gobject);

	switch (property_id) {
	case PROP_CONFIG:
		self->priv->config = Nexaris_RR_CONFIG (g_value_dup_object (value));
		return;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID (gobject, property_id, param_spec);
	}
}

static GObject *
nexaris_rr_labeler_constructor (GType type, guint n_construct_properties, GObjectConstructParam *construct_properties)
{
	NexarisRRLabeler *self = (NexarisRRLabeler*) G_OBJECT_CLASS (nexaris_rr_labeler_parent_class)->constructor (type, n_construct_properties, construct_properties);

	setup_from_config (self);

	return (GObject*) self;
}

static void
nexaris_rr_labeler_class_init (NexarisRRLabelerClass *klass)
{
	GObjectClass *object_class;

	object_class = (GObjectClass *) klass;

	object_class->set_property = nexaris_rr_labeler_set_property;
	object_class->finalize = nexaris_rr_labeler_finalize;
	object_class->constructor = nexaris_rr_labeler_constructor;

	g_object_class_install_property (object_class, PROP_CONFIG, g_param_spec_object ("config",
											 "Configuration",
											 "RandR configuration to label",
											 Nexaris_TYPE_RR_CONFIG,
											 G_PARAM_WRITABLE | G_PARAM_CONSTRUCT_ONLY |
											 G_PARAM_STATIC_NICK | G_PARAM_STATIC_BLURB));
}

static void
nexaris_rr_labeler_finalize (GObject *object)
{
	NexarisRRLabeler *labeler;

	labeler = Nexaris_RR_LABELER (object);

	if (labeler->priv->config != NULL) {
		g_object_unref (labeler->priv->config);
	}

	if (labeler->priv->windows != NULL) {
		nexaris_rr_labeler_hide (labeler);
		g_free (labeler->priv->windows);
	}

	g_free (labeler->priv->palette);

	G_OBJECT_CLASS (nexaris_rr_labeler_parent_class)->finalize (object);
}

/**
 * nexaris_rr_labeler_new:
 * @config: Configuration of the screens to label
 *
 * Create a GUI element that will display colored labels on each connected monitor.
 * This is useful when users are required to identify which monitor is which, e.g. for
 * for configuring multiple monitors.
 * The labels will be shown by default, use nexaris_rr_labeler_hide to hide them.
 *
 * Returns: A new #NexarisRRLabeler
 */
NexarisRRLabeler *
nexaris_rr_labeler_new (NexarisRRConfig *config)
{
	g_return_val_if_fail (Nexaris_IS_RR_CONFIG (config), NULL);

	return g_object_new (Nexaris_TYPE_RR_LABELER, "config", config, NULL);
}

/**
 * nexaris_rr_labeler_hide:
 * @labeler: A #NexarisRRLabeler
 *
 * Hide ouput labels.
 */
void
nexaris_rr_labeler_hide (NexarisRRLabeler *labeler)
{
	int i;
	NexarisRRLabelerPrivate *priv;

	g_return_if_fail (Nexaris_IS_RR_LABELER (labeler));

	priv = labeler->priv;

	if (priv->windows == NULL)
		return;

	for (i = 0; i < priv->num_outputs; i++)
		if (priv->windows[i] != NULL) {
			gtk_window_destroy (GTK_WINDOW (priv->windows[i]));
			priv->windows[i] = NULL;
		}
	g_free (priv->windows);
	priv->windows = NULL;
}

/**
 * nexaris_rr_labeler_get_rgba_for_output:
 * @labeler: A #NexarisRRLabeler
 * @output: Output device (i.e. monitor) to query
 * @color_out: (out): Color of selected monitor.
 *
 * Get the color used for the label on a given output (monitor).
 */
void
nexaris_rr_labeler_get_rgba_for_output (NexarisRRLabeler *labeler, NexarisRROutputInfo *output, GdkRGBA *color_out)
{
	int i;
	NexarisRROutputInfo **outputs;

	g_return_if_fail (Nexaris_IS_RR_LABELER (labeler));
	g_return_if_fail (Nexaris_IS_RR_OUTPUT_INFO (output));
	g_return_if_fail (color_out != NULL);

	outputs = nexaris_rr_config_get_outputs (labeler->priv->config);

	for (i = 0; i < labeler->priv->num_outputs; i++)
		if (outputs[i] == output) {
			*color_out = labeler->priv->palette[i];
			return;
		}

	g_warning ("trying to get the color for unknown NexarisOutputInfo %p; returning magenta!", output);

	color_out->red   = 1.0;
	color_out->green = 0.0;
	color_out->blue  = 1.0;
	color_out->alpha = 1.0;
}