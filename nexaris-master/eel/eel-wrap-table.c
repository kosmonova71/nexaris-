/* -*- Mode: C; indent-tabs-mode: t; c-basic-offset: 8; tab-width: 8 -*- */

/* eel-wrap-box.c - A table that can wrap its contents as needed.

   Copyright (C) 2000 Eazel, Inc.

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

   Authors: Ramiro Estrugo <ramiro@eazel.com>
*/

#include <config.h>
#include "eel-wrap-table.h"

#include "eel-art-extensions.h"
#include "eel-art-gtk-extensions.h"
#include "eel-gtk-extensions.h"
#include <gtk/gtk.h>

/* Arguments */
enum
{
    PROP_0,
    PROP_X_SPACING,
    PROP_Y_SPACING,
    PROP_X_JUSTIFICATION,
    PROP_Y_JUSTIFICATION,
    PROP_HOMOGENEOUS
};

/* Detail member struct */
struct EelWrapTablePrivate
{
    guint x_spacing;
    guint y_spacing;
    EelJustification x_justification;
    EelJustification y_justification;
    gboolean homogeneous;

    guint is_scrolled : 1;
    guint cols;
};

/* GTK4: children are tracked by GTK itself via gtk_widget_set_parent();
 * iterate them with gtk_widget_get_first_child()/gtk_widget_get_next_sibling(). */

/* Private EelWrapTable methods */
static void eel_wrap_table_measure (GtkWidget      *widget,
                                    GtkOrientation  orientation,
                                    int             for_size,
                                    int            *minimum,
                                    int            *natural,
                                    int            *minimum_baseline,
                                    int            *natural_baseline);
static void eel_wrap_table_size_allocate (GtkWidget      *widget,
                                          int             width,
                                          int             height,
                                          int             baseline);
static void eel_wrap_table_snapshot (GtkWidget   *widget,
                                     GtkSnapshot *snapshot);

static EelDimensions wrap_table_get_max_child_dimensions (const EelWrapTable  *wrap_table);
static EelDimensions wrap_table_get_content_dimensions   (const EelWrapTable  *wrap_table,
                                                          int                  width);
static EelIRect      wrap_table_get_content_bounds       (const EelWrapTable  *wrap_table);
static void          wrap_table_measure_child            (GtkWidget           *child,
                                                          int                 *width,
                                                          int                 *height);
static void          wrap_table_layout                   (EelWrapTable        *wrap_table,
                                                          int                  width,
                                                          int                  height);

G_DEFINE_TYPE_WITH_PRIVATE (EelWrapTable, eel_wrap_table, GTK_TYPE_WIDGET)

static void
eel_wrap_table_init (EelWrapTable *wrap_table)
{
    wrap_table->details = eel_wrap_table_get_instance_private (wrap_table);
    wrap_table->details->x_justification = EEL_JUSTIFICATION_BEGINNING;
    wrap_table->details->y_justification = EEL_JUSTIFICATION_END;
    wrap_table->details->cols = 1;
}

static void
eel_wrap_table_dispose (GObject *object)
{
    EelWrapTable *wrap_table = EEL_WRAP_TABLE (object);
    GtkWidget *child;

    /* Unparent all children */
    child = gtk_widget_get_first_child (GTK_WIDGET (wrap_table));
    while (child != NULL)
    {
        GtkWidget *next = gtk_widget_get_next_sibling (child);
        gtk_widget_unparent (child);
        child = next;
    }

    G_OBJECT_CLASS (eel_wrap_table_parent_class)->dispose (object);
}

/* GObjectClass methods */

static void
eel_wrap_table_set_property (GObject      *object,
                             guint         property_id,
                             const GValue *value,
                             GParamSpec   *pspec)
{
    EelWrapTable *wrap_table;

    g_assert (EEL_IS_WRAP_TABLE (object));

    wrap_table = EEL_WRAP_TABLE (object);

    switch (property_id)
    {
    case PROP_X_SPACING:
        eel_wrap_table_set_x_spacing (wrap_table, g_value_get_uint (value));
        break;

    case PROP_Y_SPACING:
        eel_wrap_table_set_y_spacing (wrap_table, g_value_get_uint (value));
        break;

    case PROP_X_JUSTIFICATION:
        eel_wrap_table_set_x_justification (wrap_table, g_value_get_enum (value));
        break;

    case PROP_Y_JUSTIFICATION:
        eel_wrap_table_set_y_justification (wrap_table, g_value_get_enum (value));
        break;

    case PROP_HOMOGENEOUS:
        eel_wrap_table_set_homogeneous (wrap_table, g_value_get_boolean (value));
        break;

    default:
        g_assert_not_reached ();
    }
}

