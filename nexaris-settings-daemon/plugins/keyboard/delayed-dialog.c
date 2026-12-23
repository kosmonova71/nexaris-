/*
 * Copyright © 2006 Novell, Inc.
 * Copyright (C) 2026 Nexaris Developer Andrew Power
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License as
 * published by the Free Software Foundation; either version 2, or (at
 * your option) any later version.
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

#include <stdlib.h>
#include <string.h>

#include <gtk/gtk.h>
#ifdef GDK_WINDOWING_X11
#include <gdk/x11/gdkx.h>
#include <X11/Xlib.h>
#endif

/* Wayland-only build (configure --enable-x11 is off by default):
 * compile out the X11 code paths.  They are all guarded by
 * GDK_WINDOWING_X11 and already unreachable on Wayland displays. */
#ifndef ENABLE_X11
#undef GDK_WINDOWING_X11
#endif

#include "delayed-dialog.h"

static gboolean        delayed_show_timeout (gpointer   data);
static gboolean        wm_selection_check     (gpointer   data);

static GSList *dialogs = NULL;
static guint   wm_check_id = 0;
static guint   max_wait_id = 0;

/**
 * msd_delayed_show_dialog:
 * @dialog: the dialog
 *
 * Shows the dialog as with gtk_widget_show(), unless a window manager
 * hasn't been started yet, in which case it will wait up to 5 seconds
 * for that to happen before showing the dialog.
 **/
void
msd_delayed_show_dialog (GtkWidget *dialog)
{
#ifdef GDK_WINDOWING_X11
        GdkDisplay *display = gtk_widget_get_display (dialog);
        Display *xdisplay;
        Atom selection_atom;

        if (!GDK_IS_X11_DISPLAY (display))
        {
                gtk_widget_set_visible (dialog, TRUE);
                return;
        }

        xdisplay = gdk_x11_display_get_xdisplay (display);

        /* GTK4 only supports a single X screen, so the window manager
         * selection is always WM_S0.
         */
        selection_atom = XInternAtom (xdisplay, "WM_S0", True);
        if (selection_atom &&
            XGetSelectionOwner (xdisplay, selection_atom) != None) {
                gtk_widget_set_visible (dialog, TRUE);
                return;
        }
#else
        gtk_widget_set_visible (dialog, TRUE);
        return;
#endif

        dialogs = g_slist_prepend (dialogs, dialog);

        if (wm_check_id == 0)
                wm_check_id = g_timeout_add (100, wm_selection_check, NULL);
        if (max_wait_id == 0)
                max_wait_id = g_timeout_add (5000, delayed_show_timeout, NULL);
}

static void
show_all_pending_dialogs (void)
{
        GSList *l;

        for (l = dialogs; l; l = l->next)
                gtk_widget_set_visible (l->data, TRUE);
        g_slist_free (dialogs);
        dialogs = NULL;

        if (wm_check_id != 0) {
                g_source_remove (wm_check_id);
                wm_check_id = 0;
        }
        if (max_wait_id != 0) {
                g_source_remove (max_wait_id);
                max_wait_id = 0;
        }
}

static gboolean
delayed_show_timeout (gpointer data G_GNUC_UNUSED)
{
        max_wait_id = 0;
        show_all_pending_dialogs ();
        return G_SOURCE_REMOVE;
}

static gboolean
wm_selection_check (gpointer data G_GNUC_UNUSED)
{
#ifdef GDK_WINDOWING_X11
        if (dialogs != NULL) {
                GtkWidget *dialog = dialogs->data;
                GdkDisplay *display = gtk_widget_get_display (dialog);
                Display *xdisplay;
                Atom selection_atom;

                if (!GDK_IS_X11_DISPLAY (display))
                {
                        show_all_pending_dialogs ();
                        return G_SOURCE_REMOVE;
                }

                xdisplay = gdk_x11_display_get_xdisplay (display);

                selection_atom = XInternAtom (xdisplay, "WM_S0", True);
                if (selection_atom &&
                    XGetSelectionOwner (xdisplay, selection_atom) != None) {
                        show_all_pending_dialogs ();
                        return G_SOURCE_REMOVE;
                }
        }
#else
        show_all_pending_dialogs ();
        return G_SOURCE_REMOVE;
#endif

        return G_SOURCE_CONTINUE;
}
