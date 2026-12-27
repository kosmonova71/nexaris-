/* System tray main() */

/*
 * Copyright (C) 2002 Red Hat, Inc.
 * Copyright (C) 2003-2006 Vincent Untz
 * Copyright (C) 2011 Perberos
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License as
 * published by the Free Software Foundation; either version 2 of the
 * License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA
 * 02110-1301, USA.
 */

#include <config.h>

#include <string.h>

#include <nexaris-panel-applet.h>
#include <nexaris-panel-applet-gsettings.h>

#include <glib/gi18n.h>
#include <gtk/gtk.h>
#include <gio/gio.h>

#include "main.h"
#include "na-grid.h"

#ifdef PROVIDE_WATCHER_SERVICE
# include "libstatus-notifier-watcher/gf-status-notifier-watcher.h"
#endif

#define NOTIFICATION_AREA_ICON "nexaris-panel-notification-area"

typedef struct
{
  GtkWidget *preferences_dialog;
  GtkWidget *min_icon_size_spin;
  GtkWidget *close_button;
} NAPreferencesDialog;

struct _NaTrayAppletPrivate
{
  GtkWidget               *grid;

  NAPreferencesDialog     *dialog;
  GtkBuilder              *builder;
  GSimpleActionGroup      *actions;

  GSettings               *settings;
  gint                     min_icon_size;

#ifdef PROVIDE_WATCHER_SERVICE
  GfStatusNotifierWatcher *sn_watcher;
#endif
};

G_DEFINE_TYPE_WITH_PRIVATE (NaTrayApplet, na_tray_applet, PANEL_TYPE_APPLET)

static void (*parent_class_realize) (GtkWidget *widget);
static void (*parent_class_change_background)(NexarisPanelApplet* panel_applet, NexarisPanelAppletBackgroundType type, GdkRGBA* color, cairo_pattern_t* pattern);
static void (*parent_class_change_orient)(NexarisPanelApplet       *panel_applet, NexarisPanelAppletOrient  orient);

#ifdef PROVIDE_WATCHER_SERVICE
/* Quite dirty way of providing the org.kde.StatusNotifierWatcher service
 * ourselves, in case the session doesn't already */

static GfStatusNotifierWatcher *sn_watcher_service = NULL;

static GfStatusNotifierWatcher *
sn_watcher_service_ref (void)
{
  GSettings *settings;
  settings = g_settings_new ("org.nexaris.panel");

  if (g_settings_get_boolean (settings, "enable-sni-support") == TRUE)
    {
      if (sn_watcher_service != NULL)
        g_object_ref (sn_watcher_service);
      else
        {
          sn_watcher_service = gf_status_notifier_watcher_new ();
          g_object_add_weak_pointer ((GObject *) sn_watcher_service,
                                     (gpointer *) &sn_watcher_service);
        }
    }

  g_object_unref (settings);
  return sn_watcher_service;
}
#endif

static GtkOrientation
get_gtk_orientation_from_applet_orient (NexarisPanelAppletOrient orient)
{
  switch (orient)
    {
    case Nexaris_PANEL_APPLET_ORIENT_LEFT:
    case Nexaris_PANEL_APPLET_ORIENT_RIGHT:
      return GTK_ORIENTATION_VERTICAL;
    case Nexaris_PANEL_APPLET_ORIENT_UP:
    case Nexaris_PANEL_APPLET_ORIENT_DOWN:
    default:
      return GTK_ORIENTATION_HORIZONTAL;
    }

  g_assert_not_reached ();

  return GTK_ORIENTATION_HORIZONTAL;
}

static void
gsettings_changed_min_icon_size (GSettings    *settings,
                                 gchar        *key,
                                 NaTrayApplet *applet)
{
  applet->priv->min_icon_size = g_settings_get_int (settings, key);

  if (applet->priv->dialog)
    gtk_spin_button_set_value (GTK_SPIN_BUTTON (applet->priv->dialog->min_icon_size_spin),
                               applet->priv->min_icon_size);

  na_grid_set_min_icon_size (NA_GRID (applet->priv->grid), applet->priv->min_icon_size);
}

