/*
 * panel-separator.c: panel "Separator" module
 *
 * Copyright (C) 2005 Carlos Garcia Campos <carlosgc@gnome.org>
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
 *      Carlos Garcia Campos <carlosgc@gnome.org>
 */

#include <config.h>

#include "panel-separator.h"
#include "panel-background.h"
#include "panel-profile.h"
#include "nexaris-panel-compat.h"

#include <gsk/gskcaironode.h>

#define SEPARATOR_SIZE 10

struct _PanelSeparatorPrivate {
	AppletInfo     *info;
	PanelWidget    *panel;

	GtkOrientation  orientation;
};

G_DEFINE_TYPE_WITH_PRIVATE (PanelSeparator, panel_separator, GTK_TYPE_WIDGET)

static void
panel_separator_snapshot (GtkWidget   *widget,
			  GtkSnapshot *snapshot)
{
	PanelSeparator  *separator;
	GtkStyleContext *context;
	GtkStateFlags    state;
	GtkBorder        padding;
	int              width;
	int              height;
	cairo_t         *cr;
	GskRenderNode   *node;
	graphene_rect_t  bounds;

	separator = PANEL_SEPARATOR (widget);

	state = gtk_widget_get_state_flags (widget);
	width = gtk_widget_get_width (widget);
	height = gtk_widget_get_height (widget);

	context = panel_widget_get_style_context (widget);
	panel_style_context_get_padding (context, &padding);

	panel_style_context_save (context);
	panel_style_context_set_state (context, state);

	bounds = GRAPHENE_RECT_INIT (0, 0, width, height);
	node = gsk_cairo_node_new (&bounds);
	cr = gsk_cairo_node_get_draw_context (node);

	if (separator->priv->orientation == GTK_ORIENTATION_HORIZONTAL) {
		int x;

		x = (width - padding.left - padding.right) / 2 + padding.left;
		x = MIN (x, width - padding.right);

		cairo_set_source_rgb (cr, 0.5, 0.5, 0.5);
		cairo_set_line_width (cr, 1);
		cairo_move_to (cr, x + 0.5, padding.top);
		cairo_line_to (cr, x + 0.5, height - padding.bottom);
		cairo_stroke (cr);
	} else {
		int y;

		y = (height - padding.top - padding.bottom) / 2 + padding.top;
		y = MIN (y, height - padding.bottom);

		cairo_set_source_rgb (cr, 0.5, 0.5, 0.5);
		cairo_set_line_width (cr, 1);
		cairo_move_to (cr, padding.left, y + 0.5);
		cairo_line_to (cr, width - padding.right, y + 0.5);
		cairo_stroke (cr);
	}

	cairo_destroy (cr);

	gtk_snapshot_append_node (snapshot, node);
	gsk_render_node_unref (node);

	panel_style_context_restore (context);
}

static void
panel_separator_measure (GtkWidget      *widget,
			 GtkOrientation  orientation,
			 int              for_size,
			 int             *minimum,
			 int             *natural,
			 int             *minimum_baseline,
			 int             *natural_baseline)
{
	PanelSeparator *separator;
	int             size;

	separator = PANEL_SEPARATOR (widget);

	size = panel_toplevel_get_size (separator->priv->panel->toplevel);

	if (orientation == separator->priv->orientation) {
		*minimum = *natural = size;
	} else {
		*minimum = *natural = SEPARATOR_SIZE;
	}

	if (minimum_baseline)
		*minimum_baseline = -1;
	if (natural_baseline)
		*natural_baseline = -1;
}

static void
panel_separator_size_allocate (GtkWidget *widget,
			       int       width,
			       int       height,
			       int       baseline)
{
	int              old_width;
	int              old_height;
	PanelBackground *background;

	old_width  = gtk_widget_get_width (widget);
	old_height = gtk_widget_get_height (widget);

	GTK_WIDGET_CLASS (panel_separator_parent_class)->size_allocate (widget,
								 width,
								 height,
								 baseline);

	if (old_width == width && old_height == height)
		return;

	background = &PANEL_SEPARATOR (widget)->priv->panel->toplevel->background;
	if (background->type == PANEL_BACK_NONE ||
	   (background->type == PANEL_BACK_COLOR && !background->has_alpha))
		return;

	panel_separator_change_background (PANEL_SEPARATOR (widget));
}

static void
panel_separator_class_init (PanelSeparatorClass *klass)
{
	GtkWidgetClass *widget_class  = GTK_WIDGET_CLASS (klass);

	widget_class->snapshot      = panel_separator_snapshot;
	widget_class->measure       = panel_separator_measure;
	widget_class->size_allocate = panel_separator_size_allocate;

	gtk_widget_class_set_css_name (widget_class, "PanelSeparator");
}

static void
panel_separator_init (PanelSeparator *separator)
{
	separator->priv = panel_separator_get_instance_private (separator);

	separator->priv->info  = NULL;
	separator->priv->panel = NULL;
	separator->priv->orientation = GTK_ORIENTATION_HORIZONTAL;
}

void
panel_separator_set_orientation (PanelSeparator   *separator,
				 PanelOrientation  orientation)
{
	GtkOrientation orient = GTK_ORIENTATION_HORIZONTAL;

	g_return_if_fail (PANEL_IS_SEPARATOR (separator));

	switch (orientation) {
	case PANEL_ORIENTATION_TOP:
	case PANEL_ORIENTATION_BOTTOM:
		orient = GTK_ORIENTATION_HORIZONTAL;
		break;
	case PANEL_ORIENTATION_RIGHT:
	case PANEL_ORIENTATION_LEFT:
		orient = GTK_ORIENTATION_VERTICAL;
		break;
	}

	if (orient == separator->priv->orientation)
		return;

	separator->priv->orientation = orient;

	gtk_widget_queue_draw (GTK_WIDGET (separator));
}

void
panel_separator_load_from_gsettings (PanelWidget *panel,
				 gboolean     locked,
				 int          position,
				 PanelObjectPackType pack_type,
				 int          pack_index,
				 const char  *id)
{
	PanelSeparator *separator;

	separator = g_object_new (PANEL_TYPE_SEPARATOR, NULL);

	separator->priv->panel = panel;

	separator->priv->info = nexaris_panel_applet_register (GTK_WIDGET (separator),
						       NULL, NULL,
						       panel, locked, position,
						       pack_type, pack_index, TRUE,
						       PANEL_OBJECT_SEPARATOR,
						       id);

	if (!separator->priv->info) {
		g_object_unref (separator);
		return;
	}

	panel_widget_set_applet_expandable (panel, GTK_WIDGET (separator),
					    FALSE, TRUE);
	panel_widget_set_applet_size_constrained (panel,
						  GTK_WIDGET (separator), TRUE);
}

void
panel_separator_create (PanelToplevel *toplevel,
			int            position)
{
	char *id;
	PanelObjectPackType pack_type = PANEL_OBJECT_PACK_START;
	int pack_index = 0;

	panel_widget_get_insert_at_pos (panel_toplevel_get_panel_widget (toplevel),
				      &pack_type, &pack_index, position);

	id = panel_profile_prepare_object (PANEL_OBJECT_SEPARATOR,
					   toplevel,
					   position, pack_type, pack_index);
	panel_profile_add_to_list (PANEL_GSETTINGS_OBJECTS, id);
	g_free (id);
}

void
panel_separator_change_background (PanelSeparator *separator)
{
	panel_background_apply_css(&separator->priv->panel->toplevel->background, GTK_WIDGET(separator));
}
