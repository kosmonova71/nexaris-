/* -*- Mode: C; tab-width: 8; indent-tabs-mode: t; c-basic-offset: 8 -*- */
/*
 *  Copyright © 2002 Christophe Fergeau
 *  Copyright © 2003, 2004 Marco Pesenti Gritti
 *  Copyright © 2003, 2004, 2005 Christian Persch
 *    (ephy-notebook.c)
 *
 *  Copyright © 2008 Free Software Foundation, Inc.
 *    (caja-notebook.c)
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2, or (at your option)
 *  any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program; if not, write to the Free Software
 *  Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301, USA.
 *
 */

#include <config.h>

#include <glib/gi18n.h>
#include <gio/gio.h>
#include <gtk/gtk.h>

#include "caja-gtk4-compat.h"

#include <libcaja-private/caja-dnd.h>

#include "caja-notebook.h"
#include "caja-navigation-window.h"
#include "caja-window-manage-views.h"
#include "caja-window-private.h"
#include "caja-window-slot.h"
#include "caja-navigation-window-pane.h"

#define AFTER_ALL_TABS -1

static void caja_notebook_constructed (GObject *object);

static void caja_notebook_page_added_cb (GtkNotebook *notebook,
                                         GtkWidget   *page,
                                         guint        page_num,
                                         gpointer     user_data);
static void caja_notebook_page_removed_cb (GtkNotebook *notebook,
                                           GtkWidget   *page,
                                           guint        page_num,
                                           gpointer     user_data);
static void caja_notebook_button_press_cb (GtkGestureClick *gesture,
                                           gint             n_press,
                                           gdouble          x,
                                           gdouble          y,
                                           gpointer         user_data);
static void caja_notebook_scroll_cb (GtkEventControllerScroll *controller,
                                     gdouble                    dx,
                                     gdouble                    dy,
                                     gpointer                   user_data);

enum
{
    TAB_CLOSE_REQUEST,
    LAST_SIGNAL
};

static guint signals[LAST_SIGNAL] = { 0 };

G_DEFINE_TYPE (CajaNotebook, caja_notebook, GTK_TYPE_NOTEBOOK);

static void
caja_notebook_class_init (CajaNotebookClass *klass)
{
    GObjectClass *object_class = G_OBJECT_CLASS (klass);

    object_class->constructed = caja_notebook_constructed;

    /* GTK4: GtkContainerClass/GtkNotebookClass vfuncs are gone.  Page
     * add/remove handling moved to the "page-added"/"page-removed"
     * signals and tab scrolling to a GtkEventControllerScroll (see
     * caja_notebook_init). */

    signals[TAB_CLOSE_REQUEST] =
        g_signal_new ("tab-close-request",
                      G_OBJECT_CLASS_TYPE (object_class),
                      G_SIGNAL_RUN_LAST,
                      G_STRUCT_OFFSET (CajaNotebookClass, tab_close_request),
                      NULL, NULL,
                      g_cclosure_marshal_VOID__OBJECT,
                      G_TYPE_NONE,
                      1,
                      CAJA_TYPE_WINDOW_SLOT);
}

static gint
find_tab_num_at_pos (CajaNotebook *notebook, gdouble abs_x, gdouble abs_y)
{
    GtkPositionType tab_pos;
    int page_num = 0;
    GtkNotebook *nb = GTK_NOTEBOOK (notebook);
    GtkWidget *page;

    tab_pos = gtk_notebook_get_tab_pos (GTK_NOTEBOOK (notebook));

    while ((page = gtk_notebook_get_nth_page (nb, page_num)))
    {
        GtkWidget *tab;
        graphene_rect_t bounds;
        gdouble max_x, max_y;

        tab = gtk_notebook_get_tab_label (nb, page);
        g_return_val_if_fail (tab != NULL, -1);

        if (!gtk_widget_get_mapped (GTK_WIDGET (tab)))
        {
            page_num++;
            continue;
        }

        /* GTK4: gtk_widget_get_window()/gdk_window_get_origin() are
         * gone; use widget-relative bounds instead. */
        if (!gtk_widget_compute_bounds (tab, GTK_WIDGET (notebook), &bounds))
        {
            page_num++;
            continue;
        }

        max_x = bounds.origin.x + bounds.size.width;
        max_y = bounds.origin.y + bounds.size.height;

        if (((tab_pos == GTK_POS_TOP)
                || (tab_pos == GTK_POS_BOTTOM))
                &&(abs_x<=max_x))
        {
            return page_num;
        }
        else if (((tab_pos == GTK_POS_LEFT)
                  || (tab_pos == GTK_POS_RIGHT))
                 && (abs_y<=max_y))
        {
            return page_num;
        }

        page_num++;
    }
    return AFTER_ALL_TABS;
}