static void
setup_gsettings (NaTrayApplet *applet)
{
  applet->priv->settings = nexaris_panel_applet_settings_new (Nexaris_PANEL_APPLET (applet), NA_TRAY_SCHEMA);
  g_signal_connect_object (G_OBJECT(applet->priv->settings), "changed::" KEY_MIN_ICON_SIZE, G_CALLBACK (gsettings_changed_min_icon_size), applet, 0);
}

static void
na_preferences_dialog_min_icon_size_changed (NaTrayApplet  *applet,
                                             GtkSpinButton *spin_button)
{
  applet->priv->min_icon_size = gtk_spin_button_get_value_as_int (spin_button);
  g_settings_set_int (applet->priv->settings, KEY_MIN_ICON_SIZE, applet->priv->min_icon_size);
}

static gboolean
na_preferences_dialog_close_request (GtkWindow   *window,
                                     gpointer     user_data)
{
  gtk_widget_set_visible (GTK_WIDGET (window), FALSE);
  return TRUE;
}

static void
na_preferences_dialog_close_clicked (GtkButton  *button,
                                     GtkWidget  *preferences_dialog)
{
  gtk_widget_set_visible (preferences_dialog, FALSE);
}

static void
ensure_prefs_window_is_created (NaTrayApplet *applet)
{
  if (applet->priv->dialog)
    return;

  applet->priv->dialog = g_new0 (NAPreferencesDialog, 1);

  applet->priv->dialog->preferences_dialog = GTK_WIDGET (gtk_builder_get_object (applet->priv->builder, "notification_area_preferences_dialog"));

  gtk_window_set_icon_name (GTK_WINDOW (applet->priv->dialog->preferences_dialog), NOTIFICATION_AREA_ICON);

  applet->priv->dialog->min_icon_size_spin = GTK_WIDGET (gtk_builder_get_object (applet->priv->builder, "min_icon_size_spin"));
  g_return_if_fail (applet->priv->dialog->min_icon_size_spin != NULL);

  applet->priv->dialog->close_button = GTK_WIDGET (gtk_builder_get_object (applet->priv->builder, "closebutton"));
  g_return_if_fail (applet->priv->dialog->close_button != NULL);

  gtk_spin_button_set_range (GTK_SPIN_BUTTON (applet->priv->dialog->min_icon_size_spin), 7, 130);
  gtk_spin_button_set_value (GTK_SPIN_BUTTON (applet->priv->dialog->min_icon_size_spin), applet->priv->min_icon_size);

  g_signal_connect_swapped (applet->priv->dialog->min_icon_size_spin, "value-changed",
                            G_CALLBACK (na_preferences_dialog_min_icon_size_changed),
                            applet);

  g_signal_connect (applet->priv->dialog->close_button, "clicked",
                    G_CALLBACK (na_preferences_dialog_close_clicked),
                    applet->priv->dialog->preferences_dialog);

  g_signal_connect (applet->priv->dialog->preferences_dialog, "close-request",
                    G_CALLBACK (na_preferences_dialog_close_request), applet);
}

static void
properties_dialog (GSimpleAction *action,
                   GVariant      *parameter,
                   gpointer       user_data)
{
  NaTrayApplet *applet = NA_TRAY_APPLET (user_data);

  ensure_prefs_window_is_created (applet);

  gtk_window_present (GTK_WINDOW (applet->priv->dialog->preferences_dialog));
}

