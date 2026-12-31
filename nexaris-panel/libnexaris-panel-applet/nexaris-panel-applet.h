/*
 * nexaris-panel-applet.h: panel applet writing API.
 *
 * Copyright (C) 2001 Sun Microsystems, Inc.
 * Copyright (C) 2026 Nexaris Developer Andrew Power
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
 *
 * Authors:
 *     Mark McLoughlin <mark@skynet.ie>
 */

#ifndef __Nexaris_PANEL_APPLET_H__
#define __Nexaris_PANEL_APPLET_H__

#include <glib.h>
#include <gtk/gtk.h>
#include <gdk/gdk.h>
#include <cairo.h>
#include <cairo-gobject.h>

G_BEGIN_DECLS

#define PANEL_TYPE_APPLET nexaris_panel_applet_get_type ()
G_DECLARE_DERIVABLE_TYPE (NexarisPanelApplet, nexaris_panel_applet, Nexaris_PANEL, APPLET, GtkBox)

typedef enum {
    Nexaris_PANEL_APPLET_ORIENT_UP,
    Nexaris_PANEL_APPLET_ORIENT_DOWN,
    Nexaris_PANEL_APPLET_ORIENT_LEFT,
    Nexaris_PANEL_APPLET_ORIENT_RIGHT
#define Nexaris_PANEL_APPLET_ORIENT_FIRST Nexaris_PANEL_APPLET_ORIENT_UP
#define Nexaris_PANEL_APPLET_ORIENT_LAST  Nexaris_PANEL_APPLET_ORIENT_RIGHT
} NexarisPanelAppletOrient;

typedef enum {
    PANEL_NO_BACKGROUND,
    PANEL_COLOR_BACKGROUND,
    PANEL_PIXMAP_BACKGROUND
} NexarisPanelAppletBackgroundType;

typedef enum {
    Nexaris_PANEL_APPLET_FLAGS_NONE   = 0,
    Nexaris_PANEL_APPLET_EXPAND_MAJOR = 1 << 0,
    Nexaris_PANEL_APPLET_EXPAND_MINOR = 1 << 1,
    Nexaris_PANEL_APPLET_HAS_HANDLE   = 1 << 2
#define Nexaris_PANEL_APPLET_FLAGS_ALL (Nexaris_PANEL_APPLET_EXPAND_MAJOR|Nexaris_PANEL_APPLET_EXPAND_MINOR|Nexaris_PANEL_APPLET_HAS_HANDLE)
} NexarisPanelAppletFlags;

typedef gboolean (*NexarisPanelAppletFactoryCallback) (NexarisPanelApplet *applet, const gchar *iid, gpointer user_data);

struct _NexarisPanelAppletClass {
    GtkBoxClass box_class;

    void    (*change_orient)            (NexarisPanelApplet         *applet,
                                         NexarisPanelAppletOrient    orient);

    void    (*change_size)              (NexarisPanelApplet   *applet,
                                         guint              size);

    void    (*change_background)        (NexarisPanelApplet               *applet,
                                         NexarisPanelAppletBackgroundType  type,
                                         GdkRGBA                       *color,
                                         cairo_pattern_t               *pattern);

    void    (*move_focus_out_of_applet) (NexarisPanelApplet    *frame,
                                         GtkDirectionType    direction);

    gboolean (*activate)                (NexarisPanelApplet    *applet,
                                         const gchar        *action,
                                         guint32             timestamp);
};

GtkWidget*              nexaris_panel_applet_new                       (void);

GType                   nexaris_panel_applet_get_type                  (void) G_GNUC_CONST;

NexarisPanelAppletOrient   nexaris_panel_applet_get_orient                (NexarisPanelApplet   *applet);

guint                   nexaris_panel_applet_get_size                  (NexarisPanelApplet   *applet);

NexarisPanelAppletBackgroundType   nexaris_panel_applet_get_background    (NexarisPanelApplet   *applet,
                                                 /* return values */ GdkRGBA           *color,
                                                                     cairo_pattern_t  **pattern);

void                    nexaris_panel_applet_set_background_widget     (NexarisPanelApplet   *applet,
                                                                     GtkWidget         *widget);

gchar*                  nexaris_panel_applet_get_preferences_path      (NexarisPanelApplet   *applet);

NexarisPanelAppletFlags    nexaris_panel_applet_get_flags                 (NexarisPanelApplet   *applet);

void                    nexaris_panel_applet_set_flags                 (NexarisPanelApplet       *applet,
                                                                     NexarisPanelAppletFlags   flags);