/* GTK4: "button-press-event" is gone; use a GtkGestureClick. */
static void
caja_notebook_button_press_cb (GtkGestureClick *gesture,
                               gint             n_press,
                               gdouble          x,
                               gdouble          y,
                               gpointer         user_data)
{
    CajaNotebook *notebook = CAJA_NOTEBOOK (user_data);
    guint button;
    GdkModifierType state;
    int tab_clicked;

    button = gtk_gesture_single_get_current_button (GTK_GESTURE_SINGLE (gesture));
    if (button != GDK_BUTTON_MIDDLE && button != GDK_BUTTON_SECONDARY)
        return;

    state = 0;
    {
        GdkEvent *event;

        event = gtk_event_controller_get_current_event (
                    GTK_EVENT_CONTROLLER (gesture));
        if (event != NULL)
            state = gdk_event_get_modifier_state (event);
    }

    if ((state & gtk_accelerator_get_default_mod_mask ()) != 0)
        return;

    tab_clicked = find_tab_num_at_pos (notebook, x, y);

    if (tab_clicked == -1)
    {
        /* GTK4: event consumption is not possible from a gesture; the
         * parent context-menu handler must check for clicks outside
         * tab labels itself. */
        return;
    }

    /* switch to the page the mouse is over */
    gtk_notebook_set_current_page (GTK_NOTEBOOK (notebook), tab_clicked);
}

static void
caja_notebook_init (CajaNotebook *notebook)
{
    GtkGesture *click_gesture;
    GtkEventController *scroll_controller;

    gtk_widget_add_css_class (GTK_WIDGET (notebook), "caja-notebook");

    gtk_notebook_set_scrollable (GTK_NOTEBOOK (notebook), TRUE);
    gtk_notebook_set_show_border (GTK_NOTEBOOK (notebook), FALSE);
    gtk_notebook_set_show_tabs (GTK_NOTEBOOK (notebook), FALSE);
    gtk_notebook_set_group_name (GTK_NOTEBOOK (notebook), "CajaNotebook");

    /* GTK4: GtkNotebookClass::insert_page/remove are gone; handle page
     * bookkeeping through the notebook signals instead. */
    g_signal_connect (notebook, "page-added",
                      G_CALLBACK (caja_notebook_page_added_cb), NULL);
    g_signal_connect (notebook, "page-removed",
                      G_CALLBACK (caja_notebook_page_removed_cb), NULL);

    /* GTK4: "button-press-event" is gone; use a GtkGestureClick. */
    click_gesture = gtk_gesture_click_new ();
    g_signal_connect (click_gesture, "pressed",
                      G_CALLBACK (caja_notebook_button_press_cb), notebook);
    gtk_widget_add_controller (GTK_WIDGET (notebook),
                               GTK_EVENT_CONTROLLER (click_gesture));

    /* GTK4: the scroll_event vfunc is gone; use a scroll controller. */
    scroll_controller = gtk_event_controller_scroll_new (
        GTK_EVENT_CONTROLLER_SCROLL_VERTICAL);
    g_signal_connect (scroll_controller, "scroll",
                      G_CALLBACK (caja_notebook_scroll_cb), notebook);
    gtk_widget_add_controller (GTK_WIDGET (notebook), scroll_controller);
}

static void
caja_notebook_constructed (GObject *object)
{
    GtkWidget *widget = GTK_WIDGET (object);

    G_OBJECT_CLASS (caja_notebook_parent_class)->constructed (object);

    /* GTK4: no gtk_widget_add_events() needed; the controllers added in
     * caja_notebook_init() receive scroll and button events directly. */
    (void) widget;
}

