#include "config.h"

#include "panel-window-menu-bar.h"

#include <string.h>

#include <glib/gi18n.h>

#include <gtk/gtk.h>

#include <libpanel-util/panel-error.h>

#define WINDOW_MENU_BAR_PRIVATE(obj) \
    G_TYPE_INSTANCE_GET_PRIVATE ((obj), PANEL_TYPE_WINDOW_MENU_BAR, WindowMenuBarPrivate)

#define WINDOW_MENU_BAR_GET_PRIVATE(obj) \
    (WINDOW_MENU_BAR_PRIVATE (obj))

struct _WindowMenuBarPrivate {
    GtkWidget *box;
    GList *items;
    gchar *window_title;
    gboolean is_top_level;
    GtkEventController *key_controller;
    gint current_focused_item_index;
    GtkWidget *popup_menu;
    GdkEventButton *last_event;
};

enum {
    WINDOW_MENU_BAR_ITEM_ACTIVATE,
    WINDOW_MENU_BAR_ITEM_SECONDARY_ACTIVATE,
    WINDOW_MENU_BAR_TOGGLED,
    WINDOW_MENU_BAR_LAST_SIGNAL
};

G_DEFINE_TYPE_WITH_PRIVATE(WindowMenuBar, window_menu_bar, GTK_TYPE_BOX)

static guint window_menu_bar_signals[WINDOW_MENU_BAR_LAST_SIGNAL] = {0};

/* Part 3: class initialization */

static void
window_menu_bar_class_init (WindowMenuBarClass *klass)
{
    GObjectClass *gobject_class = G_OBJECT_CLASS (klass);
    GtkWidgetClass *widget_class = GTK_WIDGET_CLASS (klass);

    /* Install properties */
    g_object_class_install_property (gobject_class, 
        1, 
        g_param_string_new ("title", "Window title", "The window title displayed in the menu bar"));

    /* Connect signals */
    window_menu_bar_signals[WINDOW_MENU_BAR_ITEM_ACTIVATE] =
        g_signal_new ("item-activate",
                      G_OBJECT_TYPE (klass),
                      G_SIGNAL_RUN_LAST,
                      G_STRUCT_OFFSET (WindowMenuBarClass, item_activate),
                      NULL, NULL,
                      g_cclosure_marshal_VOID__OBJ_INT,
                      G_TYPE_NONE, 1, G_TYPE_INT);

    window_menu_bar_signals[WINDOW_MENU_BAR_ITEM_SECONDARY_ACTIVATE] =
        g_signal_new ("item-secondary-activate",
                      G_OBJECT_TYPE (klass),
                      G_SIGNAL_RUN_LAST,
                      G_STRUCT_OFFSET (WindowMenuBarClass, item_secondary_activate),
                      NULL, NULL,
                      g_cclosure_marshal_VOID__DBL_DBL,
                      G_TYPE_NONE, 2, G_TYPE_DOUBLE, G_TYPE_DOUBLE);

    window_menu_bar_signals[WINDOW_MENU_BAR_TOGGLED] =
        g_signal_new ("toggled",
                      G_OBJECT_TYPE (klass),
                      G_SIGNAL_RUN_LAST,
                      G_STRUCT_OFFSET (WindowMenuBarClass, toggled),
                      NULL, NULL,
                      g_cclosure_marshal_VOID__BOOL,
                      G_TYPE_NONE, 1, G_TYPE_BOOLEAN);

    widget_class->destroy = NULL; /* Will be set in finalize */
}

/* Part 4: initialization */

static void
window_menu_bar_init (WindowMenuBar *self)
{
    WindowMenuBarPrivate *priv = self->priv;

    /* Initialize private data */
    priv->box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_box_set_homogeneous (GTK_BOX (priv->box), FALSE);
    gtk_widget_set_size_request (priv->box, -1, -1);

    /* Set up the box as the main widget */
    gtk_widget_set_child (GTK_WIDGET (self), priv->box);
    gtk_widget_set_visible (priv->box, TRUE);

    /* Initialize items list */
    priv->items = NULL;

    /* Initialize window title */
    priv->window_title = g_strdup ("");

    /* Initialize keyboard navigation */
    priv->key_controller = NULL;
    priv->current_focused_item_index = -1;

    /* Initialize popup */
    priv->popup_menu = NULL;
    priv->last_event = NULL;
}

/* Part 5: finalize */

static void
window_menu_bar_finalize (GObject *object)
{
    WindowMenuBar *self = WINDOW_MENU_BAR (object);
    WindowMenuBarPrivate *priv = self->priv;

    /* Clean up the popup menu */
    if (priv->popup_menu != NULL) {
        gtk_widget_destroy (priv->popup_menu);
        priv->popup_menu = NULL;
    }

    /* Clean up the items list */
    if (priv->items != NULL) {
        g_list_free_full (priv->items, (GDestroyNotify) g_free);
        priv->items = NULL;
    }

    /* Clean up the window title */
    if (priv->window_title != NULL) {
        g_free (priv->window_title);
        priv->window_title = NULL;
    }

    /* Clean up the key controller */
    if (priv->key_controller != NULL) {
        g_object_unref (priv->key_controller);
        priv->key_controller = NULL;
    }

    G_OBJECT_CLASS (window_menu_bar_parent_class)->finalize (object);
}

/* Part 6: public API - window_menu_bar_new */

