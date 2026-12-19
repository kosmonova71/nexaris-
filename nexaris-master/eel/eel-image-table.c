/* -*- Mode: C; indent-tabs-mode: t; c-basic-offset: 8; tab-width: 8 -*- */

/* eel-image-table.c - An image table.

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
#include "eel-image-table.h"

#include "eel-art-extensions.h"
#include "eel-art-gtk-extensions.h"
#include "eel-gtk-extensions.h"
#include "eel-labeled-image.h"
#include "eel-marshal.h"
#include <gtk/gtk.h>

/* Arguments */
enum
{
    ARG_0,
    ARG_CHILD_UNDER_POINTER
};

/* Detail member struct */
struct EelImageTablePrivate
{
    GtkWidget *child_under_pointer;
    GtkWidget *child_being_pressed;
};

/* Signals */
typedef enum
{
    CHILD_ENTER,
    CHILD_LEAVE,
    CHILD_PRESSED,
    CHILD_RELEASED,
    CHILD_CLICKED,
    LAST_SIGNAL
} ImageTableSignals;

/* Signals */
static guint image_table_signals[LAST_SIGNAL] = { 0 };

/* GTK4: pointer tracking is done with event controllers attached to the
 * image table widget itself; motion/press/release coordinates are
 * delivered relative to the widget, matching the child bounds used by
 * eel_wrap_table_find_child_at_event_point(). */

/* Private EelImageTable methods */
static void     image_table_set_child_ptr           (GtkWidget          **slot,
        GtkWidget           *child);
static gboolean image_table_motion_enter_event         (GtkEventControllerMotion *controller,
        gdouble             x,
        gdouble             y,
        gpointer            user_data);
static gboolean image_table_motion_leave_event         (GtkEventControllerMotion *controller,
        gdouble             x,
        gdouble             y,
        gpointer            user_data);
static gboolean image_table_motion_notify_event        (GtkEventControllerMotion *controller,
        gdouble             x,
        gdouble             y,
        gpointer            user_data);
static void     image_table_button_press_event         (GtkGestureClick     *gesture,
        int                 n_press,
        double              x,
        double              y,
        gpointer            user_data);
static void     image_table_button_release_event       (GtkGestureClick     *gesture,
        int                 n_press,
        double              x,
        double              y,
        gpointer            user_data);

G_DEFINE_TYPE_WITH_PRIVATE (EelImageTable, eel_image_table, EEL_TYPE_WRAP_TABLE)

static void
eel_image_table_init (EelImageTable *image_table)
{
    GtkEventController *motion;
    GtkGesture *click;
    GtkWidget *widget = GTK_WIDGET (image_table);

    image_table->details = eel_image_table_get_instance_private (image_table);

    /* GTK4: track pointer enter/leave/motion over the table.  The
     * controller is attached to the table widget; events from children
     * propagate to it. */
    motion = GTK_EVENT_CONTROLLER (gtk_event_controller_motion_new ());
    g_signal_connect (motion, "enter",
                      G_CALLBACK (image_table_motion_enter_event),
                      image_table);
    g_signal_connect (motion, "leave",
                      G_CALLBACK (image_table_motion_leave_event),
                      image_table);
    g_signal_connect (motion, "motion",
                      G_CALLBACK (image_table_motion_notify_event),
                      image_table);
    gtk_widget_add_controller (widget, motion);

    click = gtk_gesture_click_new ();
    g_signal_connect (click, "pressed",
                      G_CALLBACK (image_table_button_press_event),
                      image_table);
    g_signal_connect (click, "released",
                      G_CALLBACK (image_table_button_release_event),
                      image_table);
    gtk_widget_add_controller (widget, GTK_EVENT_CONTROLLER (click));
}

/* GObjectClass methods */
static void
eel_image_table_finalize (GObject *object)
{
    G_OBJECT_CLASS (eel_image_table_parent_class)->finalize (object);
}

