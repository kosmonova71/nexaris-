/* -*- Mode: C; indent-tabs-mode: t; c-basic-offset: 8; tab-width: 8 -*- */

/*
 * Caja
 *
 * Copyright (C) 2000 Eazel, Inc.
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
 * Author: Maciej Stachowiak <mjs@eazel.com>
 *         Ettore Perazzoli <ettore@gnu.org>
 *         Michael Meeks <michael@nuclecu.unam.mx>
 *	   Andy Hertzfeld <andy@eazel.com>
 *
 */

/* caja-location-bar.c - Location bar for Caja
 */

#include <config.h>
#include <stdio.h>
#include <string.h>

/* gdkkeysyms.h is pulled in by <gdk/gdk.h>/<gtk/gtk.h> in GTK4 */
#include <gtk/gtk.h>
#include "caja-gtk4-compat.h"
#include <glib/gi18n.h>

#include <eel/eel-accessibility.h>
#include <eel/eel-glib-extensions.h>
#include <eel/eel-gtk-macros.h>
#include <eel/eel-stock-dialogs.h>
#include <eel/eel-string.h>
#include <eel/eel-vfs-extensions.h>

#include <libcaja-private/caja-icon-dnd.h>
#include <libcaja-private/caja-clipboard.h>

#include "caja-location-bar.h"
#include "caja-location-entry.h"
#include "caja-window-private.h"
#include "caja-window.h"
#include "caja-navigation-window-pane.h"

#define CAJA_DND_URI_LIST_TYPE 	  "text/uri-list"
#define CAJA_DND_TEXT_PLAIN_TYPE 	  "text/plain"

static const char untranslated_location_label[] = N_("Location:");
static const char untranslated_go_to_label[] = N_("Go To:");
#define LOCATION_LABEL _(untranslated_location_label)
#define GO_TO_LABEL _(untranslated_go_to_label)

struct _CajaLocationBarPrivate
{
    GtkLabel *label;
    CajaEntry *entry;

    char *last_location;

    guint idle_id;
};

enum
{
    CAJA_DND_MC_DESKTOP_ICON,
    CAJA_DND_URI_LIST,
    CAJA_DND_TEXT_PLAIN,
    CAJA_DND_NTARGETS
};

enum {
	CANCEL,
	LOCATION_CHANGED,
	LAST_SIGNAL
};

static guint signals[LAST_SIGNAL];

/* GTK4: drop-target MIME types (previously GtkTargetEntry). */
static const char *drop_mime_types [] =
{
    CAJA_DND_URI_LIST_TYPE,
    CAJA_DND_TEXT_PLAIN_TYPE,
};

G_DEFINE_TYPE_WITH_PRIVATE (CajaLocationBar, caja_location_bar, GTK_TYPE_BOX);

static CajaNavigationWindow *
caja_location_bar_get_window (GtkWidget *bar)
{
    return CAJA_NAVIGATION_WINDOW (gtk_widget_get_ancestor (bar, CAJA_TYPE_WINDOW));
}

/**
 * caja_location_bar_get_location
 *
 * Get the "URI" represented by the text in the location bar.
 *
 * @bar: A CajaLocationBar.
 *
 * returns a newly allocated "string" containing the mangled
 * (by g_file_parse_name) text that the user typed in...maybe a URI
 * but not guaranteed.
 *
 **/
static char *
caja_location_bar_get_location (CajaLocationBar *bar)
{
    char *user_location, *uri;
    GFile *location;

    user_location = gtk_editable_get_chars (GTK_EDITABLE (bar->details->entry), 0, -1);
    location = g_file_parse_name (user_location);
    g_free (user_location);
    uri = g_file_get_uri (location);
    g_object_unref (location);
    return uri;
}

static void
emit_location_changed (CajaLocationBar *bar)
{
    char *location;

    location = caja_location_bar_get_location (bar);
    g_signal_emit (bar,
                   signals[LOCATION_CHANGED], 0,
                   location);
    g_free (location);
}

/* GTK4: shared body of the drop handlers.  Consumes a NULL-terminated
 * URI list; returns whether the drop was accepted. */