/* GTK4: replaces the GtkNotebookClass::insert_page() vfunc. */
static void
caja_notebook_page_added_cb (GtkNotebook *notebook,
                             GtkWidget   *page,
                             guint        page_num,
                             gpointer     user_data)
{
    (void) page_num;
    (void) user_data;

    gtk_notebook_set_show_tabs (notebook,
                                gtk_notebook_get_n_pages (notebook) > 1);
    gtk_notebook_set_tab_reorderable (notebook, page, TRUE);
    gtk_notebook_set_tab_detachable (notebook, page, TRUE);
}

/* GTK4: replaces the GtkContainerClass::remove() vfunc. */
static void
caja_notebook_page_removed_cb (GtkNotebook *notebook,
                               GtkWidget   *page,
                               guint        page_num,
                               gpointer     user_data)
{
    (void) page;
    (void) page_num;
    (void) user_data;

    gtk_notebook_set_show_tabs (notebook,
                                gtk_notebook_get_n_pages (notebook) > 1);
}

void
caja_notebook_sync_loading (CajaNotebook *notebook,
                            CajaWindowSlot *slot)
{
    GtkWidget *tab_label, *spinner, *icon;
    gboolean active;

    g_return_if_fail (CAJA_IS_NOTEBOOK (notebook));
    g_return_if_fail (CAJA_IS_WINDOW_SLOT (slot));

    tab_label = gtk_notebook_get_tab_label (GTK_NOTEBOOK (notebook), slot->content_box);
    g_return_if_fail (GTK_IS_WIDGET (tab_label));

    spinner = GTK_WIDGET (g_object_get_data (G_OBJECT (tab_label), "spinner"));
    icon = GTK_WIDGET (g_object_get_data (G_OBJECT (tab_label), "icon"));
    g_return_if_fail (spinner != NULL && icon != NULL);

    /* GTK4: GtkSpinner has no "active"/"running" property.  This code
     * always pairs show+start and hide+stop, so visibility is an exact
     * proxy for the running state the GTK3 property reported. */
    active = gtk_widget_get_visible (spinner);
    if (active == slot->allow_stop)
    {
        return;
    }

    if (slot->allow_stop)
    {
        gtk_widget_set_visible (icon, FALSE);
        gtk_widget_set_visible (spinner, TRUE);
        gtk_spinner_start (GTK_SPINNER (spinner));
    }
    else
    {
        gtk_spinner_stop (GTK_SPINNER (spinner));
        gtk_widget_set_visible (spinner, FALSE);
        gtk_widget_set_visible (icon, TRUE);
    }
}

void
caja_notebook_sync_tab_label (CajaNotebook *notebook,
                              CajaWindowSlot *slot)
{
    GtkWidget *hbox, *label;

    g_return_if_fail (CAJA_IS_NOTEBOOK (notebook));
    g_return_if_fail (CAJA_IS_WINDOW_SLOT (slot));
    g_return_if_fail (GTK_IS_WIDGET (slot->content_box));

    hbox = gtk_notebook_get_tab_label (GTK_NOTEBOOK (notebook), slot->content_box);
    g_return_if_fail (GTK_IS_WIDGET (hbox));

    label = GTK_WIDGET (g_object_get_data (G_OBJECT (hbox), "label"));
    g_return_if_fail (GTK_IS_WIDGET (label));

    gtk_label_set_text (GTK_LABEL (label), slot->title);

    if (slot->location != NULL)
    {
        char *location_name;

        /* Set the tooltip on the label's parent (the tab label hbox),
         * so it covers all of the tab label.
         */
        location_name = g_file_get_parse_name (slot->location);
        gtk_widget_set_tooltip_text (gtk_widget_get_parent (label), location_name);
        g_free (location_name);
    }
    else
    {
        gtk_widget_set_tooltip_text (gtk_widget_get_parent (label), NULL);
    }
}

static void
close_button_clicked_cb (GtkWidget *widget,
                         CajaWindowSlot *slot)
{
    GtkWidget *notebook;

    notebook = gtk_widget_get_ancestor (slot->content_box, CAJA_TYPE_NOTEBOOK);
    if (notebook != NULL)
    {
        g_signal_emit (notebook, signals[TAB_CLOSE_REQUEST], 0, slot);
    }
}