static void
eel_image_table_dispose (GObject *object)
{
    EelImageTable *image_table = EEL_IMAGE_TABLE (object);

    /* Drop weak references to tracked children */
    image_table_set_child_ptr (&image_table->details->child_under_pointer, NULL);
    image_table_set_child_ptr (&image_table->details->child_being_pressed, NULL);

    G_OBJECT_CLASS (eel_image_table_parent_class)->dispose (object);
}

/* Private EelImageTable methods */

static void
image_table_emit_signal (EelImageTable *image_table,
                         GtkWidget *child,
                         guint signal_index,
                         int x,
                         int y,
                         int button,
                         guint state,
                         GdkEvent *gdk_event)
{
    EelImageTableEvent event;

    g_assert (EEL_IS_IMAGE_TABLE (image_table));
    g_assert (GTK_IS_WIDGET (child));
    g_assert (signal_index < LAST_SIGNAL);

    event.x = x;
    event.y = y;
    event.button = button;
    event.state = state;
    event.event = gdk_event;

    g_signal_emit (image_table,
                   image_table_signals[signal_index],
                   0,
                   child,
                   &event);
}

static void
eel_image_table_class_init (EelImageTableClass *image_table_class)
{
    GObjectClass *object_class = G_OBJECT_CLASS (image_table_class);

    /* GObjectClass */
    object_class->finalize = eel_image_table_finalize;
    object_class->dispose = eel_image_table_dispose;

    /* Signals */
    image_table_signals[CHILD_ENTER] = g_signal_new ("child_enter",
                                       G_TYPE_FROM_CLASS (object_class),
                                       G_SIGNAL_RUN_LAST,
                                       G_STRUCT_OFFSET (EelImageTableClass, child_enter),
                                       NULL, NULL,
                                       eel_marshal_VOID__OBJECT_POINTER,
                                       G_TYPE_NONE,
                                       2,
                                       GTK_TYPE_WIDGET,
                                       G_TYPE_POINTER);
    image_table_signals[CHILD_LEAVE] = g_signal_new ("child_leave",
                                       G_TYPE_FROM_CLASS (object_class),
                                       G_SIGNAL_RUN_LAST,
                                       G_STRUCT_OFFSET (EelImageTableClass, child_leave),
                                       NULL, NULL,
                                       eel_marshal_VOID__OBJECT_POINTER,
                                       G_TYPE_NONE,
                                       2,
                                       GTK_TYPE_WIDGET,
                                       G_TYPE_POINTER);
    image_table_signals[CHILD_PRESSED] = g_signal_new ("child_pressed",
                                         G_TYPE_FROM_CLASS (object_class),
                                         G_SIGNAL_RUN_LAST,
                                         G_STRUCT_OFFSET (EelImageTableClass, child_pressed),
                                         NULL, NULL,
                                         eel_marshal_VOID__OBJECT_POINTER,
                                         G_TYPE_NONE,
                                         2,
                                         GTK_TYPE_WIDGET,
                                         G_TYPE_POINTER);
    image_table_signals[CHILD_RELEASED] = g_signal_new ("child_released",
                                          G_TYPE_FROM_CLASS (object_class),
                                          G_SIGNAL_RUN_LAST,
                                          G_STRUCT_OFFSET (EelImageTableClass, child_released),
                                          NULL, NULL,
                                          eel_marshal_VOID__OBJECT_POINTER,
                                          G_TYPE_NONE,
                                          2,
                                          GTK_TYPE_WIDGET,
                                          G_TYPE_POINTER);
    image_table_signals[CHILD_CLICKED] = g_signal_new ("child_clicked",
                                         G_TYPE_FROM_CLASS (object_class),
                                         G_SIGNAL_RUN_LAST,
                                         G_STRUCT_OFFSET (EelImageTableClass, child_clicked),
                                         NULL, NULL,
                                         eel_marshal_VOID__OBJECT_POINTER,
                                         G_TYPE_NONE,
                                         2,
                                         GTK_TYPE_WIDGET,
                                         G_TYPE_POINTER);

}

