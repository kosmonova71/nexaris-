/* -*- Mode: C; indent-tabs-mode: t; c-basic-offset: 8; tab-width: 8 -*- */

/* eel-gtk-extensions.c - implementation of new functions that operate on
  			  gtk classes. Perhaps some of these should be
  			  rolled into gtk someday.

   Copyright (C) 1999, 2000, 2001 Eazel, Inc.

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

   Authors: John Sullivan <sullivan@eazel.com>
            Ramiro Estrugo <ramiro@eazel.com>
	    Darin Adler <darin@eazel.com>
*/

#include <config.h>
#include "caja-gtk4-compat.h"
#include "eel-gtk-extensions.h"

#include "eel-gdk-pixbuf-extensions.h"
#include "eel-glib-extensions.h"
#include "eel-nexaris-extensions.h"
#include "eel-marshal.h"
#include "eel-string.h"

#include <gdk/gdk.h>
#include <gtk/gtk.h>
#include <glib/gi18n-lib.h>
#include <math.h>

/* Used for window size sanity-checking. The sizes are big enough to
 * prevent at least normal-sized nexaris panels from obscuring the window.
 */
#define MINIMUM_ON_SCREEN_WIDTH		100
#define MINIMUM_ON_SCREEN_HEIGHT	100

/**
 * eel_gtk_window_get_geometry_string:
 * @window: a #GtkWindow
 *
 * Obtains the geometry string for this window, suitable for
 * set_geometry_string(). Position is not available in GTK4 (client-side
 * window positioning was removed), so only the default size is reported.
 *
 * Return value: geometry string, must be freed
 **/
char*
eel_gtk_window_get_geometry_string (GtkWindow *window)
{
    char *str;
    int w, h;

    g_return_val_if_fail (GTK_IS_WINDOW (window), NULL);

    w = gtk_widget_get_width (GTK_WIDGET (window));
    h = gtk_widget_get_height (GTK_WIDGET (window));
    if (w <= 0 || h <= 0)
    {
        gtk_window_get_default_size (window, &w, &h);
    }

    str = g_strdup_printf ("%dx%d+0+0", w, h);

    return str;
}

static void
sanity_check_window_dimensions (guint *width, guint *height)
{
    g_assert (width != NULL);
    g_assert (height != NULL);

    GdkDisplay *display = gdk_display_get_default ();
    GListModel *monitors = gdk_display_get_monitors (display);
    GdkMonitor *monitor = NULL;
    GdkRectangle geom = { 0, 0, 0, 0 };

    if (monitors != NULL && g_list_model_get_n_items (monitors) > 0)
        monitor = GDK_MONITOR (g_list_model_get_item (monitors, 0));

    /* Pin the size of the window to the monitor, so we don't end up in
     * a state where the window is so big essential parts of it can't
     * be reached.
     */
    if (monitor != NULL)
        gdk_monitor_get_geometry (monitor, &geom);

    if (geom.width > 0)
        *width = MIN ((int)*width, geom.width);
    if (geom.height > 0)
        *height = MIN ((int)*height, geom.height);
}

/**
 * eel_gtk_window_set_initial_geometry:
 *
 * Sets the size of a GtkWindow before the GtkWindow is shown. Position
 * cannot be set in GTK4 (client-side window positioning was removed);
 * only EEL_GDK_WIDTH_VALUE/EEL_GDK_HEIGHT_VALUE are honored.
 *
 * @window: A non-visible GtkWindow
 * @geometry_flags: A EelGdkGeometryFlags value defining which of
 * the following parameters have defined values
 * @left: pixel coordinate for left of window (ignored in GTK4)
 * @top: pixel coordinate for top of window (ignored in GTK4)
 * @width: width of window in pixels
 * @height: height of window in pixels
 */
void
eel_gtk_window_set_initial_geometry (GtkWindow *window,
                                     EelGdkGeometryFlags geometry_flags,
                                     int left,
                                     int top,
                                     guint width,
                                     guint height)
{
    g_return_if_fail (GTK_IS_WINDOW (window));

    g_return_if_fail (!gtk_widget_get_visible (GTK_WIDGET (window)));

    if ((geometry_flags & EEL_GDK_WIDTH_VALUE) && (geometry_flags & EEL_GDK_HEIGHT_VALUE))
    {
        sanity_check_window_dimensions (&width, &height);
        gtk_window_set_default_size (GTK_WINDOW (window), (int)width, (int)height);
    }
}

