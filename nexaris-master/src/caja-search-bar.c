/* -*- Mode: C; indent-tabs-mode: t; c-basic-offset: 8; tab-width: 8 -*- */
/*
 * Copyright (C) 2005 Novell, Inc.
 *
 * Caja is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License as
 * published by the Free Software Foundation; either version 2 of the
 * License, or (at your option) any later version.
 *
 * Caja is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * General Public License for more details.
 *
 * You should have received a copy of the GNU General Public
 * License along with this program; see the file COPYING.  If not,
 * write to the Free Software Foundation, Inc., 51 Franklin St, Fifth Floor,
 * Boston, MA 02110-1301, USA.
 *
 * Author: Anders Carlsson <andersca@imendio.com>
 *
 */

#include <config.h>

#include <glib/gi18n.h>
#include <gtk/gtk.h>
#include <gdk/gdkkeysyms.h>

#include "caja-gtk4-compat.h"

#include <eel/eel-gtk-macros.h>

#include <libcaja-private/caja-clipboard.h>

#include "caja-search-bar.h"

struct CajaSearchBarDetails
{
    GtkWidget *entry;
    gboolean entry_borrowed;
};

enum
{
    ACTIVATE,
    CANCEL,
    FOCUS_IN,
    LAST_SIGNAL
};

static guint signals[LAST_SIGNAL] = { 0 };

static void  caja_search_bar_class_init       (CajaSearchBarClass *class);
static void  caja_search_bar_init             (CajaSearchBar      *bar);

EEL_CLASS_BOILERPLATE (CajaSearchBar,
                       caja_search_bar,
                       GTK_TYPE_BOX)

static void
finalize (GObject *object)
{
    CajaSearchBar *bar;

    bar = CAJA_SEARCH_BAR (object);

    g_free (bar->details);

    EEL_CALL_PARENT (G_OBJECT_CLASS, finalize, (object));
}

static void
caja_search_bar_class_init (CajaSearchBarClass *class)
{
    GObjectClass *gobject_class;

    gobject_class = G_OBJECT_CLASS (class);
    gobject_class->finalize = finalize;

    signals[ACTIVATE] =
        g_signal_new ("activate",
                      G_TYPE_FROM_CLASS (class),
                      G_SIGNAL_RUN_LAST,
                      G_STRUCT_OFFSET (CajaSearchBarClass, activate),
                      NULL, NULL,
                      g_cclosure_marshal_VOID__VOID,
                      G_TYPE_NONE, 0);

    signals[FOCUS_IN] =
        g_signal_new ("focus-in",
                      G_TYPE_FROM_CLASS (class),
                      G_SIGNAL_RUN_LAST,
                      G_STRUCT_OFFSET (CajaSearchBarClass, focus_in),
                      NULL, NULL,
                      g_cclosure_marshal_VOID__VOID,
                      G_TYPE_NONE, 0);

    signals[CANCEL] =
        g_signal_new ("cancel",
                      G_TYPE_FROM_CLASS (class),
                      G_SIGNAL_RUN_LAST | G_SIGNAL_ACTION,
                      G_STRUCT_OFFSET (CajaSearchBarClass, cancel),
                      NULL, NULL,
                      g_cclosure_marshal_VOID__VOID,
                      G_TYPE_NONE, 0);
}

/* GTK4: GtkBindingSet is gone; Escape is handled by a key controller.
 * When the entry is "borrowed" (by the query editor) the controller
 * does not emit "cancel". */
static gboolean
caja_search_bar_escape_key_cb (GtkEventControllerKey *controller,
                               guint                  keyval,
                               guint                  keycode,
                               GdkModifierType        state,
                               gpointer                user_data)
{
    CajaSearchBar *bar = user_data;

    if (keyval == GDK_KEY_Escape && !bar->details->entry_borrowed)
    {
        g_signal_emit (bar, signals[CANCEL], 0);
        return TRUE;
    }

    return FALSE;
}

static gboolean
entry_has_text (CajaSearchBar *bar)
{
    const char *text;

    text = gtk_entry_get_text (GTK_ENTRY (bar->details->entry));

    return text != NULL && text[0] != '\0';
}

static void
entry_icon_release_cb (GtkEntry *entry,
                       GtkEntryIconPosition position,
                       GdkEvent *event,
                       CajaSearchBar *bar)
{
    g_signal_emit_by_name (entry, "activate", 0);
}

