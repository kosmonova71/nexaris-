/* -*- Mode: C; indent-tabs-mode: t; c-basic-offset: 8; tab-width: 8 -*- */

/* eel-background-box.c - an event box that renders an eel background

   Copyright (C) 2002 Sun Microsystems, Inc.

   The Nexaris Library is free software; you can redistribute it and/or
   modify it under the terms of the GNU Library General Public License as
   published by the Free Software Foundation; either version 2 of the
   License, or (at your option) any later version.

   The Nexaris Library is distributed in the hope that it will be useful,
   but WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
   Library General Public License for more details.

   You should have received a copy of the GNU Library General Public
   License along with the Nexaris Library; see the file COPYING.LIB.  If not,
   write to the Free Software Foundation, Inc., 51 Franklin St, Fifth Floor,
   Boston, MA 02110-1301, USA.

   Author: Dave Camp <dave@ximian.com>
*/

#include <config.h>
#include "eel-background-box.h"

#include "eel-background.h"

/* GTK4: GtkEventBox is gone; EelBackgroundBox is a plain GtkWidget that
 * renders an EelBackground behind its single child.  Children are added
 * with gtk_widget_set_parent() and found via sibling iteration. */
G_DEFINE_TYPE (EelBackgroundBox, eel_background_box, GTK_TYPE_WIDGET)

static GtkWidget *
eel_background_box_get_child (GtkWidget *widget)
{
    return gtk_widget_get_first_child (widget);
}

static void
eel_background_box_measure (GtkWidget      *widget,
                            GtkOrientation  orientation,
                            int             for_size,
                            int            *minimum,
                            int            *natural,
                            int            *minimum_baseline,
                            int            *natural_baseline)
{
    GtkWidget *child = eel_background_box_get_child (widget);

    if (child != NULL && gtk_widget_get_visible (child))
        gtk_widget_measure (child, orientation, for_size,
                            minimum, natural,
                            minimum_baseline, natural_baseline);
    else
    {
        *minimum = 0;
        *natural = 0;
        if (minimum_baseline)
            *minimum_baseline = -1;
        if (natural_baseline)
            *natural_baseline = -1;
    }
}

static void
eel_background_box_size_allocate (GtkWidget *widget,
                                  int        width,
                                  int        height,
                                  int        baseline)
{
    GtkWidget *child = eel_background_box_get_child (widget);
    GtkAllocation child_allocation;

    if (child == NULL)
        return;

    child_allocation.x = 0;
    child_allocation.y = 0;
    child_allocation.width = width;
    child_allocation.height = height;

    gtk_widget_size_allocate (child, &child_allocation, -1);
}

static void
eel_background_box_snapshot (GtkWidget   *widget,
                             GtkSnapshot *snapshot)
{
    GtkWidget *child;
    cairo_t *cr;
    graphene_rect_t bounds;

    /* Draw the EelBackground first, then the child on top of it. */
    graphene_rect_init (&bounds, 0, 0,
                        gtk_widget_get_width (widget),
                        gtk_widget_get_height (widget));
    cr = gtk_snapshot_append_cairo (snapshot, &bounds);
    eel_background_draw (widget, cr);
    cairo_destroy (cr);

    for (child = gtk_widget_get_first_child (widget); child != NULL;
         child = gtk_widget_get_next_sibling (child))
    {
        if (gtk_widget_get_visible (child))
            gtk_widget_snapshot_child (widget, child, snapshot);
    }
}

static void
eel_background_box_init (EelBackgroundBox *box)
{
}

static void
eel_background_box_class_init (EelBackgroundBoxClass *klass)
{
    GtkWidgetClass *widget_class = GTK_WIDGET_CLASS (klass);

    widget_class->measure = eel_background_box_measure;
    widget_class->size_allocate = eel_background_box_size_allocate;
    widget_class->snapshot = eel_background_box_snapshot;
}

GtkWidget*
eel_background_box_new (void)
{
    EelBackgroundBox *background_box;

    background_box = EEL_BACKGROUND_BOX (g_object_new (eel_background_box_get_type (), NULL));

    return GTK_WIDGET (background_box);
}