static gboolean
location_bar_handle_drop_uris (GtkWidget *widget,
                               char     **names)
{
    int name_count;
    CajaNavigationWindow *window;
    gboolean new_windows_for_extras;
    CajaLocationBar *self = CAJA_LOCATION_BAR (widget);

    if (names == NULL || *names == NULL)
    {
        g_warning ("No D&D URI's");
        g_strfreev (names);
        return FALSE;
    }

    window = caja_location_bar_get_window (widget);
    new_windows_for_extras = FALSE;
    /* Ask user if they really want to open multiple windows
     * for multiple dropped URIs. This is likely to have been
     * a mistake.
     */
    name_count = g_strv_length (names);
    if (name_count > 1)
    {
        char *prompt;
        char *detail;

        prompt = g_strdup_printf (ngettext("Do you want to view %d location?",
                                           "Do you want to view %d locations?",
                                           name_count),
                                  name_count);
        detail = g_strdup_printf (ngettext("This will open %d separate window.",
                                           "This will open %d separate windows.",
                                           name_count),
                                  name_count);
        /* eel_run_simple_dialog should really take in pairs
         * like gtk_dialog_new_with_buttons() does. */
        new_windows_for_extras = eel_run_simple_dialog
                                 (GTK_WIDGET (window),
                                  TRUE,
                                  GTK_MESSAGE_QUESTION,
                                  prompt,
                                  detail,
                                  "process-stop", "gtk-ok",
                                  NULL) != 0 /* Nexaris_OK */;

        g_free (prompt);
        g_free (detail);

        if (!new_windows_for_extras)
        {
            g_strfreev (names);
            return FALSE;
        }
    }

    caja_location_bar_set_location (self, names[0]);
    emit_location_changed (self);

    if (new_windows_for_extras)
    {
        CajaApplication *application;
        GdkScreen *screen;
        int i;
        CajaWindow *new_window = NULL;
        GFile *location = NULL;

        application = CAJA_WINDOW (window)->application;
        screen = gtk_window_get_screen (GTK_WINDOW (window));

        for (i = 1; names[i] != NULL; ++i)
        {
            new_window = caja_application_create_navigation_window (application, screen);

            location = g_file_new_for_uri (names[i]);
            caja_window_go_to (new_window, location);
            g_object_unref (location);
        }
    }

    g_strfreev (names);

    return TRUE;
}

/* GTK4: GtkDropTargetAsync "drop" plumbing; the payload is read
 * asynchronously then dispatched to location_bar_handle_drop_uris(). */
typedef struct
{
    GtkWidget *widget;
    GdkDrop *drop;
} LocationBarDropRead;

static void
location_bar_drop_read_cb (GObject      *source_object,
                           GAsyncResult *result,
                           gpointer      user_data)
{
    LocationBarDropRead *read = user_data;
    GError *error = NULL;
    const GValue *value;
    GdkDragAction action;

    value = gdk_drop_read_value_finish (read->drop, result, &error);
    if (error != NULL)
    {
        g_warning ("drop data read failed: %s", error->message);
        g_error_free (error);
    }

    if (value != NULL && G_VALUE_HOLDS_STRING (value))
    {
        char **names = g_uri_list_extract_uris (g_value_get_string (value));

        location_bar_handle_drop_uris (read->widget, names);
    }

    /* GTK4 has no negotiated "selected action"; prefer COPY. */
    action = gdk_drop_get_actions (read->drop);
    if (action != GDK_ACTION_ASK)
    {
        if (action & GDK_ACTION_COPY)
            action = GDK_ACTION_COPY;
        else if (action & GDK_ACTION_MOVE)
            action = GDK_ACTION_MOVE;
        else if (action & GDK_ACTION_LINK)
            action = GDK_ACTION_LINK;
        else
            action = GDK_ACTION_COPY;
    }

    gdk_drop_finish (read->drop, action);
    g_object_unref (read->drop);
    g_free (read);
}