static void
help_cb (GSimpleAction *action,
         GVariant      *parameter,
         gpointer       user_data)
{
	GError* error = NULL;
	char* uri;
	#define NA_HELP_DOC "nexaris-user-guide"

	uri = g_strdup_printf("help:%s/%s", NA_HELP_DOC, "panels-notification-area");
	g_app_info_launch_default_for_uri (uri, NULL, &error);
	g_free(uri);

	if (error && g_error_matches (error, G_IO_ERROR, G_IO_ERROR_CANCELLED))
	{
		g_error_free(error);
	}
	else if(error)
	{
		GtkWidget *window;
		GtkWidget *box;
		GtkWidget *primary_label;
		GtkWidget *secondary_label;
		GtkWidget *close_button;
		char *primary;

		primary = g_markup_printf_escaped (_("Could not display help document '%s'"), NA_HELP_DOC);

		window = gtk_window_new ();
		gtk_window_set_title (GTK_WINDOW (window), _("Error displaying help document"));
		gtk_window_set_modal (GTK_WINDOW (window), TRUE);
		gtk_window_set_resizable (GTK_WINDOW (window), FALSE);
		gtk_window_set_icon_name (GTK_WINDOW (window), NOTIFICATION_AREA_ICON);

		box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 6);
		gtk_widget_set_margin_top (box, 12);
		gtk_widget_set_margin_bottom (box, 12);
		gtk_widget_set_margin_start (box, 12);
		gtk_widget_set_margin_end (box, 12);

		primary_label = gtk_label_new (primary);
		gtk_label_set_xalign (GTK_LABEL (primary_label), 0.0);
		gtk_box_append (GTK_BOX (box), primary_label);

		secondary_label = gtk_label_new (error->message);
		gtk_label_set_xalign (GTK_LABEL (secondary_label), 0.0);
		gtk_label_set_wrap (GTK_LABEL (secondary_label), TRUE);
		gtk_box_append (GTK_BOX (box), secondary_label);

		close_button = gtk_button_new_with_label (_("_Close"));
		gtk_box_append (GTK_BOX (box), close_button);

		gtk_window_set_child (GTK_WINDOW (window), box);

		g_signal_connect_swapped (close_button, "clicked",
		                          G_CALLBACK (gtk_window_destroy), window);

		g_error_free(error);
		g_free(primary);

		gtk_window_present (GTK_WINDOW (window));
	}
}

static void about_cb(GSimpleAction *action,
                     GVariant      *parameter,
                     gpointer       user_data)
{
	const gchar* authors[] = {
		"Havoc Pennington <hp@redhat.com>",
		"Anders Carlsson <andersca@gnu.org>",
		"Vincent Untz <vuntz@gnome.org>",
		"Alberts Muktupāvels",
		"Colomban Wendling <cwendling@hypra.fr>",
		"Fabien Broquard <braikar@gmail.com>",
		NULL
	};

	const char* documenters[] = {
		"Sun GNOME Documentation Team <gdocteam@sun.com>",
		NULL
	};

	GtkWidget *about = g_object_new (GTK_TYPE_ABOUT_DIALOG,
		"program-name", _("Notification Area"),
		"title", _("About Notification Area"),
		"authors", authors,
		/* "comments", _(comments), */
		"copyright", _("Copyright \xc2\xa9 2002 Red Hat, Inc.\n"
		               "Copyright \xc2\xa9 2003-2006 Vincent Untz\n"
		               "Copyright \xc2\xa9 2011 Perberos\n"
		               "Copyright \xc2\xa9 2012-2021 Nexaris developers"),
		"documenters", documenters,
		"logo-icon-name", NOTIFICATION_AREA_ICON,
		"translator-credits", _("translator-credits"),
		"version", VERSION,
		NULL);

	g_signal_connect_swapped (about, "response",
	                          G_CALLBACK (gtk_window_destroy), about);
	gtk_window_present (GTK_WINDOW (about));
}

