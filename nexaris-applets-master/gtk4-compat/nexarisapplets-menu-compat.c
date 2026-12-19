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

#include "nexarisapplets-gtk4-compat.h"

#define NexarisAPPLETS_MENU_BOX_KEY "caja-menu-box"
#define NexarisAPPLETS_MENU_ATTACH_KEY "caja-menu-attach"

static GtkWidget *
menu_box (GtkWidget *menu)
{
    return g_object_get_data (G_OBJECT (menu), NexarisAPPLETS_MENU_BOX_KEY);
}

/* GTK4 note: gtk_widget_set_parent() adopts the widget — the parent
 * owns it and gtk_widget_unparent() releases that last reference.
 * Menus therefore stay parented to their anchor widget after closing
 * (hidden), exactly like GTK3 menus attached with
 * gtk_menu_attach_to_widget() did. */
GtkWidget *
nexarisapplets_compat_menu_new (void)
{
    GtkWidget *popover = gtk_popover_new ();
    GtkWidget *box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);

    gtk_popover_set_child (GTK_POPOVER (popover), box);
    g_object_set_data (G_OBJECT (popover), NexarisAPPLETS_MENU_BOX_KEY, box);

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
nexarisapplets_compat_menu_shell_append (GtkWidget *menu_shell, GtkWidget *child)
{
    menu_box_insert_at (menu_shell, child, -1);
}

void
nexarisapplets_compat_menu_shell_prepend (GtkWidget *menu_shell, GtkWidget *child)
{
    menu_box_insert_at (menu_shell, child, 0);
}

void
nexarisapplets_compat_menu_shell_insert (GtkWidget *menu_shell, GtkWidget *child,
                               gint position)
{
    menu_box_insert_at (menu_shell, child, position);
}

void
nexarisapplets_compat_menu_shell_select_item (GtkWidget *menu_shell, GtkWidget *item)
{
    (void) menu_shell;
    if (item != NULL)
        gtk_widget_grab_focus (item);
}

