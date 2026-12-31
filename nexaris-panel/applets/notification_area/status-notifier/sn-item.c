/*
 * Copyright (C) 2016 Alberts Muktupāvels
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program. If not, see <http://www.gnu.org/licenses/>.
 */

#include <config.h>

#include <gtk/gtk.h>
#ifdef GDK_WINDOWING_WAYLAND
#include <gtk4-layer-shell/gtk4-layer-shell.h>
#endif

#include <nexaris-panel-applet.h>

#include "sn-dbus-menu.h"
#include "sn-item.h"

#include "na-item.h"

#ifndef NEXARIS_PANEL_APPLET
#define NEXARIS_PANEL_APPLET(obj) \
    (G_TYPE_CHECK_INSTANCE_CAST ((obj), nexaris_panel_applet_get_type (), NexarisPanelApplet))
#define NEXARIS_IS_PANEL_APPLET(obj) \
    (G_TYPE_CHECK_INSTANCE_TYPE ((obj), nexaris_panel_applet_get_type ()))
#endif

#ifdef GDK_WINDOWING_WAYLAND
#define SN_ITEM_POPUP_LAYER_WINDOW_KEY "sn-item-popup-layer-window"
#define SN_ITEM_POPUP_LAYER_TIMER "sn-item-popup-layer-timer"

static gboolean
sn_item_restore_layer_timeout (gpointer user_data)
{
	GtkWidget *popover = GTK_WIDGET (user_data);
	GtkWindow *window = g_object_get_data (G_OBJECT (popover), SN_ITEM_POPUP_LAYER_WINDOW_KEY);
	if (window)
		gtk_layer_set_layer (window, GTK_LAYER_SHELL_LAYER_TOP);
	g_object_set_data (G_OBJECT (popover), SN_ITEM_POPUP_LAYER_TIMER, NULL);
	g_object_set_data (G_OBJECT (popover), SN_ITEM_POPUP_LAYER_WINDOW_KEY, NULL);
	return G_SOURCE_REMOVE;
}

static void
sn_item_restore_layer (GtkWidget *popover, gpointer user_data)
{
	GtkWindow *window = (GtkWindow *) user_data;
	if (window)
		gtk_layer_set_layer (window, GTK_LAYER_SHELL_LAYER_TOP);

	guint *timer_id = g_object_get_data (G_OBJECT (popover), SN_ITEM_POPUP_LAYER_TIMER);
	if (timer_id) {
		g_source_remove (*timer_id);
		g_free (timer_id);
	}
	g_object_set_data (G_OBJECT (popover), SN_ITEM_POPUP_LAYER_TIMER, NULL);
	g_object_set_data (G_OBJECT (popover), SN_ITEM_POPUP_LAYER_WINDOW_KEY, NULL);
}

static void
sn_item_promote_layer (GtkWidget *popover, GtkWidget *button)
{
	GtkRoot *root = gtk_widget_get_root (button);
	GtkWindow *window = (GtkWindow *) root;
	if (!window)
		return;

	gtk_layer_set_layer (window, GTK_LAYER_SHELL_LAYER_OVERLAY);

	guint *timer_id = g_object_get_data (G_OBJECT (popover), SN_ITEM_POPUP_LAYER_TIMER);
	if (timer_id) {
		g_source_remove (*timer_id);
		g_free (timer_id);
	}

	g_object_set_data (G_OBJECT (popover), SN_ITEM_POPUP_LAYER_WINDOW_KEY, window);
	g_signal_connect (popover, "closed", G_CALLBACK (sn_item_restore_layer), window);

	timer_id = g_new0 (guint, 1);
	*timer_id = g_timeout_add_seconds (30, sn_item_restore_layer_timeout, popover);
	g_object_set_data (G_OBJECT (popover), SN_ITEM_POPUP_LAYER_TIMER, timer_id);
}
#endif /* GDK_WINDOWING_WAYLAND */

struct _SnItemPrivate
{
  gchar          *bus_name;
  gchar          *object_path;

  GtkOrientation  orientation;

  GtkWidget      *menu;
};

enum
{
  PROP_0,

  PROP_BUS_NAME,
  PROP_OBJECT_PATH,

  PROP_ORIENTATION,

  LAST_PROP
};

enum
{
  SIGNAL_READY,

  LAST_SIGNAL
};

static guint signals[LAST_SIGNAL] = { 0 };

static void na_item_init (NaItemInterface *iface);