static void
image_table_handle_motion (EelImageTable *image_table,
                           int x,
                           int y,
                           GdkEvent *event)
{
    GtkWidget *child;
    GtkWidget *leave_emit_child = NULL;
    GtkWidget *enter_emit_child = NULL;

    g_assert (EEL_IS_IMAGE_TABLE (image_table));

    child = eel_wrap_table_find_child_at_event_point (EEL_WRAP_TABLE (image_table), x, y);

    if (child && !gtk_widget_get_sensitive (child))
    {
        return;
    }

    if (child == image_table->details->child_under_pointer)
    {
        return;
    }

    if (child != NULL)
    {
        if (image_table->details->child_under_pointer != NULL)
        {
            leave_emit_child = image_table->details->child_under_pointer;
        }

        image_table_set_child_ptr (&image_table->details->child_under_pointer, child);
        enter_emit_child = image_table->details->child_under_pointer;
    }
    else
    {
        if (image_table->details->child_under_pointer != NULL)
        {
            leave_emit_child = image_table->details->child_under_pointer;
        }

        image_table_set_child_ptr (&image_table->details->child_under_pointer, NULL);
    }

    if (leave_emit_child != NULL)
    {
        image_table_emit_signal (image_table,
                                 leave_emit_child,
                                 CHILD_LEAVE,
                                 x,
                                 y,
                                 0,
                                 0,
                                 (GdkEvent *)event);
    }

    if (enter_emit_child != NULL)
    {
        image_table_emit_signal (image_table,
                                 enter_emit_child,
                                 CHILD_ENTER,
                                 x,
                                 y,
                                 0,
                                 0,
                                 (GdkEvent *)event);
    }
}

/* GTK4 event-controller callbacks (replacing the GTK3 *_event signal
 * handlers that were connected to the windowed ancestor). */

static void
image_table_set_child_ptr (GtkWidget **slot,
                           GtkWidget  *child)
{
    if (*slot != NULL)
        g_object_remove_weak_pointer (G_OBJECT (*slot), (gpointer *) slot);

    *slot = child;

    if (child != NULL)
        g_object_add_weak_pointer (G_OBJECT (child), (gpointer *) slot);
}

static gboolean
image_table_motion_enter_event (GtkEventControllerMotion *controller,
                                gdouble                    x,
                                gdouble                    y,
                                gpointer                   user_data)
{
    EelImageTable *image_table = EEL_IMAGE_TABLE (user_data);

    g_assert (EEL_IS_IMAGE_TABLE (image_table));

    image_table_handle_motion (image_table, (int) x, (int) y, NULL);

    return FALSE;
}

static gboolean
image_table_motion_leave_event (GtkEventControllerMotion *controller,
                                gdouble                    x,
                                gdouble                    y,
                                gpointer                   user_data)
{
    EelImageTable *image_table = EEL_IMAGE_TABLE (user_data);
    EelIRect bounds;
    int lx = -1;
    int ly = -1;

    g_assert (EEL_IS_IMAGE_TABLE (image_table));

    bounds = eel_gtk_widget_get_bounds (GTK_WIDGET (image_table));

    if (eel_irect_contains_point (bounds, (int) x, (int) y))
    {
        lx = (int) x;
        ly = (int) y;
    }

    image_table_handle_motion (image_table, lx, ly, NULL);

    return FALSE;
}

static gboolean
image_table_motion_notify_event (GtkEventControllerMotion *controller,
                                 gdouble                    x,
                                 gdouble                    y,
                                 gpointer                   user_data)
{
    EelImageTable *image_table = EEL_IMAGE_TABLE (user_data);

    g_assert (EEL_IS_IMAGE_TABLE (image_table));

    image_table_handle_motion (image_table, (int) x, (int) y, NULL);

    return FALSE;
}

