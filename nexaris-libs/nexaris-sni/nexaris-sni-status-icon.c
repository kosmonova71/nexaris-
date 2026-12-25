/* -*- Mode: C; tab-width: 8; indent-tabs-mode: nil; c-basic-offset: 8 -*-
 *
 * Copyright (C) 2025 Nexaris Developers
 *
 * GTK4 StatusNotifierItem implementation used in place of the removed
 * GtkStatusIcon.  Publishes org.kde.StatusNotifierItem on the session
 * bus and serves popup menus through libdbusmenu-glib.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA 02111-1307, USA.
 *
 */

#include "config.h"

#include <string.h>
#include <unistd.h>

#include <gdk/gdk.h>
#include <gtk/gtk.h>
#include <libdbusmenu-glib/dbusmenu-glib.h>

#include "nexaris-sni-status-icon.h"

#define SNI_OBJECT_PATH "/StatusNotifierItem"
#define SNI_INTERFACE   "org.kde.StatusNotifierItem"
#define PROPS_INTERFACE "org.freedesktop.DBus.Properties"

static const gchar sni_introspection_xml[] =
"<node>"
"  <interface name='org.kde.StatusNotifierItem'>"
"    <method name='ContextMenu'>"
"      <arg name='x' type='i' direction='in'/>"
"      <arg name='y' type='i' direction='in'/>"
"    </method>"
"    <method name='Activate'>"
"      <arg name='x' type='i' direction='in'/>"
"      <arg name='y' type='i' direction='in'/>"
"    </method>"
"    <method name='SecondaryActivate'>"
"      <arg name='x' type='i' direction='in'/>"
"      <arg name='y' type='i' direction='in'/>"
"    </method>"
"    <method name='Scroll'>"
"      <arg name='delta' type='i' direction='in'/>"
"      <arg name='orientation' type='s' direction='in'/>"
"    </method>"
"    <property name='Category' type='s' access='read'/>"
"    <property name='Id' type='s' access='read'/>"
"    <property name='Title' type='s' access='read'/>"
"    <property name='Status' type='s' access='read'/>"
"    <property name='WindowId' type='i' access='read'/>"
"    <property name='IconName' type='s' access='read'/>"
"    <property name='IconPixmap' type='a(iiay)' access='read'/>"
"    <property name='OverlayIconName' type='s' access='read'/>"
"    <property name='OverlayIconPixmap' type='a(iiay)' access='read'/>"
"    <property name='AttentionIconName' type='s' access='read'/>"
"    <property name='AttentionIconPixmap' type='a(iiay)' access='read'/>"
"    <property name='AttentionMovieName' type='s' access='read'/>"
"    <property name='ToolTip' type='(sa(iiay)ss)' access='read'/>"
"    <signal name='NewTitle'/>"
"    <signal name='NewIcon'/>"
"    <signal name='NewAttentionIcon'/>"
"    <signal name='NewOverlayIcon'/>"
"    <signal name='NewToolTip'/>"
"    <signal name='NewStatus'><arg name='status' type='s'/></signal>"
"    <property name='IconThemePath' type='s' access='read'/>"
"    <property name='ItemIsMenu' type='b' access='read'/>"
"    <property name='Menu' type='o' access='read'/>"
"    <property name='XAyatanaLabel' type='s' access='read'/>"
"    <signal name='NewIconThemePath'><arg name='icon_theme_path' type='s'/></signal>"
"    <signal name='XAyatanaNewLabel'>"
"      <arg name='label' type='s'/>"
"      <arg name='guide' type='s'/>"
"    </signal>"
"  </interface>"
"</node>";

typedef struct _NexarisSniStatusIconMenuItem NexarisSniStatusIconMenuItem;

struct _NexarisSniStatusIconMenuItem {
        DbusmenuMenuitem  *dbus_item;
        char              *action;
        NexarisSniStatusIconMenu *menu;
};

struct _NexarisSniStatusIconMenu {
        GObject parent_instance;

        NexarisSniStatusIcon     *icon;
        NexarisSniStatusIconMenu *top;         /* top-level menu (self for roots) */
        DbusmenuMenuitem  *root;        /* root item of this (sub)menu tree */
        DbusmenuMenuitem  *parent_item; /* parent menuitem for submenus */
        GList             *items;       /* item structs on the TOP menu */
        char              *dbus_path;
        DbusmenuServer    *server;      /* non-NULL for the top-level menu only */
        gint               next_id;
};

/* dbusmenu ids are gint; the counter lives on the top menu so ids are
 * unique across the whole menu tree. */
struct _NexarisSniStatusIcon {
        GObject parent_instance;

