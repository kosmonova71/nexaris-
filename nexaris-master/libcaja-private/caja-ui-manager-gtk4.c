/*
 * GTK4 implementation of the GtkUIManager/GtkAction compatibility layer.
 *
 * Menus are built as GMenuModel trees and presented with
 * GtkPopoverMenuBar (menubar), GtkPopoverMenu (popup menus) and a GtkBox
 * of buttons (toolbar).  GtkActions are bridged to GSimpleActions in a
 * per-manager "win" action group; activation dispatches back to the
 * GtkActionEntry callbacks so existing call sites keep working.
 */

#include "config.h"

#include <gtk/gtk.h>
#include <gdk/gdk.h>
#include <libxml/parser.h>
#include <libxml/tree.h>
#include <string.h>

#include "caja-gtk4-compat.h"

/* ------------------------------------------------------------------ */
/* UI node tree                                                        */
/* ------------------------------------------------------------------ */

typedef enum
{
    UI_NODE_ROOT,
    UI_NODE_MENUBAR,
    UI_NODE_TOOLBAR,
    UI_NODE_POPUP,
    UI_NODE_MENU,
    UI_NODE_MENUITEM,
    UI_NODE_SEPARATOR,
    UI_NODE_PLACEHOLDER,
    UI_NODE_TOOLITEM
} UiNodeType;

typedef struct _UiNode UiNode;
struct _UiNode
{
    UiNodeType  type;
    gchar      *name;        /* path component */
    gchar      *action;      /* action name for menu/menuitem/toolitem */
    guint       merge_id;
    GList      *children;
    UiNode     *parent;
};

static void action_sync_gaction (GtkAction *action);
static void gtk_action_populate_menu (GtkAction *action, GMenu *menu);

static UiNode *ui_node_new (UiNodeType type, const gchar *name,
                            const gchar *action, guint merge_id)
{
    UiNode *node = g_new0 (UiNode, 1);
    node->type = type;
    node->name = g_strdup (name);
    node->action = g_strdup (action);
    node->merge_id = merge_id;
    return node;
}

static void ui_node_free (UiNode *node)
{
    GList *l;
    if (!node) return;
    for (l = node->children; l; l = l->next)
        ui_node_free (l->data);
    g_list_free (node->children);
    g_free (node->name);
    g_free (node->action);
    g_free (node);
}

static void ui_node_append (UiNode *parent, UiNode *child)
{
    child->parent = parent;
    parent->children = g_list_append (parent->children, child);
}

static void ui_node_remove (UiNode *parent, UiNode *child)
{
    parent->children = g_list_remove (parent->children, child);
    child->parent = NULL;
    ui_node_free (child);
}

static const gchar *ui_node_path_name (const UiNode *node)
{
    return node->name ? node->name : node->action;
}

/* Find direct child by path component. */
static UiNode *ui_node_find_child (UiNode *parent, const gchar *name)
{
    GList *l;
    for (l = parent->children; l; l = l->next)
    {
        UiNode *c = l->data;
        const gchar *pn = ui_node_path_name (c);
        if (pn && name && strcmp (pn, name) == 0)
            return c;
    }
    return NULL;
}

/* Resolve "/A/B/C" against the tree; returns node or NULL. */
static UiNode *ui_node_resolve (UiNode *root, const gchar *path)
{
    UiNode *node = root;
    gchar **parts;
    gsize i;

    if (!path || path[0] != '/')
        return NULL;
    parts = g_strsplit (path + 1, "/", -1);
    for (i = 0; parts[i] && parts[i][0]; i++)
    {
        node = ui_node_find_child (node, parts[i]);
        if (!node)
            break;
    }
    {
        gboolean ok = node != NULL &&
                      (parts[i] == NULL || parts[i][0] == '\0');
        g_strfreev (parts);
        return ok ? node : NULL;
    }
}

/* ------------------------------------------------------------------ */
/* GtkAction                                                           */
/* ------------------------------------------------------------------ */

struct _GtkActionGroup
{
    GObject      parent_instance;
    gchar       *name;
    gchar       *translation_domain;
    GList       *actions;      /* GtkAction* */
    GtkUIManager *manager;
};

/* Binds a GtkWindow's GtkShortcutController (created from a GListModel)
 * to this UI manager so accelerators stay live as action groups and
 * actions come and go. */
typedef struct
{
    GtkWindow   *window;
    GtkShortcutController *controller;
    GListStore  *shortcut_model;
} ShortcutTuple;

typedef struct
{
    GtkUIManager *manager;
    GtkAction    *action;
} AccelEntry;

struct _GtkActionGroupClass { GObjectClass parent_class; };
struct _GtkUIManagerClass { GObjectClass parent_class; };

G_DEFINE_TYPE (GtkAction, gtk_action, G_TYPE_OBJECT)
G_DEFINE_TYPE (GtkActionGroup, gtk_action_group, G_TYPE_OBJECT)
G_DEFINE_TYPE (GtkUIManager, gtk_ui_manager, G_TYPE_OBJECT)

static void ui_manager_register_action (GtkUIManager *manager, GtkAction *action);
static void ui_manager_unregister_action (GtkUIManager *manager, GtkAction *action);
static void ui_manager_rebuild (GtkUIManager *manager);
static void ui_manager_refresh_shortcuts (GtkUIManager *manager);
static GtkAction *ui_manager_find_action (GtkUIManager *manager, const gchar *name);
static gchar *action_effective_accel (GtkAction *action);

static void
gtk_action_finalize (GObject *object)
{
    GtkAction *action = GTK_ACTION (object);
    g_free (action->name);
    g_free (action->label);
    g_free (action->tooltip);
    g_free (action->stock_id);
    g_free (action->icon_name);
    g_free (action->accel);
    g_free (action->accel_path);
    g_free (action->gaction_name);
    g_list_free (action->proxies);
    /* radio_group is a GSList shared by every member of the radio group
     * (gtk_action_group_add_radio_actions assigns the same list to all
     * members), so freeing it per-action double-frees.  GTK3 treats the
     * group as borrowed; don't free it here. */
    G_OBJECT_CLASS (gtk_action_parent_class)->finalize (object);
}

static void
gtk_action_real_connect_proxy (GtkAction *action, GtkWidget *proxy)
{
    g_signal_emit_by_name (action, "connect-proxy", proxy);
}

static void
gtk_action_real_disconnect_proxy (GtkAction *action, GtkWidget *proxy)
{
    g_signal_emit_by_name (action, "disconnect-proxy", proxy);
}

static void
gtk_action_real_activate (GtkAction *action)
{
    if (action->callback)
        ((void (*) (GtkAction *, gpointer)) action->callback) (action, action->user_data);
}

static void
gtk_action_populate_menu (GtkAction *action, GMenu *menu)
{
    /* Default implementation does nothing. Subclasses can override to
     * dynamically populate the menu. */
    (void) action;
    (void) menu;
}

enum {
    ACTION_PROP_0,
    ACTION_PROP_NAME,
    ACTION_PROP_LABEL,
    ACTION_PROP_SHORT_LABEL,
    ACTION_PROP_TOOLTIP,
    ACTION_PROP_STOCK_ID,
    ACTION_PROP_SHORTCUT,
    ACTION_PROP_SENSITIVE,
    ACTION_PROP_VISIBLE,
    ACTION_PROP_IS_ACTIVE,
    ACTION_PROP_ICON_NAME,
    ACTION_PROP_ACCEL,
    ACTION_PROP_GICON,
    ACTION_PROP_USE_ACTION_APPEARANCE,
    ACTION_PROP_HIDE_IF_EMPTY,
    ACTION_PROP_IS_IMPORTANT
};

static void
gtk_action_set_property (GObject      *object,
                         guint         prop_id,
                         const GValue *value,
                         GParamSpec   *pspec)
{
    GtkAction *action = GTK_ACTION (object);

    switch (prop_id)
    {
    case ACTION_PROP_NAME:
        g_free (action->name);
        action->name = g_value_dup_string (value);
        break;
    case ACTION_PROP_LABEL:
    case ACTION_PROP_SHORT_LABEL:
        g_free (action->label);
        action->label = g_value_dup_string (value);
        break;
    case ACTION_PROP_TOOLTIP:
        g_free (action->tooltip);
        action->tooltip = g_value_dup_string (value);
        break;
    case ACTION_PROP_STOCK_ID:
        g_free (action->stock_id);
        action->stock_id = g_value_dup_string (value);
        break;
    case ACTION_PROP_SHORTCUT:
    case ACTION_PROP_ACCEL:
        g_free (action->accel);
        action->accel = g_value_dup_string (value);
        break;
    case ACTION_PROP_SENSITIVE:
        gtk_action_set_sensitive (action, g_value_get_boolean (value));
        break;
    case ACTION_PROP_VISIBLE:
        gtk_action_set_visible (action, g_value_get_boolean (value));
        break;
    case ACTION_PROP_IS_ACTIVE:
        action->is_active = g_value_get_boolean (value);
        action_sync_gaction (action);
        break;
    case ACTION_PROP_ICON_NAME:
        g_free (action->icon_name);
        action->icon_name = g_value_dup_string (value);
        break;
    case ACTION_PROP_GICON:
        /* GIcon icons are not used by the GTK4 shim; ignore. */
        break;
    case ACTION_PROP_USE_ACTION_APPEARANCE:
    case ACTION_PROP_HIDE_IF_EMPTY:
    case ACTION_PROP_IS_IMPORTANT:
        break;
    default:
        G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
        break;
    }
}