/**
 * eel_gtk_window_set_initial_geometry_from_string:
 *
 * Sets the size of a GtkWindow before the GtkWindow is shown. The
 * geometry is passed in as a string. Position data in the string is
 * ignored on GTK4.
 *
 * @window: A non-visible GtkWindow
 * @geometry_string: A string suitable for use with eel_gdk_parse_geometry
 * @minimum_width: If the width from the string is smaller than this,
 * use this for the width.
 * @minimum_height: If the height from the string is smaller than this,
 * use this for the height.
 * @ignore_position: If true position data from string will be ignored.
 */
void
eel_gtk_window_set_initial_geometry_from_string (GtkWindow *window,
        const char *geometry_string,
        guint minimum_width,
        guint minimum_height,
        gboolean ignore_position)
{
    int left, top;
    guint width, height;
    EelGdkGeometryFlags geometry_flags;

    g_return_if_fail (GTK_IS_WINDOW (window));
    g_return_if_fail (geometry_string != NULL);

    g_return_if_fail (!gtk_widget_get_visible (GTK_WIDGET (window)));

    geometry_flags = eel_gdk_parse_geometry (geometry_string, &left, &top, &width, &height);

    if (geometry_flags & EEL_GDK_WIDTH_VALUE)
    {
        width = MAX (width, minimum_width);
    }
    if (geometry_flags & EEL_GDK_HEIGHT_VALUE)
    {
        height = MAX (height, minimum_height);
    }

    /* Ignore saved window position if requested (and GTK4 ignores it
     * unconditionally anyway). */
    if (ignore_position)
    {
        geometry_flags &= ~(EEL_GDK_X_VALUE | EEL_GDK_Y_VALUE);
    }

    eel_gtk_window_set_initial_geometry (window, geometry_flags, left, top, width, height);
}

/**
 * eel_pop_up_context_menu:
 *
 * Pop up a context menu (a #GtkPopover) at the given position relative
 * to @relative_to.
 *
 * @popover: The popover to pop up.
 * @relative_to: The widget the popover is attached to.
 * @x: x coordinate of the popup point, in @relative_to coordinates.
 * @y: y coordinate of the popup point, in @relative_to coordinates.
 **/
void
eel_pop_up_context_menu (GtkPopover  *popover,
                         GtkWidget   *relative_to,
                         gdouble      x,
                         gdouble      y)
{
    GdkRectangle rect;

    g_return_if_fail (GTK_IS_POPOVER (popover));
    g_return_if_fail (GTK_IS_WIDGET (relative_to));

    /* Attach the popover to the widget it points from, then present it
     * at the requested position. */
    if (gtk_widget_get_parent (GTK_WIDGET (popover)) != relative_to)
        gtk_widget_set_parent (GTK_WIDGET (popover), relative_to);

    rect.x = floor (x);
    rect.y = floor (y);
    rect.width = 1;
    rect.height = 1;

    gtk_popover_set_pointing_to (popover, &rect);
    gtk_popover_present (popover);
}

/**
 * eel_gtk_box_append_separator:
 *
 * Append a separator widget to a box, matching the old
 * eel_gtk_menu_append_separator() behaviour for popover menus built
 * from boxes of buttons.
 *
 * @box: The box to append to.
 *
 * Return value: the new #GtkSeparator
 **/
GtkWidget *
eel_gtk_box_append_separator (GtkBox *box)
{
    GtkWidget *separator;

    g_return_val_if_fail (GTK_IS_BOX (box), NULL);

    separator = gtk_separator_new (GTK_ORIENTATION_HORIZONTAL);
    gtk_widget_set_hexpand (separator, TRUE);
    gtk_box_append (box, separator);

    return separator;
}

/**
 * eel_gtk_label_make_bold.
 *
 * Switches the font of label to a bold equivalent.
 * @label: The label.
 **/
void
eel_gtk_label_make_bold (GtkLabel *label)
{
    PangoFontDescription *font_desc;

    font_desc = pango_font_description_new ();

    pango_font_description_set_weight (font_desc,
                                       PANGO_WEIGHT_BOLD);

    /* This will only affect the weight of the font, the rest is
     * from the current state of the widget, which comes from the
     * theme or user prefs, since the font desc only has the
     * weight flag turned on.
     */
    PangoAttrList *attrs = pango_attr_list_new ();
    PangoAttribute *font_desc_attr = pango_attr_font_desc_new (font_desc);
    pango_attr_list_insert (attrs, font_desc_attr);
    gtk_label_set_attributes (label, attrs);
    pango_attr_list_unref (attrs);

    pango_font_description_free (font_desc);
}

