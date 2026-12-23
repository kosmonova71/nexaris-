/*
 * panel-frame.c: A frame which only draws certain edges.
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
 *
 * Authors:
 *	Mark McLoughlin <mark@skynet.ie>
 */

#include <config.h>
#include <libpanel-util/panel-color.h>

#include "panel-frame.h"
#include "nexaris-panel-compat.h"
#include "panel-typebuiltins.h"

G_DEFINE_TYPE (PanelFrame, panel_frame, GTK_TYPE_WIDGET)

enum {
	PROP_0,
	PROP_EDGES
};

static void
panel_frame_get_padding (PanelFrame *frame,
			 GtkBorder  *padding)
{
	GtkStyleContext *context;

	context = panel_widget_get_style_context (GTK_WIDGET (frame));
	panel_style_context_get_padding (context, padding);
}

static void
panel_frame_measure (GtkWidget      *widget,
		     GtkOrientation  orientation,
		     int              for_size,
		     int             *minimum,
		     int             *natural,
		     int             *minimum_baseline,
		     int             *natural_baseline)
{
	PanelFrame *frame = (PanelFrame *) widget;
	GtkBorder   padding;
	int         child_min = 0;
	int         child_nat = 0;
	int         extra = 0;

	panel_frame_get_padding (frame, &padding);

	if (frame->child && gtk_widget_get_visible (frame->child))
		gtk_widget_measure (frame->child, orientation, for_size,
				    &child_min, &child_nat,
				    NULL, NULL);

	*minimum = child_min;
	*natural = child_nat;

	if (orientation == GTK_ORIENTATION_HORIZONTAL) {
		if (frame->edges & PANEL_EDGE_LEFT)
			extra += padding.left;
		if (frame->edges & PANEL_EDGE_RIGHT)
			extra += padding.right;
	} else {
		if (frame->edges & PANEL_EDGE_TOP)
			extra += padding.top;
		if (frame->edges & PANEL_EDGE_BOTTOM)
			extra += padding.bottom;
	}

	*minimum += extra;
	*natural += extra;

	if (*minimum < 1)
		*minimum = 1;
	if (*natural < 1)
		*natural = 1;

	if (minimum_baseline)
		*minimum_baseline = -1;
	if (natural_baseline)
		*natural_baseline = -1;
}

static void
panel_frame_size_allocate (GtkWidget *widget,
			   int       width,
			   int       height,
			   int       baseline)
{
	PanelFrame *frame = (PanelFrame *) widget;
	GtkBorder   padding;
	GtkAllocation child_allocation;

	panel_frame_get_padding (frame, &padding);

	child_allocation.x      = 0;
	child_allocation.y      = 0;
	child_allocation.width  = width;
	child_allocation.height = height;

	if (frame->edges & PANEL_EDGE_LEFT) {
		child_allocation.x     += padding.left;
		child_allocation.width -= padding.left;
	}

	if (frame->edges & PANEL_EDGE_TOP) {
		child_allocation.y      += padding.top;
		child_allocation.height -= padding.top;
	}

	if (frame->edges & PANEL_EDGE_RIGHT)
		child_allocation.width -= padding.right;

	if (frame->edges & PANEL_EDGE_BOTTOM)
		child_allocation.height -= padding.bottom;

	if (child_allocation.width < 0)
		child_allocation.width = 0;
	if (child_allocation.height < 0)
		child_allocation.height = 0;

	if (frame->child && gtk_widget_get_visible (frame->child))
		gtk_widget_size_allocate (frame->child, &child_allocation, -1);
}

static void
panel_frame_shade (const GdkRGBA *color,
		   float         factor,
		   GdkRGBA      *result)
{
	result->red   = MIN (color->red   * factor, 1.0);
	result->green = MIN (color->green * factor, 1.0);
	result->blue  = MIN (color->blue  * factor, 1.0);
	result->alpha = color->alpha;
}