G_DEFINE_ABSTRACT_TYPE_WITH_CODE (SnItem, sn_item, SN_TYPE_FLAT_BUTTON,
                                  G_ADD_PRIVATE (SnItem)
                                  G_IMPLEMENT_INTERFACE (GTK_TYPE_ORIENTABLE,
                                                         NULL)
                                  G_IMPLEMENT_INTERFACE (NA_TYPE_ITEM,
                                                         na_item_init))

static void
sn_item_dispose (GObject *object)
{
  SnItem *item;
  SnItemPrivate *priv;

  item = SN_ITEM (object);
  priv = SN_ITEM (item)->priv;

  g_clear_object (&priv->menu);

  G_OBJECT_CLASS (sn_item_parent_class)->dispose (object);
}

static void
sn_item_finalize (GObject *object)
{
  SnItem *item;
  SnItemPrivate *priv;

  item = SN_ITEM (object);
  priv = SN_ITEM (item)->priv;

  g_clear_pointer (&priv->bus_name, g_free);
  g_clear_pointer (&priv->object_path, g_free);

  G_OBJECT_CLASS (sn_item_parent_class)->finalize (object);
}

static void
sn_item_get_property (GObject    *object,
                      guint       property_id,
                      GValue     *value,
                      GParamSpec *pspec)
{
  SnItem *item;
  SnItemPrivate *priv;

  item = SN_ITEM (object);
  priv = SN_ITEM (item)->priv;

  switch (property_id)
    {
      case PROP_BUS_NAME:
        g_value_set_string (value, priv->bus_name);
        break;

      case PROP_OBJECT_PATH:
        g_value_set_string (value, priv->object_path);
        break;

      case PROP_ORIENTATION:
        g_value_set_enum (value, priv->orientation);
        break;

      default:
        G_OBJECT_WARN_INVALID_PROPERTY_ID (object, property_id, pspec);
        break;
    }
}

static void
sn_item_set_property (GObject      *object,
                      guint         property_id,
                      const GValue *value,
                      GParamSpec   *pspec)
{
  SnItem *item;
  SnItemPrivate *priv;

  item = SN_ITEM (object);
  priv = SN_ITEM (item)->priv;

  switch (property_id)
    {
      case PROP_BUS_NAME:
        priv->bus_name = g_value_dup_string (value);
        break;

      case PROP_OBJECT_PATH:
        priv->object_path = g_value_dup_string (value);
        break;

      case PROP_ORIENTATION:
        priv->orientation = g_value_get_enum (value);
        break;

      default:
        G_OBJECT_WARN_INVALID_PROPERTY_ID (object, property_id, pspec);
        break;
    }
}

static void
sn_item_get_action_coordinates (SnItem *item,
                                gint   *x,
                                gint   *y)
{
  GtkWidget *widget;
  SnItemPrivate *priv;
  GtkWidget *toplevel;
  graphene_rect_t bounds;
  gint width;
  gint height;

  priv = SN_ITEM (item)->priv;
  widget = GTK_WIDGET (item);
  toplevel = GTK_WIDGET (gtk_widget_get_root (widget));

  if (!gtk_widget_compute_bounds (widget, toplevel, &bounds))
    {
      *x = 0;
      *y = 0;
      return;
    }

  width = gtk_widget_get_width (widget);
  height = gtk_widget_get_height (widget);

  *x = (gint) bounds.origin.x;
  *y = (gint) bounds.origin.y;

  if (priv->orientation == GTK_ORIENTATION_HORIZONTAL)
    *y += height;
  else
    *x += width;
}

static void
sn_item_show_menu (SnItem *item)
{
  SnItemPrivate *priv;
  GtkWidget *widget;

  priv = SN_ITEM (item)->priv;
  widget = GTK_WIDGET (item);

  if (priv->menu != NULL)
    {
      if (gtk_widget_get_parent (priv->menu) == NULL)
        gtk_widget_set_parent (priv->menu, widget);

#ifdef GDK_WINDOWING_WAYLAND
      sn_item_promote_layer (GTK_WIDGET (priv->menu), widget);
#endif

      gtk_popover_popup (GTK_POPOVER (priv->menu));
    }
  else
    {
      gint x;
      gint y;

      sn_item_get_action_coordinates (item, &x, &y);

      SN_ITEM_GET_CLASS (item)->context_menu (item, x, y);
    }
}

static void
sn_item_button_pressed (GtkGestureClick *gesture,
                        gint             n_press,
                        gdouble          x,
                        gdouble          y,
                        gpointer         user_data)
{
  SnItem *item;
  guint button;
  gint ax;
  gint ay;

  button = gtk_gesture_single_get_current_button (GTK_GESTURE_SINGLE (gesture));

  if (button != GDK_BUTTON_MIDDLE && button != GDK_BUTTON_SECONDARY)
    return;

  item = SN_ITEM (user_data);

  sn_item_get_action_coordinates (item, &ax, &ay);

  if (button == GDK_BUTTON_MIDDLE)
    {
      SN_ITEM_GET_CLASS (item)->secondary_activate (item, ax, ay);
    }
  else
    {
      sn_item_show_menu (item);
    }
}