static void
tree_view_gesture_pressed_cb (GtkGestureClick *gesture,
                               int              n_press,
                               double           x,
                               double           y,
                               GtkTreeView     *tree_view)
{
    GtkTreePath *path;
    GtkTreeViewColumn *column;

    if (n_press != 1)
        return;

    if (gtk_tree_view_get_path_at_pos (tree_view, x, y, &path, &column, NULL, NULL))
    {
        gtk_tree_view_row_activated (tree_view, path, column);
        gtk_tree_path_free (path);
    }
}

void
eel_gtk_tree_view_set_activate_on_single_click (GtkTreeView *tree_view,
        gboolean should_activate)
{
    GtkGestureClick *gesture;

    gesture = GTK_GESTURE_CLICK (g_object_get_data (G_OBJECT (tree_view),
                                                  "eel-tree-view-activate"));
    (void) 0;

    if (gesture != NULL && !should_activate)
    {
        g_signal_handlers_disconnect_by_func (gesture,
                                              G_CALLBACK (tree_view_gesture_pressed_cb),
                                              tree_view);
        gtk_widget_remove_controller (GTK_WIDGET (tree_view),
                                      GTK_EVENT_CONTROLLER (gesture));
        g_object_set_data (G_OBJECT (tree_view), "eel-tree-view-activate", NULL);
    }
    else if (gesture == NULL && should_activate)
    {
        gesture = GTK_GESTURE_CLICK (gtk_gesture_click_new ());
        gtk_gesture_single_set_button (GTK_GESTURE_SINGLE (gesture), 1);
        g_signal_connect (gesture, "pressed",
                          G_CALLBACK (tree_view_gesture_pressed_cb),
                          tree_view);
        gtk_widget_add_controller (GTK_WIDGET (tree_view),
                                   GTK_EVENT_CONTROLLER (gesture));
        g_object_set_data_full (G_OBJECT (tree_view), "eel-tree-view-activate",
                                g_object_ref (gesture), g_object_unref);
    }
}

void
eel_gtk_message_dialog_set_details_label (GtkMessageDialog *dialog,
				  const gchar *details_text)
{
	GtkWidget *content_area, *expander, *label;

	content_area = gtk_message_dialog_get_message_area (dialog);
	expander = gtk_expander_new_with_mnemonic (_("Show more _details"));
	gtk_widget_set_margin_top (expander, 6);
	gtk_widget_set_margin_bottom (expander, 6);

	label = gtk_label_new (details_text);
	gtk_label_set_wrap (GTK_LABEL (label), TRUE);
	gtk_label_set_selectable (GTK_LABEL (label), TRUE);
	gtk_label_set_xalign (GTK_LABEL (label), 0);

	gtk_expander_set_child (GTK_EXPANDER (expander), label);
	gtk_box_append (GTK_BOX (content_area), expander);

	gtk_widget_set_visible (label, TRUE);
	gtk_widget_set_visible (expander, TRUE);
}

GtkWidget *
eel_image_menu_item_new_from_icon (const gchar *icon_name,
                                   const gchar *label_name)
{
    gchar *concat;
    GtkWidget *icon;
    GSettings *icon_settings;
    GtkWidget *box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);

    icon_settings = g_settings_new ("org.nexaris.interface");
    if ((icon_name) && (g_settings_get_boolean (icon_settings, "menus-have-icons")))
        /*Load the icon if user has icons in menus turned on*/
        icon = gtk_image_new_from_icon_name (icon_name);
    else
        /*Load an empty icon to hold the space*/
        icon = gtk_image_new ();

    concat = g_strconcat (label_name, "     ", NULL);
    GtkWidget *label_menu = gtk_label_new_with_mnemonic (concat);

    gtk_box_append (GTK_BOX (box), icon);
    gtk_box_append (GTK_BOX (box), label_menu);

    g_object_unref(icon_settings);
    g_free (concat);

    /* GTK4: return an activatable row.  GtkButton still emits the
     * "activate" signal legacy callers connect to; the icon+label box
     * is its child. */
    {
        GtkWidget *button = gtk_button_new ();
        gtk_widget_add_css_class (button, "flat");
        gtk_widget_set_hexpand (button, TRUE);
        gtk_button_set_child (GTK_BUTTON (button), box);
        return button;
    }
}

/* Convert a cairo image surface to a GdkTexture (a GdkPaintable) for
 * gtk_image_new_from_paintable().  Only works for image surfaces. */