static GtkWidget *
build_tab_label (CajaNotebook *nb, CajaWindowSlot *slot)
{
    CajaDragSlotProxyInfo *drag_info;
    GtkWidget *hbox, *label, *close_button, *image, *spinner, *icon;

    /* set hbox spacing and label padding (see below) so that there's an
     * equal amount of space around the label */
    hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 4);
    gtk_widget_set_visible (hbox, TRUE);

    /* setup load feedback */
    spinner = gtk_spinner_new ();
    gtk_box_pack_start (GTK_BOX (hbox), spinner, FALSE, FALSE, 0);

    /* setup site icon, empty by default */
    icon = gtk_image_new ();
    gtk_box_pack_start (GTK_BOX (hbox), icon, FALSE, FALSE, 0);
    /* don't show the icon */

    /* setup label */
    label = gtk_label_new (NULL);
    gtk_label_set_ellipsize (GTK_LABEL (label), PANGO_ELLIPSIZE_END);
    gtk_label_set_single_line_mode (GTK_LABEL (label), TRUE);
    gtk_label_set_xalign (GTK_LABEL (label), 0.0);
    gtk_label_set_yalign (GTK_LABEL (label), 0.5);

    gtk_widget_set_margin_start (label, 0);
    gtk_widget_set_margin_end (label, 0);
    gtk_widget_set_margin_top (label, 0);
    gtk_widget_set_margin_bottom (label, 0);

    gtk_box_pack_start (GTK_BOX (hbox), label, TRUE, TRUE, 0);
    gtk_widget_set_visible (label, TRUE);

    /* setup close button */
    close_button = gtk_button_new ();
    /* GTK4: gtk_button_set_relief() is gone; GTK4 buttons have no
     * relief by default. */
    /* don't allow focus on the close button */
    gtk_widget_set_focus_on_click (close_button, FALSE);

    gtk_widget_set_name (close_button, "caja-tab-close-button");

    image = gtk_image_new_from_icon_name ("window-close");
    gtk_widget_set_tooltip_text (close_button, _("Close tab"));
    g_signal_connect_object (close_button, "clicked",
                             G_CALLBACK (close_button_clicked_cb), slot, 0);

    gtk_button_set_child (GTK_BUTTON (close_button), image);
    gtk_widget_set_visible (image, TRUE);

    gtk_box_pack_start (GTK_BOX (hbox), close_button, FALSE, FALSE, 0);
    gtk_widget_set_visible (close_button, TRUE);

    drag_info = g_new0 (CajaDragSlotProxyInfo, 1);
    drag_info->target_slot = slot;
    g_object_set_data_full (G_OBJECT (hbox), "proxy-drag-info",
                            drag_info, (GDestroyNotify) g_free);

    caja_drag_slot_proxy_init (hbox, drag_info);

    g_object_set_data (G_OBJECT (hbox), "label", label);
    g_object_set_data (G_OBJECT (hbox), "spinner", spinner);
    g_object_set_data (G_OBJECT (hbox), "icon", icon);
    g_object_set_data (G_OBJECT (hbox), "close-button", close_button);

    return hbox;
}

int
caja_notebook_add_tab (CajaNotebook *notebook,
                       CajaWindowSlot *slot,
                       int position,
                       gboolean jump_to)
{
    GtkNotebook *gnotebook = GTK_NOTEBOOK (notebook);
    GtkWidget *tab_label;

    g_return_val_if_fail (CAJA_IS_NOTEBOOK (notebook), -1);
    g_return_val_if_fail (CAJA_IS_WINDOW_SLOT (slot), -1);

    tab_label = build_tab_label (notebook, slot);

    position = gtk_notebook_insert_page (GTK_NOTEBOOK (notebook),
                                         slot->content_box,
                                         tab_label,
                                         position);

    /* GTK4: the "tab-expand" child property is gone; approximate it by
     * letting the tab label expand. */
    gtk_widget_set_hexpand (tab_label, TRUE);

    caja_notebook_sync_tab_label (notebook, slot);
    caja_notebook_sync_loading (notebook, slot);

    /* FIXME gtk bug! */
    /* FIXME: this should be fixed in gtk 2.12; check & remove this! */
    /* The signal handler may have reordered the tabs */
    position = gtk_notebook_page_num (gnotebook, slot->content_box);

    if (jump_to)
    {
        gtk_notebook_set_current_page (gnotebook, position);

    }

    return position;
}