static void
gtk_action_get_property (GObject    *object,
                         guint       prop_id,
                         GValue     *value,
                         GParamSpec *pspec)
{
    GtkAction *action = GTK_ACTION (object);

    switch (prop_id)
    {
    case ACTION_PROP_NAME:
        g_value_set_string (value, action->name);
        break;
    case ACTION_PROP_LABEL:
    case ACTION_PROP_SHORT_LABEL:
        g_value_set_string (value, action->label);
        break;
    case ACTION_PROP_TOOLTIP:
        g_value_set_string (value, action->tooltip);
        break;
    case ACTION_PROP_STOCK_ID:
        g_value_set_string (value, action->stock_id);
        break;
    case ACTION_PROP_SHORTCUT:
    case ACTION_PROP_ACCEL:
        g_value_set_string (value, action->accel);
        break;
    case ACTION_PROP_SENSITIVE:
        g_value_set_boolean (value, action->sensitive);
        break;
    case ACTION_PROP_VISIBLE:
        g_value_set_boolean (value, action->visible);
        break;
    case ACTION_PROP_IS_ACTIVE:
        g_value_set_boolean (value, action->is_active);
        break;
    case ACTION_PROP_ICON_NAME:
        g_value_set_string (value, action->icon_name);
        break;
    case ACTION_PROP_GICON:
    case ACTION_PROP_USE_ACTION_APPEARANCE:
    case ACTION_PROP_HIDE_IF_EMPTY:
    case ACTION_PROP_IS_IMPORTANT:
        g_value_set_boolean (value, FALSE);
        break;
    default:
        G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
        break;
    }
}

static void
gtk_action_populate_menu (GtkAction *action, GMenu *menu);

