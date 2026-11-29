/* -*- mode: C; c-file-style: "gnu"; indent-tabs-mode: nil; -*- */

/* Marco fixed tooltip routine */

/*
 * Copyright (C) 2001 Havoc Pennington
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
 */

#include <config.h>
#include <gtk/gtk.h>
#if GTK_CHECK_VERSION (4, 0, 0) && defined (GDK_WINDOWING_X11)
#include <gdk/x11/gdkx.h>
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#endif
#include "fixedtip.h"
#include "ui.h"

/**
 * The floating rectangle.  This is a GtkWindow, and it contains
 * the "label" widget, below.
 */
static GtkWidget *tip = NULL;

/**
 * The actual text that gets displayed.
 */
static GtkWidget *label = NULL;



static GdkMonitor *
monitor_at_point (GdkDisplay *display, int x, int y)
{
  GListModel *monitors = gdk_display_get_monitors (display);
  gsize n = g_list_model_get_n_items (monitors);
  GdkMonitor *found = NULL;

  for (gsize i = 0; i < n; i++)
    {
      GdkMonitor *mon = g_list_model_get_item (monitors, i);
      GdkRectangle geom;
      gdk_monitor_get_geometry (mon, &geom);
      if (x >= geom.x && x < geom.x + geom.width &&
          y >= geom.y && y < geom.y + geom.height)
        {
          found = mon;
          break;
        }
      g_object_unref (mon);
    }
  /* gdk_display_get_monitors() is transfer-none: do not unref the model */
  return found;
}

static gboolean
tip_close_request (GtkWindow *window, GtkWidget **tip_ptr)
{
  *tip_ptr = NULL;
  return FALSE;
}

#if defined (GDK_WINDOWING_X11)
/* Mark the tooltip as _NET_WM_WINDOW_TYPE_UTILITY so the WM treats it
 * as an override-style hint window: no frame, no taskbar entry, no
 * focus stealing.
 */
static void
set_utility_window_type (void)
{
  GdkSurface *surface = gtk_native_get_surface (GTK_NATIVE (tip));
  if (!GDK_IS_X11_SURFACE (surface))
    return;

  Display *xdpy = gdk_x11_display_get_xdisplay (gdk_display_get_default ());
  Window xid = gdk_x11_surface_get_xid (surface);
  Atom type_atom = XInternAtom (xdpy, "_NET_WM_WINDOW_TYPE", False);
  Atom utility_atom = XInternAtom (xdpy, "_NET_WM_WINDOW_TYPE_UTILITY", False);

  XChangeProperty (xdpy, xid, type_atom, XA_ATOM, 32, PropModeReplace,
                   (unsigned char *) &utility_atom, 1);
  XFlush (xdpy);
}
#endif /* GDK_WINDOWING_X11 */

static void
fixed_tip_create (void)
{
  tip = gtk_window_new ();
  gtk_window_set_decorated (GTK_WINDOW (tip), FALSE);
  gtk_window_set_resizable (GTK_WINDOW (tip), FALSE);
  gtk_widget_add_css_class (tip, "tooltip");

  label = gtk_label_new (NULL);
  gtk_label_set_wrap (GTK_LABEL (label), TRUE);
  gtk_label_set_xalign (GTK_LABEL (label), 0.5);
  gtk_label_set_yalign (GTK_LABEL (label), 0.5);
  gtk_window_set_child (GTK_WINDOW (tip), label);

  g_signal_connect (tip, "close-request",
                    G_CALLBACK (tip_close_request), &tip);
}

void
meta_fixed_tip_show (int root_x, int root_y,
                     const char *markup_text)
{
  gint w;
  gint h;
  GdkMonitor *mon_num;
  GdkRectangle monitor;
  gint screen_right_edge;

  if (tip == NULL)
    fixed_tip_create ();

  /* Realize the window first: measuring an unrealized widget can hit
   * GTK's display/monitor lookup before the widget has a root.
   */
  gtk_widget_realize (tip);
#if defined (GDK_WINDOWING_X11)
  set_utility_window_type ();
#endif
  gtk_window_present (GTK_WINDOW (tip));

  gtk_label_set_markup (GTK_LABEL (label), markup_text);

  {
    GdkDisplay *disp = gtk_widget_get_display (tip);
    mon_num = monitor_at_point (disp, root_x, root_y);
    if (mon_num == NULL)
      {
        GListModel *monitors = gdk_display_get_monitors (disp);
        if (monitors != NULL && g_list_model_get_n_items (monitors) > 0)
          mon_num = g_list_model_get_item (monitors, 0);
        /* transfer-none model: no unref */
      }
    if (mon_num != NULL)
      gdk_monitor_get_geometry (mon_num, &monitor);
    else
      {
        monitor.x = monitor.y = 0;
        monitor.width = 1 << 20;
        monitor.height = 1 << 20;
      }
    /* measure the label: 4px padding on each side like the GTK3 border */
    gtk_widget_measure (label, GTK_ORIENTATION_HORIZONTAL, -1,
                        NULL, &w, NULL, NULL);
    gtk_widget_measure (label, GTK_ORIENTATION_VERTICAL, -1,
                        NULL, &h, NULL, NULL);
    w += 8;
    h += 8;
    if (w < 1) w = 1;
    if (h < 1) h = 1;
    g_clear_object (&mon_num);
  }

  screen_right_edge = monitor.x + monitor.width;

  if (meta_ui_get_direction() == META_UI_DIRECTION_RTL)
      root_x = MAX(0, root_x - w);

  if ((root_x + w) > screen_right_edge)
    root_x -= (root_x + w) - screen_right_edge;

  /* GTK4 has no gtk_window_move(); position via X11 when available,
   * otherwise let the compositor place it.
   */

#if defined (GDK_WINDOWING_X11)
  {
    GdkSurface *surface = gtk_native_get_surface (GTK_NATIVE (tip));
    if (GDK_IS_X11_SURFACE (surface))
      {
        /* Move via the WM's own connection: client move requests on a
         * managed toplevel are redirected to the WM anyway.
         */
        Display *wm_dpy = meta_ui_get_display ();
        Window xid = gdk_x11_surface_get_xid (surface);
        XMoveResizeWindow (wm_dpy, xid, root_x, root_y, w, h);
        XFlush (wm_dpy);
      }
  }
#endif /* GDK_WINDOWING_X11 */
}

void
meta_fixed_tip_hide (void)
{
  if (tip)
    {
      gtk_window_destroy (GTK_WINDOW (tip));
      tip = NULL;
    }
}