static void
eel_wrap_table_get_property (GObject    *object,
                             guint       property_id,
                             GValue     *value,
                             GParamSpec *pspec)
{
    EelWrapTable *wrap_table;

    g_assert (EEL_IS_WRAP_TABLE (object));

    wrap_table = EEL_WRAP_TABLE (object);

    switch (property_id)
    {
    case PROP_X_SPACING:
        g_value_set_uint (value, eel_wrap_table_get_x_spacing (wrap_table));
        break;

    case PROP_Y_SPACING:
        g_value_set_uint (value, eel_wrap_table_get_y_spacing (wrap_table));
        break;

    case PROP_X_JUSTIFICATION:
        g_value_set_enum (value, eel_wrap_table_get_x_justification (wrap_table));
        break;

    case PROP_Y_JUSTIFICATION:
        g_value_set_enum (value, eel_wrap_table_get_y_justification (wrap_table));
        break;

    case PROP_HOMOGENEOUS:
        g_value_set_boolean (value, eel_wrap_table_get_homogeneous (wrap_table));
        break;

    default:
        g_assert_not_reached ();
    }
}

/* GtkWidgetClass methods */

/* Measure the content size.  Width is flexible (fills available space),
 * height is the wrapped content height. */
static void
eel_wrap_table_measure (GtkWidget      *widget,
                        GtkOrientation  orientation,
                        int             for_size,
                        int            *minimum,
                        int            *natural,
                        int            *minimum_baseline,
                        int            *natural_baseline)
{
    EelWrapTable *wrap_table = EEL_WRAP_TABLE (widget);
    EelDimensions content_dimensions;

    g_assert (EEL_IS_WRAP_TABLE (widget));

    content_dimensions = wrap_table_get_content_dimensions (wrap_table, for_size);

    if (orientation == GTK_ORIENTATION_HORIZONTAL)
    {
        /* Use as much width as is available */
        *minimum = 0;
        *natural = for_size > 0 ? for_size : content_dimensions.width;
    }
    else
    {
        *minimum = content_dimensions.height;
        *natural = content_dimensions.height;
    }

    if (minimum_baseline)
        *minimum_baseline = -1;
    if (natural_baseline)
        *natural_baseline = -1;
}

static void
eel_wrap_table_size_allocate (GtkWidget *widget,
                              int        width,
                              int        height,
                              int        baseline)
{
    EelWrapTable *wrap_table = EEL_WRAP_TABLE (widget);

    g_assert (EEL_IS_WRAP_TABLE (widget));

    wrap_table_layout (wrap_table, width, height);
}

static void
eel_wrap_table_snapshot (GtkWidget   *widget,
                         GtkSnapshot *snapshot)
{
    EelWrapTable *wrap_table = EEL_WRAP_TABLE (widget);
    GtkWidget *child;

    g_assert (EEL_IS_WRAP_TABLE (widget));

    for (child = gtk_widget_get_first_child (widget); child != NULL;
         child = gtk_widget_get_next_sibling (child))
    {
        if (gtk_widget_get_visible (child))
            gtk_widget_snapshot_child (widget, child, snapshot);
    }
}

/* Public API to add a child (gtk_container_add() can't reach our child
 * tracking since GTK4 has no GtkContainer vfuncs; children added via
 * gtk_widget_set_parent() are still found via sibling iteration). */
void
eel_wrap_table_add (GtkWidget *wrap_table_widget, GtkWidget *child)
{
    g_return_if_fail (EEL_IS_WRAP_TABLE (wrap_table_widget));
    g_return_if_fail (GTK_IS_WIDGET (child));

    gtk_widget_set_parent (child, wrap_table_widget);

    if (gtk_widget_get_realized (wrap_table_widget))
        gtk_widget_queue_resize (wrap_table_widget);
}