        GDBusConnection *connection;
        GDBusNodeInfo    *node_info;
        guint             name_owner_id;
        guint             object_reg_id;
        char             *bus_name;
        gboolean          embedded;

        char             *icon_name;
        char             *tooltip_text;
        char             *title;
        char             *name;
        GdkPixbuf        *pixbuf;
        NexarisSniStatusIconStatus status;
        gboolean          visible;

        NexarisSniStatusIconMenu *menu;

        /* dbusmenu item id -> action string */
        GHashTable       *item_actions;
};

enum {
        SIGNAL_ACTIVATE,
        SIGNAL_SECONDARY_ACTIVATE,
        SIGNAL_POPUP_MENU,
        SIGNAL_SCROLL,
        SIGNAL_MENU_ITEM_ACTIVATED,
        LAST_SIGNAL
};

static guint nexaris_sni_status_icon_signals[LAST_SIGNAL];

static void nexaris_sni_status_icon_unpublish (NexarisSniStatusIcon *icon);
static void nexaris_sni_status_icon_emit_status      (NexarisSniStatusIcon *icon);

/* ------------------------------------------------------------------ */
/* pixbuf <-> PNG for IconPixmap                                       */
/* ------------------------------------------------------------------ */

static GVariant *
pixbuf_to_icon_pixmap (GdkPixbuf *pixbuf)
{
        GVariantBuilder builder;
        gchar *png_data = NULL;
        gsize png_size = 0;
        GVariant *bytes_var;
        guint width, height;

        g_variant_builder_init (&builder, G_VARIANT_TYPE ("a(iiay)"));
        if (pixbuf == NULL)
                return g_variant_builder_end (&builder);

        if (!gdk_pixbuf_save_to_buffer (pixbuf, &png_data, &png_size,
                                        "png", NULL, NULL))
                return g_variant_builder_end (&builder);

        width = gdk_pixbuf_get_width (pixbuf);
        height = gdk_pixbuf_get_height (pixbuf);

        /* 'ay' serializes as the raw byte contents */
        bytes_var = g_variant_new_from_data (G_VARIANT_TYPE ("ay"),
                                             (gconstpointer) png_data, png_size,
                                             TRUE, (GDestroyNotify) g_free, NULL);

        g_variant_builder_open (&builder, G_VARIANT_TYPE ("(iiay)"));
        g_variant_builder_add (&builder, "i", (gint) width);
        g_variant_builder_add (&builder, "i", (gint) height);
        g_variant_builder_add_value (&builder, bytes_var);
        g_variant_builder_close (&builder);

        return g_variant_builder_end (&builder);
}

static GVariant *
icon_get_pixmap_variant (NexarisSniStatusIcon *icon)
{
        return pixbuf_to_icon_pixmap (icon->pixbuf);
}

/* ------------------------------------------------------------------ */
/* D-Bus property get                                                  */
/* ------------------------------------------------------------------ */

static const char *
status_to_string (NexarisSniStatusIconStatus status)
{
        switch (status) {
        case NEXARIS_SNI_STATUS_ICON_STATUS_ACTIVE:
                return "Active";
        case NEXARIS_SNI_STATUS_ICON_STATUS_NEEDS_ATTENTION:
                return "NeedsAttention";
        default:
                return "Passive";
        }
}

static GVariant *
get_property_value (NexarisSniStatusIcon *icon, const char *property_name)
{
        if (g_strcmp0 (property_name, "Category") == 0)
                return g_variant_new_string ("ApplicationStatus");
        if (g_strcmp0 (property_name, "Id") == 0)
                return g_variant_new_string (icon->name ? icon->name : "nexaris-settings-daemon");
        if (g_strcmp0 (property_name, "Title") == 0)
                return g_variant_new_string (icon->title ? icon->title : "");
        if (g_strcmp0 (property_name, "Status") == 0)
                return g_variant_new_string (icon->visible ?
                                             status_to_string (icon->status) :
                                             "Passive");
        if (g_strcmp0 (property_name, "WindowId") == 0)
                return g_variant_new_int32 (0);
        if (g_strcmp0 (property_name, "IconName") == 0)
                return g_variant_new_string (icon->icon_name ? icon->icon_name : "");
        if (g_strcmp0 (property_name, "IconPixmap") == 0)
                return icon_get_pixmap_variant (icon);
        if (g_strcmp0 (property_name, "OverlayIconName") == 0 ||
            g_strcmp0 (property_name, "AttentionIconName") == 0 ||
            g_strcmp0 (property_name, "AttentionMovieName") == 0 ||
            g_strcmp0 (property_name, "IconThemePath") == 0 ||
            g_strcmp0 (property_name, "XAyatanaLabel") == 0)
                return g_variant_new_string ("");
        if (g_strcmp0 (property_name, "OverlayIconPixmap") == 0 ||
            g_strcmp0 (property_name, "AttentionIconPixmap") == 0)
                return pixbuf_to_icon_pixmap (NULL);
        if (g_strcmp0 (property_name, "ToolTip") == 0) {
                GVariant *pixmap = icon_get_pixmap_variant (icon);
                GVariant *tip;
                GVariantBuilder b;
                g_variant_builder_init (&b, G_VARIANT_TYPE ("(sa(iiay)ss)"));
                g_variant_builder_add (&b, "s", icon->icon_name ? icon->icon_name : "");
                g_variant_builder_add_value (&b, pixmap);
                g_variant_builder_add (&b, "s", icon->title ? icon->title : "");
                g_variant_builder_add (&b, "s", icon->tooltip_text ? icon->tooltip_text : "");
                tip = g_variant_builder_end (&b);
                g_variant_unref (pixmap);
                return tip;
        }
        if (g_strcmp0 (property_name, "ItemIsMenu") == 0)
                return g_variant_new_boolean (icon->menu != NULL);
        if (g_strcmp0 (property_name, "Menu") == 0) {
                if (icon->menu && icon->menu->server && icon->menu->dbus_path)
                        return g_variant_new_object_path (icon->menu->dbus_path);
                return g_variant_new_object_path ("");
        }

        return NULL;
}