static gboolean
location_bar_drop_cb (GtkDropTargetAsync *drop_target,
                      GdkDrop             *drop,
                      gdouble              x,
                      gdouble              y,
                      gpointer             user_data)
{
    GtkWidget *widget = user_data;
    LocationBarDropRead *read;
    GdkContentFormats *formats;

    /* Only handle payloads we can turn into a URI list. */
    formats = gdk_drop_get_formats (drop);
    if (!gdk_content_formats_contain_mime_type (formats, CAJA_DND_URI_LIST_TYPE) &&
        !gdk_content_formats_contain_mime_type (formats, CAJA_DND_TEXT_PLAIN_TYPE))
    {
        gdk_content_formats_unref (formats);
        gdk_drop_finish (drop, GDK_ACTION_COPY);
        return TRUE;
    }
    gdk_content_formats_unref (formats);

    read = g_new0 (LocationBarDropRead, 1);
    read->widget = widget;
    read->drop = g_object_ref (drop);

    gdk_drop_read_value_async (drop, G_TYPE_STRING, G_PRIORITY_DEFAULT,
                               NULL, location_bar_drop_read_cb, read);

    return TRUE;
}

/* GTK4: GtkDragSource "prepare" signal; the payload is the entry
 * text offered as both text/uri-list and text/plain. */
static GdkContentProvider *
location_bar_drag_prepare (GtkDragSource *source,
                           double         x,
                           double         y,
                           gpointer       user_data)
{
    CajaLocationBar *self = user_data;
    char *entry_text;
    GBytes *bytes;
    GdkContentProvider *providers[2];
    GdkContentProvider *provider;

    entry_text = caja_location_bar_get_location (self);
    bytes = g_bytes_new (entry_text, eel_strlen (entry_text));
    g_free (entry_text);

    providers[0] = gdk_content_provider_new_for_bytes
                   (CAJA_DND_URI_LIST_TYPE, bytes);
    providers[1] = gdk_content_provider_new_for_bytes
                   (CAJA_DND_TEXT_PLAIN_TYPE, bytes);
    g_bytes_unref (bytes);

    if (providers[0] == NULL || providers[1] == NULL)
    {
        g_clear_object (&providers[0]);
        g_clear_object (&providers[1]);
        return NULL;
    }

    provider = gdk_content_provider_new_union (providers, 2);

    return provider;
}

/* routine that determines the usize for the label widget as larger
   then the size of the largest string and then sets it to that so
   that we don't have localization problems. see
   gtk_label_finalize_lines in gtklabel.c (line 618) for the code that
   we are imitating here. */

static void
style_set_handler (GtkWidget *widget, GtkStyleContext *previous_style)
{
    PangoLayout *layout;
    int width, width2;
    int xpad;
    gint margin_start, margin_end;

    layout = gtk_label_get_layout (GTK_LABEL(widget));

    layout = pango_layout_copy (layout);

    pango_layout_set_text (layout, LOCATION_LABEL, -1);
    pango_layout_get_pixel_size (layout, &width, NULL);

    pango_layout_set_text (layout, GO_TO_LABEL, -1);
    pango_layout_get_pixel_size (layout, &width2, NULL);
    width = MAX (width, width2);

    margin_start = gtk_widget_get_margin_start (widget);
    margin_end = gtk_widget_get_margin_end (widget);
    xpad = margin_start + margin_end;

    width += 2 * xpad;

    gtk_widget_set_size_request (widget, width, -1);

    g_object_unref (layout);
}

static gboolean
label_button_pressed_callback (GtkWidget             *widget,
                               GdkEventButton        *event)
{
    CajaNavigationWindow *window;
    CajaWindowSlot       *slot;
    CajaView             *view;
    GtkWidget                *label;

    if (event->button != 3)
    {
        return FALSE;
    }

    window = caja_location_bar_get_window (gtk_widget_get_parent (widget));
    slot = CAJA_WINDOW (window)->details->active_pane->active_slot;
    view = slot->content_view;
    label = gtk_bin_get_child (GTK_BIN (widget));
    /* only pop-up if the URI in the entry matches the displayed location */
    if (view == NULL ||
            strcmp (gtk_label_get_text (GTK_LABEL (label)), LOCATION_LABEL))
    {
        return FALSE;
    }

    caja_view_pop_up_location_context_menu (view, event, NULL);

    return FALSE;
}