void
eel_wrap_table_remove (GtkWidget *wrap_table_widget, GtkWidget *child)
{
    EelWrapTable *wrap_table;
    gboolean child_was_visible;

    g_return_if_fail (EEL_IS_WRAP_TABLE (wrap_table_widget));
    g_return_if_fail (GTK_IS_WIDGET (child));

    wrap_table = EEL_WRAP_TABLE (wrap_table_widget);
    child_was_visible = gtk_widget_get_visible (child);

    gtk_widget_unparent (child);

    if (child_was_visible)
        gtk_widget_queue_resize (wrap_table_widget);
}

/* Class init methods */
static void
eel_wrap_table_class_init (EelWrapTableClass *wrap_table_class)
{
    GObjectClass *gobject_class = G_OBJECT_CLASS (wrap_table_class);
    GtkWidgetClass *widget_class = GTK_WIDGET_CLASS (wrap_table_class);

    /* GObjectClass */
    gobject_class->dispose = eel_wrap_table_dispose;
    gobject_class->set_property = eel_wrap_table_set_property;
    gobject_class->get_property = eel_wrap_table_get_property;

    /* GtkWidgetClass */
    widget_class->measure = eel_wrap_table_measure;
    widget_class->size_allocate = eel_wrap_table_size_allocate;
    widget_class->snapshot = eel_wrap_table_snapshot;

    /* Arguments */
    g_object_class_install_property
    (gobject_class,
     PROP_X_SPACING,
     g_param_spec_uint ("x_spacing", NULL, NULL,
                        0, G_MAXINT, 0, G_PARAM_READWRITE));

    g_object_class_install_property
    (gobject_class,
     PROP_Y_SPACING,
     g_param_spec_uint ("y_spacing", NULL, NULL,
                        0, G_MAXINT, 0, G_PARAM_READWRITE));

    g_object_class_install_property
    (gobject_class,
     PROP_X_JUSTIFICATION,
     g_param_spec_enum ("x_justification", NULL, NULL,
                        GTK_TYPE_JUSTIFICATION,
                        GTK_JUSTIFY_LEFT,
                        G_PARAM_READWRITE));

    g_object_class_install_property
    (gobject_class,
     PROP_Y_JUSTIFICATION,
     g_param_spec_enum ("y_justification", NULL, NULL,
                        GTK_TYPE_JUSTIFICATION,
                        GTK_JUSTIFY_LEFT,
                        G_PARAM_READWRITE));

    g_object_class_install_property
    (gobject_class,
     PROP_HOMOGENEOUS,
     g_param_spec_boolean ("homogeneous", NULL, NULL,
                           FALSE, G_PARAM_READWRITE));
}

/* Private EelWrapTable methods */

static int
wrap_table_get_num_fitting (int available,
                            int spacing,
                            int max_child_size)
{
    int num;

    g_assert (max_child_size > 0);
    g_assert (spacing >= 0);

    available = MAX (available, 0);

    num = (available + spacing) / (max_child_size + spacing);
    num = MAX (num, 1);

    return num;
}

static void
wrap_table_measure_child (GtkWidget *child, int *width, int *height)
{
    int min_w, nat_w, min_h, nat_h;

    gtk_widget_measure (child, GTK_ORIENTATION_HORIZONTAL, -1,
                        &min_w, &nat_w, NULL, NULL);
    gtk_widget_measure (child, GTK_ORIENTATION_VERTICAL, -1,
                        &min_h, &nat_h, NULL, NULL);

    *width = nat_w;
    *height = nat_h;
}

/* Compute the wrapped content height for a given width.  If width <= 0,
 * the widget's current width is used. */