/* ------------------------------------------------------------------ */
/* D-Bus dispatch                                                      */
/* ------------------------------------------------------------------ */

static void
sni_emit_signal (NexarisSniStatusIcon *icon, const char *signal_name)
{
        if (icon->connection == NULL)
                return;
        g_dbus_connection_emit_signal (icon->connection,
                                      icon->bus_name,
                                      SNI_OBJECT_PATH,
                                      SNI_INTERFACE,
                                      signal_name,
                                      NULL,
                                      NULL);
}

static void
nexaris_sni_status_icon_emit_status (NexarisSniStatusIcon *icon)
{
        if (icon->connection == NULL)
                return;
        g_dbus_connection_emit_signal (icon->connection,
                                      icon->bus_name,
                                      SNI_OBJECT_PATH,
                                      SNI_INTERFACE,
                                      "NewStatus",
                                      g_variant_new ("(s)",
                                                     status_to_string (icon->status)),
                                      NULL);
}

static void
handle_method_call (GDBusConnection       *connection,
                    const gchar           *sender,
                    const gchar           *object_path,
                    const gchar           *interface_name,
                    const gchar           *method_name,
                    GVariant              *parameters,
                    GDBusMethodInvocation  *invocation,
                    gpointer                user_data)
{
        NexarisSniStatusIcon *icon = NEXARIS_SNI_STATUS_ICON (user_data);

        if (g_strcmp0 (interface_name, PROPS_INTERFACE) == 0) {
                if (g_strcmp0 (method_name, "Get") == 0) {
                        const gchar *iface = NULL, *prop = NULL;
                        GVariant *value;
                        g_variant_get (parameters, "(&s&s)", &iface, &prop);
                        value = get_property_value (icon, prop);
                        if (value) {
                                g_dbus_method_invocation_return_value
                                        (invocation,
                                         g_variant_new ("(v)", value));
                                g_variant_unref (value);
                        } else {
                                g_dbus_method_invocation_return_error
                                        (invocation, G_DBUS_ERROR,
                                         G_DBUS_ERROR_INVALID_ARGS,
                                         "Unknown property %s", prop);
                        }
                } else if (g_strcmp0 (method_name, "GetAll") == 0) {
                        const gchar *iface = NULL;
                        GVariantBuilder b;
                        const gchar *names[] = {
                                "Category", "Id", "Title", "Status", "WindowId",
                                "IconName", "IconPixmap", "OverlayIconName",
                                "OverlayIconPixmap", "AttentionIconName",
                                "AttentionIconPixmap", "AttentionMovieName",
                                "ToolTip", "IconThemePath", "ItemIsMenu",
                                "Menu", "XAyatanaLabel", NULL
                        };
                        int i;
                        g_variant_get (parameters, "(&s)", &iface);
                        g_variant_builder_init (&b, G_VARIANT_TYPE ("a{sv}"));
                        for (i = 0; names[i]; i++) {
                                GVariant *v = get_property_value (icon, names[i]);
                                if (v) {
                                        g_variant_builder_add (&b, "{sv}", names[i], v);
                                        g_variant_unref (v);
                                }
                        }
                        g_dbus_method_invocation_return_value
                                (invocation, g_variant_new ("(a{sv})",
                                                            g_variant_builder_end (&b)));
                } else if (g_strcmp0 (method_name, "Set") == 0) {
                        g_dbus_method_invocation_return_error
                                (invocation, G_DBUS_ERROR, G_DBUS_ERROR_UNKNOWN_METHOD,
                                "Property %s is read-only", method_name);
                } else {
                        g_dbus_method_invocation_return_error
                                (invocation, G_DBUS_ERROR, G_DBUS_ERROR_UNKNOWN_METHOD,
                                "Unknown method %s.%s", interface_name, method_name);
                }
                return;
        }

        if (g_strcmp0 (method_name, "Activate") == 0) {
                g_signal_emit (icon, nexaris_sni_status_icon_signals[SIGNAL_ACTIVATE], 0);
                g_dbus_method_invocation_return_value (invocation, NULL);
        } else if (g_strcmp0 (method_name, "SecondaryActivate") == 0) {
                g_signal_emit (icon, nexaris_sni_status_icon_signals[SIGNAL_SECONDARY_ACTIVATE], 0);
                g_dbus_method_invocation_return_value (invocation, NULL);
        } else if (g_strcmp0 (method_name, "ContextMenu") == 0) {
                /* Callers rebuild the menu synchronously in the handler */
                g_signal_emit (icon, nexaris_sni_status_icon_signals[SIGNAL_POPUP_MENU],
                               0, 0u, 0u);
                g_dbus_method_invocation_return_value (invocation, NULL);
        } else if (g_strcmp0 (method_name, "Scroll") == 0) {
                gint delta = 0;
                const gchar *orientation = "vertical";
                g_variant_get (parameters, "(is)", &delta, &orientation);
                g_signal_emit (icon, nexaris_sni_status_icon_signals[SIGNAL_SCROLL], 0,
                               delta, orientation);
                g_dbus_method_invocation_return_value (invocation, NULL);
        } else {
                g_dbus_method_invocation_return_error
                        (invocation, G_DBUS_ERROR, G_DBUS_ERROR_UNKNOWN_METHOD,
                        "Unknown method %s", method_name);
        }
}