static void
editable_activate_callback (GtkEntry *entry,
                            gpointer user_data)
{
    CajaLocationBar *self = user_data;
    const char *entry_text;

    entry_text = gtk_entry_get_text (entry);
    if (entry_text != NULL && *entry_text != '\0')
    {
            emit_location_changed (self);
    }
}

/**
 * caja_location_bar_update_label
 *
 * if the text in the entry matches the uri, set the label to "location", otherwise use "goto"
 *
 **/
static void
caja_location_bar_update_label (CajaLocationBar *bar)
{
    const char *current_text;
    GFile *location;
    GFile *last_location;

    if (bar->details->last_location == NULL){
        gtk_label_set_text (GTK_LABEL (bar->details->label), GO_TO_LABEL);
        caja_location_entry_set_secondary_action (CAJA_LOCATION_ENTRY (bar->details->entry),
                                                  CAJA_LOCATION_ENTRY_ACTION_GOTO);
        return;
    }

    current_text = gtk_entry_get_text (GTK_ENTRY (bar->details->entry));
    location = g_file_parse_name (current_text);
    last_location = g_file_parse_name (bar->details->last_location);

    if (g_file_equal (last_location, location)) {
        gtk_label_set_text (GTK_LABEL (bar->details->label), LOCATION_LABEL);
        caja_location_entry_set_secondary_action (CAJA_LOCATION_ENTRY (bar->details->entry),
                                                  CAJA_LOCATION_ENTRY_ACTION_CLEAR);
    } else {
        gtk_label_set_text (GTK_LABEL (bar->details->label), GO_TO_LABEL);
        caja_location_entry_set_secondary_action (CAJA_LOCATION_ENTRY (bar->details->entry),
                                                  CAJA_LOCATION_ENTRY_ACTION_GOTO);
    }

    g_object_unref (location);
    g_object_unref (last_location);
}

static void
editable_changed_callback (GtkEntry *entry,
                           gpointer user_data)
{
    caja_location_bar_update_label (CAJA_LOCATION_BAR (user_data));
}

void
caja_location_bar_activate (CajaLocationBar *bar)
{
    /* Put the keyboard focus in the text field when switching to this mode,
     * and select all text for easy overtyping
     */
    gtk_widget_grab_focus (GTK_WIDGET (bar->details->entry));
    caja_entry_select_all (bar->details->entry);
}

static void
caja_location_bar_cancel (CajaLocationBar *bar)
{
    char *last_location;

    last_location = bar->details->last_location;
    caja_location_bar_set_location (bar, last_location);
}

static void
finalize (GObject *object)
{
    CajaLocationBar *bar;

    bar = CAJA_LOCATION_BAR (object);

    /* cancel the pending idle call, if any */
    if (bar->details->idle_id != 0)
    {
        g_source_remove (bar->details->idle_id);
        bar->details->idle_id = 0;
    }

    g_free (bar->details->last_location);
    bar->details->last_location = NULL;

    G_OBJECT_CLASS (caja_location_bar_parent_class)->finalize (object);
}

static void
caja_location_bar_class_init (CajaLocationBarClass *klass)
 {
    GObjectClass *gobject_class;
    GtkBindingSet *binding_set;

    gobject_class = G_OBJECT_CLASS (klass);
    gobject_class->finalize = finalize;

    klass->cancel = caja_location_bar_cancel;

    signals[CANCEL] = g_signal_new
            ("cancel",
            G_TYPE_FROM_CLASS (klass),
            G_SIGNAL_RUN_LAST | G_SIGNAL_ACTION,
            G_STRUCT_OFFSET (CajaLocationBarClass,
                             cancel),
            NULL, NULL,
            g_cclosure_marshal_VOID__VOID,
            G_TYPE_NONE, 0);

    signals[LOCATION_CHANGED] = g_signal_new
            ("location-changed",
            G_TYPE_FROM_CLASS (klass),
            G_SIGNAL_RUN_LAST, 0,
            NULL, NULL,
            g_cclosure_marshal_VOID__STRING,
            G_TYPE_NONE, 1, G_TYPE_STRING);

    binding_set = gtk_binding_set_by_class (klass);
    gtk_binding_entry_add_signal (binding_set, GDK_KEY_Escape, 0, "cancel", 0);
}