static EelDimensions
wrap_table_get_content_dimensions (const EelWrapTable *wrap_table, int width)
{
    EelDimensions content_dimensions;
    guint num_children;
    int widget_width;

    content_dimensions = eel_dimensions_empty;

    num_children = eel_wrap_table_get_num_children (wrap_table);

    if (num_children > 0)
    {
        EelDimensions max_child_dimensions;
        int num_cols;
        int num_rows;

        if (width > 0)
            widget_width = width;
        else
            widget_width = gtk_widget_get_width (GTK_WIDGET (wrap_table));

        max_child_dimensions = wrap_table_get_max_child_dimensions (wrap_table);
        max_child_dimensions.width = MAX (max_child_dimensions.width, 1);
        max_child_dimensions.height = MAX (max_child_dimensions.height, 1);

        num_cols = wrap_table_get_num_fitting (widget_width,
                                               wrap_table->details->x_spacing,
                                               max_child_dimensions.width);
        num_rows = num_children / num_cols;
        num_rows = MAX (num_rows, 1);

        if ((num_children % num_rows) > 0)
        {
            num_rows++;
        }

        content_dimensions.width = widget_width;
        content_dimensions.height = num_rows * max_child_dimensions.height;

        content_dimensions.width += (num_cols - 1) * wrap_table->details->x_spacing;
        content_dimensions.height += (num_rows - 1) * wrap_table->details->y_spacing;
    }

    return content_dimensions;
}

static EelIRect
wrap_table_get_content_bounds (const EelWrapTable *wrap_table)
{
    EelIRect content_bounds;
    int width, height;

    g_assert (EEL_IS_WRAP_TABLE (wrap_table));

    /* GTK4 has no container border-width; content fills the widget. */
    width = gtk_widget_get_width (GTK_WIDGET (wrap_table));
    height = gtk_widget_get_height (GTK_WIDGET (wrap_table));

    content_bounds.x0 = 0;
    content_bounds.y0 = 0;
    content_bounds.x1 = width;
    content_bounds.y1 = height;

    return content_bounds;
}

static EelDimensions
wrap_table_get_max_child_dimensions (const EelWrapTable *wrap_table)
{
    EelDimensions max_dimensions;
    GtkWidget *child;

    g_assert (EEL_IS_WRAP_TABLE (wrap_table));

    max_dimensions = eel_dimensions_empty;

    for (child = gtk_widget_get_first_child (GTK_WIDGET (wrap_table));
         child != NULL; child = gtk_widget_get_next_sibling (child))
    {
        if (gtk_widget_get_visible (child))
        {
            int width, height;
            EelDimensions child_dimensions;

            wrap_table_measure_child (child, &width, &height);

            child_dimensions.width = width;
            child_dimensions.height = height;

            max_dimensions.width = MAX (max_dimensions.width, child_dimensions.width);
            max_dimensions.height = MAX (max_dimensions.height, child_dimensions.height);
        }
    }

    return max_dimensions;
}