static gboolean
sni_register_object (NexarisSniStatusIcon *icon)
{
        GError *error = NULL;
        static GDBusInterfaceVTable vtable = {
                .method_call = handle_method_call,
                .get_property = NULL,
                .set_property = NULL,
        };
        guint reg_id;

        if (icon->object_reg_id)
                return TRUE;
        if (icon->connection == NULL || icon->node_info == NULL)
                return FALSE;

        reg_id = g_dbus_connection_register_object
                (icon->connection, SNI_OBJECT_PATH,
                 icon->node_info->interfaces[0], &vtable,
                 icon, NULL, &error);
        if (reg_id == 0) {
                g_warning ("Failed to register StatusNotifierItem object: %s",
                           error->message);
                g_error_free (error);
                return FALSE;
        }
        icon->object_reg_id = reg_id;
        return TRUE;
}

/* ------------------------------------------------------------------ */
/* bus name ownership + watcher registration                          */
/* ------------------------------------------------------------------ */

static int sni_index_counter = 0;

static void
name_acquired_cb (GDBusConnection *connection,
                  const gchar     *name,
                  gpointer          user_data)
{
        NexarisSniStatusIcon *icon = NEXARIS_SNI_STATUS_ICON (user_data);

        icon->connection = g_object_ref (connection);
        icon->bus_name = g_strdup (name);
        icon->embedded = TRUE;

        if (sni_register_object (icon)) {
                /* Tell the watcher about us; ignore errors if none is running */
                g_dbus_connection_call (connection,
                                        "org.kde.StatusNotifierWatcher",
                                        "/StatusNotifierWatcher",
                                        "org.kde.StatusNotifierWatcher",
                                        "RegisterStatusNotifierItem",
                                        g_variant_new ("(s)", name),
                                        NULL, G_DBUS_CALL_FLAGS_NONE,
                                        -1, NULL, NULL, NULL);
        }
        nexaris_sni_status_icon_emit_status (icon);
}

static void
name_lost_cb (GDBusConnection *connection,
              const gchar     *name,
              gpointer          user_data)
{
        NexarisSniStatusIcon *icon = NEXARIS_SNI_STATUS_ICON (user_data);

        icon->embedded = FALSE;
        g_clear_pointer (&icon->connection, g_object_unref);
        g_clear_pointer (&icon->bus_name, g_free);
        if (icon->object_reg_id) {
                g_dbus_connection_unregister_object (connection,
                                                     icon->object_reg_id);
                icon->object_reg_id = 0;
        }
}

