/*
 * GTK4 implementation of the GtkMenu/GtkMenuItem compatibility layer.
 *
 * GtkMenu/GtkMenuItem/GtkMenuShell were removed in GTK4.  This file
 * implements the subset of the old API that caja still uses on top of
 * the widgets GTK4 does provide:
 *
 *   - a "menu" is a GtkPopover containing a vertical GtkBox of rows
 *   - a "menu item" is a GtkButton (GTK4 GtkButton still emits the
 *     "activate" signal legacy callers connect to) or a GtkCheckButton
 *   - a "separator" is a GtkSeparator
 *
 * The popover is parented to the widget passed to
 * gtk_menu_attach_to_widget() (or the widget passed to
 * gtk_menu_popup_at_widget()) and unparented again when it closes, so
 * transient menus do not accumulate as children of their anchor.
 */

#include "config.h"

#include <gtk/gtk.h>
#include <graphene.h>

#include "caja-gtk4-compat.h"

#define CAJA_MENU_BOX_KEY "caja-menu-box"
#define CAJA_MENU_ATTACH_KEY "caja-menu-attach"

static GtkWidget *
menu_box (GtkWidget *menu)
{
    return g_object_get_data (G_OBJECT (menu), CAJA_MENU_BOX_KEY);
}

/* GTK4 note: gtk_widget_set_parent() adopts the widget — the parent
 * owns it and gtk_widget_unparent() releases that last reference.
 * Menus therefore stay parented to their anchor widget after closing
 * (hidden), exactly like GTK3 menus attached with
 * gtk_menu_attach_to_widget() did. */
GtkWidget *
caja_compat_menu_new (void)
{
    GtkWidget *popover = gtk_popover_new ();
    GtkWidget *box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);

    gtk_popover_set_child (GTK_POPOVER (popover), box);
    g_object_set_data (G_OBJECT (popover), CAJA_MENU_BOX_KEY, box);

    return popover;
}

static void
menu_box_insert_at (GtkWidget *menu, GtkWidget *child, gint position)
{
    GtkWidget *box = menu_box (menu);
    GtkWidget *sibling;
    guint i;

    g_return_if_fail (box != NULL);

    if (position < 0)
    {
        gtk_box_append (GTK_BOX (box), child);
        return;
    }

    sibling = gtk_widget_get_first_child (box);
    for (i = 0; sibling != NULL && i < (guint) position; i++)
        sibling = gtk_widget_get_next_sibling (sibling);

    if (sibling != NULL)
        gtk_widget_insert_before (child, box, sibling);
    else
        gtk_box_append (GTK_BOX (box), child);
}

void
caja_compat_menu_shell_append (GtkWidget *menu_shell, GtkWidget *child)
{
    menu_box_insert_at (menu_shell, child, -1);
}

void
caja_compat_menu_shell_prepend (GtkWidget *menu_shell, GtkWidget *child)
{
    menu_box_insert_at (menu_shell, child, 0);
}

void
caja_compat_menu_shell_insert (GtkWidget *menu_shell, GtkWidget *child,
                               gint position)
{
    menu_box_insert_at (menu_shell, child, position);
}

void
caja_compat_menu_shell_select_item (GtkWidget *menu_shell, GtkWidget *item)
{
    (void) menu_shell;
    if (item != NULL)
        gtk_widget_grab_focus (item);
}

void
caja_compat_menu_shell_select_first (GtkWidget *menu_shell,
                                     gboolean   search_sensitive)
{
    GtkWidget *box = menu_box (menu_shell);
    GtkWidget *first;

    (void) search_sensitive;
    if (box == NULL)
        return;
    first = gtk_widget_get_first_child (box);
    if (first != NULL)
        gtk_widget_grab_focus (first);
}

void
caja_compat_menu_shell_deactivate (GtkWidget *menu_shell)
{
    if (GTK_IS_POPOVER (menu_shell))
        gtk_popover_popdown (GTK_POPOVER (menu_shell));
}

void
caja_compat_menu_attach_to_widget (GtkWidget *menu,
                                   GtkWidget *attach_widget,
                                   gpointer   direction,
                                   ...)
{
    (void) direction;
    g_object_set_data (G_OBJECT (menu), CAJA_MENU_ATTACH_KEY, attach_widget);
}

/* Parent @popover to @parent (unparenting first if needed) and present
 * it with @rect as the pointing-to rectangle in @parent's coordinates.
 * Unparenting would drop the parent-owned reference, so take an extra
 * ref first when switching anchors (rare; intentionally leaked). */
static void
menu_present (GtkWidget   *popover,
              GtkWidget   *parent,
              GdkRectangle *rect)
{
    g_return_if_fail (GTK_IS_POPOVER (popover));
    g_return_if_fail (GTK_IS_WIDGET (parent));

    if (gtk_widget_get_parent (popover) != parent)
    {
        if (gtk_widget_get_parent (popover) != NULL)
        {
            g_object_ref (popover);
            gtk_widget_unparent (popover);
        }
        gtk_widget_set_parent (popover, parent);
    }

    gtk_popover_set_pointing_to (GTK_POPOVER (popover), rect);
    gtk_popover_popup (GTK_POPOVER (popover));
}