static gboolean
sn_item_key_pressed (GtkEventControllerKey *controller,
                     guint                  keyval,
                     guint                  keycode,
                     GdkModifierType        state,
                     gpointer                user_data)
{
  SnItem *item;

  if (keyval != GDK_KEY_Menu)
    return GDK_EVENT_PROPAGATE;

  item = SN_ITEM (user_data);
  sn_item_show_menu (item);

  return GDK_EVENT_STOP;
}

static gboolean
sn_item_scroll (GtkEventControllerScroll *controller,
                gdouble                   dx,
                gdouble                   dy,
                gpointer                   user_data)
{
  SnItem *item;
  GdkEvent *event;
  GdkScrollDirection direction;
  SnItemOrientation orientation;
  gdouble sdx;
  gdouble sdy;
  gint delta;

  item = SN_ITEM (user_data);
  event = gtk_event_controller_get_current_event (GTK_EVENT_CONTROLLER (controller));

  direction = gdk_scroll_event_get_direction (event);
  gdk_scroll_event_get_deltas (event, &sdx, &sdy);

  switch (direction)
    {
      case GDK_SCROLL_UP:
      case GDK_SCROLL_DOWN:
        orientation = SN_ITEM_ORIENTATION_VERTICAL;
        break;

      case GDK_SCROLL_LEFT:
      case GDK_SCROLL_RIGHT:
        orientation = SN_ITEM_ORIENTATION_HORIZONTAL;
        break;

      case GDK_SCROLL_SMOOTH:
      default:
        orientation = SN_ITEM_ORIENTATION_VERTICAL;
        break;
    }

  if (direction == GDK_SCROLL_SMOOTH)
    {
      if (sdy != 0)
        delta = (gint) sdy;
      else
        delta = (gint) sdx;
    }
  else
    {
      switch (direction)
        {
          case GDK_SCROLL_UP:
          case GDK_SCROLL_LEFT:
            delta = 1;
            break;

          case GDK_SCROLL_DOWN:
          case GDK_SCROLL_RIGHT:
            delta = -1;
            break;

          default:
            delta = 0;
            break;
        }
    }

  SN_ITEM_GET_CLASS (item)->scroll (item, delta, orientation);

  return GDK_EVENT_STOP;
}

static void
sn_item_clicked (GtkButton *button)
{
  SnItem *item;
  gint x;
  gint y;

  item = SN_ITEM (button);

  sn_item_get_action_coordinates (item, &x, &y);

  SN_ITEM_GET_CLASS (item)->activate (item, x, y);
}

static void
sn_item_ready (SnItem *item)
{
  const gchar *menu;
  SnItemPrivate *priv;

  menu = SN_ITEM_GET_CLASS (item)->get_menu (item);

  if (menu == NULL || *menu == '\0' || g_strcmp0 (menu, "/") == 0)
    return;

  priv = SN_ITEM (item)->priv;
  priv->menu = GTK_WIDGET (sn_dbus_menu_new (priv->bus_name, menu));
  g_object_ref_sink (priv->menu);

  {
    GtkWidget *widget = GTK_WIDGET (item);
    GtkWidget *parent = widget;
    NexarisPanelAppletOrient orient = Nexaris_PANEL_APPLET_ORIENT_UP;

    /* Honor panel orientation so menus pop away from the panel edge
     * instead of being hidden under it. */
    while (parent != NULL && !NEXARIS_IS_PANEL_APPLET (parent))
      parent = gtk_widget_get_parent (parent);

    if (parent != NULL)
      orient = nexaris_panel_applet_get_orient (NEXARIS_PANEL_APPLET (parent));

    switch (orient) {
    case Nexaris_PANEL_APPLET_ORIENT_UP:
      gtk_popover_set_position (GTK_POPOVER (priv->menu), GTK_POS_TOP);
      break;
    case Nexaris_PANEL_APPLET_ORIENT_DOWN:
      gtk_popover_set_position (GTK_POPOVER (priv->menu), GTK_POS_BOTTOM);
      break;
    case Nexaris_PANEL_APPLET_ORIENT_LEFT:
      gtk_popover_set_position (GTK_POPOVER (priv->menu), GTK_POS_LEFT);
      break;
    case Nexaris_PANEL_APPLET_ORIENT_RIGHT:
    default:
      gtk_popover_set_position (GTK_POPOVER (priv->menu), GTK_POS_RIGHT);
      break;
    }
  }
}