void                    nexaris_panel_applet_set_size_hints            (NexarisPanelApplet    *applet,
                                                                     const int          *size_hints,
                                                                     int                 n_elements,
                                                                     int                 base_size);

gboolean                nexaris_panel_applet_get_locked_down           (NexarisPanelApplet    *applet);

/* Does nothing when not on X11 */
void                    nexaris_panel_applet_request_focus             (NexarisPanelApplet    *applet,
                                                                     guint32             timestamp);

void                    nexaris_panel_applet_setup_menu                (NexarisPanelApplet    *applet,
                                                                     GMenuModel         *menu_model);

void                    nexaris_panel_applet_setup_menu_from_file      (NexarisPanelApplet    *applet,
                                                                     const gchar        *filename);

void                    nexaris_panel_applet_setup_menu_from_resource  (NexarisPanelApplet    *applet,
                                                                     const gchar        *resource_path);

int                     nexaris_panel_applet_factory_main              (const gchar   *factory_id,
                                                                     gboolean       out_process,
                                                                     GType          applet_type,
                                                                     NexarisPanelAppletFactoryCallback callback,
                                                                     gpointer       data);

int                     nexaris_panel_applet_factory_setup_in_process  (const gchar    *factory_id,
                                                                     GType           applet_type,
                                                                     NexarisPanelAppletFactoryCallback callback,
                                                                     gpointer        data);

/*
 * These macros are getting a bit unwieldy.
 *
 * Things to define for these:
 *     + required if Native Language Support is enabled (ENABLE_NLS):
 *                   GETTEXT_PACKAGE and NexarisLOCALEDIR
 */

#if !defined(ENABLE_NLS)
    #define _Nexaris_PANEL_APPLET_SETUP_GETTEXT(call_textdomain) \
        do { } while (0)
#else /* defined(ENABLE_NLS) */
    #ifndef NexarisLOCALEDIR
    #  if defined(NEXARISLOCALEDIR)
    #    define NexarisLOCALEDIR NEXARISLOCALEDIR
    #  elif defined(NEXARISLOCALEDIR)
    #    define NexarisLOCALEDIR NEXARISLOCALEDIR
    #  elif defined(LOCALEDIR)
    #    define NexarisLOCALEDIR LOCALEDIR
    #  else
    #    define NexarisLOCALEDIR "/usr/share/locale"
    #  endif
    #endif
    #include <libintl.h>
    #define _Nexaris_PANEL_APPLET_SETUP_GETTEXT(call_textdomain) \
    do { \
        bindtextdomain (GETTEXT_PACKAGE, NexarisLOCALEDIR); \
        bind_textdomain_codeset (GETTEXT_PACKAGE, "UTF-8"); \
        if (call_textdomain) \
            textdomain (GETTEXT_PACKAGE); \
    } while (0)
#endif /* !defined(ENABLE_NLS) */

#define Nexaris_PANEL_APPLET_OUT_PROCESS_FACTORY(factory_id, type, name, callback, data) \
int main(int argc, char *argv[]) \
{ \
    GOptionContext *context; \
    GError *error; \
    int retval; \
     \
    _Nexaris_PANEL_APPLET_SETUP_GETTEXT (TRUE); \
     \
    context = g_option_context_new(""); \
     \
    error = NULL; \
    if (!g_option_context_parse (context, &argc, &argv, &error)) \
    { \
        if (error) \
        { \
            g_printerr ("Cannot parse arguments: %s.\n", error->message); \
            g_error_free (error); \
        } \
        else \
        { \
            g_printerr ("Cannot parse arguments.\n"); \
        } \
        g_option_context_free (context); \
        return 1; \
    } \
     \
    gtk_init (); \
     \
    retval = nexaris_panel_applet_factory_main (factory_id,TRUE, type, callback, data); \
    g_option_context_free (context); \
     \
    return retval; \
}

#define Nexaris_PANEL_APPLET_IN_PROCESS_FACTORY(factory_id, type, descr, callback, data) \
gboolean _nexaris_panel_applet_shlib_factory (void);    \
G_MODULE_EXPORT gint _nexaris_panel_applet_shlib_factory(void) \
{ \
    _Nexaris_PANEL_APPLET_SETUP_GETTEXT(FALSE); \
return nexaris_panel_applet_factory_setup_in_process (factory_id, type,                 \
                                               callback, data);  \
}

G_END_DECLS

#endif /* __Nexaris_PANEL_APPLET_H__ */