static void
nexaris_sni_status_icon_ensure_published (NexarisSniStatusIcon *icon)
{
        char name[64];

        if (icon->name_owner_id || icon->bus_name)
                return;

        g_snprintf (name, sizeof (name), "org.kde.StatusNotifierItem-%d-%d",
                    (int) getpid (), sni_index_counter++);

        if (icon->node_info == NULL)
                icon->node_info =
                        g_dbus_node_info_new_for_xml (sni_introspection_xml, NULL);

        icon->name_owner_id = g_bus_own_name (G_BUS_TYPE_SESSION,
                                              name,
                                              G_BUS_NAME_OWNER_FLAGS_NONE,
                                              name_acquired_cb,
                                              NULL,
                                              name_lost_cb,
                                              icon, NULL);
}

static void
nexaris_sni_status_icon_unpublish (NexarisSniStatusIcon *icon)
{
        if (icon->name_owner_id) {
                g_bus_unown_name (icon->name_owner_id);
                icon->name_owner_id = 0;
        }
        /* connection/bus_name/object_reg_id are cleaned by name_lost_cb */
        g_clear_pointer (&icon->node_info, g_dbus_node_info_unref);
}

/* ------------------------------------------------------------------ */
/* dbusmenu menu wrapper                                               */
/* ------------------------------------------------------------------ */

static void
menu_item_activated_cb (DbusmenuServer *server,
                        gint             id,
                        guint            timestamp,
                        gpointer          user_data)
{
        NexarisSniStatusIcon *icon = NEXARIS_SNI_STATUS_ICON (user_data);
        const char *action;

        action = g_hash_table_lookup (icon->item_actions,
                                      GINT_TO_POINTER (id));
        if (action)
                g_signal_emit (icon,
                               nexaris_sni_status_icon_signals[SIGNAL_MENU_ITEM_ACTIVATED],
                               0, action);
}

static NexarisSniStatusIconMenuItem *
menu_item_new (NexarisSniStatusIconMenu     *menu,
               DbusmenuMenuitem      *dbus_item,
               const char            *action)
{
        NexarisSniStatusIconMenuItem *item;
        NexarisSniStatusIconMenu *top = menu->top ? menu->top : menu;

        item = g_new0 (NexarisSniStatusIconMenuItem, 1);
        item->dbus_item = dbus_item;
        item->action = g_strdup (action);
        item->menu = menu;

        top->items = g_list_prepend (top->items, item);
        return item;
}

static DbusmenuMenuitem *
menu_make_dbus_item (NexarisSniStatusIconMenu *menu,
                     const char        *label,
                     const char        *icon_name,
                     const char        *action,
                     gboolean            separator,
                     gboolean            checkable,
                     gboolean            checked,
                     gboolean            radio,
                     DbusmenuMenuitem   *parent_dbus)
{
        NexarisSniStatusIconMenu *top = menu->top ? menu->top : menu;
        DbusmenuMenuitem *dbus_item;

        dbus_item = dbusmenu_menuitem_new_with_id (top->next_id++);
        if (separator) {
                dbusmenu_menuitem_property_set (dbus_item,
                                                DBUSMENU_MENUITEM_PROP_TYPE,
                                                "separator");
        } else {
                if (label)
                        dbusmenu_menuitem_property_set (dbus_item,
                                                        DBUSMENU_MENUITEM_PROP_LABEL,
                                                        label);
                if (icon_name)
                        dbusmenu_menuitem_property_set (dbus_item,
                                                        DBUSMENU_MENUITEM_PROP_ICON_NAME,
                                                        icon_name);
                if (checkable) {
                        dbusmenu_menuitem_property_set (dbus_item,
                                                        DBUSMENU_MENUITEM_PROP_TOGGLE_TYPE,
                                                        radio ? "radio" : "check");
                        dbusmenu_menuitem_property_set_int (dbus_item,
                                                            DBUSMENU_MENUITEM_PROP_TOGGLE_STATE,
                                                            checked ? DBUSMENU_MENUITEM_TOGGLE_STATE_CHECKED
                                                                    : DBUSMENU_MENUITEM_TOGGLE_STATE_UNCHECKED);
                }
        }

        if (parent_dbus)
                dbusmenu_menuitem_child_append (parent_dbus, dbus_item);

        (void) action;
        return dbus_item;
}

NexarisSniStatusIconMenu *
nexaris_sni_status_icon_menu_new (void)
{
        NexarisSniStatusIconMenu *menu;

        menu = g_new0 (NexarisSniStatusIconMenu, 1);
        menu->top = menu;
        menu->root = dbusmenu_menuitem_new_with_id (0);
        dbusmenu_menuitem_set_root (menu->root, TRUE);
        menu->next_id = 1;
        return menu;
}

