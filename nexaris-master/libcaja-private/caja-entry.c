/* -*- Mode: C; indent-tabs-mode: t; c-basic-offset: 8; tab-width: 8 -*- */

/* CajaEntry: one-line text editing widget. This consists of bug fixes
 * and other improvements to GtkEntry, and all the changes could be rolled
 * into GtkEntry some day.
 *
 * Copyright (C) 2000 Eazel, Inc.
 *
 * Author: John Sullivan <sullivan@eazel.com>
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Library General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Library General Public License for more details.
 *
 * You should have received a copy of the GNU Library General Public
 * License along with this library; if not, write to the
 * Free Software Foundation, Inc., 51 Franklin St, Fifth Floor,
 * Boston, MA 02110-1301, USA.
 */

#include <config.h>
#include <string.h>
#include <gtk/gtk.h>
#include <glib/gi18n.h>

#include "caja-gtk4-compat.h"

#include <eel/eel-gdk-extensions.h>
#include <eel/eel-gtk-macros.h>

#include "caja-entry.h"
#include "caja-global-preferences.h"

struct CajaEntryDetails
{
    gboolean user_edit;
    gboolean special_tab_handling;

    guint select_idle_id;
};

enum
{
    USER_CHANGED,
    SELECTION_CHANGED,
    LAST_SIGNAL
};
static guint signals[LAST_SIGNAL] = { 0 };

static void caja_entry_editable_init (GtkEditableInterface *iface);
static gboolean caja_entry_key_pressed (GtkEventControllerKey *controller,
                                        unsigned int keyval,
                                        unsigned int keycode,
                                        GdkModifierType state,
                                        gpointer user_data);

G_DEFINE_TYPE_WITH_CODE (CajaEntry, caja_entry, GTK_TYPE_ENTRY,
                         G_IMPLEMENT_INTERFACE (GTK_TYPE_EDITABLE,
                                 caja_entry_editable_init));

static GtkEditableInterface *parent_editable_interface = NULL;

static void
caja_entry_init (CajaEntry *entry)
{
    entry->details = g_new0 (CajaEntryDetails, 1);

    entry->details->user_edit = TRUE;

    /* Capture-phase key controller: runs before GtkEntry's own input
     * handling so the special Tab behaviour can consume the key. */
    {
        GtkEventController *controller;

        controller = gtk_event_controller_key_new ();
        gtk_event_controller_set_propagation_phase (controller,
                                                    GTK_PHASE_CAPTURE);
        g_signal_connect (controller, "key-pressed",
                          G_CALLBACK (caja_entry_key_pressed), entry);
        gtk_widget_add_controller (GTK_WIDGET (entry), controller);
    }
}

GtkWidget *
caja_entry_new (void)
{
    return g_object_new (CAJA_TYPE_ENTRY, NULL);
}

static void
caja_entry_finalize (GObject *object)
{
    CajaEntry *entry;

    entry = CAJA_ENTRY (object);

    if (entry->details->select_idle_id != 0)
    {
        g_source_remove (entry->details->select_idle_id);
    }

    g_free (entry->details);

    G_OBJECT_CLASS (caja_entry_parent_class)->finalize (object);
}

/* GTK4: widget *_event vfuncs are gone; key handling is done with a
 * GtkEventControllerKey in the capture phase so it runs before the
 * entry's own input handling. */
static gboolean
caja_entry_key_pressed (GtkEventControllerKey *controller,
                        unsigned int keyval,
                        unsigned int keycode,
                        GdkModifierType state,
                        gpointer user_data)
{
    CajaEntry *entry;
    GtkEditable *editable;

    entry = CAJA_ENTRY (user_data);
    editable = GTK_EDITABLE (entry);

    if (!gtk_editable_get_editable (editable))
    {
        return FALSE;
    }

    switch (keyval)
    {
    case GDK_KEY_Tab:
        /* The location bar entry wants TAB to work kind of
         * like it does in the shell for command completion,
         * so if we get a tab and there's a selection, we
         * should position the insertion point at the end of
         * the selection.
         */
        if (entry->details->special_tab_handling && gtk_editable_get_selection_bounds (editable, NULL, NULL))
        {
            int position;

            position = strlen (gtk_entry_get_text (GTK_ENTRY (editable)));
            gtk_editable_select_region (editable, position, position);
            return TRUE;
        }
        break;

    default:
        break;
    }

    return FALSE;
}

/* GTK4: motion/button/key_press event vfuncs are gone.  Selection
 * changes caused by mouse or keyboard input are funnelled through
 * GtkEditable::set_selection_bounds (overridden below), which emits
 * SELECTION_CHANGED, so the per-event observers are no longer needed. */

/**
 * caja_entry_select_all
 *
 * Select all text, leaving the text cursor position at the end.
 *
 * @entry: A CajaEntry
 **/
void
caja_entry_select_all (CajaEntry *entry)
{
    g_return_if_fail (CAJA_IS_ENTRY (entry));

    gtk_editable_set_position (GTK_EDITABLE (entry), -1);
    gtk_editable_select_region (GTK_EDITABLE (entry), 0, -1);
}