static void
caja_location_bar_init (CajaLocationBar *bar)
{
    GtkWidget *label;
    GtkWidget *entry;
    GtkWidget *event_box;

    bar->details = caja_location_bar_get_instance_private (bar);

    gtk_orientable_set_orientation (GTK_ORIENTABLE (bar),
                                    GTK_ORIENTATION_HORIZONTAL);

    event_box = gtk_event_box_new ();
    gtk_event_box_set_visible_window (GTK_EVENT_BOX (event_box), FALSE);

    gtk_container_set_border_width (GTK_CONTAINER (event_box), 4);
    label = gtk_label_new (LOCATION_LABEL);
    gtk_container_add   (GTK_CONTAINER (event_box), label);
    gtk_label_set_justify (GTK_LABEL (label), GTK_JUSTIFY_RIGHT);
    gtk_label_set_xalign (GTK_LABEL (label), 1.0);
    gtk_label_set_yalign (GTK_LABEL (label), 0.5);
    /* GTK4: "style_set" is gone; size the label once up front and
     * again when the scale factor changes (font metrics source). */
    style_set_handler (label, NULL);
    g_signal_connect (label, "notify::scale-factor",
                      G_CALLBACK (style_set_handler), NULL);

    gtk_box_pack_start (GTK_BOX (bar), event_box, FALSE, TRUE, 4);

    entry = caja_location_entry_new ();

    g_signal_connect_object (entry, "activate",
                             G_CALLBACK (editable_activate_callback), bar, G_CONNECT_AFTER);
    g_signal_connect_object (entry, "changed",
                             G_CALLBACK (editable_changed_callback), bar, 0);

    gtk_box_pack_start (GTK_BOX (bar), entry, TRUE, TRUE, 0);

    eel_accessibility_set_up_label_widget_relation (label, entry);

    /* Label context menu */
    caja_compat_connect_button_press_dash (event_box,
                                           G_CALLBACK (label_button_pressed_callback), NULL);

    /* Drag source (GTK4: GtkDragSource; the entry text is offered as
     * text/uri-list and text/plain via a union provider). */
    {
        GtkDragSource *drag_source = gtk_drag_source_new ();

        /* GtkDragSource only supports a single start button; the
         * GTK3 code allowed buttons 1 and 3. */
        gtk_drag_source_set_actions (drag_source,
                                     GDK_ACTION_COPY | GDK_ACTION_LINK);
        g_signal_connect (drag_source, "prepare",
                          G_CALLBACK (location_bar_drag_prepare), bar);
        gtk_widget_add_controller (GTK_WIDGET (event_box),
                                   GTK_EVENT_CONTROLLER (drag_source));
    }

    /* Drag dest (GTK4: GtkDropTargetAsync). */
    {
        GdkContentFormats *formats = gdk_content_formats_new (drop_mime_types,
                                                               G_N_ELEMENTS (drop_mime_types));
        GtkDropTargetAsync *drop_target;

        drop_target = gtk_drop_target_async_new (formats,
                                                 GDK_ACTION_COPY | GDK_ACTION_MOVE | GDK_ACTION_LINK);
        g_signal_connect (drop_target, "drop",
                          G_CALLBACK (location_bar_drop_cb), bar);
        gtk_widget_add_controller (GTK_WIDGET (bar),
                                   GTK_EVENT_CONTROLLER (drop_target));
    }

    bar->details->label = GTK_LABEL (label);
    bar->details->entry = CAJA_ENTRY (entry);

    gtk_widget_set_visible (GTK_WIDGET (bar), TRUE);
}

GtkWidget *
caja_location_bar_new (CajaNavigationWindowPane *pane)
{
    GtkWidget *bar;
    CajaLocationBar *location_bar;

    bar = gtk_widget_new (CAJA_TYPE_LOCATION_BAR, NULL);
    location_bar = CAJA_LOCATION_BAR (bar);

    /* Clipboard (GTK4 port: libcaja-private API now takes only the
     * editable; UI-manager clipboard actions are handled separately). */
    caja_clipboard_set_up_editable (GTK_EDITABLE (location_bar->details->entry));

    return bar;
}