void
nexarisapplets_compat_menu_shell_select_first (GtkWidget *menu_shell,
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
nexarisapplets_compat_menu_shell_deactivate (GtkWidget *menu_shell)
{
    if (GTK_IS_POPOVER (menu_shell))
        gtk_popover_popdown (GTK_POPOVER (menu_shell));
}

void
nexarisapplets_compat_menu_attach_to_widget (GtkWidget *menu,
                                   GtkWidget *attach_widget,
                                   gpointer   direction,
                                   ...)
{
    (void) direction;
    g_object_set_data (G_OBJECT (menu), NexarisAPPLETS_MENU_ATTACH_KEY, attach_widget);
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
nexarisapplets_compat_menu_popup_at_widget (GtkWidget       *menu,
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
nexarisapplets_compat_menu_popup_at_pointer (GtkWidget      *menu,
                                   const GdkEvent *trigger_event)
{
    GtkWidget *parent;
    GdkRectangle rect;
    double sx = 0, sy = 0;

    parent = g_object_get_data (G_OBJECT (menu), NexarisAPPLETS_MENU_ATTACH_KEY);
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

    /* Compat events carry widget-relative coordinates already (they are
     * synthesized by the *_event shims in nexarisapplets-gtk4-compat.h, not real
     * GdkEvents), so gdk_event_get_position() must not be used on them. */
    if (trigger_event != NULL &&
        nexarisapplets_compat_event_get_xy (trigger_event, &sx, &sy))
    {
        /* sx/sy are already in the anchor widget's coordinate space. */
    }

    rect.x = (int) sx;
    rect.y = (int) sy;
    rect.width = 1;
    rect.height = 1;

    gtk_popover_set_pointing_to (GTK_POPOVER (menu), &rect);
    gtk_popover_popup (GTK_POPOVER (menu));
}

void
nexarisapplets_compat_menu_popup (GtkWidget *menu, guint button, guint32 activate_time)
{
    GtkWidget *parent;
    GdkRectangle rect;

    (void) button;
    (void) activate_time;

    parent = g_object_get_data (G_OBJECT (menu), NexarisAPPLETS_MENU_ATTACH_KEY);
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

/* GtkButton only listens to the primary button, so middle-click on a
 * menu item produced no "activate" at all in GTK4.  Restore the GTK3
 * behavior: record the press as the "current event" (so handlers that
 * call gtk_get_current_event(), e.g. open-in-new-tab checks, see the
 * real button/modifiers) and emit "activate" ourselves on middle
 * release. */
static guint caja_menu_activation_clear_idle = 0;

static gboolean
menu_item_clear_activation_idle (gpointer data)
{
    (void) data;
    caja_menu_activation_clear_idle = 0;
    nexarisapplets_compat_clear_activation_event ();
    return G_SOURCE_REMOVE;
}

static void
menu_item_track_button_pressed (GtkGestureClick *gesture,
                                guint            n_press,
                                double           x,
                                double           y,
                                gpointer         user_data)
{
    (void) n_press;
    (void) x;
    (void) y;
    (void) user_data;

    nexarisapplets_compat_set_activation_event (
        gtk_gesture_single_get_current_button (GTK_GESTURE_SINGLE (gesture)),
        gtk_event_controller_get_current_event_state
            (GTK_EVENT_CONTROLLER (gesture)));

    /* The activate emission happens on release, within the same event
     * dispatch; clearing on idle keeps the record valid for it while
     * ensuring later (e.g. keyboard) activations see no stale event. */
    if (caja_menu_activation_clear_idle == 0)
        caja_menu_activation_clear_idle =
            g_idle_add (menu_item_clear_activation_idle, NULL);
}

static void
menu_item_middle_click_released (GtkGestureClick *gesture,
                                 guint            n_press,
                                 double           x,
                                 double           y,
                                 gpointer         user_data)
{
    GtkWidget *item = user_data;

    (void) n_press;
    (void) x;
    (void) y;

    if (gtk_gesture_single_get_current_button (GTK_GESTURE_SINGLE (gesture)) != 2)
        return;

    /* Refresh the recorded event with release-time modifier state. */
    nexarisapplets_compat_set_activation_event (
        2,
        gtk_event_controller_get_current_event_state
            (GTK_EVENT_CONTROLLER (gesture)));
    g_signal_emit_by_name (item, "activate");
    nexarisapplets_compat_clear_activation_event ();
}

static void
menu_item_track_activation_buttons (GtkWidget *item)
{
    GtkGestureClick *track = GTK_GESTURE_CLICK (gtk_gesture_click_new ());
    GtkGestureClick *middle = GTK_GESTURE_CLICK (gtk_gesture_click_new ());

    /* Observe every button for the "current event" record; non-exclusive
     * so it cannot interfere with GtkButton's own primary-button
     * gesture. */
    gtk_gesture_single_set_button (GTK_GESTURE_SINGLE (track), 0);
    gtk_gesture_single_set_exclusive (GTK_GESTURE_SINGLE (track), FALSE);
    g_signal_connect (track, "pressed",
                      G_CALLBACK (menu_item_track_button_pressed), item);
    gtk_widget_add_controller (item, GTK_EVENT_CONTROLLER (track));

    /* Middle button only: GtkButton ignores it, so emit activate
     * ourselves on release. */
    gtk_gesture_single_set_button (GTK_GESTURE_SINGLE (middle), 2);
    gtk_gesture_single_set_exclusive (GTK_GESTURE_SINGLE (middle), FALSE);
    g_signal_connect (middle, "released",
                      G_CALLBACK (menu_item_middle_click_released), item);
    gtk_widget_add_controller (item, GTK_EVENT_CONTROLLER (middle));
}

GtkWidget *
nexarisapplets_compat_menu_item_new (void)
{
    GtkWidget *item = gtk_button_new ();
    menu_item_track_activation_buttons (item);
    return item;
}

GtkWidget *
nexarisapplets_compat_menu_item_new_with_label (const gchar *label)
{
    GtkWidget *item = gtk_button_new_with_label (label);
    menu_item_track_activation_buttons (item);
    return item;
}

GtkWidget *
nexarisapplets_compat_check_menu_item_new_with_label (const gchar *label)
{
    GtkWidget *item = gtk_check_button_new_with_label (label);
    menu_item_track_activation_buttons (item);
    return item;
}

GtkWidget *
nexarisapplets_compat_check_menu_item_new_with_mnemonic (const gchar *label)
{
    GtkWidget *item = gtk_check_button_new_with_mnemonic (label);
    menu_item_track_activation_buttons (item);
    return item;
}

gboolean
nexarisapplets_compat_check_menu_item_get_active (GtkWidget *item)
{
    if (GTK_IS_CHECK_BUTTON (item))
        return gtk_check_button_get_active (GTK_CHECK_BUTTON (item));
    return FALSE;
}

void
nexarisapplets_compat_check_menu_item_set_active (GtkWidget *item, gboolean active)
{
    if (GTK_IS_CHECK_BUTTON (item))
        gtk_check_button_set_active (GTK_CHECK_BUTTON (item), active);
}

void
nexarisapplets_compat_check_menu_item_set_inconsistent (GtkWidget *item,
                                              gboolean   setting)
{
    /* GTK4 check buttons have no inconsistent state; approxiNexaris by
     * toggling sensitivity off while inconsistent. */
    (void) item;
    (void) setting;
}

GtkWidget *
nexarisapplets_compat_radio_menu_item_new_with_label (GSList      *group,
                                            const gchar *label)
{
    GtkWidget *item;

    /* GTK4 removed GtkRadioButton; a check button is the closest
     * equivalent (exclusive-group semantics are not reproduced). */
    (void) group;
    item = gtk_check_button_new_with_label (label);
    menu_item_track_activation_buttons (item);
    return item;
}

GSList *
nexarisapplets_compat_radio_menu_item_get_group (GtkWidget *item)
{
    (void) item;
    return NULL;
}

GtkWidget *
nexarisapplets_compat_separator_menu_item_new (void)
{
    return gtk_separator_new (GTK_ORIENTATION_HORIZONTAL);
}