static void
na_tray_applet_realize (GtkWidget *widget)
{
  NaTrayApplet      *applet = NA_TRAY_APPLET (widget);
  GMenu             *menu;
  GSimpleAction     *action;

  if (parent_class_realize)
    parent_class_realize (widget);

  /* GTK4 widgets can be unrealized and re-realized (e.g. when the
   * panel reparents applets); only do one-time setup once or the
   * builder/settings/action-group would leak on each cycle */
  if (applet->priv->actions != NULL)
    return;

  applet->priv->actions = g_simple_action_group_new ();

  action = g_simple_action_new ("preferences", NULL);
  g_signal_connect (action, "activate", G_CALLBACK (properties_dialog), applet);
  g_action_map_add_action (G_ACTION_MAP (applet->priv->actions), G_ACTION (action));
  g_object_unref (action);

  action = g_simple_action_new ("help", NULL);
  g_signal_connect (action, "activate", G_CALLBACK (help_cb), applet);
  g_action_map_add_action (G_ACTION_MAP (applet->priv->actions), G_ACTION (action));
  g_object_unref (action);

  action = g_simple_action_new ("about", NULL);
  g_signal_connect (action, "activate", G_CALLBACK (about_cb), applet);
  g_action_map_add_action (G_ACTION_MAP (applet->priv->actions), G_ACTION (action));
  g_object_unref (action);

  gtk_widget_insert_action_group (GTK_WIDGET (applet), "na", G_ACTION_GROUP (applet->priv->actions));

  menu = g_menu_new ();
  g_menu_append (menu, _("_Preferences"), "na.preferences");
  g_menu_append (menu, _("_Help"), "na.help");
  g_menu_append (menu, _("_About"), "na.about");

  nexaris_panel_applet_setup_menu (Nexaris_PANEL_APPLET (applet), G_MENU_MODEL (menu));
  g_object_unref (menu);

  setup_gsettings (applet);

  /* load min icon size */
  gsettings_changed_min_icon_size (applet->priv->settings, KEY_MIN_ICON_SIZE, applet);

  applet->priv->builder = gtk_builder_new ();
  gtk_builder_set_translation_domain (applet->priv->builder, GETTEXT_PACKAGE);
  gtk_builder_add_from_resource (applet->priv->builder, NA_RESOURCE_PATH "notification-area-preferences-dialog.ui", NULL);
}

static void
na_tray_applet_dispose (GObject *object)
{
  g_clear_object (&NA_TRAY_APPLET (object)->priv->settings);
#ifdef PROVIDE_WATCHER_SERVICE
  g_clear_object (&NA_TRAY_APPLET (object)->priv->sn_watcher);
#endif

  g_clear_object (&NA_TRAY_APPLET (object)->priv->builder);
  g_clear_pointer (&NA_TRAY_APPLET (object)->priv->dialog, g_free);

  G_OBJECT_CLASS (na_tray_applet_parent_class)->dispose (object);
}

static void
na_tray_applet_change_background(NexarisPanelApplet* panel_applet, NexarisPanelAppletBackgroundType type, GdkRGBA* color, cairo_pattern_t* pattern)
{
  NaTrayApplet *applet = NA_TRAY_APPLET (panel_applet);

  if (parent_class_change_background) {
    parent_class_change_background (panel_applet, type, color, pattern);
  }

  if (applet->priv->grid)
    na_grid_force_redraw (NA_GRID (applet->priv->grid));
}

static void
na_tray_applet_change_orient (NexarisPanelApplet       *panel_applet,
                              NexarisPanelAppletOrient  orient)
{
  NaTrayApplet *applet = NA_TRAY_APPLET (panel_applet);

  if (parent_class_change_orient)
    parent_class_change_orient (panel_applet, orient);

  if (!applet->priv->grid)
    return;

  gtk_orientable_set_orientation (GTK_ORIENTABLE (applet->priv->grid),
                                  get_gtk_orientation_from_applet_orient (orient));
}