void
panel_frame_draw (GtkWidget      *widget,
		  cairo_t       *cr,
		  PanelFrameEdge edges)
{
	PanelFrame       *frame = (PanelFrame *) widget;
	GtkStyleContext  *context;
	GdkRGBA           bg;
	GdkRGBA           dark, light;
	GtkBorder         padding;
	int               x, y, width, height;

	if (edges == PANEL_EDGE_NONE)
		return;

	context = panel_widget_get_style_context (widget);

	width = gtk_widget_get_width (widget);
	height = gtk_widget_get_height (widget);

	panel_style_context_get_color (context, &bg);

	panel_frame_shade (&bg, 0.7, &dark);
	panel_frame_shade (&bg, 1.3, &light);

	panel_frame_get_padding (frame, &padding);

	/* Copied from gtk_default_draw_shadow() */

	x = y = 0;

	cairo_set_line_width (cr, 1);

	if (frame->edges & PANEL_EDGE_BOTTOM && padding.bottom > 0) {
		if (padding.bottom > 1) {
			gdk_cairo_set_source_rgba (cr, &dark);
			cairo_move_to (cr, x + .5, y + height - 2 + .5);
			cairo_line_to (cr, x + width - 1 - .5, y + height - 2 + .5);
			cairo_stroke (cr);

			cairo_set_source_rgb (cr, 0., 0., 0.);
			cairo_move_to (cr, x + .5, y + height - 1 - .5);
			cairo_line_to (cr, x + width - 1 - .5, y + height - 1 - .5);
			cairo_stroke (cr);
		} else {
			gdk_cairo_set_source_rgba (cr, &dark);
			cairo_move_to (cr, x + .5, y + height - 1 - .5);
			cairo_line_to (cr, x + width - 1 - .5, y + height - 1 - .5);
			cairo_stroke (cr);
		}
	}

	if (frame->edges & PANEL_EDGE_RIGHT && padding.right > 0) {
		if (padding.right > 1) {
			gdk_cairo_set_source_rgba (cr, &dark);
			cairo_move_to (cr, x + width - 2 - .5, y + .5);
			cairo_line_to (cr, x + width - 2 - .5, y + height - 1 - .5);
			cairo_stroke (cr);

			cairo_set_source_rgb (cr, 0., 0., 0.);
			cairo_move_to (cr, x + width - 1 - .5, y + .5);
			cairo_line_to (cr, x + width - 1 - .5, y + height - 1 - .5);
			cairo_stroke (cr);
		} else {
			gdk_cairo_set_source_rgba (cr, &dark);
			cairo_move_to (cr, x + width - 1 - .5, y + .5);
			cairo_line_to (cr, x + width - 1 - .5, y + height - 1 - .5);
			cairo_stroke (cr);
		}
	}

	if (frame->edges & PANEL_EDGE_TOP && padding.top > 0) {
		gdk_cairo_set_source_rgba (cr, &light);
		cairo_move_to (cr, x + .5, y + .5);
		cairo_line_to (cr, x + width - 1 - .5, y + .5);
		cairo_stroke (cr);

		if (padding.top > 1) {
			gdk_cairo_set_source_rgba (cr, &bg);
			cairo_move_to (cr, x + .5, y + 1 + .5);
			cairo_line_to (cr, x + width - 1 - .5, y + 1 + .5);
			cairo_stroke (cr);
		}
	}

	if (frame->edges & PANEL_EDGE_LEFT && padding.left > 0) {
		gdk_cairo_set_source_rgba (cr, &light);
		cairo_move_to (cr, x + .5, y + .5);
		cairo_line_to (cr, x + .5, y + height - 1 - .5);
		cairo_stroke (cr);

		if (padding.left > 1) {
			gdk_cairo_set_source_rgba (cr, &bg);
			cairo_move_to (cr, x + 1 + .5, y + .5);
			cairo_line_to (cr, x + 1 + .5, y + height - 1 - .5);
			cairo_stroke (cr);
		}
	}
}

static void
panel_frame_snapshot (GtkWidget   *widget,
		      GtkSnapshot *snapshot)
{
	PanelFrame      *frame = (PanelFrame *) widget;
	int              width;
	int              height;
	cairo_t         *cr;
	GskRenderNode   *node;
	graphene_rect_t  bounds;

	width = gtk_widget_get_width (widget);
	height = gtk_widget_get_height (widget);

	bounds = GRAPHENE_RECT_INIT (0, 0, width, height);
	node = gsk_cairo_node_new (&bounds);
	cr = gsk_cairo_node_get_draw_context (node);

	panel_frame_draw (widget, cr, frame->edges);

	gtk_snapshot_append_node (snapshot, node);
	gsk_render_node_unref (node);

	if (frame->child && gtk_widget_get_visible (frame->child))
		gtk_widget_snapshot_child (widget, frame->child, snapshot);
}

static void
panel_frame_set_property (GObject      *object,
			  guint         prop_id,
			  const GValue *value,
			  GParamSpec   *pspec)
{
	PanelFrame *frame;

	g_return_if_fail (PANEL_IS_FRAME (object));

	frame = PANEL_FRAME (object);

	switch (prop_id) {
	case PROP_EDGES:
		panel_frame_set_edges (frame, g_value_get_enum (value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
		break;
	}
}

static void
panel_frame_get_property (GObject    *object,
			  guint       prop_id,
			  GValue     *value,
			  GParamSpec *pspec)
{
	PanelFrame *frame;

	g_return_if_fail (PANEL_IS_FRAME (object));

	frame = PANEL_FRAME (object);

	switch (prop_id) {
	case PROP_EDGES:
		g_value_set_enum (value, frame->edges);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
		break;
	}
}

static void
panel_frame_class_init (PanelFrameClass *klass)
{
	GObjectClass   *gobject_class   = (GObjectClass    *) klass;
	GtkWidgetClass *widget_class    = (GtkWidgetClass  *) klass;

	gobject_class->set_property = panel_frame_set_property;
        gobject_class->get_property = panel_frame_get_property;

	widget_class->measure       = panel_frame_measure;
	widget_class->size_allocate = panel_frame_size_allocate;
	widget_class->snapshot      = panel_frame_snapshot;

	gtk_widget_class_set_css_name (widget_class, "PanelFrame");

	g_object_class_install_property (
		gobject_class,
		PROP_EDGES,
		g_param_spec_enum (
			"edges",
			"Edges",
			"Which edges to draw",
			PANEL_TYPE_FRAME_EDGE,
			PANEL_EDGE_NONE,
			G_PARAM_READWRITE | G_PARAM_CONSTRUCT));
}

static void
panel_frame_init (PanelFrame *frame)
{
	frame->edges = PANEL_EDGE_NONE;
}

GtkWidget *
panel_frame_new (PanelFrameEdge edges)
{
	return g_object_new (PANEL_TYPE_FRAME, "edges", edges, NULL);
}

void
panel_frame_set_edges (PanelFrame     *frame,
		       PanelFrameEdge  edges)
{
	g_return_if_fail (PANEL_IS_FRAME (frame));

	if (frame->edges == edges)
		return;

	frame->edges = edges;

	gtk_widget_queue_resize (GTK_WIDGET (frame));

	g_object_notify (G_OBJECT (frame), "edges");
}

PanelFrameEdge
panel_frame_get_edges (PanelFrame *frame)
{
	g_return_val_if_fail (PANEL_IS_FRAME (frame), 0);

	return frame->edges;
}