static void
wrap_table_layout (EelWrapTable *wrap_table, int width, int height)
{
    GtkWidget *item;
    EelIPoint pos;
    EelDimensions max_child_dimensions;
    EelIRect content_bounds;
    guint num_cols;
    GtkAllocation item_allocation;

    g_assert (EEL_IS_WRAP_TABLE (wrap_table));

    max_child_dimensions = wrap_table_get_max_child_dimensions (wrap_table);
    max_child_dimensions.width = MAX (max_child_dimensions.width, 1);
    max_child_dimensions.height = MAX (max_child_dimensions.height, 1);

    content_bounds = wrap_table_get_content_bounds (wrap_table);
    pos.x = content_bounds.x0;
    pos.y = content_bounds.y0;

    num_cols = wrap_table_get_num_fitting (width,
                                           wrap_table->details->x_spacing,
                                           max_child_dimensions.width);
    if (num_cols != wrap_table->details->cols)
    {
        wrap_table->details->cols = num_cols;
        gtk_widget_queue_resize (GTK_WIDGET (wrap_table));
        return;
    }

    for (item = gtk_widget_get_first_child (GTK_WIDGET (wrap_table));
         item != NULL; item = gtk_widget_get_next_sibling (item))
    {
        if (!gtk_widget_get_visible (item))
            continue;

        memset (&item_allocation, 0, sizeof (item_allocation));

        if (wrap_table->details->homogeneous)
        {
            item_allocation.x = pos.x;
            item_allocation.y = pos.y;
            item_allocation.width = max_child_dimensions.width;
            item_allocation.height = max_child_dimensions.height;

            if ((pos.x + max_child_dimensions.width) > content_bounds.x1)
            {
                pos.x = content_bounds.x0 + wrap_table->details->x_spacing + max_child_dimensions.width;
                pos.y += (max_child_dimensions.height + wrap_table->details->y_spacing);
                item_allocation.x = content_bounds.x0;
                item_allocation.y = pos.y;
            }
            else
            {
                pos.x += (wrap_table->details->x_spacing + max_child_dimensions.width);
            }
        }
        else
        {
            int child_width, child_height;

            wrap_table_measure_child (item, &child_width, &child_height);

            item_allocation.x = pos.x;
            item_allocation.y = pos.y;
            item_allocation.width = child_width;
            item_allocation.height = child_height;

            g_assert (item_allocation.width <= max_child_dimensions.width);
            g_assert (item_allocation.height <= max_child_dimensions.height);

            if ((pos.x + max_child_dimensions.width) > content_bounds.x1)
            {
                pos.x = content_bounds.x0 + wrap_table->details->x_spacing + max_child_dimensions.width;
                pos.y += (max_child_dimensions.height + wrap_table->details->y_spacing);
                item_allocation.x = content_bounds.x0;
                item_allocation.y = pos.y;
            }
            else
            {
                pos.x += (wrap_table->details->x_spacing + max_child_dimensions.width);
            }

            switch (wrap_table->details->x_justification)
            {
            case EEL_JUSTIFICATION_MIDDLE:
                item_allocation.x += (max_child_dimensions.width - item_allocation.width) / 2;
                break;
            case EEL_JUSTIFICATION_END:
                item_allocation.x += (max_child_dimensions.width - item_allocation.width);
                break;
            default:
                break;
            }

            switch (wrap_table->details->y_justification)
            {
            case EEL_JUSTIFICATION_MIDDLE:
                item_allocation.y += (max_child_dimensions.height - item_allocation.height) / 2;
                break;
            case EEL_JUSTIFICATION_END:
                item_allocation.y += (max_child_dimensions.height - item_allocation.height);
                break;
            default:
                break;
            }
        }

        gtk_widget_size_allocate (item, &item_allocation, -1);
    }
}

/**
 * eel_wrap_table_new:
 *
 */
GtkWidget*
eel_wrap_table_new (gboolean homogeneous)
{
    EelWrapTable *wrap_table;

    wrap_table = EEL_WRAP_TABLE (g_object_new (eel_wrap_table_get_type (), NULL));

    eel_wrap_table_set_homogeneous (wrap_table, homogeneous);

    return GTK_WIDGET (wrap_table);
}

/**
 * eel_wrap_table_set_x_spacing:
 * @wrap_table: A EelWrapTable.
 * @x_spacing: The new horizontal spacing between wraps.
 *
 */
void
eel_wrap_table_set_x_spacing (EelWrapTable *wrap_table,
                              guint x_spacing)
{
    g_return_if_fail (EEL_IS_WRAP_TABLE (wrap_table));

    if (wrap_table->details->x_spacing == x_spacing)
    {
        return;
    }

    wrap_table->details->x_spacing = x_spacing;

    gtk_widget_queue_resize (GTK_WIDGET (wrap_table));
}

/**
 * eel_wrap_table_get_item_spacing:
 * @wrap_table: A EelWrapTable.
 *
 * Returns: The horizontal spacing between wraps.
 */
guint
eel_wrap_table_get_x_spacing (const EelWrapTable *wrap_table)
{
    g_return_val_if_fail (EEL_IS_WRAP_TABLE (wrap_table), 0);

    return wrap_table->details->x_spacing;
}

/**
 * eel_wrap_table_set_y_spacing:
 * @wrap_table: A EelWrapTable.
 * @y_spacing: The new horizontal spacing between wraps.
 *
 */
void
eel_wrap_table_set_y_spacing (EelWrapTable *wrap_table,
                              guint y_spacing)
{
    g_return_if_fail (EEL_IS_WRAP_TABLE (wrap_table));

    if (wrap_table->details->y_spacing == y_spacing)
    {
        return;
    }

    wrap_table->details->y_spacing = y_spacing;

    gtk_widget_queue_resize (GTK_WIDGET (wrap_table));
}

/**
 * eel_wrap_table_get_item_spacing:
 * @wrap_table: A EelWrapTable.
 *
 * Returns: The horizontal spacing between wraps.
 */