NexarisSniStatusIconMenuItem *
nexaris_sni_status_icon_menu_append (NexarisSniStatusIconMenu *menu,
                             const char        *label,
                             const char        *icon_name,
                             const char        *action)
{
        DbusmenuMenuitem *dbus_item;
        NexarisSniStatusIconMenuItem *item;

        g_return_val_if_fail (menu != NULL, NULL);

        dbus_item = menu_make_dbus_item (menu, label, icon_name, action,
                                         FALSE, FALSE, FALSE, FALSE,
                                         menu->root);
        item = menu_item_new (menu, dbus_item, action);
        g_object_unref (dbus_item);
        return item;
}

NexarisSniStatusIconMenuItem *
nexaris_sni_status_icon_menu_append_separator (NexarisSniStatusIconMenu *menu)
{
        DbusmenuMenuitem *dbus_item;
        NexarisSniStatusIconMenuItem *item;

        g_return_val_if_fail (menu != NULL, NULL);

        dbus_item = menu_make_dbus_item (menu, NULL, NULL, NULL,
                                         TRUE, FALSE, FALSE, FALSE,
                                         menu->root);
        item = menu_item_new (menu, dbus_item, NULL);
        g_object_unref (dbus_item);
        return item;
}

NexarisSniStatusIconMenuItem *
nexaris_sni_status_icon_menu_append_checkable (NexarisSniStatusIconMenu *menu,
                                       const char        *label,
                                       const char        *icon_name,
                                       const char        *action,
                                       gboolean            checked,
                                       gboolean            radio)
{
        DbusmenuMenuitem *dbus_item;
        NexarisSniStatusIconMenuItem *item;

        g_return_val_if_fail (menu != NULL, NULL);

        dbus_item = menu_make_dbus_item (menu, label, icon_name, action,
                                         FALSE, TRUE, checked, radio,
                                         menu->root);
        item = menu_item_new (menu, dbus_item, action);
        g_object_unref (dbus_item);
        return item;
}

NexarisSniStatusIconMenu *
nexaris_sni_status_icon_menu_item_submenu (NexarisSniStatusIconMenuItem *item)
{
        NexarisSniStatusIconMenu *sub;
        NexarisSniStatusIconMenu *top;

        g_return_val_if_fail (item != NULL, NULL);

        sub = g_new0 (NexarisSniStatusIconMenu, 1);
        top = item->menu->top ? item->menu->top : item->menu;
        sub->top = top;
        sub->icon = top->icon;
        sub->parent_item = item->dbus_item;

        /* The parent menuitem itself is the submenu entry; its children
         * form the submenu content. */
        dbusmenu_menuitem_property_set (item->dbus_item,
                                        DBUSMENU_MENUITEM_PROP_CHILD_DISPLAY,
                                        "submenu");
        sub->root = item->dbus_item;
        g_object_ref (sub->root);

        return sub;
}

static void
nexaris_sni_status_icon_menu_item_free (NexarisSniStatusIconMenuItem *item)
{
        if (item->dbus_item)
                g_object_unref (item->dbus_item);
        g_free (item->action);
        g_free (item);
}

void
nexaris_sni_status_icon_menu_free (NexarisSniStatusIconMenu *menu)
{
        GList *l;

        if (menu == NULL)
                return;

        if (menu->server) {
                g_object_unref (menu->server);
                menu->server = NULL;
        }
        /* only the top menu owns the item list */
        if (menu->top == menu || menu->top == NULL) {
                for (l = menu->items; l; l = l->next)
                        nexaris_sni_status_icon_menu_item_free (l->data);
                g_list_free (menu->items);
                if (menu->root)
                        g_object_unref (menu->root);
        } else if (menu->root) {
                g_object_unref (menu->root);
        }
        g_free (menu->dbus_path);
        g_free (menu);
}

void
nexaris_sni_status_icon_menu_item_set_checked (NexarisSniStatusIconMenuItem *item,
                                       gboolean                checked)
{
        g_return_if_fail (item != NULL);
        dbusmenu_menuitem_property_set_int (item->dbus_item,
                                            DBUSMENU_MENUITEM_PROP_TOGGLE_STATE,
                                            checked ? DBUSMENU_MENUITEM_TOGGLE_STATE_CHECKED
                                                    : DBUSMENU_MENUITEM_TOGGLE_STATE_UNCHECKED);
}

void
nexaris_sni_status_icon_menu_item_set_sensitive (NexarisSniStatusIconMenuItem *item,
                                         gboolean                sensitive)
{
        g_return_if_fail (item != NULL);
        dbusmenu_menuitem_property_set_bool (item->dbus_item,
                                             DBUSMENU_MENUITEM_PROP_ENABLED,
                                             sensitive);
}