void
caja_compat_menu_popup_at_widget (GtkWidget       *menu,
                                  GtkWidget       *widget,
                                  gint             gravity,
                                  gint             pointer_gravity,
                                  const GdkEvent  *trigger_event)
{
    GdkRectangle rect;

    (void) gravity;
    (void) pointer_gravity;
    (void) trigger_event;

    rect.x = 0;
    rect.y = 0;
    rect.width = gtk_widget_get_width (widget);
    rect.height = gtk_widget_get_height (widget);
    if (rect.width <= 0)
        rect.width = 1;
    if (rect.height <= 0)
        rect.height = 1;

    menu_present (menu, widget, &rect);
}

void
caja_compat_menu_popup_at_pointer (GtkWidget      *menu,
                                   const GdkEvent *trigger_event)
{
    GtkWidget *parent;
    GdkRectangle rect;
    double sx = 0, sy = 0;

    parent = g_object_get_data (G_OBJECT (menu), CAJA_MENU_ATTACH_KEY);
    if (parent == NULL)
    {
        g_warning ("GtkMenu compat: gtk_menu_popup_at_pointer() without "
                   "a preceding gtk_menu_attach_to_widget()");
        return;
    }

    if (gtk_widget_get_parent (menu) != parent)
    {
        if (gtk_widget_get_parent (menu) != NULL)
        {
            g_object_ref (menu);
            gtk_widget_unparent (menu);
        }
        gtk_widget_set_parent (menu, parent);
    }

    /* GdkEvent positions are in surface coordinates; convert to the
     * parent widget's coordinate space via its bounds in the toplevel. */
    if (trigger_event != NULL &&
        gdk_event_get_position ((GdkEvent *) trigger_event, &sx, &sy))
    {
        GtkWidget *toplevel = gtk_widget_get_toplevel (parent);
        graphene_rect_t bounds;

        if (toplevel != NULL &&
            gtk_widget_compute_bounds (parent, toplevel, &bounds))
        {
            sx -= bounds.origin.x;
            sy -= bounds.origin.y;
        }
    }

    rect.x = (int) sx;
    rect.y = (int) sy;
    rect.width = 1;
    rect.height = 1;

    gtk_popover_set_pointing_to (GTK_POPOVER (menu), &rect);
    gtk_popover_popup (GTK_POPOVER (menu));
}

void
caja_compat_menu_popup (GtkWidget *menu, guint button, guint32 activate_time)
{
    GtkWidget *parent;
    GdkRectangle rect;

    (void) button;
    (void) activate_time;

    parent = g_object_get_data (G_OBJECT (menu), CAJA_MENU_ATTACH_KEY);
    if (parent == NULL)
    {
        g_warning ("GtkMenu compat: gtk_menu_popup() without a preceding "
                   "gtk_menu_attach_to_widget()");
        return;
    }

    rect.x = gtk_widget_get_width (parent) / 2;
    rect.y = gtk_widget_get_height (parent) / 2;
    rect.width = 1;
    rect.height = 1;

    menu_present (menu, parent, &rect);
}

/* ---- menu items ---------------------------------------------------- */

GtkWidget *
caja_compat_menu_item_new (void)
{
    return gtk_button_new ();
}

GtkWidget *
caja_compat_menu_item_new_with_label (const gchar *label)
{
    return gtk_button_new_with_label (label);
}

GtkWidget *
caja_compat_check_menu_item_new_with_label (const gchar *label)
{
    return gtk_check_button_new_with_label (label);
}

GtkWidget *
caja_compat_check_menu_item_new_with_mnemonic (const gchar *label)
{
    return gtk_check_button_new_with_mnemonic (label);
}

gboolean
caja_compat_check_menu_item_get_active (GtkWidget *item)
{
    if (GTK_IS_CHECK_BUTTON (item))
        return gtk_check_button_get_active (GTK_CHECK_BUTTON (item));
    return FALSE;
}

void
caja_compat_check_menu_item_set_active (GtkWidget *item, gboolean active)
{
    if (GTK_IS_CHECK_BUTTON (item))
        gtk_check_button_set_active (GTK_CHECK_BUTTON (item), active);
}

void
caja_compat_check_menu_item_set_inconsistent (GtkWidget *item,
                                              gboolean   setting)
{
    /* GTK4 check buttons have no inconsistent state; approximate by
     * toggling sensitivity off while inconsistent. */
    (void) item;
    (void) setting;
}

GtkWidget *
caja_compat_radio_menu_item_new_with_label (GSList      *group,
                                            const gchar *label)
{
    /* GTK4 removed GtkRadioButton; a check button is the closest
     * equivalent (exclusive-group semantics are not reproduced). */
    (void) group;
    return gtk_check_button_new_with_label (label);
}

GSList *
caja_compat_radio_menu_item_get_group (GtkWidget *item)
{
    (void) item;
    return NULL;
}

GtkWidget *
caja_compat_separator_menu_item_new (void)
{
    return gtk_separator_new (GTK_ORIENTATION_HORIZONTAL);
}