guint
eel_wrap_table_get_y_spacing (const EelWrapTable *wrap_table)
{
    g_return_val_if_fail (EEL_IS_WRAP_TABLE (wrap_table), 0);

    return wrap_table->details->y_spacing;
}

/**
 * eel_wrap_table_find_child_at_event_point:
 * @wrap_table: A EelWrapTable.
 * @x: Event x;
 * @y: Event y;
 *
 * Returns: Child found at given coordinates or NULL of no child is found.
 */
GtkWidget *
eel_wrap_table_find_child_at_event_point (const EelWrapTable *wrap_table,
        int x,
        int y)
{
    GtkWidget *child;

    g_return_val_if_fail (EEL_IS_WRAP_TABLE (wrap_table), NULL);

    for (child = gtk_widget_get_first_child (GTK_WIDGET (wrap_table));
         child != NULL; child = gtk_widget_get_next_sibling (child))
    {
        if (gtk_widget_get_visible (child))
        {
            EelIRect child_bounds;

            child_bounds = eel_gtk_widget_get_bounds (child);

            if (eel_irect_contains_point (child_bounds, x, y))
            {
                return child;
            }
        }
    }

    return NULL;
}

/**
 * eel_wrap_table_set_x_justification:
 * @wrap_table: A EelWrapTable.
 * @x_justification: The new horizontal justification between wraps.
 *
 */
void
eel_wrap_table_set_x_justification (EelWrapTable *wrap_table,
                                    EelJustification x_justification)
{
    g_return_if_fail (EEL_IS_WRAP_TABLE (wrap_table));
    g_return_if_fail (x_justification >= EEL_JUSTIFICATION_BEGINNING);
    g_return_if_fail (x_justification <= EEL_JUSTIFICATION_END);

    if (wrap_table->details->x_justification == x_justification)
    {
        return;
    }

    wrap_table->details->x_justification = x_justification;
    gtk_widget_queue_resize (GTK_WIDGET (wrap_table));
}

/**
 * eel_wrap_table_get_item_justification:
 * @wrap_table: A EelWrapTable.
 *
 * Returns: The horizontal justification between wraps.
 */
EelJustification
eel_wrap_table_get_x_justification (const EelWrapTable *wrap_table)
{
    g_return_val_if_fail (EEL_IS_WRAP_TABLE (wrap_table), 0);

    return wrap_table->details->x_justification;
}

/**
 * eel_wrap_table_set_y_justification:
 * @wrap_table: A EelWrapTable.
 * @y_justification: The new horizontal justification between wraps.
 *
 */
void
eel_wrap_table_set_y_justification (EelWrapTable *wrap_table,
                                    EelJustification y_justification)
{
    g_return_if_fail (EEL_IS_WRAP_TABLE (wrap_table));
    g_return_if_fail (y_justification >= EEL_JUSTIFICATION_BEGINNING);
    g_return_if_fail (y_justification <= EEL_JUSTIFICATION_END);

    if (wrap_table->details->y_justification == y_justification)
    {
        return;
    }

    wrap_table->details->y_justification = y_justification;
    gtk_widget_queue_resize (GTK_WIDGET (wrap_table));
}

/**
 * eel_wrap_table_get_item_justification:
 * @wrap_table: A EelWrapTable.
 *
 * Returns: The horizontal justification between wraps.
 */
EelJustification
eel_wrap_table_get_y_justification (const EelWrapTable *wrap_table)
{
    g_return_val_if_fail (EEL_IS_WRAP_TABLE (wrap_table), 0);

    return wrap_table->details->y_justification;
}

/**
 * eel_wrap_table_set_homogeneous:
 * @wrap_table: A EelWrapTable.
 * @homogeneous: The new horizontal spacing between wraps.
 *
 */
void
eel_wrap_table_set_homogeneous (EelWrapTable *wrap_table,
                                gboolean homogeneous)
{
    if (EEL_IS_WRAP_TABLE (wrap_table) &&
        wrap_table->details->homogeneous != homogeneous)
    {
        wrap_table->details->homogeneous = homogeneous;
        gtk_widget_queue_resize (GTK_WIDGET (wrap_table));
    }
}