static gboolean
select_all_at_idle (gpointer callback_data)
{
    CajaEntry *entry;

    entry = CAJA_ENTRY (callback_data);

    caja_entry_select_all (entry);

    entry->details->select_idle_id = 0;

    return FALSE;
}

/**
 * caja_entry_select_all_at_idle
 *
 * Select all text at the next idle, not immediately.
 * This is useful when reacting to a key press, because
 * changing the selection and the text cursor position doesn't
 * work in a key_press signal handler.
 *
 * @entry: A CajaEntry
 **/
void
caja_entry_select_all_at_idle (CajaEntry *entry)
{
    g_return_if_fail (CAJA_IS_ENTRY (entry));

    /* If the text cursor position changes in this routine
     * then gtk_entry_key_press will unselect (and we want
     * to move the text cursor position to the end).
     */

    if (entry->details->select_idle_id == 0)
    {
        entry->details->select_idle_id = g_idle_add (select_all_at_idle, entry);
    }
}

/**
 * caja_entry_set_text
 *
 * This function wraps gtk_entry_set_text.  It sets undo_registered
 * to TRUE and preserves the old value for a later restore.  This is
 * done so the programmatic changes to the entry do not register
 * with the undo manager.
 *
 * @entry: A CajaEntry
 * @test: The text to set
 **/

void
caja_entry_set_text (CajaEntry *entry, const gchar *text)
{
    g_return_if_fail (CAJA_IS_ENTRY (entry));

    entry->details->user_edit = FALSE;
    gtk_entry_set_text (GTK_ENTRY (entry), text);
    entry->details->user_edit = TRUE;

    g_signal_emit (entry, signals[SELECTION_CHANGED], 0);
}

static void
caja_entry_set_selection_bounds (GtkEditable *editable,
                                 int start_pos,
                                 int end_pos)
{
    parent_editable_interface->set_selection_bounds (editable, start_pos, end_pos);

    g_signal_emit (editable, signals[SELECTION_CHANGED], 0);
}

static void
caja_entry_insert_text (GtkEditable *editable, const gchar *text,
                        int length, int *position)
{
    CajaEntry *entry;

    entry = CAJA_ENTRY(editable);

    /* Fire off user changed signals */
    if (entry->details->user_edit)
    {
        g_signal_emit (editable, signals[USER_CHANGED], 0);
    }

    parent_editable_interface->insert_text (editable, text, length, position);

    g_signal_emit (editable, signals[SELECTION_CHANGED], 0);
}

static void
caja_entry_delete_text (GtkEditable *editable, int start_pos, int end_pos)
{
    CajaEntry *entry;

    entry = CAJA_ENTRY (editable);

    /* Fire off user changed signals */
    if (entry->details->user_edit)
    {
        g_signal_emit (editable, signals[USER_CHANGED], 0);
    }

    parent_editable_interface->delete_text (editable, start_pos, end_pos);

    g_signal_emit (editable, signals[SELECTION_CHANGED], 0);
}

/* The selection_clear_event workaround for the GTK bug no longer
 * applies: GdkEventSelection/GdkSelection are gone in GTK4. */
static void
caja_entry_editable_init (GtkEditableInterface *iface)
{
    parent_editable_interface = g_type_interface_peek_parent (iface);

    iface->insert_text = caja_entry_insert_text;
    iface->delete_text = caja_entry_delete_text;
    iface->set_selection_bounds = caja_entry_set_selection_bounds;

    /* Otherwise we might need some memcpy loving */
    g_assert (iface->do_insert_text != NULL);
    g_assert (iface->do_delete_text != NULL);
}

static void
caja_entry_class_init (CajaEntryClass *class)
{
    GtkWidgetClass *widget_class;
    GObjectClass *gobject_class;

    widget_class = GTK_WIDGET_CLASS (class);
    gobject_class = G_OBJECT_CLASS (class);

    /* GTK4: no more *_event vfuncs on GtkWidgetClass.  The Tab special
     * handling is installed as a capture-phase key controller in
     * caja_entry_init(); selection-change notification is covered by
     * the GtkEditable::set_selection_bounds override. */

    gobject_class->finalize = caja_entry_finalize;

    /* Set up signals */
    signals[USER_CHANGED] = g_signal_new
                            ("user_changed",
                             G_TYPE_FROM_CLASS (class),
                             G_SIGNAL_RUN_LAST,
                             G_STRUCT_OFFSET (CajaEntryClass, user_changed),
                             NULL, NULL,
                             g_cclosure_marshal_VOID__VOID,
                             G_TYPE_NONE, 0);
    signals[SELECTION_CHANGED] = g_signal_new
                                 ("selection_changed",
                                  G_TYPE_FROM_CLASS (class),
                                  G_SIGNAL_RUN_LAST,
                                  G_STRUCT_OFFSET (CajaEntryClass, selection_changed),
                                  NULL, NULL,
                                  g_cclosure_marshal_VOID__VOID,
                                  G_TYPE_NONE, 0);
}

void
caja_entry_set_special_tab_handling (CajaEntry *entry,
                                     gboolean special_tab_handling)
{
    g_return_if_fail (CAJA_IS_ENTRY (entry));

    entry->details->special_tab_handling = special_tab_handling;
}

