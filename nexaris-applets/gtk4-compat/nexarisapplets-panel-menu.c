/*
 * GTK3-compatible panel applet menu setup for the GTK4 port.
 *
 * Upstream GTK3 libnexaris-panel-applet provided:
 *   nexaris_panel_applet_setup_menu (applet, ui_xml, action_group)
 *   nexaris_panel_applet_setup_menu_from_resource (applet, resource_path, action_group)
 *   nexaris_panel_applet_setup_menu_from_file (applet, filename, action_group)
 *
 * The GTK4 library only accepts a GMenuModel via
 * nexaris_panel_applet_setup_menu (applet, model).  These wrappers keep
 * the GTK3 call sites working by feeding the UI description through
 * the GtkUIManager compat layer (which already builds GMenuModel
 * trees with "win.<action>" detailed names) and inserting the
 * manager's "win" action group into the applet widget.
 *
 * The GtkUIManager is kept alive for the lifetime of the applet via
 * g_object_set_data_full so the bridged GSimpleActions (whose
 * callbacks reference GtkAction objects owned by the caller's
 * GtkActionGroup) stay valid.
 */

#include "config.h"

#include <gtk/gtk.h>
#include <glib/gi18n-lib.h>

#include <nexaris-panel-applet.h>

#include "nexarisapplets-gtk4-compat.h"

#define PANEL_MENU_UI_MANAGER_KEY "nexarisapplets-panel-ui-manager"

static void
panel_menu_attach_ui_manager (NexarisPanelApplet *applet, GtkUIManager *ui)
{
    GtkWidget *widget = GTK_WIDGET (applet);

    g_object_set_data_full (G_OBJECT (widget), PANEL_MENU_UI_MANAGER_KEY,
                            g_object_ref (ui), g_object_unref);

    /* The menus reference actions as "win.<name>"; make the manager's
     * win action group visible to the applet widget subtree. */
    gtk_widget_insert_action_group (widget, "win",
                                    nexarisapplets_ui_manager_win_actions (ui));
}

static void
panel_menu_setup (NexarisPanelApplet *applet,
                  const gchar     *ui_description,
                  GtkActionGroup  *action_group)
{
    GtkUIManager *ui;
    GMenuModel   *model;
    guint         merge_id;
    gchar        *wrapped;
    GError       *error = NULL;

    ui = gtk_ui_manager_new ();

    if (action_group != NULL)
        gtk_ui_manager_insert_action_group (ui, action_group, 0);

    /* GTK3 accepted fragments with several top-level elements; wrap
     * them so the fragment is a single well-formed XML document. */
    wrapped = g_strdup_printf ("<ui>%s</ui>", ui_description ? ui_description : "");

    merge_id = gtk_ui_manager_new_merge_id (ui);
    gtk_ui_manager_add_ui_from_string (ui, wrapped, -1, action_group, &error);
    g_free (wrapped);

    if (error != NULL)
    {
        g_warning ("%s", error->message);
        g_error_free (error);
    }

    model = nexarisapplets_ui_manager_root_menu_model (ui);
    if (model != NULL)
    {
        nexaris_panel_applet_setup_menu (applet, model);
        g_object_unref (model);
    }

    panel_menu_attach_ui_manager (applet, ui);

    /* merge_id kept for symmetry with GTK3 bookkeeping; removal is a
     * no-op for panel menus which live as long as the applet. */
    (void) merge_id;
}

void
nexarisapplets_panel_setup_menu (NexarisPanelApplet *applet,
                              const gchar     *ui_description,
                              GtkActionGroup  *action_group)
{
    panel_menu_setup (applet, ui_description, action_group);
}

void
nexarisapplets_panel_setup_menu_from_resource (NexarisPanelApplet *applet,
                                            const gchar     *resource_path,
                                            GtkActionGroup  *action_group)
{
    GBytes  *bytes;
    gsize    len;
    const gchar *data;
    gchar   *contents;
    GError  *error = NULL;

    bytes = g_resources_lookup_data (resource_path,
                                     G_RESOURCE_LOOKUP_FLAGS_NONE,
                                     &error);
    if (bytes == NULL)
    {
        g_warning ("nexarisapplets: failed to load panel menu resource %s: %s",
                   resource_path,
                   error != NULL ? error->message : "resource not found");
        if (error != NULL)
            g_error_free (error);
        return;
    }

    len = g_bytes_get_size (bytes);
    data = g_bytes_get_data (bytes, NULL);
    contents = g_strndup (data, len);
    panel_menu_setup (applet, contents, action_group);
    g_free (contents);

    g_bytes_unref (bytes);
}