/**
 * eel_wrap_table_get_item_spacing:
 * @wrap_table: A EelWrapTable.
 *
 * Returns: The horizontal spacing between wraps.
 */
gboolean
eel_wrap_table_get_homogeneous (const EelWrapTable *wrap_table)
{
    g_return_val_if_fail (EEL_IS_WRAP_TABLE (wrap_table), FALSE);

    return wrap_table->details->homogeneous;
}

/**
 * eel_wrap_table_reorder_child:
 * @wrap_table: A EelWrapTable.
 * @child: Child to reorder.
 * @position: New position to put child at.
 *
 * Reorder the given chilren into the given position.
 *
 * Position is interpreted as follows:
 *
 *  0 - Place child at start of table.
 * -1 - Place child at end of table.
 *  n - Place child at nth position.  Count starts at 0.
 */
void
eel_wrap_table_reorder_child (EelWrapTable *wrap_table,
                              GtkWidget *child,
                              int position)
{
    GtkWidget *sibling;
    int index;
    gboolean found_child = FALSE;
    guint num_children;

    g_return_if_fail (EEL_IS_WRAP_TABLE (wrap_table));
    g_return_if_fail (gtk_widget_get_first_child (GTK_WIDGET (wrap_table)) != NULL);

    num_children = eel_wrap_table_get_num_children (wrap_table);

    if (position == -1)
    {
        position = num_children - 1;
    }

    g_return_if_fail (position >= 0);
    g_return_if_fail ((guint) position < num_children);

    /* verify child is ours and count position */
    index = 0;
    for (sibling = gtk_widget_get_first_child (GTK_WIDGET (wrap_table));
         sibling != NULL; sibling = gtk_widget_get_next_sibling (sibling))
    {
        if (sibling == child)
            found_child = TRUE;
        index++;
    }

    g_return_if_fail (found_child);

    /* GTK4: remove the child then re-insert it at the target position. */
    gtk_widget_unparent (child);

    {
        GtkWidget *target = NULL;
        int i = 0;

        for (sibling = gtk_widget_get_first_child (GTK_WIDGET (wrap_table));
             sibling != NULL; sibling = gtk_widget_get_next_sibling (sibling))
        {
            if (i == position)
            {
                target = sibling;
                break;
            }
            i++;
        }

        /* insert_before with NULL sibling appends at the end */
        gtk_widget_insert_before (child, GTK_WIDGET (wrap_table), target);
    }

    gtk_widget_queue_resize (GTK_WIDGET (wrap_table));
}

/**
 * eel_wrap_table_get_num_children:
 * @wrap_table: A EelWrapTable.
 *
 * Returns: The number of children being managed by the wrap table.
 */
guint
eel_wrap_table_get_num_children (const EelWrapTable *wrap_table)
{
    GtkWidget *child;
    guint count = 0;

    g_return_val_if_fail (EEL_IS_WRAP_TABLE (wrap_table), 0);

    for (child = gtk_widget_get_first_child (GTK_WIDGET (wrap_table));
         child != NULL; child = gtk_widget_get_next_sibling (child))
        count++;

    return count;
}

GtkWidget *
eel_scrolled_wrap_table_new (gboolean homogeneous,
                             GtkShadowType shadow_type,
                             GtkWidget **wrap_table_out)
{
    GtkWidget *scrolled_window;
    GtkWidget *wrap_table;
    GtkWidget *viewport;

    g_return_val_if_fail (wrap_table_out != NULL, NULL);

    scrolled_window = gtk_scrolled_window_new ();
    gtk_scrolled_window_set_policy (GTK_SCROLLED_WINDOW (scrolled_window),
                                    GTK_POLICY_NEVER,
                                    GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_overlay_scrolling (GTK_SCROLLED_WINDOW (scrolled_window), FALSE);

    wrap_table = eel_wrap_table_new (homogeneous);
    gtk_scrolled_window_set_child (GTK_SCROLLED_WINDOW (scrolled_window),
                                   wrap_table);

    gtk_widget_set_visible (wrap_table, TRUE);

    EEL_WRAP_TABLE (wrap_table)->details->is_scrolled = 1;

    *wrap_table_out = wrap_table;
    return scrolled_window;
}