static void
image_table_button_press_event (GtkGestureClick *gesture,
                                int              n_press,
                                double           x,
                                double           y,
                                gpointer         user_data)
{
    EelImageTable *image_table = EEL_IMAGE_TABLE (user_data);
    GtkWidget *child;
    guint state;
    int button;

    g_assert (EEL_IS_IMAGE_TABLE (image_table));

    child = eel_wrap_table_find_child_at_event_point (EEL_WRAP_TABLE (image_table),
                                                    (int) x, (int) y);

    if (child && !gtk_widget_get_sensitive (child))
    {
        return;
    }

    if (child != NULL)
    {
        if (child == image_table->details->child_under_pointer)
        {
            image_table_set_child_ptr (&image_table->details->child_being_pressed,
                                       child);
            state = gtk_event_controller_get_current_event_state (
                GTK_EVENT_CONTROLLER (gesture));
            button = gtk_gesture_single_get_current_button (
                GTK_GESTURE_SINGLE (gesture));
            image_table_emit_signal (image_table,
                                     child,
                                     CHILD_PRESSED,
                                     (int) x,
                                     (int) y,
                                     button,
                                     state,
                                     NULL);
        }
    }
}

static void
image_table_button_release_event (GtkGestureClick *gesture,
                                  int              n_press,
                                  double           x,
                                  double           y,
                                  gpointer         user_data)
{
    EelImageTable *image_table = EEL_IMAGE_TABLE (user_data);
    GtkWidget *child;
    GtkWidget *released_emit_child = NULL;
    GtkWidget *clicked_emit_child = NULL;
    guint state;
    int button;

    g_assert (EEL_IS_IMAGE_TABLE (image_table));

    child = eel_wrap_table_find_child_at_event_point (EEL_WRAP_TABLE (image_table),
                                                    (int) x, (int) y);

    if (child && !gtk_widget_get_sensitive (child))
    {
        return;
    }

    if (image_table->details->child_being_pressed != NULL)
    {
        released_emit_child = image_table->details->child_being_pressed;
    }

    if (child != NULL)
    {
        if (child == image_table->details->child_being_pressed)
        {
            clicked_emit_child = child;
        }
    }

    image_table_set_child_ptr (&image_table->details->child_being_pressed, NULL);

    state = gtk_event_controller_get_current_event_state (
        GTK_EVENT_CONTROLLER (gesture));
    button = gtk_gesture_single_get_current_button (
        GTK_GESTURE_SINGLE (gesture));

    if (released_emit_child != NULL)
    {
        image_table_emit_signal (image_table,
                                 released_emit_child,
                                 CHILD_RELEASED,
                                 (int) x,
                                 (int) y,
                                 button,
                                 state,
                                 NULL);
    }

    if (clicked_emit_child != NULL)
    {
        image_table_emit_signal (image_table,
                                 clicked_emit_child,
                                 CHILD_CLICKED,
                                 (int) x,
                                 (int) y,
                                 button,
                                 state,
                                 NULL);
    }
}


/**
 * eel_image_table_new:
 */
GtkWidget*
eel_image_table_new (gboolean homogeneous)
{
    EelImageTable *image_table;

    image_table = EEL_IMAGE_TABLE (g_object_new (eel_image_table_get_type (), NULL));

    eel_wrap_table_set_homogeneous (EEL_WRAP_TABLE (image_table), homogeneous);

    return GTK_WIDGET (image_table);
}

/**
 * eel_image_table_add_empty_child:
 * @image_table: A EelImageTable.
 *
 * Add a "empty" child to the table.  Useful when you want to have
 * empty space between 2 children.
 *
 * Returns: The empty child - A EelLabeledImage widget with no label
 *          or pixbuf.
 */
GtkWidget *
eel_image_table_add_empty_image (EelImageTable *image_table)
{
    GtkWidget *empty;

    g_return_val_if_fail (EEL_IS_IMAGE_TABLE (image_table), NULL);

    empty = eel_labeled_image_new (NULL, NULL);
    gtk_widget_set_parent (empty, GTK_WIDGET (image_table));
    gtk_widget_set_sensitive (empty, FALSE);

    return empty;
}