static const gchar *
sn_item_get_id (NaItem *item)
{
  return SN_ITEM_GET_CLASS (item)->get_id (SN_ITEM (item));
}

static NaItemCategory
sn_item_get_category (NaItem *item)
{
  const gchar *string;
  NaItemCategory category;

  string = SN_ITEM_GET_CLASS (item)->get_category (SN_ITEM (item));

  if (g_strcmp0 (string, "Hardware") == 0)
    category = NA_ITEM_CATEGORY_HARDWARE;
  else if (g_strcmp0 (string, "SystemServices") == 0)
    category = NA_ITEM_CATEGORY_SYSTEM_SERVICES;
  else if (g_strcmp0 (string, "Communications") == 0)
    category = NA_ITEM_CATEGORY_COMMUNICATIONS;
  else
    category = NA_ITEM_CATEGORY_APPLICATION_STATUS;

  return category;
}

static void
na_item_init (NaItemInterface *iface)
{
  iface->get_id = sn_item_get_id;
  iface->get_category = sn_item_get_category;
}

static void
install_properties (GObjectClass *object_class)
{
  g_object_class_install_property (object_class, PROP_BUS_NAME,
    g_param_spec_string ("bus-name", "bus-name", "bus-name", NULL,
                         G_PARAM_CONSTRUCT_ONLY | G_PARAM_READWRITE |
                         G_PARAM_STATIC_STRINGS));

  g_object_class_install_property (object_class, PROP_OBJECT_PATH,
    g_param_spec_string ("object-path", "object-path", "object-path", NULL,
                         G_PARAM_CONSTRUCT_ONLY | G_PARAM_READWRITE |
                         G_PARAM_STATIC_STRINGS));

  g_object_class_override_property (object_class, PROP_ORIENTATION,
                                    "orientation");
}

static void
install_signals (SnItemClass *item_class)
{
  signals[SIGNAL_READY] =
    g_signal_new ("ready", G_TYPE_FROM_CLASS (item_class), G_SIGNAL_RUN_LAST,
                  G_STRUCT_OFFSET (SnItemClass, ready), NULL, NULL, NULL,
                  G_TYPE_NONE, 0);
}

static void
sn_item_class_init (SnItemClass *item_class)
{
  GObjectClass *object_class;
  GtkButtonClass *button_class;

  object_class = G_OBJECT_CLASS (item_class);
  button_class = GTK_BUTTON_CLASS (item_class);

  object_class->dispose = sn_item_dispose;
  object_class->finalize = sn_item_finalize;
  object_class->get_property = sn_item_get_property;
  object_class->set_property = sn_item_set_property;

  button_class->clicked = sn_item_clicked;

  item_class->ready = sn_item_ready;

  install_properties (object_class);
  install_signals (item_class);
}

static void
sn_item_init (SnItem *item)
{
  GtkGesture *gesture;
  GtkEventController *controller;

  item->priv = sn_item_get_instance_private (item);

  gesture = gtk_gesture_click_new ();
  gtk_gesture_single_set_button (GTK_GESTURE_SINGLE (gesture), 0);
  g_signal_connect (gesture, "pressed",
                    G_CALLBACK (sn_item_button_pressed), item);
  gtk_widget_add_controller (GTK_WIDGET (item), GTK_EVENT_CONTROLLER (gesture));

  controller = gtk_event_controller_scroll_new (
    GTK_EVENT_CONTROLLER_SCROLL_VERTICAL |
    GTK_EVENT_CONTROLLER_SCROLL_HORIZONTAL);
  g_signal_connect (controller, "scroll",
                    G_CALLBACK (sn_item_scroll), item);
  gtk_widget_add_controller (GTK_WIDGET (item), controller);

  controller = gtk_event_controller_key_new ();
  g_signal_connect (controller, "key-pressed",
                    G_CALLBACK (sn_item_key_pressed), item);
  gtk_widget_add_controller (GTK_WIDGET (item), controller);
}

const gchar *
sn_item_get_bus_name (SnItem *item)
{
  SnItemPrivate *priv;

  priv = SN_ITEM (item)->priv;

  return priv->bus_name;
}

const gchar *
sn_item_get_object_path (SnItem *item)
{
  SnItemPrivate *priv;

  priv = SN_ITEM (item)->priv;

  return priv->object_path;
}

void
sn_item_emit_ready (SnItem *item)
{
  g_signal_emit (item, signals[SIGNAL_READY], 0);
}