static gboolean
na_tray_applet_focus (GtkWidget        *widget,
                      GtkDirectionType  direction)
{
  NaTrayApplet *applet = NA_TRAY_APPLET (widget);

  /* We let the grid handle the focus movement because we behave more like a
   * container than a single applet.  But if focus didn't move, we let the
   * applet do its thing. */
  if (gtk_widget_child_focus (applet->priv->grid, direction))
    return TRUE;

  if (GTK_WIDGET_CLASS (na_tray_applet_parent_class)->focus)
    return GTK_WIDGET_CLASS (na_tray_applet_parent_class)->focus (widget, direction);

  return FALSE;
}

static void
na_tray_applet_class_init (NaTrayAppletClass *class)
{
  GObjectClass     *object_class = G_OBJECT_CLASS (class);
  GtkWidgetClass   *widget_class = GTK_WIDGET_CLASS (class);
  NexarisPanelAppletClass *applet_class = Nexaris_PANEL_APPLET_CLASS (class);

  object_class->dispose = na_tray_applet_dispose;

  parent_class_realize = widget_class->realize;
  widget_class->realize = na_tray_applet_realize;

  parent_class_change_background = applet_class->change_background;
  applet_class->change_background = na_tray_applet_change_background;

  widget_class->focus = na_tray_applet_focus;

  parent_class_change_orient = applet_class->change_orient;
  applet_class->change_orient = na_tray_applet_change_orient;

  gtk_widget_class_set_css_name (widget_class, "na-tray-applet");
}

static void
na_tray_applet_init (NaTrayApplet *applet)
{
  NexarisPanelAppletOrient orient;

  applet->priv = na_tray_applet_get_instance_private (applet);

#ifdef PROVIDE_WATCHER_SERVICE
  applet->priv->sn_watcher = sn_watcher_service_ref ();
#endif

  orient = nexaris_panel_applet_get_orient (Nexaris_PANEL_APPLET (applet));
  applet->priv->grid = na_grid_new (get_gtk_orientation_from_applet_orient (orient));

  /* GTK4: gtk_box_append() does not set expand; match the old
   * gtk_container_add() packing (expand + fill). */
  gtk_widget_set_hexpand (GTK_WIDGET (applet->priv->grid), TRUE);
  gtk_widget_set_vexpand (GTK_WIDGET (applet->priv->grid), TRUE);
  gtk_box_append (GTK_BOX (applet), GTK_WIDGET (applet->priv->grid));
  gtk_widget_set_visible (GTK_WIDGET (applet->priv->grid), TRUE);

  gtk_accessible_update_property (GTK_ACCESSIBLE (applet),
                                  GTK_ACCESSIBLE_PROPERTY_LABEL,
                                  _("Panel Notification Area"), -1);

  nexaris_panel_applet_set_flags (Nexaris_PANEL_APPLET (applet),
                          Nexaris_PANEL_APPLET_HAS_HANDLE|Nexaris_PANEL_APPLET_EXPAND_MINOR);
}

static gboolean
applet_factory (NexarisPanelApplet *applet,
                const gchar *iid,
                gpointer     user_data)
{
  if (!(strcmp (iid, "NotificationArea") == 0 ||
        strcmp (iid, "SystemTrayApplet") == 0))
    return FALSE;

#ifndef NOTIFICATION_AREA_INPROCESS
  gtk_window_set_default_icon_name (NOTIFICATION_AREA_ICON);
#endif

  gtk_widget_set_visible (GTK_WIDGET (applet), TRUE);

  return TRUE;
}

#ifdef NOTIFICATION_AREA_INPROCESS
	Nexaris_PANEL_APPLET_IN_PROCESS_FACTORY ("NotificationAreaAppletFactory",
				 NA_TYPE_TRAY_APPLET,
				 "NotificationArea",
				 applet_factory,
				 NULL)
#else
	Nexaris_PANEL_APPLET_OUT_PROCESS_FACTORY ("NotificationAreaAppletFactory",
				  NA_TYPE_TRAY_APPLET,
				  "NotificationArea",
				  applet_factory,
				  NULL)
#endif