static void
gtk_action_class_init (GtkActionClass *klass)
{
    GObjectClass *gobject_class = G_OBJECT_CLASS (klass);
    gobject_class->finalize = gtk_action_finalize;
    gobject_class->set_property = gtk_action_set_property;
    gobject_class->get_property = gtk_action_get_property;
    klass->connect_proxy = gtk_action_real_connect_proxy;
    klass->disconnect_proxy = gtk_action_real_disconnect_proxy;
    klass->activate = gtk_action_real_activate;
    klass->populate_menu = gtk_action_populate_menu;

    g_object_class_install_property (gobject_class, ACTION_PROP_NAME,
        g_param_spec_string ("name", NULL, NULL, NULL,
                             G_PARAM_READWRITE | G_PARAM_CONSTRUCT_ONLY |
                             G_PARAM_STATIC_STRINGS));
    g_object_class_install_property (gobject_class, ACTION_PROP_LABEL,
        g_param_spec_string ("label", NULL, NULL, NULL,
                             G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
    g_object_class_install_property (gobject_class, ACTION_PROP_SHORT_LABEL,
        g_param_spec_string ("short-label", NULL, NULL, NULL,
                             G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
    g_object_class_install_property (gobject_class, ACTION_PROP_TOOLTIP,
        g_param_spec_string ("tooltip", NULL, NULL, NULL,
                             G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
    g_object_class_install_property (gobject_class, ACTION_PROP_STOCK_ID,
        g_param_spec_string ("stock-id", NULL, NULL, NULL,
                             G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
    g_object_class_install_property (gobject_class, ACTION_PROP_SHORTCUT,
        g_param_spec_string ("shortcut", NULL, NULL, NULL,
                             G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
    g_object_class_install_property (gobject_class, ACTION_PROP_ACCEL,
        g_param_spec_string ("accel", NULL, NULL, NULL,
                             G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
    g_object_class_install_property (gobject_class, ACTION_PROP_ICON_NAME,
        g_param_spec_string ("icon-name", NULL, NULL, NULL,
                             G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
    g_object_class_install_property (gobject_class, ACTION_PROP_SENSITIVE,
        g_param_spec_boolean ("sensitive", NULL, NULL, TRUE,
                              G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
    g_object_class_install_property (gobject_class, ACTION_PROP_VISIBLE,
        g_param_spec_boolean ("visible", NULL, NULL, TRUE,
                              G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
    g_object_class_install_property (gobject_class, ACTION_PROP_IS_ACTIVE,
        g_param_spec_boolean ("is-active", NULL, NULL, FALSE,
                              G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
    g_object_class_install_property (gobject_class, ACTION_PROP_GICON,
        g_param_spec_object ("gicon", NULL, NULL, G_TYPE_ICON,
                             G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
    g_object_class_install_property (gobject_class, ACTION_PROP_USE_ACTION_APPEARANCE,
        g_param_spec_boolean ("use-action-appearance", NULL, NULL, FALSE,
                              G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
    g_object_class_install_property (gobject_class, ACTION_PROP_HIDE_IF_EMPTY,
        g_param_spec_boolean ("hide-if-empty", NULL, NULL, FALSE,
                              G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
    g_object_class_install_property (gobject_class, ACTION_PROP_IS_IMPORTANT,
        g_param_spec_boolean ("is-important", NULL, NULL, FALSE,
                              G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));

    g_signal_new ("connect-proxy",
                  GTK_TYPE_ACTION, G_SIGNAL_RUN_LAST,
                  G_STRUCT_OFFSET (GtkActionClass, connect_proxy),
                  NULL, NULL,
                  g_cclosure_marshal_VOID__OBJECT,
                  G_TYPE_NONE, 1, GTK_TYPE_WIDGET);
    g_signal_new ("disconnect-proxy",
                  GTK_TYPE_ACTION, G_SIGNAL_RUN_LAST,
                  G_STRUCT_OFFSET (GtkActionClass, disconnect_proxy),
                  NULL, NULL,
                  g_cclosure_marshal_VOID__OBJECT,
                  G_TYPE_NONE, 1, GTK_TYPE_WIDGET);
    g_signal_new ("activate",
                  GTK_TYPE_ACTION, G_SIGNAL_RUN_LAST | G_SIGNAL_ACTION,
                  G_STRUCT_OFFSET (GtkActionClass, activate),
                  NULL, NULL,
                  g_cclosure_marshal_VOID__VOID,
                  G_TYPE_NONE, 0);
}

static void
gtk_action_init (GtkAction *action)
{
    action->sensitive = TRUE;
    action->visible = TRUE;
}

static gboolean
ui_manager_flush_action_sync (gpointer user_data)
{
    GtkUIManager *manager = user_data;
    GSList *l;
    GSList *pending;

    manager->sync_idle = 0;

    /* Detach the list first: g_simple_action_set_{enabled,state} can
     * re-enter action_sync_gaction and append new items. */
    pending = manager->pending_action_sync;
    manager->pending_action_sync = NULL;

    for (l = pending; l; l = l->next)
    {
        GtkAction *action = l->data;
        const gchar *name = action->gaction_name;
        GSimpleAction *gaction = name
            ? g_hash_table_lookup (manager->gactions, name) : NULL;

        if (gaction)
        {
            g_simple_action_set_enabled (gaction, action->sensitive);
            if (action->is_toggle &&
                g_action_get_state_type (G_ACTION (gaction)) != NULL)
            {
                GVariant *state = g_variant_new_boolean (action->is_active);
                /* set_state consumes the state reference */
                g_simple_action_set_state (gaction, state);
            }
        }
        g_object_unref (action);
    }

    g_slist_free (pending);

    if (manager->pending_action_sync && manager->sync_idle == 0)
        manager->sync_idle = g_idle_add (ui_manager_flush_action_sync, manager);

    return G_SOURCE_REMOVE;
}

static void
action_sync_gaction (GtkAction *action)
{
    GtkUIManager *manager;

    if (!action->gaction_name || !action->group || !action->group->manager)
        return;
    manager = action->group->manager;
    if (!g_hash_table_lookup (manager->gactions, action->gaction_name))
        return;

    /* Defer the update to idle time: emitting notify::enabled while the
     * GtkPopoverMenu widgets are still unrealized crashes inside GTK's
     * menu-tracker sensitivity propagation (gtk_widget_get_scale_factor
     * dereferences a stale widget root). */
    manager->pending_action_sync =
        g_slist_append (manager->pending_action_sync, g_object_ref (action));
    if (manager->sync_idle == 0)
        manager->sync_idle = g_idle_add (ui_manager_flush_action_sync, manager);
}

static void
action_notify_manager (GtkAction *action)
{
    if (action->group && action->group->manager)
        action->group->manager->dirty = TRUE;
}

GtkAction *
gtk_action_new (const gchar *name, const gchar *label, const gchar *tooltip,
                const gchar *stock_id, GCallback callback, gpointer user_data)
{
    GtkAction *action = g_object_new (GTK_TYPE_ACTION, NULL);
    action->name = g_strdup (name);
    action->label = g_strdup (label);
    action->tooltip = g_strdup (tooltip);
    action->stock_id = g_strdup (stock_id);
    action->callback = callback;
    action->user_data = user_data;
    return action;
}

GtkToggleAction *
gtk_toggle_action_new (const gchar *name, const gchar *label,
                       const gchar *tooltip, const gchar *stock_id,
                       GCallback callback, gpointer user_data, gboolean active)
{
    GtkToggleAction *action = (GtkToggleAction *) gtk_action_new (
        name, label, tooltip, stock_id, callback, user_data);
    GTK_ACTION (action)->is_toggle = TRUE;
    GTK_ACTION (action)->is_active = active;
    return action;
}

GtkRadioAction *
gtk_radio_action_new (const gchar *name, const gchar *label,
                      const gchar *tooltip, const gchar *stock_id,
                      GCallback callback, gpointer user_data, guint value)
{
    GtkRadioAction *action = (GtkRadioAction *) gtk_action_new (
        name, label, tooltip, stock_id, callback, user_data);
    GTK_ACTION (action)->is_toggle = TRUE;
    GTK_ACTION (action)->radio_value = value;
    return action;
}

void
gtk_action_activate (GtkAction *action)
{
    if (action == NULL)
        return;
    GtkActionClass *klass;

    g_return_if_fail (GTK_IS_ACTION (action));

    if (action->blocked > 0)
        return;

    if (action->is_toggle)
    {
        GSList *l;

        if (action->radio_group)
        {
            /* radio: activate self, deactivate siblings */
            action->is_active = TRUE;
            for (l = action->radio_group; l; l = l->next)
            {
                GtkAction *other = l->data;
                if (other != action && other->is_active)
                {
                    other->is_active = FALSE;
                    action_sync_gaction (other);
                    for (GList *p = other->proxies; p; p = p->next)
                        if (GTK_IS_TOGGLE_BUTTON (p->data))
                            gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (p->data), FALSE);
                }
            }
        }
        else
            action->is_active = !action->is_active;
        action_sync_gaction (action);
        for (GList *p = action->proxies; p; p = p->next)
            if (GTK_IS_TOGGLE_BUTTON (p->data))
                gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (p->data), action->is_active);
    }

    klass = GTK_ACTION_CLASS (g_type_class_peek (G_TYPE_FROM_INSTANCE (action)));
    if (klass->activate)
        klass->activate (action);
    else
        gtk_action_real_activate (action);
}

void
gtk_action_set_sensitive (GtkAction *action, gboolean sensitive)
{
    if (action == NULL)
        return;
    GList *l;

    g_return_if_fail (GTK_IS_ACTION (action));
    if (action->sensitive == sensitive)
        return;
    action->sensitive = sensitive;
    action_sync_gaction (action);
    for (l = action->proxies; l; l = l->next)
        gtk_widget_set_sensitive (l->data, sensitive);
}

gboolean
gtk_action_get_sensitive (GtkAction *action)
{
    if (action == NULL)
        return FALSE;
    return action ? action->sensitive : FALSE;
}

gboolean
gtk_action_is_sensitive (GtkAction *action)
{
    if (action == NULL)
        return FALSE;
    return gtk_action_get_sensitive (action);
}

void
gtk_action_set_visible (GtkAction *action, gboolean visible)
{
    if (action == NULL)
        return;
    g_return_if_fail (GTK_IS_ACTION (action));
    if (action->visible == visible)
        return;
    action->visible = visible;
    action_notify_manager (action);
}

gboolean
gtk_action_get_visible (GtkAction *action)
{
    if (action == NULL)
        return FALSE;
    return action ? action->visible : FALSE;
}

const gchar *
gtk_action_get_name (GtkAction *action)
{
    if (action == NULL)
        return NULL;
    return action ? action->name : NULL;
}

void
gtk_action_set_label (GtkAction *action, const gchar *label)
{
    if (action == NULL)
        return;
    g_return_if_fail (GTK_IS_ACTION (action));
    g_free (action->label);
    action->label = g_strdup (label);
    action_notify_manager (action);
}

void
gtk_action_set_tooltip (GtkAction *action, const gchar *tooltip)
{
    if (action == NULL)
        return;
    g_return_if_fail (GTK_IS_ACTION (action));
    g_free (action->tooltip);
    action->tooltip = g_strdup (tooltip);
}

void
gtk_action_set_icon_name (GtkAction *action, const gchar *icon_name)
{
    if (action == NULL)
        return;
    g_return_if_fail (GTK_IS_ACTION (action));
    g_free (action->icon_name);
    action->icon_name = g_strdup (icon_name);
    action_notify_manager (action);
}

void
gtk_action_set_gicon (GtkAction *action, GIcon *icon)
{
    if (action == NULL)
        return;
    const gchar *name = NULL;
    if (icon && G_IS_THEMED_ICON (icon))
        name = g_themed_icon_get_names (G_THEMED_ICON (icon)) ?
               ((const gchar **) g_themed_icon_get_names (G_THEMED_ICON (icon)))[0] : NULL;
    gtk_action_set_icon_name (action, name);
}

void
gtk_action_set_accel_path (GtkAction *action, const gchar *accel_path)
{
    if (action == NULL)
        return;
    g_return_if_fail (GTK_IS_ACTION (action));
    g_free (action->accel_path);
    action->accel_path = g_strdup (accel_path);
    if (action->group && action->group->manager)
        ui_manager_refresh_shortcuts (action->group->manager);
}

void
gtk_action_block_activate (GtkAction *action)
{
    if (action == NULL)
        return;
    g_return_if_fail (GTK_IS_ACTION (action));
    action->blocked++;
}

void
gtk_action_unblock_activate (GtkAction *action)
{
    if (action == NULL)
        return;
    g_return_if_fail (GTK_IS_ACTION (action));
    if (action->blocked > 0)
        action->blocked--;
}

void
gtk_toggle_action_set_active (GtkToggleAction *action, gboolean active)
{
    if (action == NULL)
        return;
    GtkAction *a = GTK_ACTION (action);
    GSList *l;

    g_return_if_fail (GTK_IS_ACTION (a));
    if (!a->is_toggle)
        return;
    if (a->radio_group && active)
    {
        a->is_active = TRUE;
        for (l = a->radio_group; l; l = l->next)
        {
            GtkAction *other = l->data;
            if (other != a && other->is_active)
            {
                other->is_active = FALSE;
                action_sync_gaction (other);
                for (GList *p = other->proxies; p; p = p->next)
                    if (GTK_IS_TOGGLE_BUTTON (p->data))
                        gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (p->data), FALSE);
            }
        }
    }
    else
        a->is_active = active;
    action_sync_gaction (a);
    for (GList *p = a->proxies; p; p = p->next)
        if (GTK_IS_TOGGLE_BUTTON (p->data))
            gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (p->data), a->is_active);
}

gboolean
gtk_toggle_action_get_active (GtkToggleAction *action)
{
    if (action == NULL)
        return FALSE;
    GtkAction *a = GTK_ACTION (action);
    return a && a->is_toggle ? a->is_active : FALSE;
}

void
gtk_radio_action_set_group (GtkRadioAction *action, GSList *group)
{
    GtkAction *a;
    GSList *l;

    if (action == NULL)
        return;
    a = GTK_ACTION (action);
    g_return_if_fail (GTK_IS_ACTION (a));
    g_return_if_fail (!g_slist_find (group, a));

    /* GTK3 semantics: radio_group is a single list shared by every
     * member (the action included).  Leaving an old group shrinks the
     * shared list for the remaining members; joining prepends the
     * action and re-points every member at the new shared head. */
    if (a->radio_group)
    {
        a->radio_group = g_slist_remove (a->radio_group, a);
        for (l = a->radio_group; l; l = l->next)
            ((GtkAction *) l->data)->radio_group = a->radio_group;
    }

    a->radio_group = g_slist_prepend (group, a);

    if (group)
    {
        for (l = a->radio_group; l; l = l->next)
            ((GtkAction *) l->data)->radio_group = a->radio_group;
    }
    else
    {
        gtk_toggle_action_set_active (action, TRUE);
    }
}

GSList *
gtk_radio_action_get_group (GtkRadioAction *action)
{
    if (action == NULL)
        return NULL;
    GtkAction *a = GTK_ACTION (action);
    return a ? a->radio_group : NULL;
}

gint
gtk_radio_action_get_current_value (GtkRadioAction *action)
{
    if (action == NULL)
        return 0;
    GtkAction *a = GTK_ACTION (action);
    GSList *l;
    if (!a || !a->radio_group)
        return a ? (gint) a->radio_value : 0;
    for (l = a->radio_group; l; l = l->next)
    {
        GtkAction *other = l->data;
        if (other->is_active)
            return (gint) other->radio_value;
    }
    return (gint) a->radio_value;
}

/* ------------------------------------------------------------------ */
/* GtkActionGroup                                                     */
/* ------------------------------------------------------------------ */

static void
gtk_action_group_finalize (GObject *object)
{
    GtkActionGroup *group = GTK_ACTION_GROUP (object);
    g_free (group->name);
    g_free (group->translation_domain);
    g_list_free_full (group->actions, g_object_unref);
    G_OBJECT_CLASS (gtk_action_group_parent_class)->finalize (object);
}

static void
gtk_action_group_class_init (GtkActionGroupClass *klass)
{
    GObjectClass *gobject_class = G_OBJECT_CLASS (klass);

    gobject_class->finalize = gtk_action_group_finalize;

    /* GTK3 GtkActionGroup signals that callers still connect to.
     * The compat layer has no widget proxies, so these are never
     * emitted; registering them keeps g_signal_connect() from
     * critical'ing. */
    g_signal_new ("connect-proxy",
                  GTK_TYPE_ACTION_GROUP, G_SIGNAL_RUN_LAST,
                  0, NULL, NULL,
                  g_cclosure_marshal_generic,
                  G_TYPE_NONE, 2, GTK_TYPE_ACTION, GTK_TYPE_WIDGET);
    g_signal_new ("disconnect-proxy",
                  GTK_TYPE_ACTION_GROUP, G_SIGNAL_RUN_LAST,
                  0, NULL, NULL,
                  g_cclosure_marshal_generic,
                  G_TYPE_NONE, 2, GTK_TYPE_ACTION, GTK_TYPE_WIDGET);
    g_signal_new ("pre-activate",
                  GTK_TYPE_ACTION_GROUP, G_SIGNAL_RUN_LAST,
                  0, NULL, NULL,
                  g_cclosure_marshal_generic,
                  G_TYPE_NONE, 1, GTK_TYPE_ACTION);
}

static void
gtk_action_group_init (GtkActionGroup *group)
{
}

GtkActionGroup *
gtk_action_group_new (const gchar *name)
{
    GtkActionGroup *group = g_object_new (GTK_TYPE_ACTION_GROUP, NULL);
    group->name = g_strdup (name);
    return group;
}

static void
group_translate (GtkActionGroup *group, const gchar **label, const gchar **tooltip)
{
    if (!group->translation_domain)
        return;
    if (label && *label)
        *label = g_dgettext (group->translation_domain, *label);
    if (tooltip && *tooltip)
        *tooltip = g_dgettext (group->translation_domain, *tooltip);
}

static GtkAction *
group_create_action (GtkActionGroup *group, const gchar *name,
                     const gchar *label, const gchar *tooltip,
                     const gchar *stock_id, const gchar *accel,
                     GCallback callback, gpointer user_data,
                     gboolean is_toggle, gboolean is_active, guint radio_value)
{
    GtkAction *action;
    const gchar *l = label, *t = tooltip;

    group_translate (group, &l, &t);
    if (is_toggle && radio_value != G_MAXUINT)
        action = (GtkAction *) gtk_radio_action_new (name, l, t, stock_id,
                                                     callback, user_data, radio_value);
    else if (is_toggle)
        action = (GtkAction *) gtk_toggle_action_new (name, l, t, stock_id,
                                                      callback, user_data, is_active);
    else
        action = gtk_action_new (name, l, t, stock_id, callback, user_data);
    if (accel)
        gtk_action_set_accel_path (action, accel);
    return action;
}

void
gtk_action_group_add_actions (GtkActionGroup *group,
                              const GtkActionEntry *entries,
                              guint n_entries, gpointer user_data)
{
    guint i;

    
    /* The GTK4 merge-ui stubs leave *action_group NULL; the
     * GtkActionGroup API must tolerate that instead of crashing. */
    if (group == NULL)
        return;
g_return_if_fail (GTK_IS_ACTION_GROUP (group));
    for (i = 0; i < n_entries; i++)
    {
        GtkAction *action = group_create_action (
            group, entries[i].name,
            entries[i].label ? entries[i].label : entries[i].name,
            entries[i].tooltip, entries[i].stock_id,
            entries[i].accelerator, entries[i].callback, user_data,
            FALSE, FALSE, G_MAXUINT);
        gtk_action_group_add_action (group, action);
        g_object_unref (action);
    }
}

void
gtk_action_group_add_toggle_actions (GtkActionGroup *group,
                                     const GtkToggleActionEntry *entries,
                                     guint n_entries, gpointer user_data)
{
    guint i;

    
    /* The GTK4 merge-ui stubs leave *action_group NULL; the
     * GtkActionGroup API must tolerate that instead of crashing. */
    if (group == NULL)
        return;
g_return_if_fail (GTK_IS_ACTION_GROUP (group));
    for (i = 0; i < n_entries; i++)
    {
        GtkAction *action = group_create_action (
            group, entries[i].name,
            entries[i].label ? entries[i].label : entries[i].name,
            entries[i].tooltip, entries[i].stock_id,
            entries[i].accelerator, entries[i].callback, user_data,
            TRUE, entries[i].is_active, G_MAXUINT);
        gtk_action_group_add_action (group, action);
        g_object_unref (action);
    }
}

void
gtk_action_group_add_radio_actions (GtkActionGroup *group,
                                    const GtkRadioActionEntry *entries,
                                    guint n_entries, gint value,
                                    GCallback callback, gpointer user_data)
{
    GSList *radio_group = NULL;
    guint i;

    
    /* The GTK4 merge-ui stubs leave *action_group NULL; the
     * GtkActionGroup API must tolerate that instead of crashing. */
    if (group == NULL)
        return;
g_return_if_fail (GTK_IS_ACTION_GROUP (group));
    /* GTK3: each action joins the shared radio group as it is created;
     * gtk_radio_action_set_group/get_group keep every member pointed
     * at the same list.  The entry matching @value starts active and
     * accelerators go through add_action_with_accel like GTK3. */
    for (i = 0; i < n_entries; i++)
    {
        GtkAction *action = group_create_action (
            group, entries[i].name,
            entries[i].label ? entries[i].label : entries[i].name,
            entries[i].tooltip, entries[i].stock_id,
            NULL, callback, user_data,
            TRUE, FALSE, entries[i].value);

        gtk_radio_action_set_group ((GtkRadioAction *) action, radio_group);
        radio_group = gtk_radio_action_get_group ((GtkRadioAction *) action);

        if ((gint) action->radio_value == value)
            gtk_toggle_action_set_active ((GtkToggleAction *) action, TRUE);

        gtk_action_group_add_action_with_accel (group, action,
                                                 entries[i].accelerator);
        g_object_unref (action);
    }
}

void
gtk_action_group_add_action (GtkActionGroup *group, GtkAction *action)
{
    /* The GTK4 merge-ui stubs leave *action_group NULL; the
     * GtkActionGroup API must tolerate that instead of crashing. */
    if (group == NULL)
        return;
    g_return_if_fail (GTK_IS_ACTION_GROUP (group));
    g_return_if_fail (GTK_IS_ACTION (action));

    if (gtk_action_group_get_action (group, action->name))
    {
        g_warning ("GtkActionGroup: Action '%s' already exists", action->name);
        return;
    }
    group->actions = g_list_append (group->actions, g_object_ref (action));
    action->group = group;
    if (group->manager)
    {
        ui_manager_register_action (group->manager, action);
        ui_manager_refresh_shortcuts (group->manager);
    }
}

void
gtk_action_group_add_action_with_accel (GtkActionGroup *group,
                                        GtkAction *action,
                                        const gchar *accel)
{
    gtk_action_group_add_action (group, action);
    if (accel)
    {
        GtkAction *a = gtk_action_group_get_action (group, action->name);
        if (a)
        {
            g_free (a->accel);
            a->accel = g_strdup (accel);
            /* add_action() already refreshed shortcuts before the
             * accel was stored; rebuild so it takes effect. */
            if (a->group && a->group->manager)
                ui_manager_refresh_shortcuts (a->group->manager);
        }
    }
}

GtkAction *
gtk_action_group_get_action (GtkActionGroup *group, const gchar *action_name)
{
    GList *l;

    
    /* The GTK4 merge-ui stubs leave *action_group NULL; the
     * GtkActionGroup API must tolerate that instead of crashing. */
    if (group == NULL)
        return NULL;
g_return_val_if_fail (GTK_IS_ACTION_GROUP (group), NULL);
    for (l = group->actions; l; l = l->next)
    {
        GtkAction *action = l->data;
        if (action->name && strcmp (action->name, action_name) == 0)
            return action;
    }
    return NULL;
}

void
gtk_action_group_remove_action (GtkActionGroup *group, gpointer action_or_name)
{
    GList *l;
    const gchar *action_name;

    
    /* The GTK4 merge-ui stubs leave *action_group NULL; the
     * GtkActionGroup API must tolerate that instead of crashing. */
    if (group == NULL)
        return;
g_return_if_fail (GTK_IS_ACTION_GROUP (group));
    if (G_IS_OBJECT (action_or_name))
        action_name = GTK_ACTION (action_or_name)->name;
    else
        action_name = action_or_name;
    for (l = group->actions; l; l = l->next)
    {
        GtkAction *action = l->data;
        if (action->name && strcmp (action->name, action_name) == 0)
        {
            if (group->manager)
                ui_manager_unregister_action (group->manager, action);
            action->group = NULL;
            group->actions = g_list_remove (group->actions, action);
            /* The toolbar/menu widgets cached for this action are now
             * stale; flag a rebuild before the unref can free it. */
            if (group->manager)
            {
                group->manager->dirty = TRUE;
                ui_manager_refresh_shortcuts (group->manager);
            }
            g_object_unref (action);
            return;
        }
    }
}

void
gtk_action_group_set_translation_domain (GtkActionGroup *group,
                                         const gchar *domain)
{
    
    /* The GTK4 merge-ui stubs leave *action_group NULL; the
     * GtkActionGroup API must tolerate that instead of crashing. */
    if (group == NULL)
        return;
g_return_if_fail (GTK_IS_ACTION_GROUP (group));
    g_free (group->translation_domain);
    group->translation_domain = g_strdup (domain);
}

/* ------------------------------------------------------------------ */
/* GSimpleAction bridge                                                */
/* ------------------------------------------------------------------ */

static void
gaction_activate_cb (GSimpleAction *gaction, GVariant *param, gpointer user_data)
{
    GtkAction *action = user_data;
    gtk_action_activate (action);
}

static void
ui_manager_register_action (GtkUIManager *manager, GtkAction *action)
{
    static guint counter = 0;
    GSimpleAction *gaction;

    if (action->gaction_name)
        return;
    action->gaction_name = g_strdup_printf ("a%u", counter++);
    if (action->is_toggle)
    {
        /* new_stateful takes over the state reference */
        gaction = g_simple_action_new_stateful (action->gaction_name, NULL,
                                                g_variant_new_boolean (action->is_active));
    }
    else
        gaction = g_simple_action_new (action->gaction_name, NULL);
    g_simple_action_set_enabled (gaction, action->sensitive);
    g_signal_connect_object (gaction, "activate", G_CALLBACK (gaction_activate_cb), action, 0);
    g_hash_table_insert (manager->gactions, g_strdup (action->gaction_name), gaction);
    g_action_map_add_action (G_ACTION_MAP (manager->win_actions), G_ACTION (gaction));
    action_sync_gaction (action);
}

static void
ui_manager_unregister_action (GtkUIManager *manager, GtkAction *action)
{
    if (!action->gaction_name)
        return;
    g_action_map_remove_action (G_ACTION_MAP (manager->win_actions), action->gaction_name);
    g_hash_table_remove (manager->gactions, action->gaction_name);
    g_free (action->gaction_name);
    action->gaction_name = NULL;
}

static GtkAction *
ui_manager_find_action (GtkUIManager *manager, const gchar *name)
{
    GList *l;

    if (!manager)
        return NULL;
    for (l = manager->groups; l; l = l->next)
    {
        GtkActionGroup *group = l->data;
        GtkAction *action = gtk_action_group_get_action (group, name);
        if (action)
            return action;
    }
    return NULL;
}

/* ------------------------------------------------------------------ */
/* XML parsing                                                         */
/* ------------------------------------------------------------------ */

static UiNodeType
ui_node_type_from_tag (const gchar *tag)
{
    if (!strcmp (tag, "menubar")) return UI_NODE_MENUBAR;
    if (!strcmp (tag, "toolbar")) return UI_NODE_TOOLBAR;
    if (!strcmp (tag, "popup")) return UI_NODE_POPUP;
    if (!strcmp (tag, "menu")) return UI_NODE_MENU;
    if (!strcmp (tag, "menuitem")) return UI_NODE_MENUITEM;
    if (!strcmp (tag, "separator")) return UI_NODE_SEPARATOR;
    if (!strcmp (tag, "placeholder")) return UI_NODE_PLACEHOLDER;
    if (!strcmp (tag, "toolitem")) return UI_NODE_TOOLITEM;
    return UI_NODE_ROOT;
}

static UiNode *
ui_parse_node (xmlNode *xnode, guint merge_id)
{
    UiNode *node;
    UiNodeType type;
    const gchar *name, *action;
    xmlNode *child;
    gchar *name_copy = NULL, *action_copy = NULL;

    type = ui_node_type_from_tag ((const gchar *) xnode->name);
    if (type == UI_NODE_ROOT || type == UI_NODE_MENUBAR)
    {
        /* handled by caller for top-level; treat as container */
    }

    {
        xmlChar *n = xmlGetProp (xnode, (const xmlChar *) "name");
        xmlChar *a = xmlGetProp (xnode, (const xmlChar *) "action");
        name = n ? (const gchar *) n : NULL;
        action = a ? (const gchar *) a : NULL;
        name_copy = name ? g_strdup (name) : NULL;
        action_copy = action ? g_strdup (action) : NULL;
        xmlFree (n);
        xmlFree (a);
    }

    if (type == UI_NODE_SEPARATOR || type == UI_NODE_PLACEHOLDER)
        node = ui_node_new (type, name_copy, NULL, merge_id);
    else
        node = ui_node_new (type, name_copy ? name_copy : action_copy,
                            action_copy, merge_id);
    g_free (name_copy);
    g_free (action_copy);

    for (child = xnode->children; child; child = child->next)
    {
        if (child->type != XML_ELEMENT_NODE)
            continue;
        if (!strcmp ((const gchar *) child->name, "accelerator"))
            continue;
        {
            UiNode *c = ui_parse_node (child, merge_id);
            if (c)
                ui_node_append (node, c);
        }
    }
    return node;
}

/* Merge parsed fragment children into an existing node (menus merge by
 * path name; everything else appends). */
static void
ui_merge_children (UiNode *dest, UiNode *src)
{
    while (src->children != NULL)
    {
        UiNode *child = src->children->data;
        UiNode *existing;

        src->children = g_list_remove (src->children, child);

        existing = ui_node_find_child (dest, ui_node_path_name (child));
        if (existing && (child->type == UI_NODE_MENU ||
                         child->type == UI_NODE_MENUBAR ||
                         child->type == UI_NODE_TOOLBAR ||
                         child->type == UI_NODE_POPUP ||
                         child->type == UI_NODE_PLACEHOLDER))
        {
            ui_merge_children (existing, child);
            ui_node_free (child);
        }
        else
        {
            child->parent = dest;
            dest->children = g_list_append (dest->children, child);
        }
    }
}

/* ------------------------------------------------------------------ */
/* Menu model building                                                 */
/* ------------------------------------------------------------------ */

static const gchar *
ui_action_label (GtkUIManager *manager, const gchar *action_name)
{
    GtkAction *action = ui_manager_find_action (manager, action_name);
    if (action && action->label)
        return action->label;
    return action_name;
}

static const gchar *
ui_action_detailed_name (GtkAction *action)
{
    static GString *buf = NULL;
    if (!buf)
        buf = g_string_new (NULL);
    g_string_truncate (buf, 0);
    g_string_append (buf, "win.");
    g_string_append (buf, action->gaction_name);
    return buf->str;
}

/* Append node's children into GMenu @menu. */
static void
gmenu_fill (GtkUIManager *manager, GMenu *menu, UiNode *parent);

static void
gmenu_append_node (GtkUIManager *manager, GMenu *menu, UiNode *node)
{
    GtkAction *action;

    switch (node->type)
    {
    case UI_NODE_SEPARATOR:
    {
        GMenuItem *sep = g_menu_item_new (NULL, NULL);
        g_menu_append_item (menu, sep);
        g_object_unref (sep);
        break;
    }
    case UI_NODE_MENUITEM:
        action = node->action ? ui_manager_find_action (manager, node->action) : NULL;
        if (!action || !action->visible)
            break;
        g_menu_append (menu, ui_action_label (manager, node->action),
                       ui_action_detailed_name (action));
        break;
    case UI_NODE_MENU:
    case UI_NODE_MENUBAR:
    case UI_NODE_TOOLBAR:
    case UI_NODE_POPUP:
    {
        GMenu *sub = g_menu_new ();
        gmenu_fill (manager, sub, node);
        g_menu_append_submenu (menu, ui_action_label (manager, node->action ? node->action : node->name),
                               G_MENU_MODEL (sub));
        g_object_unref (sub);
        break;
    }
    case UI_NODE_PLACEHOLDER:
        gmenu_fill (manager, menu, node);
        break;
    default:
        break;
    }
}

static void
gmenu_fill (GtkUIManager *manager, GMenu *menu, UiNode *parent)
{
    GList *l;
    for (l = parent->children; l; l = l->next)
        gmenu_append_node (manager, menu, l->data);
}

/* ------------------------------------------------------------------ */
/* Widget construction                                                 */
/* ------------------------------------------------------------------ */

static void
widget_insert_win_actions (GtkWidget *widget, GtkUIManager *manager)
{
    gtk_widget_insert_action_group (widget, "win", G_ACTION_GROUP (manager->win_actions));
}

static GtkWidget *
build_menubar (GtkUIManager *manager, UiNode *node)
{
    GMenu *bar;
    GtkWidget *widget;

    bar = g_menu_new ();
    gmenu_fill (manager, bar, node);
    widget = gtk_popover_menu_bar_new_from_model (G_MENU_MODEL (bar));
    g_object_unref (bar);
    widget_insert_win_actions (widget, manager);
    return widget;
}

static GtkWidget *
build_popup (GtkUIManager *manager, UiNode *node)
{
    GMenu *menu;
    GtkWidget *widget;

    menu = g_menu_new ();
    gmenu_fill (manager, menu, node);
    widget = gtk_popover_menu_new_from_model (G_MENU_MODEL (menu));
    g_object_unref (menu);
    widget_insert_win_actions (widget, manager);
    return widget;
}

static void
toolbar_add_toolitem (GtkUIManager *manager, GtkWidget *box, UiNode *node);

static GtkWidget *
build_submenu_popover (GtkUIManager *manager, UiNode *menu_node)
{
    GMenu *menu = g_menu_new ();
    GtkWidget *popover;
    gmenu_fill (manager, menu, menu_node);
    popover = gtk_popover_menu_new_from_model (G_MENU_MODEL (menu));
    g_object_unref (menu);
    widget_insert_win_actions (popover, manager);
    return popover;
}

/* Mark widgets created by the UI-manager toolbar builder so rebuilds
 * only remove those, and delist action proxies before unparenting
 * (an unparented widget with no other refs is finalized, which would
 * leave dangling pointers in GtkAction::proxies). */
static void
toolbar_mark_managed (GtkWidget *widget, GtkAction *action)
{
    g_object_set_data (G_OBJECT (widget), "caja-ui-managed", GINT_TO_POINTER (1));
    if (action)
        g_object_set_data (G_OBJECT (widget), "caja-ui-action", action);
}

static void
toolbar_forget_child (GtkWidget *child)
{
    GtkAction *action = g_object_get_data (G_OBJECT (child), "caja-ui-action");
    if (action)
        action->proxies = g_list_remove (action->proxies, child);
}

/* Callback for when a submenu popover becomes visible - dynamically populate menu */
static void
submenu_popover_notify_visible (GObject *popover, GParamSpec *pspec, gpointer user_data)
{
    GtkWidget *menu_button = user_data;
    GtkPopover *pop = gtk_menu_button_get_popover (GTK_MENU_BUTTON (menu_button));
    gboolean visible;

    if (!GTK_IS_POPOVER_MENU (pop))
        return;

    g_object_get (pop, "visible", &visible, NULL);
    if (!visible)
        return;

    /* Get the action and menu_node stored on the menu button */
    GtkAction *action = g_object_get_data (G_OBJECT (menu_button), "caja-ui-action");
    UiNode *menu_node = g_object_get_data (G_OBJECT (menu_button), "caja-ui-menu-node");
    GtkUIManager *manager = g_object_get_data (G_OBJECT (menu_button), "caja-ui-manager");
    if (!action || !menu_node || !manager)
        return;

    /* Create a new GMenu and populate it */
    GMenu *menu = g_menu_new ();
    gmenu_fill (manager, menu, menu_node);
    
    /* Call the action's populate_menu virtual function */
    G_TYPE_INSTANCE_GET_CLASS (action, GTK_TYPE_ACTION, GtkActionClass)->populate_menu (action, menu);

    /* Set the new menu model on the popover */
    gtk_popover_menu_set_menu_model (GTK_POPOVER_MENU (pop), G_MENU_MODEL (menu));
    g_object_unref (menu);
}

/* Store the manager on the menu button so we can access it in the callback */
static void
toolbar_add_toolitem (GtkUIManager *manager, GtkWidget *box, UiNode *node)
{
    GtkAction *action;
    GtkWidget *button;
    const gchar *icon_name = NULL;

    action = node->action ? ui_manager_find_action (manager, node->action) : NULL;
    if (!action || !action->visible)
        return;
    if (action->icon_name)
        icon_name = action->icon_name;
    else if (action->stock_id)
        icon_name = action->stock_id;

    /* submenu toolitem? */
    {
        UiNode *menu_child = NULL;
        GList *l;
        for (l = node->children; l; l = l->next)
            if (((UiNode *) l->data)->type == UI_NODE_MENU)
                menu_child = l->data;
        if (menu_child)
        {
            GtkWidget *mb = gtk_menu_button_new ();
            GtkWidget *pop = build_submenu_popover (manager, menu_child);
            gtk_menu_button_set_popover (GTK_MENU_BUTTON (mb), pop);
            if (icon_name)
                gtk_menu_button_set_icon_name (GTK_MENU_BUTTON (mb), icon_name);
            else
                gtk_menu_button_set_label (GTK_MENU_BUTTON (mb),
                                           ui_action_label (manager, node->action));
            gtk_widget_set_sensitive (mb, action->sensitive);
            
            /* Store action and menu_node for dynamic menu population */
            g_object_set_data (G_OBJECT (mb), "caja-ui-action", action);
            g_object_set_data (G_OBJECT (mb), "caja-ui-menu-node", menu_child);
            g_object_set_data (G_OBJECT (mb), "caja-ui-manager", manager);
            
            /* Connect to popover's notify::visible for dynamic menu population */
            g_signal_connect (pop, "notify::visible",
                              G_CALLBACK (submenu_popover_notify_visible), mb);
            
            action->proxies = g_list_append (action->proxies, mb);
            toolbar_mark_managed (mb, action);
            gtk_box_append (GTK_BOX (box), mb);
            return;
        }
    }

    if (action->is_toggle)
        button = gtk_toggle_button_new ();
    else
        button = gtk_button_new ();
    if (icon_name)
    {
        GtkWidget *img = gtk_image_new_from_icon_name (icon_name);
        gtk_button_set_child (GTK_BUTTON (button), img);
        gtk_widget_set_tooltip_text (button, action->tooltip ? action->tooltip : "");
    }
    else
        gtk_button_set_label (GTK_BUTTON (button),
                              ui_action_label (manager, node->action));
    gtk_widget_set_sensitive (button, action->sensitive);
    g_signal_connect_object (button, "clicked",
                              G_CALLBACK (gtk_action_activate), action, G_CONNECT_SWAPPED);
    action->proxies = g_list_append (action->proxies, button);
    toolbar_mark_managed (button, action);
    gtk_box_append (GTK_BOX (box), button);
}

static GtkWidget *
build_toolbar (GtkUIManager *manager, UiNode *node)
{
    GtkWidget *box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 0);
    GList *l;

    gtk_widget_add_css_class (box, "caja-toolbar");
    widget_insert_win_actions (box, manager);
    for (l = node->children; l; l = l->next)
    {
        UiNode *child = l->data;
        if (child->type == UI_NODE_TOOLITEM)
            toolbar_add_toolitem (manager, box, child);
        else if (child->type == UI_NODE_SEPARATOR)
        {
            GtkWidget *sep = gtk_separator_new (GTK_ORIENTATION_VERTICAL);
            toolbar_mark_managed (sep, NULL);
            gtk_box_append (GTK_BOX (box), sep);
        }
        else if (child->type == UI_NODE_PLACEHOLDER)
        {
            GList *l2;
            for (l2 = child->children; l2; l2 = l2->next)
            {
                UiNode *gc = l2->data;
                if (gc->type == UI_NODE_TOOLITEM)
                    toolbar_add_toolitem (manager, box, gc);
                else if (gc->type == UI_NODE_SEPARATOR)
                {
                    GtkWidget *sep = gtk_separator_new (GTK_ORIENTATION_VERTICAL);
                    toolbar_mark_managed (sep, NULL);
                    gtk_box_append (GTK_BOX (box), sep);
                }
            }
        }
    }
    return box;
}

static GtkWidget *
build_menuitem_proxy (GtkUIManager *manager, UiNode *node)
{
    /* Lightweight stand-in widget for menuitem paths; callers only use it
     * for no-op configuration stubs. */
    GtkWidget *proxy = gtk_button_new ();
    gtk_widget_set_visible (proxy, FALSE);
    return proxy;
}

static GtkWidget *
build_widget_for_node (GtkUIManager *manager, UiNode *node)
{
    switch (node->type)
    {
    case UI_NODE_MENUBAR:  return build_menubar (manager, node);
    case UI_NODE_TOOLBAR:  return build_toolbar (manager, node);
    case UI_NODE_POPUP:    return build_popup (manager, node);
    case UI_NODE_MENUITEM: return build_menuitem_proxy (manager, node);
    default:               return NULL;
    }
}

/* ------------------------------------------------------------------ */
/* GtkUIManager                                                         */
/* ------------------------------------------------------------------ */

enum
{
    SIGNAL_CONNECT_PROXY,
    SIGNAL_DISCONNECT_PROXY,
    LAST_SIGNAL
};

static guint ui_manager_signals[LAST_SIGNAL];

static void
gtk_ui_manager_finalize (GObject *object)
{
    GtkUIManager *manager = GTK_UI_MANAGER (object);
    ui_node_free (manager->root);
    g_list_free_full (manager->groups, g_object_unref);
    g_hash_table_destroy (manager->widgets);
    g_hash_table_destroy (manager->gactions);
    g_object_unref (manager->win_actions);
    g_list_free_full (manager->accels, g_free);
    if (manager->sync_idle)
        g_source_remove (manager->sync_idle);
    if (manager->pending_action_sync)
    {
        g_slist_free_full (manager->pending_action_sync, g_object_unref);
        manager->pending_action_sync = NULL;
    }
    while (manager->shortcut_tuples)
    {
        ShortcutTuple *tuple = manager->shortcut_tuples->data;
        if (tuple->shortcut_model)
            g_object_unref (tuple->shortcut_model);
        g_free (tuple);
        manager->shortcut_tuples =
            g_slist_delete_link (manager->shortcut_tuples,
                                 manager->shortcut_tuples);
    }
    G_OBJECT_CLASS (gtk_ui_manager_parent_class)->finalize (object);
}

static void
gtk_ui_manager_class_init (GtkUIManagerClass *klass)
{
    GObjectClass *gobject_class = G_OBJECT_CLASS (klass);
    gobject_class->finalize = gtk_ui_manager_finalize;

    ui_manager_signals[SIGNAL_CONNECT_PROXY] =
        g_signal_new ("connect_proxy",
                      GTK_TYPE_UI_MANAGER, G_SIGNAL_RUN_LAST,
                      0, NULL, NULL,
                      g_cclosure_marshal_generic,
                      G_TYPE_NONE, 2, G_TYPE_POINTER, G_TYPE_POINTER);
    ui_manager_signals[SIGNAL_DISCONNECT_PROXY] =
        g_signal_new ("disconnect_proxy",
                      GTK_TYPE_UI_MANAGER, G_SIGNAL_RUN_LAST,
                      0, NULL, NULL,
                      g_cclosure_marshal_generic,
                      G_TYPE_NONE, 2, G_TYPE_POINTER, G_TYPE_POINTER);
}

static void
gtk_ui_manager_init (GtkUIManager *manager)
{
    manager->root = ui_node_new (UI_NODE_ROOT, NULL, NULL, 0);
    manager->widgets = g_hash_table_new_full (g_str_hash, g_str_equal,
                                              g_free, NULL);
    manager->gactions = g_hash_table_new_full (g_str_hash, g_str_equal,
                                               g_free, (GDestroyNotify) g_object_unref);
    manager->win_actions = g_simple_action_group_new ();
}

GtkUIManager *
gtk_ui_manager_new (void)
{
    return g_object_new (GTK_TYPE_UI_MANAGER, NULL);
}

/* Rebuild all cached widgets in place. */
static void
ui_manager_rebuild_widget (GtkUIManager *manager, const gchar *path, GtkWidget *widget, UiNode *node)
{
    if (!widget || !node)
        return;
    if (node->type == UI_NODE_MENUBAR)
    {
        GMenu *bar = g_menu_new ();
        gmenu_fill (manager, bar, node);
        gtk_popover_menu_bar_set_menu_model (GTK_POPOVER_MENU_BAR (widget),
                                             G_MENU_MODEL (bar));
        g_object_unref (bar);
    }
    else if (node->type == UI_NODE_TOOLBAR)
    {
        GtkWidget *child;
        child = gtk_widget_get_first_child (widget);
        while (child != NULL)
        {
            GtkWidget *next = gtk_widget_get_next_sibling (child);
            /* Only remove widgets this builder created; foreign children
             * (e.g. the navigation spinner) must be preserved. */
            if (g_object_get_data (G_OBJECT (child), "caja-ui-managed"))
            {
                toolbar_forget_child (child);
                gtk_widget_unparent (child);
            }
            child = next;
        }
        /* rebuild children */
        {
            GList *nl;
            for (nl = node->children; nl; nl = nl->next)
            {
                UiNode *child = nl->data;
                if (child->type == UI_NODE_TOOLITEM)
                    toolbar_add_toolitem (manager, widget, child);
                else if (child->type == UI_NODE_SEPARATOR)
                {
                    GtkWidget *sep = gtk_separator_new (GTK_ORIENTATION_VERTICAL);
                    toolbar_mark_managed (sep, NULL);
                    gtk_box_append (GTK_BOX (widget), sep);
                }
                else if (child->type == UI_NODE_PLACEHOLDER)
                {
                    GList *l2;
                    for (l2 = child->children; l2; l2 = l2->next)
                    {
                        UiNode *gc = l2->data;
                        if (gc->type == UI_NODE_TOOLITEM)
                            toolbar_add_toolitem (manager, widget, gc);
                        else if (gc->type == UI_NODE_SEPARATOR)
                        {
                            GtkWidget *sep = gtk_separator_new (GTK_ORIENTATION_VERTICAL);
                            toolbar_mark_managed (sep, NULL);
                            gtk_box_append (GTK_BOX (widget), sep);
                        }
                    }
                }
            }
        }
    }
    else if (node->type == UI_NODE_POPUP)
    {
        GMenu *menu = g_menu_new ();
        gmenu_fill (manager, menu, node);
        gtk_popover_menu_set_menu_model (GTK_POPOVER_MENU (widget),
                                         G_MENU_MODEL (menu));
        g_object_unref (menu);
    }
    (void) path;
}

static void
ui_manager_rebuild (GtkUIManager *manager)
{
    GHashTableIter iter;
    gpointer key, value;

    if (!manager->dirty)
        return;
    manager->dirty = FALSE;
    g_hash_table_iter_init (&iter, manager->widgets);
    while (g_hash_table_iter_next (&iter, &key, &value))
    {
        UiNode *node = ui_node_resolve (manager->root, key);
        ui_manager_rebuild_widget (manager, key, value, node);
    }
}

void
gtk_ui_manager_ensure_update (GtkUIManager *manager)
{
    g_return_if_fail (GTK_IS_UI_MANAGER (manager));
    ui_manager_rebuild (manager);
}

/* Insert node into tree at path; returns node or NULL. */
static UiNode *
ui_manager_insert_node (GtkUIManager *manager, guint merge_id,
                        const gchar *path, const gchar *name,
                        const gchar *action, GtkUIManagerItemType type,
                        gboolean top)
{
    UiNode *parent, *node;
    UiNodeType ntype;

    parent = ui_node_resolve (manager->root, path);
    if (!parent)
    {
        g_warning ("GtkUIManager: could not find path '%s'", path);
        return NULL;
    }

    switch (type)
    {
    case GTK_UI_MANAGER_MENU:
        ntype = UI_NODE_MENU;
        break;
    case GTK_UI_MANAGER_TOOLBAR:
        ntype = UI_NODE_TOOLITEM;
        break;
    case GTK_UI_MANAGER_POPUP:
        ntype = UI_NODE_POPUP;
        break;
    case GTK_UI_MANAGER_MENUITEM:
    default:
        ntype = UI_NODE_MENUITEM;
        break;
    }

    node = ui_node_new (ntype, name, action, merge_id);
    if (top)
    {
        node->parent = parent;
        parent->children = g_list_prepend (parent->children, node);
    }
    else
        ui_node_append (parent, node);
    manager->dirty = TRUE;
    return node;
}

guint
gtk_ui_manager_add_ui (GtkUIManager *manager, guint merge_id,
                       const gchar *path, const gchar *name,
                       const gchar *action, GtkUIManagerItemType type,
                       gboolean top)
{
    g_return_val_if_fail (GTK_IS_UI_MANAGER (manager), 0);
    ui_manager_insert_node (manager, merge_id, path, name, action, type, top);
    ui_manager_rebuild (manager);
    return merge_id;
}

guint
gtk_ui_manager_new_merge_id (GtkUIManager *manager)
{
    g_return_val_if_fail (GTK_IS_UI_MANAGER (manager), 0);
    return ++manager->merge_id_counter;
}

static void
ui_parse_fragment (GtkUIManager *manager, const gchar *xml,
                   GtkActionGroup *action_group, guint merge_id)
{
    xmlDoc *doc;
    xmlNode *root, *child;

    doc = xmlReadMemory (xml, strlen (xml), "ui", NULL, XML_PARSE_NONET);
    if (!doc)
        return;
    root = xmlDocGetRootElement (doc);
    if (!root)
    {
        xmlFreeDoc (doc);
        return;
    }

    for (child = root->children; child; child = child->next)
    {
        UiNode *node, *existing;
        UiNodeType type;

        if (child->type != XML_ELEMENT_NODE)
            continue;
        if (!strcmp ((const gchar *) child->name, "accelerator"))
            continue;

        type = ui_node_type_from_tag ((const gchar *) child->name);
        if (type == UI_NODE_ROOT)
            continue;

        node = ui_parse_node (child, merge_id);
        if (!node)
            continue;

        /* merge into existing top-level node by path name */
        existing = ui_node_find_child (manager->root, ui_node_path_name (node));
        if (existing && (type == UI_NODE_MENUBAR || type == UI_NODE_TOOLBAR ||
                         type == UI_NODE_POPUP || type == UI_NODE_MENU))
        {
            ui_merge_children (existing, node);
            ui_node_free (node);
        }
        else
            ui_node_append (manager->root, node);
    }
    xmlFreeDoc (doc);
    manager->dirty = TRUE;
}

guint
gtk_ui_manager_add_ui_from_string (GtkUIManager *manager,
                                   const gchar *ui_description,
                                   gint length,
                                   GtkActionGroup *action_group,
                                   GError **error)
{
    gchar *copy;

    g_return_val_if_fail (GTK_IS_UI_MANAGER (manager), 0);
    if (length < 0)
        length = strlen (ui_description);
    copy = g_strndup (ui_description, length);
    if (action_group && action_group->manager == NULL)
        action_group->manager = manager;
    ui_parse_fragment (manager, copy, action_group, 0);
    g_free (copy);
    ui_manager_rebuild (manager);
    return 0;
}

void
gtk_ui_manager_insert_action_group (GtkUIManager *manager,
                                    GtkActionGroup *action_group,
                                    gint pos)
{
    GList *l;

    g_return_if_fail (GTK_IS_UI_MANAGER (manager));
    g_return_if_fail (GTK_IS_ACTION_GROUP (action_group));

    if (g_list_find (manager->groups, action_group))
        return;
    if (pos < 0 || pos > (gint) g_list_length (manager->groups))
        manager->groups = g_list_append (manager->groups, action_group);
    else
    {
        GList *at = g_list_nth (manager->groups, pos);
        manager->groups = g_list_insert_before (manager->groups, at, action_group);
        if (!at)
            manager->groups = g_list_append (manager->groups, action_group);
    }
    g_object_ref (action_group);
    action_group->manager = manager;

    /* register all existing actions */
    for (l = action_group->actions; l; l = l->next)
    {
        GtkAction *action = l->data;
        action->group = action_group;
        ui_manager_register_action (manager, action);
    }
    ui_manager_refresh_shortcuts (manager);
    manager->dirty = TRUE;
}

void
gtk_ui_manager_remove_action_group (GtkUIManager *manager,
                                    GtkActionGroup *action_group)
{
    if (action_group == NULL)
        return;
    GList *l;

    g_return_if_fail (GTK_IS_UI_MANAGER (manager));
    g_return_if_fail (GTK_IS_ACTION_GROUP (action_group));

    /* Only drop the manager's ref if the group is actually inserted;
     * callers may pass groups belonging to a different (already torn
     * down) UI manager, and an unconditional unref would free a group
     * the caller still owns. */
    if (!g_list_find (manager->groups, action_group))
        return;
    for (l = action_group->actions; l; l = l->next)
        ui_manager_unregister_action (manager, l->data);
    manager->groups = g_list_remove (manager->groups, action_group);
    action_group->manager = NULL;
    /* Rebuild window shortcuts before the group (and its actions) is
     * potentially freed, so no shortcut keeps a dangling action. */
    ui_manager_refresh_shortcuts (manager);
    g_object_unref (action_group);
    manager->dirty = TRUE;
}

static gboolean
ui_node_remove_merge_id (UiNode *node, guint merge_id)
{
    GList *l = node->children;
    gboolean changed = FALSE;

    while (l)
    {
        UiNode *child = l->data;
        GList *next = l->next;
        if (child->merge_id == merge_id)
        {
            ui_node_remove (node, child);
            changed = TRUE;
        }
        else
        {
            if (ui_node_remove_merge_id (child, merge_id))
                changed = TRUE;
        }
        l = next;
    }
    return changed;
}

void
gtk_ui_manager_remove_ui (GtkUIManager *manager, guint merge_id)
{
    g_return_if_fail (GTK_IS_UI_MANAGER (manager));
    if (ui_node_remove_merge_id (manager->root, merge_id))
    {
        /* also drop cached widgets so they rebuild fresh */
        g_hash_table_remove_all (manager->widgets);
        manager->dirty = TRUE;
        ui_manager_rebuild (manager);
    }
}

/* Cached get_widget() results are raw widget pointers; drop them from
 * the hash when the widget is finalized so a later lookup cannot hand
 * back a dangling pointer. */
typedef struct
{
    GtkUIManager *manager;  /* weak */
    gchar        *path;
} UiManagerCachedWidget;

static void
ui_manager_cached_widget_destroyed (gpointer data, GObject *dead)
{
    UiManagerCachedWidget *cached = data;

    (void) dead;
    if (cached->manager)
        g_hash_table_remove (cached->manager->widgets, cached->path);
    g_free (cached->path);
    g_free (cached);
}

GtkWidget *
gtk_ui_manager_get_widget (GtkUIManager *manager, const gchar *path)
{
    GtkWidget *widget;
    UiNode *node;

    g_return_val_if_fail (GTK_IS_UI_MANAGER (manager), NULL);
    g_return_val_if_fail (path != NULL, NULL);

    ui_manager_rebuild (manager);

    widget = g_hash_table_lookup (manager->widgets, path);
    if (widget)
        return widget;

    node = ui_node_resolve (manager->root, path);
    if (!node)
        return NULL;

    widget = build_widget_for_node (manager, node);
    if (widget)
    {
        UiManagerCachedWidget *cached = g_new (UiManagerCachedWidget, 1);

        cached->manager = manager;
        /* The hash owns its key copy; cached->path is a second
         * allocation so remove_all() cannot free it out from under
         * the weak notify. */
        cached->path = g_strdup (path);
        g_hash_table_insert (manager->widgets, g_strdup (path), widget);
        g_object_add_weak_pointer (G_OBJECT (manager),
                                   (gpointer *) &cached->manager);
        g_object_weak_ref (G_OBJECT (widget),
                           ui_manager_cached_widget_destroyed, cached);
    }
    return widget;
}

const GList *
gtk_ui_manager_get_action_groups (GtkUIManager *manager)
{
    g_return_val_if_fail (GTK_IS_UI_MANAGER (manager), NULL);
    return manager->groups;
}

gpointer
gtk_ui_manager_get_accel_group (GtkUIManager *manager)
{
    return manager;
}

static gboolean
shortcut_func (GtkWidget *widget, GVariant *args, gpointer user_data)
{
    (void) widget;
    (void) args;
    gtk_action_activate (user_data);
    return TRUE;
}

static GtkShortcut *
shortcut_for_action (GtkAction *action, const gchar *accel)
{
    GtkShortcutTrigger *trigger;
    GtkShortcutAction *shortcut_action;

    trigger = gtk_shortcut_trigger_parse_string (accel);
    if (!trigger)
    {
        if (g_getenv ("CAJA_DEBUG_SHORTCUTS"))
            g_printerr ("shortcut_for_action: parse failed for '%s'\n", accel);
        return NULL;
    }

    shortcut_action = gtk_callback_action_new (shortcut_func, action, NULL);
    if (g_getenv ("CAJA_DEBUG_SHORTCUTS"))
    {
        char *ts = gtk_shortcut_trigger_to_string (trigger);
        g_printerr ("shortcut_for_action: '%s' -> '%s'\n", accel, ts);
        g_free (ts);
    }
    return gtk_shortcut_new (trigger, shortcut_action);
}

/* Rebuild every registered window's shortcut model from the current
 * action groups.  Called whenever groups or action accelerators change;
 * gtk_window_add_accel_group() runs before any group is inserted, so a
 * one-shot snapshot would leave all accelerators dead. */
static void
ui_manager_refresh_shortcuts (GtkUIManager *manager)
{
    GSList *l;
    GSList *dead = NULL;

    for (l = manager->shortcut_tuples; l; l = l->next)
    {
        ShortcutTuple *tuple = l->data;
        GList *groups;

        if (tuple->window == NULL || tuple->controller == NULL ||
            tuple->shortcut_model == NULL)
        {
            dead = g_slist_append (dead, l);
            continue;
        }

        g_list_store_remove_all (G_LIST_STORE (tuple->shortcut_model));

        for (groups = manager->groups; groups; groups = groups->next)
        {
            GtkActionGroup *group = groups->data;
            GList *al;

            for (al = group->actions; al; al = al->next)
            {
                GtkAction *action = al->data;
                g_autofree gchar *resolved_accel = action_effective_accel (action);
                GtkShortcut *shortcut;

                if (!resolved_accel || !resolved_accel[0])
                    continue;
                shortcut = shortcut_for_action (action, resolved_accel);
                if (!shortcut)
                    continue;
                g_list_store_append (G_LIST_STORE (tuple->shortcut_model),
                                     shortcut);
                g_object_unref (shortcut);
            }
        }
    }

    while (dead)
    {
        GSList *n = dead->next;
        ShortcutTuple *tuple = dead->data;

        if (tuple->shortcut_model)
            g_object_unref (tuple->shortcut_model);
        g_free (tuple);
        manager->shortcut_tuples = g_slist_remove (manager->shortcut_tuples,
                                                   tuple);
        dead = n;
    }
}

/* ------------------------------------------------------------------ */
/* Accelerators                                                         */
/* ------------------------------------------------------------------ */

/* GtkAccelMap emulation: GTK3 kept a global map of "<Window>/action"
 * paths to key bindings.  Ported code still calls
 * gtk_accel_map_add_entry()/change_entry()/lookup() (e.g. caja-window's
 * view switcher); resolve those bindings to GtkShortcutTriggers when
 * rebuilding window shortcut models.  Persistence (save/load) and the
 * GtkAccelMap object API remain stubs in caja-gtk4-compat.h. */

typedef struct
{
    guint           accel_key;
    GdkModifierType accel_mods;
} AccelMapEntry;

static GHashTable *caja_accel_map;

static GHashTable *
accel_map_table (void)
{
    if (caja_accel_map == NULL)
        caja_accel_map = g_hash_table_new_full (g_str_hash, g_str_equal,
                                                g_free, g_free);
    return caja_accel_map;
}

void
gtk_accel_map_add_entry (const gchar    *accel_path,
                         guint           accel_key,
                         GdkModifierType accel_mods)
{
    AccelMapEntry *entry;

    g_return_if_fail (accel_path != NULL);
    if (accel_key == GDK_KEY_VoidSymbol)
        return;
    entry = g_new (AccelMapEntry, 1);
    entry->accel_key = accel_key;
    entry->accel_mods = accel_mods;
    g_hash_table_insert (accel_map_table (), g_strdup (accel_path), entry);
}

gboolean
gtk_accel_map_change_entry (const gchar    *accel_path,
                            guint           accel_key,
                            GdkModifierType accel_mods,
                            gboolean        replace)
{
    if (accel_path == NULL)
        return FALSE;
    if (g_hash_table_contains (accel_map_table (), accel_path) && !replace)
        return FALSE;
    gtk_accel_map_add_entry (accel_path, accel_key, accel_mods);
    return TRUE;
}

guint
gtk_accel_map_lookup (const gchar *accel_path)
{
    AccelMapEntry *entry;

    if (accel_path == NULL)
        return 0;
    entry = g_hash_table_lookup (accel_map_table (), accel_path);
    return entry ? entry->accel_key : 0;
}

/* Convert a GTK3 (keyval, GdkModifierType) pair into a GTK4
 * GtkShortcutTrigger string ("<Control><Shift>1" style). */
static gchar *
accel_entry_to_trigger (guint accel_key, GdkModifierType accel_mods)
{
    const gchar *key_name;
    GString *trigger;

    accel_mods &= GDK_CONTROL_MASK | GDK_SHIFT_MASK | GDK_ALT_MASK |
                  GDK_SUPER_MASK | GDK_META_MASK | GDK_HYPER_MASK;
    if (accel_key == GDK_KEY_VoidSymbol)
        return NULL;
    key_name = gdk_keyval_name (accel_key);
    if (key_name == NULL)
        return NULL;

    trigger = g_string_new ("");
    if (accel_mods & GDK_CONTROL_MASK) g_string_append (trigger, "<Control>");
    if (accel_mods & GDK_SHIFT_MASK)   g_string_append (trigger, "<Shift>");
    if (accel_mods & GDK_ALT_MASK)     g_string_append (trigger, "<Alt>");
    if (accel_mods & GDK_SUPER_MASK)   g_string_append (trigger, "<Super>");
    if (accel_mods & GDK_META_MASK)    g_string_append (trigger, "<Meta>");
    if (accel_mods & GDK_HYPER_MASK)   g_string_append (trigger, "<Hyper>");
    g_string_append (trigger, key_name);
    return g_string_free (trigger, FALSE);
}

/* The effective shortcut string for an action: its explicit accel, or
 * the binding registered under its accel-map path. */
static gchar *
action_effective_accel (GtkAction *action)
{
    AccelMapEntry *entry;

    if (action->accel && action->accel[0])
        return g_strdup (action->accel);
    if (action->accel_path == NULL)
        return NULL;
    entry = g_hash_table_lookup (accel_map_table (), action->accel_path);
    if (entry == NULL)
        return NULL;
    return accel_entry_to_trigger (entry->accel_key, entry->accel_mods);
}

void
gtk_window_add_accel_group (GtkWindow *window, gpointer accel_group)
{
    GtkUIManager *manager = accel_group;
    ShortcutTuple *tuple;

    if (!GTK_IS_WINDOW (window) || !GTK_IS_UI_MANAGER (manager))
        return;

    tuple = g_new0 (ShortcutTuple, 1);
    tuple->window = window;
    tuple->shortcut_model = g_list_store_new (GTK_TYPE_SHORTCUT);
    g_object_ref_sink (tuple->shortcut_model);
    tuple->controller = GTK_SHORTCUT_CONTROLLER (
        gtk_shortcut_controller_new_for_model (
            G_LIST_MODEL (tuple->shortcut_model)));
    gtk_widget_add_controller (GTK_WIDGET (window),
                               GTK_EVENT_CONTROLLER (tuple->controller));

    /* Weak pointers keep the tuple valid if the window is destroyed
     * before the UI manager. */
    g_object_add_weak_pointer (G_OBJECT (window), (gpointer *) &tuple->window);
    g_object_add_weak_pointer (G_OBJECT (tuple->controller),
                               (gpointer *) &tuple->controller);
    g_object_add_weak_pointer (G_OBJECT (tuple->shortcut_model),
                               (gpointer *) &tuple->shortcut_model);
    manager->shortcut_tuples =
        g_slist_prepend (manager->shortcut_tuples, tuple);

    ui_manager_refresh_shortcuts (manager);
}