void
caja_location_bar_set_location (CajaLocationBar *bar,
                                const char *location)
{
    g_assert (location != NULL);

    /* Note: This is called in reaction to external changes, and
     * thus should not emit the LOCATION_CHANGED signal. */

    if (eel_uri_is_search (location))
    {
        caja_location_entry_set_special_text (CAJA_LOCATION_ENTRY (bar->details->entry),
                                              "");
    }
    else
    {
        char *formatted_location;
        GFile *file;

        file = g_file_new_for_uri (location);
        formatted_location = g_file_get_parse_name (file);
        g_object_unref (file);
        caja_location_entry_update_current_location (CAJA_LOCATION_ENTRY (bar->details->entry),
                formatted_location);

        /* Add trailing slash in display only so users can immediately type a subfolder */
        if (!g_str_has_suffix (formatted_location, G_DIR_SEPARATOR_S))
        {
            char *display_location;

            display_location = g_strconcat (formatted_location, G_DIR_SEPARATOR_S, NULL);
            caja_entry_set_text (CAJA_ENTRY (bar->details->entry), display_location);
            g_free (display_location);
        }

        g_free (formatted_location);
    }

    /* remember the original location for later comparison */

    if (bar->details->last_location != location)
    {
        g_free (bar->details->last_location);
        bar->details->last_location = g_strdup (location);
    }

    caja_location_bar_update_label (bar);
}

static void
override_background_color (GtkWidget *widget,
                           GdkRGBA   *rgba)
{
    gchar          *css;
    GtkCssProvider *provider;

    provider = gtk_css_provider_new ();

    /* GTK4: per-widget CSS providers are gone; scope the rule with a
     * css class on the entry instead. */
    gtk_widget_add_css_class (widget, "caja-location-bar-custom-bg");
    css = g_strdup_printf (".caja-location-bar-custom-bg { background-color: %s; }",
                           gdk_rgba_to_string (rgba));
    gtk_css_provider_load_from_string (provider, css);
    g_free (css);

    gtk_style_context_add_provider_for_display (gdk_display_get_default (),
                                                GTK_STYLE_PROVIDER (provider),
                                                GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref (provider);
}

/* change background color based on activity state */
void
caja_location_bar_set_active (CajaLocationBar *location_bar, gboolean is_active)
{
    GtkStyleContext *style;
    GdkRGBA color;
    GdkRGBA *c;
    static GdkRGBA bg_active;
    static GdkRGBA bg_inactive;

    style = gtk_widget_get_style_context (GTK_WIDGET (location_bar->details->entry));

    /* GTK4: GtkStyleContext color queries are deprecated stubs and never
     * set @c; fall back to a neutral color instead of dereferencing NULL. */
    c = NULL;
    if (is_active)
        gtk_style_context_get (style, GTK_STATE_FLAG_NORMAL,
                               GTK_STYLE_PROPERTY_BACKGROUND_COLOR,
                               &c, NULL);
    else
        gtk_style_context_get (style, GTK_STATE_FLAG_INSENSITIVE,
                               GTK_STYLE_PROPERTY_BACKGROUND_COLOR,
                               &c, NULL);

    if (c == NULL)
    {
        color.red = color.green = color.blue = color.alpha = 1.0;
    }
    else
    {
        color = *c;
        gdk_rgba_free (c);
    }

    if (is_active)
    {
        if (gdk_rgba_equal (&bg_active, &bg_inactive))
            bg_active = color;

        override_background_color (GTK_WIDGET (location_bar->details->entry), &bg_active);
    }
    else
    {
        if (gdk_rgba_equal (&bg_active, &bg_inactive))
            bg_inactive = color;

        override_background_color(GTK_WIDGET (location_bar->details->entry), &bg_inactive);
    }
}

CajaEntry *
caja_location_bar_get_entry (CajaLocationBar *location_bar)
{
    return location_bar->details->entry;
}