void
nexaris_sni_status_icon_menu_item_set_label (NexarisSniStatusIconMenuItem *item,
                                     const char             *label)
{
        g_return_if_fail (item != NULL);
        dbusmenu_menuitem_property_set (item->dbus_item,
                                        DBUSMENU_MENUITEM_PROP_LABEL,
                                        label ? label : "");
}

/* ------------------------------------------------------------------ */
/* NexarisSniStatusIcon                                                       */
/* ------------------------------------------------------------------ */

G_DEFINE_TYPE (NexarisSniStatusIcon, nexaris_sni_status_icon, G_TYPE_OBJECT)

static void
nexaris_sni_status_icon_finalize (GObject *object)
{
        NexarisSniStatusIcon *icon = NEXARIS_SNI_STATUS_ICON (object);

        nexaris_sni_status_icon_unpublish (icon);

        g_clear_pointer (&icon->connection, g_object_unref);
        g_clear_pointer (&icon->node_info, g_dbus_node_info_unref);
        g_clear_pointer (&icon->bus_name, g_free);
        g_clear_pointer (&icon->icon_name, g_free);
        g_clear_pointer (&icon->tooltip_text, g_free);
        g_clear_pointer (&icon->title, g_free);
        g_clear_pointer (&icon->name, g_free);
        g_clear_pointer (&icon->pixbuf, g_object_unref);
        g_clear_pointer (&icon->menu, nexaris_sni_status_icon_menu_free);
        g_clear_pointer (&icon->item_actions, g_hash_table_destroy);

        G_OBJECT_CLASS (nexaris_sni_status_icon_parent_class)->finalize (object);
}

static void
nexaris_sni_status_icon_init (NexarisSniStatusIcon *icon)
{
        icon->status = NEXARIS_SNI_STATUS_ICON_STATUS_ACTIVE;
        icon->visible = TRUE;
        icon->item_actions = g_hash_table_new (g_direct_hash, g_direct_equal);

        /* GtkStatusIcon is visible by default; publish right away */
        nexaris_sni_status_icon_ensure_published (icon);
}

static void
nexaris_sni_status_icon_class_init (NexarisSniStatusIconClass *klass)
{
        GObjectClass *gobject_class = G_OBJECT_CLASS (klass);

        gobject_class->finalize = nexaris_sni_status_icon_finalize;

        nexaris_sni_status_icon_signals[SIGNAL_ACTIVATE] =
                g_signal_new ("activate", G_TYPE_FROM_CLASS (klass),
                              G_SIGNAL_RUN_LAST, 0, NULL, NULL,
                              g_cclosure_marshal_VOID__VOID,
                              G_TYPE_NONE, 0);
        nexaris_sni_status_icon_signals[SIGNAL_SECONDARY_ACTIVATE] =
                g_signal_new ("secondary-activate", G_TYPE_FROM_CLASS (klass),
                              G_SIGNAL_RUN_LAST, 0, NULL, NULL,
                              g_cclosure_marshal_VOID__VOID,
                              G_TYPE_NONE, 0);
        nexaris_sni_status_icon_signals[SIGNAL_POPUP_MENU] =
                g_signal_new ("popup-menu", G_TYPE_FROM_CLASS (klass),
                              G_SIGNAL_RUN_LAST, 0, NULL, NULL,
                              g_cclosure_marshal_generic,
                              G_TYPE_NONE, 2, G_TYPE_UINT, G_TYPE_UINT);
        nexaris_sni_status_icon_signals[SIGNAL_SCROLL] =
                g_signal_new ("scroll", G_TYPE_FROM_CLASS (klass),
                              G_SIGNAL_RUN_LAST, 0, NULL, NULL,
                              g_cclosure_marshal_generic,
                              G_TYPE_NONE, 2, G_TYPE_INT, G_TYPE_STRING);
        nexaris_sni_status_icon_signals[SIGNAL_MENU_ITEM_ACTIVATED] =
                g_signal_new ("menu-item-activated", G_TYPE_FROM_CLASS (klass),
                              G_SIGNAL_RUN_LAST, 0, NULL, NULL,
                              g_cclosure_marshal_VOID__STRING,
                              G_TYPE_NONE, 1, G_TYPE_STRING);
}

NexarisSniStatusIcon *
nexaris_sni_status_icon_new (void)
{
        return g_object_new (NEXARIS_SNI_TYPE_STATUS_ICON, NULL);
}

NexarisSniStatusIcon *
nexaris_sni_status_icon_new_from_icon_name (const char *icon_name)
{
        NexarisSniStatusIcon *icon = nexaris_sni_status_icon_new ();
        nexaris_sni_status_icon_set_from_icon_name (icon, icon_name);
        return icon;
}