static GdkTexture *
eel_cairo_surface_to_texture (cairo_surface_t *surface)
{
    cairo_surface_t *image;
    int width, height, stride;
    const unsigned char *data;
    GBytes *bytes;
    GdkTexture *texture;

    image = cairo_surface_reference (surface);
    if (cairo_surface_get_type (image) != CAIRO_SURFACE_TYPE_IMAGE)
    {
        cairo_surface_destroy (image);
        return NULL;
    }

    width = cairo_image_surface_get_width (image);
    height = cairo_image_surface_get_height (image);
    stride = cairo_image_surface_get_stride (image);
    data = cairo_image_surface_get_data (image);

    /* cairo ARGB32 (premultiplied) maps to GDK_MEMORY_B8G8R8A8_PREMULTIPLIED
     * on little-endian; copy the pixels since cairo owns the surface data. */
    bytes = g_bytes_new (data, (gsize) stride * height);
    texture = gdk_memory_texture_new (width, height,
                                      GDK_MEMORY_B8G8R8A8_PREMULTIPLIED,
                                      bytes, stride);
    g_bytes_unref (bytes);
    cairo_surface_destroy (image);

    return texture;
}

GtkWidget *
eel_image_menu_item_new_from_surface (cairo_surface_t *icon_surface,
                                      const gchar     *label_name)
{
    gchar *concat;
    GtkWidget *icon;
    GtkWidget *box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
    GdkTexture *texture;

    texture = icon_surface != NULL ? eel_cairo_surface_to_texture (icon_surface) : NULL;
    if (texture != NULL)
        icon = gtk_image_new_from_paintable (GDK_PAINTABLE (texture));
    else
        icon = gtk_image_new ();

    concat = g_strconcat (label_name, "     ", NULL);
    GtkWidget *label_menu = gtk_label_new (concat);

    gtk_box_append (GTK_BOX (box), icon);
    gtk_box_append (GTK_BOX (box), label_menu);

    g_free (concat);

    /* GTK4: return an activatable row (see _new_from_icon). */
    {
        GtkWidget *button = gtk_button_new ();
        gtk_widget_add_css_class (button, "flat");
        gtk_widget_set_hexpand (button, TRUE);
        gtk_button_set_child (GTK_BUTTON (button), box);
        return button;
    }
}

/**
 * eel_notebook_scroll_cb:
 *
 * #GtkEventControllerScroll::scroll handler that switches notebook pages
 * when the pointer is over the notebook tabs/action widgets rather than
 * the page contents.  Connect with:
 *
 *   GtkEventController *controller = gtk_event_controller_scroll_new ();
 *   g_signal_connect (controller, "scroll",
 *                     G_CALLBACK (eel_notebook_scroll_cb), notebook);
 *   gtk_widget_add_controller (notebook_widget, controller);
 *
 * @controller: the #GtkEventControllerScroll
 * @dx: x scroll delta
 * @dy: y scroll delta
 * @user_data: the #GtkNotebook
 *
 * Return value: %TRUE if the event was handled
 **/
gboolean
eel_notebook_scroll_cb (GtkEventControllerScroll *controller,
                       gdouble                    dx,
                       gdouble                    dy,
                       gpointer                   user_data)
{
    GtkNotebook *notebook = GTK_NOTEBOOK (user_data);
    GtkWidget *child;
    double delta_x, delta_y;

    child = gtk_notebook_get_nth_page (notebook, gtk_notebook_get_current_page (notebook));
    if (child == NULL)
        return FALSE;

    delta_x = dx;
    delta_y = dy;

    switch (gtk_notebook_get_tab_pos (notebook)) {
        case GTK_POS_LEFT:
        case GTK_POS_RIGHT:
            if (delta_y > 0 || delta_x > 0)
                gtk_notebook_next_page (notebook);
            else if (delta_y < 0 || delta_x < 0)
                gtk_notebook_prev_page (notebook);
            break;
        case GTK_POS_TOP:
        case GTK_POS_BOTTOM:
        default:
            if (delta_x > 0)
                gtk_notebook_next_page (notebook);
            else if (delta_x < 0)
                gtk_notebook_prev_page (notebook);
            else if (delta_y > 0)
                gtk_notebook_next_page (notebook);
            else if (delta_y < 0)
                gtk_notebook_prev_page (notebook);
            break;
    }

    return TRUE;
}

GtkWidget *
eel_gtk_menu_tool_button_get_button (GtkWidget *button)
{
    /* GtkMenuToolButton does not exist in GTK4.  Callers use the returned
     * widget to connect button press/release signals, so return the widget
     * itself as the closest approximation. */
    return button;
}