static void
entry_activate_cb (GtkWidget *entry, CajaSearchBar *bar)
{
    if (entry_has_text (bar) && !bar->details->entry_borrowed)
    {
        g_signal_emit (bar, signals[ACTIVATE], 0);
    }
}

/* GTK4: "focus-in-event" is gone; use a GtkEventControllerFocus. */
static void
entry_focus_enter_cb (GtkEventControllerFocus *controller,
                      gpointer                 user_data)
{
    CajaSearchBar *bar;

    bar = CAJA_SEARCH_BAR (user_data);

    g_signal_emit (bar, signals[FOCUS_IN], 0);
}

static void
caja_search_bar_init (CajaSearchBar *bar)
{
    GtkWidget *label;
    GtkStyleContext *context;
    GtkEventController *key_controller;
    GtkEventController *focus_controller;

    context = gtk_widget_get_style_context (GTK_WIDGET (bar));
    gtk_style_context_add_class (context, "caja-search-bar");

    bar->details = g_new0 (CajaSearchBarDetails, 1);

    /* GTK4: GtkEventBox is gone; the bar itself is the horizontal box. */
    gtk_orientable_set_orientation (GTK_ORIENTABLE (bar), GTK_ORIENTATION_HORIZONTAL);
    gtk_widget_set_margin_start (GTK_WIDGET (bar), 6);
    gtk_widget_set_margin_end (GTK_WIDGET (bar), 6);

    key_controller = gtk_event_controller_key_new ();
    g_signal_connect (key_controller, "key-pressed",
                      G_CALLBACK (caja_search_bar_escape_key_cb), bar);
    gtk_widget_add_controller (GTK_WIDGET (bar), key_controller);

    label = gtk_label_new (_("Search:"));
    gtk_widget_show (label);

    gtk_box_append (GTK_BOX (bar), label);

    bar->details->entry = gtk_entry_new ();
    gtk_entry_set_icon_from_icon_name (GTK_ENTRY (bar->details->entry),
                                   GTK_ENTRY_ICON_SECONDARY,
                                   "edit-find");
    gtk_widget_set_hexpand (bar->details->entry, TRUE);
    gtk_widget_set_halign (bar->details->entry, GTK_ALIGN_FILL);
    gtk_box_append (GTK_BOX (bar), bar->details->entry);

    g_signal_connect (bar->details->entry, "activate",
                      G_CALLBACK (entry_activate_cb), bar);
    g_signal_connect (bar->details->entry, "icon-release",
                      G_CALLBACK (entry_icon_release_cb), bar);

    focus_controller = gtk_event_controller_focus_new ();
    g_signal_connect (focus_controller, "enter",
                      G_CALLBACK (entry_focus_enter_cb), bar);
    gtk_widget_add_controller (bar->details->entry, focus_controller);

    gtk_widget_show (bar->details->entry);
}

GtkWidget *
caja_search_bar_borrow_entry (CajaSearchBar *bar)
{
    bar->details->entry_borrowed = TRUE;

    return bar->details->entry;
}

void
caja_search_bar_return_entry (CajaSearchBar *bar)
{
    bar->details->entry_borrowed = FALSE;
}

GtkWidget *
caja_search_bar_new (CajaWindow *window)
{
    GtkWidget *bar;
    CajaSearchBar *search_bar;

    bar = g_object_new (CAJA_TYPE_SEARCH_BAR, NULL);
    search_bar = CAJA_SEARCH_BAR(bar);

    /* Clipboard */
    caja_clipboard_set_up_editable (GTK_EDITABLE (search_bar->details->entry));

    return bar;
}

CajaQuery *
caja_search_bar_get_query (CajaSearchBar *bar)
{
    const char *query_text;
    CajaQuery *query;

    query_text = gtk_entry_get_text (GTK_ENTRY (bar->details->entry));

    /* Empty string is a NULL query */
    if (query_text && query_text[0] == '\0')
    {
        return NULL;
    }

    query = caja_query_new ();
    caja_query_set_text (query, query_text);

    return query;
}

void
caja_search_bar_grab_focus (CajaSearchBar *bar)
{
    gtk_widget_grab_focus (bar->details->entry);
}

void
caja_search_bar_clear (CajaSearchBar *bar)
{
    gtk_entry_set_text (GTK_ENTRY (bar->details->entry), "");
}