void
caja_notebook_reorder_current_child_relative (CajaNotebook *notebook,
        int offset)
{
    GtkNotebook *gnotebook;
    GtkWidget *child;
    int page;

    g_return_if_fail (CAJA_IS_NOTEBOOK (notebook));

    if (!caja_notebook_can_reorder_current_child_relative (notebook, offset))
    {
        return;
    }

    gnotebook = GTK_NOTEBOOK (notebook);

    page = gtk_notebook_get_current_page (gnotebook);
    child = gtk_notebook_get_nth_page (gnotebook, page);
    gtk_notebook_reorder_child (gnotebook, child, page + offset);
}

void
caja_notebook_set_current_page_relative (CajaNotebook *notebook,
        int offset)
{
    GtkNotebook *gnotebook;
    int page;

    g_return_if_fail (CAJA_IS_NOTEBOOK (notebook));

    if (!caja_notebook_can_set_current_page_relative (notebook, offset))
    {
        return;
    }

    gnotebook = GTK_NOTEBOOK (notebook);

    page = gtk_notebook_get_current_page (gnotebook);
    gtk_notebook_set_current_page (gnotebook, page + offset);

}

static gboolean
caja_notebook_is_valid_relative_position (CajaNotebook *notebook,
        int offset)
{
    GtkNotebook *gnotebook;
    int page;
    int n_pages;

    gnotebook = GTK_NOTEBOOK (notebook);

    page = gtk_notebook_get_current_page (gnotebook);
    n_pages = gtk_notebook_get_n_pages (gnotebook) - 1;
    if (page < 0 ||
            (offset < 0 && page < -offset) ||
            (offset > 0 && page > n_pages - offset))
    {
        return FALSE;
    }

    return TRUE;
}

gboolean
caja_notebook_can_reorder_current_child_relative (CajaNotebook *notebook,
        int offset)
{
    g_return_val_if_fail (CAJA_IS_NOTEBOOK (notebook), FALSE);

    return caja_notebook_is_valid_relative_position (notebook, offset);
}

gboolean
caja_notebook_can_set_current_page_relative (CajaNotebook *notebook,
        int offset)
{
    g_return_val_if_fail (CAJA_IS_NOTEBOOK (notebook), FALSE);

    return caja_notebook_is_valid_relative_position (notebook, offset);
}

/* Tab scrolling was removed from GtkNotebook in gtk 3, so reimplement it here.
 * GTK4: the scroll_event vfunc is gone; this is the "scroll" callback of a
 * GtkEventControllerScroll. */
static void
caja_notebook_scroll_cb (GtkEventControllerScroll *controller,
                         gdouble                    dx,
                         gdouble                    dy,
                         gpointer                   user_data)
{
    GtkNotebook *notebook = GTK_NOTEBOOK (user_data);
    GtkWidget *child;
    GdkModifierType state;
    GdkEvent *event;
    int page;

    event = gtk_event_controller_get_current_event (
                GTK_EVENT_CONTROLLER (controller));
    state = event != NULL ? gdk_event_get_modifier_state (event) : 0;

    if ((state & gtk_accelerator_get_default_mod_mask ()) != 0)
        return;

    page = gtk_notebook_get_current_page (notebook);
    child = gtk_notebook_get_nth_page (notebook, page);
    if (child == NULL)
        return;

    /* GTK4 TODO: the GTK3 version ignored scrolls coming from the page
     * content and action widgets; GtkEventControllerScroll does not
     * expose the source widget, so that filtering is not possible here. */

    /* GTK4 scroll deltas are in pixels; use the dominant axis depending
     * on the tab position. */
    switch (gtk_notebook_get_tab_pos (notebook)) {
        case GTK_POS_LEFT:
        case GTK_POS_RIGHT:
            if (dy > 0)
                gtk_notebook_next_page (notebook);
            else if (dy < 0)
                gtk_notebook_prev_page (notebook);
            break;
        case GTK_POS_TOP:
        case GTK_POS_BOTTOM:
        default:
            if (dx > 0)
                gtk_notebook_next_page (notebook);
            else if (dx < 0)
                gtk_notebook_prev_page (notebook);
            break;
    }
}