void
nexaris_sni_status_icon_set_from_icon_name (NexarisSniStatusIcon *icon,
                                    const char    *icon_name)
{
        g_return_if_fail (NEXARIS_SNI_IS_STATUS_ICON (icon));

        g_free (icon->icon_name);
        icon->icon_name = g_strdup (icon_name);
        g_clear_pointer (&icon->pixbuf, g_object_unref);
        sni_emit_signal (icon, "NewIcon");
}

void
nexaris_sni_status_icon_set_from_pixbuf (NexarisSniStatusIcon *icon,
                                 GdkPixbuf     *pixbuf)
{
        g_return_if_fail (NEXARIS_SNI_IS_STATUS_ICON (icon));

        g_set_object (&icon->pixbuf, pixbuf);
        g_free (icon->icon_name);
        icon->icon_name = NULL;
        sni_emit_signal (icon, "NewIcon");
}

void
nexaris_sni_status_icon_set_name (NexarisSniStatusIcon *icon,
                          const char    *name)
{
        g_return_if_fail (NEXARIS_SNI_IS_STATUS_ICON (icon));
        g_free (icon->name);
        icon->name = g_strdup (name);
}

void
nexaris_sni_status_icon_set_tooltip_text (NexarisSniStatusIcon *icon,
                                  const char    *tooltip_text)
{
        g_return_if_fail (NEXARIS_SNI_IS_STATUS_ICON (icon));
        g_free (icon->tooltip_text);
        icon->tooltip_text = g_strdup (tooltip_text);
        sni_emit_signal (icon, "NewToolTip");
}

void
nexaris_sni_status_icon_set_visible (NexarisSniStatusIcon *icon,
                             gboolean        visible)
{
        g_return_if_fail (NEXARIS_SNI_IS_STATUS_ICON (icon));

        if (icon->visible == visible)
                return;

        icon->visible = visible;
        if (visible) {
                nexaris_sni_status_icon_ensure_published (icon);
                nexaris_sni_status_icon_emit_status (icon);
        } else {
                nexaris_sni_status_icon_unpublish (icon);
        }
}

gboolean
nexaris_sni_status_icon_is_embedded (NexarisSniStatusIcon *icon)
{
        g_return_val_if_fail (NEXARIS_SNI_IS_STATUS_ICON (icon), FALSE);
        return icon->embedded;
}

const char *
nexaris_sni_status_icon_get_icon_name (NexarisSniStatusIcon *icon)
{
        g_return_val_if_fail (NEXARIS_SNI_IS_STATUS_ICON (icon), NULL);
        return icon->icon_name;
}

void
nexaris_sni_status_icon_set_status (NexarisSniStatusIcon       *icon,
                            NexarisSniStatusIconStatus  status)
{
        g_return_if_fail (NEXARIS_SNI_IS_STATUS_ICON (icon));

        if (icon->status == status)
                return;
        icon->status = status;
        nexaris_sni_status_icon_emit_status (icon);
}

void
nexaris_sni_status_icon_set_menu (NexarisSniStatusIcon     *icon,
                          NexarisSniStatusIconMenu *menu)
{
        GList *l;

        g_return_if_fail (NEXARIS_SNI_IS_STATUS_ICON (icon));

        g_clear_pointer (&icon->menu, nexaris_sni_status_icon_menu_free);
        g_clear_pointer (&icon->item_actions, g_hash_table_destroy);
        icon->item_actions = g_hash_table_new (g_direct_hash, g_direct_equal);

        if (menu == NULL)
                return;

        /* take ownership of the caller-built menu tree */
        icon->menu = menu;
        icon->menu->icon = icon;
        icon->menu->top = icon->menu->top ? icon->menu->top : icon->menu;

        /* build the activation dispatch table from all items in the tree */
        for (l = icon->menu->top->items; l; l = l->next) {
                NexarisSniStatusIconMenuItem *item = l->data;
                gint id = dbusmenu_menuitem_get_id (item->dbus_item);
                if (id > 0 && item->action)
                        g_hash_table_insert (icon->item_actions,
                                             GINT_TO_POINTER (id),
                                             item->action);
        }

        /* top-level menu gets a dbusmenu server on the session bus */
        {
                static int menu_counter = 0;
                char path[64];

                g_snprintf (path, sizeof (path), "/NexarisSniStatusIconMenu%d",
                            menu_counter++);
                icon->menu->dbus_path = g_strdup (path);
                icon->menu->server = dbusmenu_server_new (path);
                dbusmenu_server_set_root (icon->menu->server, icon->menu->root);
                dbusmenu_server_set_status (icon->menu->server,
                                            DBUSMENU_STATUS_NORMAL);
                g_signal_connect (icon->menu->server,
                                  "item-activation-requested",
                                  G_CALLBACK (menu_item_activated_cb),
                                  icon);
        }
}