GtkWidget *
window_menu_bar_new (void)
{
    GtkWidget *menubar;

    g_return_val_if_fail (gtk_type_is_a (gtk_widget_get_type (), GTK_TYPE_BOX), NULL);

    menubar = g_object_new (PANEL_TYPE_WINDOW_MENU_BAR, NULL);

    if (menubar == NULL)
        return NULL;

    /* Set up the box properties */
    gtk_widget_set_name (menubar, "window-menu-bar");
    gtk_widget_set_hexpand (menubar, TRUE);
    gtk_widget_set_visible (menubar, TRUE);

    return menubar;
}

/* Part 7: public API - window_menu_bar_append */

gboolean
window_menu_bar_append (GtkWidget *menubar, const gchar *label)
{
    g_return_val_if_fail (menubar != NULL, FALSE);
    g_return_val_if_fail (PANEL_IS_WINDOW_MENU_BAR (menubar), FALSE);
    g_return_val_if_fail (label != NULL, FALSE);

    WindowMenuBar *self = PANEL_WINDOW_MENU_BAR (menubar);
    GtkWidget *menu_item = gtk_menu_item_new_with_mnemonic (label);

    if (menu_item == NULL)
        return FALSE;

    gtk_box_append (GTK_BOX (self->priv->box), menu_item);
    gtk_widget_set_visible (menu_item, TRUE);

    return TRUE;
}

/* Part 8: public API - window_menu_bar_popup */

void
window_menu_bar_popup (GtkWidget *menubar, gdouble x, gdouble y)
{
    g_return_if_fail (menubar != NULL);
    g_return_if_fail (PANEL_IS_WINDOW_MENU_BAR (menubar));

    WindowMenuBar *self = PANEL_WINDOW_MENU_BAR (menubar);

    /* If there's already a popup, pop it down first */
    if (self->priv->popup_menu != NULL) {
        window_menu_bar_popdown (menubar);
    }

    /* Create a popover menu if needed */
    if (self->priv->popup_menu == NULL) {
        self->priv->popup_menu = gtk_popover_new (NULL);
        gtk_widget_set_visible (self->priv->popup_menu, TRUE);
    }

    /* Position the popover */
    gtk_popover_set_pointing_to (GTK_POPOVER (self->priv->popup_menu), NULL);
    gtk_popover_set_position (GTK_POPOVER (self->priv->popup_menu), GTK_POS_BOTTOM);
    gtk_widget_set_visible (self->priv->popup_menu, TRUE);
}

/* Part 9: public API - window_menu_bar_popdown */

void
window_menu_bar_popdown (GtkWidget *menubar)
{
    g_return_if_fail (menubar != NULL);
    g_return_if_fail (PANEL_IS_WINDOW_MENU_BAR (menubar));

    WindowMenuBar *self = PANEL_WINDOW_MENU_BAR (menubar);

    if (self->priv->popup_menu != NULL) {
        gtk_widget_set_visible (self->priv->popup_menu, FALSE);
        self->priv->popup_menu = NULL;
    }
}

/* Part 10: public API - window_menu_bar_set_title */

void
window_menu_bar_set_title (GtkWidget *menubar, const char *title)
{
    g_return_if_fail (menubar != NULL);
    g_return_if_fail (PANEL_IS_WINDOW_MENU_BAR (menubar));

    WindowMenuBar *self = PANEL_WINDOW_MENU_BAR (menubar);

    if (self->priv->window_title)
        g_free (self->priv->window_title);

    self->priv->window_title = g_strdup (title ? title : "");

    /* Update the first menu item with the title, or add a title item */
    GList *children = gtk_widget_get_children (GTK_WIDGET (menubar));
    if (children != NULL && children->data != NULL) {
        GtkWidget *first_item = GTK_WIDGET (children->data);
        if (GTK_IS_MENU_ITEM (first_item)) {
            gtk_menu_item_set_label (GTK_MENU_ITEM (first_item), title ? title : "");
        }
    }
    g_list_free (children);
}

/* Part 11: public API - window_menu_bar_get_title */

const char *
window_menu_bar_get_title (GtkWidget *menubar)
{
    g_return_val_if_fail (menubar != NULL, NULL);
    g_return_val_if_fail (PANEL_IS_WINDOW_MENU_BAR (menubar), NULL);

    WindowMenuBar *self = PANEL_WINDOW_MENU_BAR (menubar);

    return self->priv->window_title;
}

/* Part 12: public API - window_menu_bar_popup_at_widget */

void
window_menu_bar_popup_at_widget (GtkWidget *menubar, GtkWidget *widget)
{
    g_return_if_fail (menubar != NULL);
    g_return_if_fail (PANEL_IS_WINDOW_MENU_BAR (menubar));
    g_return_if_fail (widget != NULL);

    WindowMenuBar *self = PANEL_WINDOW_MENU_BAR (menubar);

    /* If there's already a popup, pop it down first */
    if (self->priv->popup_menu != NULL) {
        window_menu_bar_popdown (menubar);
    }

    /* Create a popover menu if needed */
    if (self->priv->popup_menu == NULL) {
        self->priv->popup_menu = gtk_popover_new (widget);
        gtk_widget_set_visible (self->priv->popup_menu, TRUE);
    }

    /* Attach the popover to the widget */
    gtk_popover_set_transient_for (GTK_POPOVER (self->priv->popup_menu), gtk_widget_get_toplevel (widget));
    gtk_popover_set_pointing_to (GTK_POPOVER (self->priv->popup_menu), widget);
    gtk_popover_set_position (GTK_POPOVER (self->priv->popup_menu), GTK_POS_BOTTOM);
    gtk_widget_set_visible (self->priv->popup_menu, TRUE);
}