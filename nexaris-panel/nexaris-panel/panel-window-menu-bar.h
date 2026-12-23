/*\
* panel-window-menu-bar.h: Windows-style menu bar for application windows
*
* Copyright (C) 2021-2022 Nexaris Developers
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
* Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301, USA.
*\*/

#ifndef __PANEL_WINDOW_MENU_BAR_H__
#define __PANEL_WINDOW_MENU_BAR_H__

#include <gtk/gtk.h>

G_BEGIN_DECLS

/*
 * WindowMenuBar: A Windows-style menu bar for application windows.
 *
 * In GTK4, GtkMenuBar, GtkMenu, and GtkMenuItem were removed. This
 * widget provides a Windows-like menu bar using GtkPopover and
 * GtkButton subclasses, similar to the existing PanelMenuBar but
 * adapted for application windows.
 *
 * NOTE: panel-window-menu-bar.c is currently GTK3-era code (it uses
 * gtk_widget_destroy, gtk_box_set_homogeneous, gtk_menu_item_*, and
 * gtk_popover_set_transient_for, none of which exist in GTK4) and is
 * not part of the meson build. This header only declares the API the
 * .c file actually implements so the two stay consistent.
 */

#define PANEL_TYPE_WINDOW_MENU_BAR (window_menu_bar_get_type ())

#define PANEL_WINDOW_MENU_BAR(obj) \
    (G_TYPE_CHECK_INSTANCE_CAST ((obj), PANEL_TYPE_WINDOW_MENU_BAR, WindowMenuBar))
#define PANEL_WINDOW_MENU_BAR_CLASS(klass) \
    (G_TYPE_CHECK_CLASS_CAST ((klass), PANEL_TYPE_WINDOW_MENU_BAR, WindowMenuBarClass))
#define PANEL_IS_WINDOW_MENU_BAR(obj) \
    (G_TYPE_CHECK_INSTANCE_TYPE ((obj), PANEL_TYPE_WINDOW_MENU_BAR))
#define PANEL_IS_WINDOW_MENU_BAR_CLASS(klass) \
    (G_TYPE_CHECK_CLASS_TYPE ((klass), PANEL_TYPE_WINDOW_MENU_BAR))

typedef struct _WindowMenuBar      WindowMenuBar;
typedef struct _WindowMenuBarClass WindowMenuBarClass;

struct _WindowMenuBarClass
{
    GtkBoxClass parent_class;

    void (*item_activate)             (WindowMenuBar *menubar, gint index);
    void (*item_secondary_activate)   (WindowMenuBar *menubar,
                                       gdouble        x,
                                       gdouble        y);
    void (*toggled)                   (WindowMenuBar *menubar, gboolean active);
};

GType       window_menu_bar_get_type         (void) G_GNUC_CONST;

/* Create a new Windows-style menu bar widget. */
GtkWidget *window_menu_bar_new               (void);

/* Append a top-level menu entry with the given mnemonic label. */
gboolean   window_menu_bar_append            (GtkWidget  *menubar,
                                              const gchar *label);

/* Show the bar's popup menu at the given position. */
void       window_menu_bar_popup             (GtkWidget  *menubar,
                                              gdouble     x,
                                              gdouble     y);

/* Hide the bar's popup menu. */
void       window_menu_bar_popdown           (GtkWidget  *menubar);

/* Set the window title shown by the bar. */
void       window_menu_bar_set_title         (GtkWidget  *menubar,
                                              const char *title);

/* Get the window title shown by the bar. */
const char *window_menu_bar_get_title        (GtkWidget  *menubar);

/* Show the bar's popup menu anchored to the given widget. */
void       window_menu_bar_popup_at_widget   (GtkWidget  *menubar,
                                              GtkWidget  *widget);

G_END_DECLS

#endif /* __PANEL_WINDOW_MENU_BAR_H__ */
