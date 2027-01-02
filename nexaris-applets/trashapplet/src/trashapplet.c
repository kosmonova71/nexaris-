/* -*- mode: c; c-basic-offset: 8 -*-
 * trashapplet.c
 *
 * Copyright (c) 2004  Michiel Sikkes <michiel@eyesopened.nl>,
 *               2004  Emmanuele Bassi <ebassi@gmail.com>
 *               2008  Ryan Lortie <desrt@desrt.ca>
 *                     Matthias Clasen <mclasen@redhat.com>
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License as
 * published by the Free Software Foundation; either version 2 of the
 * License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
 */

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include <string.h>

#include <glib/gi18n-lib.h>
#include <gtk/gtk.h>
#include <gdk/gdkkeysyms.h>
#include <gio/gio.h>
#include <nexaris-panel-applet.h>

#include "trash-empty.h"

#define TRASH_TYPE_APPLET (trash_applet_get_type ())

G_DECLARE_FINAL_TYPE (TrashApplet, trash_applet,
                      TRASH, APPLET, NexarisPanelApplet)

struct _TrashApplet
{
  NexarisPanelApplet applet;

  GFileMonitor *trash_monitor;
  GFile *trash;

  GtkImage *image;
  GIcon *icon;
  gint items;
};

G_DEFINE_TYPE (TrashApplet, trash_applet, PANEL_TYPE_APPLET);

static void trash_applet_do_empty    (GtkAction   *action,
                                      TrashApplet *applet);
static void trash_applet_show_about  (GtkAction   *action,
                                      TrashApplet *applet);
static void trash_applet_open_folder (GtkAction   *action,
                                      TrashApplet *applet);
static void trash_applet_show_help   (GtkAction   *action,
                                      TrashApplet *applet);

static gboolean trash_applet_button_release (GtkWidget      *widget,
                                             GdkEventButton *event);
static gboolean trash_applet_key_press      (GtkWidget   *widget,
                                             GdkEventKey *event);
static GdkDragAction trash_applet_drag_enter (GtkDropTarget *target,
                                              gdouble        x,
                                              gdouble        y,
                                              GdkDragAction  action,
                                              gpointer       user_data);
static gboolean trash_applet_drag_drop     (GtkDropTarget *target,
                                            const GValue  *value,
                                            gdouble        x,
                                            gdouble        y,
                                            gpointer       user_data);
static gboolean confirm_delete_immediately (GtkWidget *parent_view,
                                            gint num_files,
                                            gboolean all);

static const GtkActionEntry trash_applet_menu_actions [] = {
	{ "EmptyTrash", "edit-clear-all", N_("_Empty Trash"),
	  NULL, NULL,
	  G_CALLBACK (trash_applet_do_empty) },
	{ "OpenTrash", "document-open", N_("_Open Trash"),
	  NULL, NULL,
	  G_CALLBACK (trash_applet_open_folder) },
	{ "HelpTrash", "help-browser", N_("_Help"),
	  NULL, NULL,
	  G_CALLBACK (trash_applet_show_help) },
	{ "AboutTrash", "help-about", N_("_About"),
	  NULL, NULL,
	  G_CALLBACK (trash_applet_show_about) }
};

static void
trash_applet_monitor_changed (TrashApplet *applet)
{
  GError *error = NULL;
  GFileInfo *info;
  GIcon *icon;
  AtkObject *atk_obj;
  gint items;

  info = g_file_query_info (applet->trash,
                            G_FILE_ATTRIBUTE_STANDARD_ICON","
                            G_FILE_ATTRIBUTE_TRASH_ITEM_COUNT,
                            0, NULL, &error);

  atk_obj = gtk_widget_get_accessible (GTK_WIDGET (applet));

  if (!info)
    {
      g_critical ("could not query trash:/: '%s'", error->message);
      g_error_free (error);

      return;
    }

  icon = g_file_info_get_icon (info);
  items = g_file_info_get_attribute_uint32 (info,
                                            G_FILE_ATTRIBUTE_TRASH_ITEM_COUNT);

  if (!g_icon_equal (icon, applet->icon))
    {
      /* note: the size is meaningless here,
       * since we do set_pixel_size() later
       */
      gtk_image_set_from_gicon (GTK_IMAGE (applet->image), icon);

      if (applet->icon)
        g_object_unref (applet->icon);

      applet->icon = g_object_ref (icon);
    }

  if (items != applet->items)
    {
      char *text;

      if (items)
        {
          text = g_strdup_printf (dngettext (GETTEXT_PACKAGE,
                                             "%d Item in Trash",
                                             "%d Items in Trash",
                                             items), items);
        }
      else
        text = g_strdup (_("No Items in Trash"));

      gtk_widget_set_tooltip_text (GTK_WIDGET (applet), text);
      atk_object_set_description (atk_obj, text);
      g_free (text);

      applet->items = items;
    }

  g_object_unref (info);
}

static void
trash_applet_set_icon_size (TrashApplet *applet,
                            gint         size)
{
  /* copied from button-widget.c in the panel */
  if (size < 22)
    size = 16;
  else if (size < 24)
    size = 22;
  else if (size < 32)
    size = 24;
  else if (size < 48)
    size = 32;
  else
    size = 48;

  /* GtkImage already contains a check to do nothing if it's the same */
  gtk_image_set_pixel_size (applet->image, size);
}

static void
trash_applet_size_allocate (GtkWidget *widget,
                            int        width,
                            int        height,
                            int        baseline)
{
  TrashApplet *applet = TRASH_APPLET (widget);

  GTK_WIDGET_CLASS (trash_applet_parent_class)
    ->size_allocate (widget, width, height, baseline);

  switch (nexaris_panel_applet_get_orient (Nexaris_PANEL_APPLET (applet)))
  {
    case Nexaris_PANEL_APPLET_ORIENT_LEFT:
    case Nexaris_PANEL_APPLET_ORIENT_RIGHT:
      trash_applet_set_icon_size (applet, width);
      break;

    case Nexaris_PANEL_APPLET_ORIENT_UP:
    case Nexaris_PANEL_APPLET_ORIENT_DOWN:
      trash_applet_set_icon_size (applet, height);
      break;
  }

}

static void
trash_applet_dispose (GObject *object)
{
  TrashApplet *applet = TRASH_APPLET (object);

  if (applet->trash_monitor)
    g_object_unref (applet->trash_monitor);
  applet->trash_monitor = NULL;

  if (applet->trash)
    g_object_unref (applet->trash);
  applet->trash = NULL;

  if (applet->image)
    g_object_unref (applet->image);
  applet->image = NULL;

  if (applet->icon)
    g_object_unref (applet->icon);
  applet->icon = NULL;

  G_OBJECT_CLASS (trash_applet_parent_class)->dispose (object);
}

static void
trash_applet_init (TrashApplet *applet)
{
  GtkDropTarget *drop_target;

  /* needed to clamp ourselves to the panel size */
  nexaris_panel_applet_set_flags (Nexaris_PANEL_APPLET (applet), Nexaris_PANEL_APPLET_EXPAND_MINOR);

  /* GTK4 removed the widget *_event class vfuncs; install the
   * equivalent event controllers instead. */
  nexarisapplets_compat_connect_button_press ((gpointer) applet,
                                           G_CALLBACK (trash_applet_button_release),
                                           NULL);
  nexarisapplets_compat_connect_key_press ((gpointer) applet,
                                        G_CALLBACK (trash_applet_key_press),
                                        NULL);

  /* setup drag and drop (GTK4 GtkDropTarget for file/URI drops) */
  drop_target = gtk_drop_target_new (GDK_TYPE_FILE_LIST, GDK_ACTION_MOVE);
  g_signal_connect (drop_target, "enter",
                    G_CALLBACK (trash_applet_drag_enter), applet);
  g_signal_connect (drop_target, "drop",
                    G_CALLBACK (trash_applet_drag_drop), applet);
  gtk_widget_add_controller (GTK_WIDGET (applet),
                             GTK_EVENT_CONTROLLER (drop_target));

  /* setup the image */
  applet->image = g_object_ref_sink (GTK_IMAGE (gtk_image_new ()));
  gtk_container_add (GTK_CONTAINER (applet),
                     GTK_WIDGET (applet->image));
  gtk_widget_set_visible (GTK_WIDGET (applet->image), TRUE);

  /* setup the trash backend */
  applet->trash = g_file_new_for_uri ("trash:/");
  applet->trash_monitor = g_file_monitor_file (applet->trash, 0, NULL, NULL);
  g_signal_connect_swapped (applet->trash_monitor, "changed",
                            G_CALLBACK (trash_applet_monitor_changed),
                            applet);

  applet->items = -1;
  trash_applet_monitor_changed (applet);
}

#define PANEL_SCHEMA "org.nexaris.panel"
#define PANEL_ENABLE_ANIMATIONS "enable-animations"
static gboolean
trash_applet_button_release (GtkWidget      *widget,
                             GdkEventButton *event)
{
  TrashApplet *applet = TRASH_APPLET (widget);
  static GSettings *settings;

  if (settings == NULL)
    settings = g_settings_new (PANEL_SCHEMA);

  if (event->button == 2)
    return FALSE;

  if ((event->button == 1) && (event->n_press <= 1))
    {
      trash_applet_open_folder (NULL, applet);
      return TRUE;
    }

  return FALSE;
}
static gboolean
trash_applet_key_press (GtkWidget   *widget,
                        GdkEventKey *event)
{
  TrashApplet *applet = TRASH_APPLET (widget);

  switch (event->keyval)
    {
     case GDK_KEY_KP_Enter:
     case GDK_KEY_ISO_Enter:
     case GDK_KEY_3270_Enter:
     case GDK_KEY_Return:
     case GDK_KEY_space:
     case GDK_KEY_KP_Space:
      trash_applet_open_folder (NULL, applet);
      return TRUE;

     default:
      break;
    }

  return FALSE;
}

static GdkDragAction
trash_applet_drag_enter (GtkDropTarget *target,
                         gdouble        x,
                         gdouble        y,
                         GdkDragAction  action,
                         gpointer       user_data)
{
  /* Accept file/URI drops as moves; non-file drags never reach this
   * target because the drop target only advertises GDK_TYPE_FILE_LIST. */
  return (action & GDK_ACTION_MOVE) ? GDK_ACTION_MOVE : 0;
}

static gboolean
trash_applet_trash_files (GtkWidget *widget, GSList *files)
{
  GList *trashed = NULL;
  GList *untrashable = NULL;
  GList *l;
  GSList *s;
  GError *error = NULL;
  gboolean retval = FALSE;

  for (s = files; s; s = s->next)
    {
      GFile *file = s->data;

      if (!g_file_trash (file, NULL, NULL))
        untrashable = g_list_prepend (untrashable, g_object_ref (file));
      else
        {
          trashed = g_list_prepend (trashed, g_object_ref (file));
          retval = TRUE;
        }
    }

  if (untrashable)
    {
      if (confirm_delete_immediately (widget,
                                      g_list_length (untrashable),
                                      trashed == NULL))
        {
          for (l = untrashable; l; l = l->next)
            {
              if (!g_file_delete (l->data, NULL, &error))
                {
                  g_clear_error (&error);
                }
            }
        }
    }

  g_list_free_full (untrashable, g_object_unref);
  g_list_free_full (trashed, g_object_unref);

  return retval;
}

static gboolean
trash_applet_drag_drop (GtkDropTarget *target,
                        const GValue  *value,
                        gdouble        x,
                        gdouble        y,
                        gpointer       user_data)
{
  TrashApplet *applet = TRASH_APPLET (user_data);
  GdkFileList *file_list;
  GSList *files;
  gboolean retval;

  file_list = g_value_get_boxed (value);
  if (!file_list)
    return FALSE;

  files = gdk_file_list_get_files (file_list);
  retval = trash_applet_trash_files (GTK_WIDGET (applet), files);
  g_slist_free (files);

  return retval;
}

/* TODO - Must HIGgify this dialog */
static void
error_dialog (TrashApplet *applet, const gchar *error, ...)
{
  va_list args;
  gchar *error_string;

  g_return_if_fail (error != NULL);

  va_start (args, error);
  error_string = g_strdup_vprintf (error, args);
  va_end (args);

  nexarisapplets_show_error (NULL, _("Error"), error_string);
  g_free (error_string);
}

static void
trash_applet_do_empty (GtkAction   *action,
                       TrashApplet *applet)
{
  trash_empty (GTK_WIDGET (applet));
}

static void
trash_applet_open_folder (GtkAction   *action,
                          TrashApplet *applet)
{
  GError *err = NULL;

  gtk_show_uri_on_window (NULL,
                          "trash:",
                          gtk_get_current_event_time (),
                          &err);

  if (err)
    {
      error_dialog (applet, _("Error while spawning caja:\n%s"),
      err->message);
      g_error_free (err);
    }
}

static void
trash_applet_show_help (GtkAction   *action,
                        TrashApplet *applet)
{
  GError *err = NULL;

  /* FIXME - Actually, we need a user guide */
  gtk_show_uri_on_window (NULL,
                          "help:nexaris-trashapplet",
                          gtk_get_current_event_time (),
                          &err);

  if (err)
    {
      error_dialog (applet,
                    _("There was an error displaying help: %s"),
                    err->message);
      g_error_free (err);
    }
}

static void
trash_applet_show_about (GtkAction   *action,
                         TrashApplet *applet)
{
  static const char *authors[] = {
    "Michiel Sikkes <michiel@eyesopened.nl>",
    "Emmanuele Bassi <ebassi@gmail.com>",
    "Sebastian Bacher <seb128@canonical.com>",
    "James Henstridge <james.henstridge@canonical.com>",
    "Ryan Lortie <desrt@desrt.ca>",
    NULL
  };

  static const char *documenters[] = {
    "Michiel Sikkes <michiel@eyesopened.nl>",
    N_("Nexaris Documentation Team"),
    NULL
  };

#ifdef ENABLE_NLS
  const char **p;
  for (p = documenters; *p; ++p)
    *p = _(*p);
#endif

  GtkWidget *about = g_object_new (GTK_TYPE_ABOUT_DIALOG,
                         "program-name", _("Trash Applet"),
                         "title", _("About Trash Applet"),
                         "version", VERSION,
                         "copyright", _("Copyright \xc2\xa9 2004 Michiel Sikkes\n"
                                        "Copyright \xc2\xa9 2008 Ryan Lortie\n"
                                        "Copyright \xc2\xa9 2012-2021 Nexaris developers"),
                         "comments", _("A Nexaris trash bin that lives in your panel. "
                                       "You can use it to view the trash or drag "
                                       "and drop items into the trash."),
                         "authors", authors,
                         "documenters", documenters,
                         "translator-credits", _("translator-credits"),
                         "logo_icon_name", "user-trash-full",
                         NULL);

    g_signal_connect_swapped (about, "response",
                              G_CALLBACK (gtk_widget_destroy), about);
    gtk_widget_set_visible (about, TRUE);
}

typedef struct {
    GtkWidget *window;
    GMainLoop *loop;
    int response;
} ConfirmData;

static void
confirm_cancel_clicked (GtkButton *button, gpointer data)
{
    ConfirmData *d = data;
    d->response = GTK_RESPONSE_CANCEL;
    g_main_loop_quit (d->loop);
}

static void
confirm_delete_clicked (GtkButton *button, gpointer data)
{
    ConfirmData *d = data;
    d->response = GTK_RESPONSE_YES;
    g_main_loop_quit (d->loop);
}

static gboolean
confirm_delete_immediately (GtkWidget *parent_view,
                            gint num_files,
                            gboolean all)
{
    GtkWidget *dialog, *hbox, *vbox, *image, *label, *buttons;
    GtkRoot *root;
    gchar *str, *prompt, *detail;
    ConfirmData data;

    dialog = gtk_window_new (GTK_WINDOW_TOPLEVEL);
    atk_object_set_role (gtk_widget_get_accessible (dialog), ATK_ROLE_ALERT);
    gtk_window_set_title (GTK_WINDOW (dialog), _("Delete Immediately?"));
    gtk_container_set_border_width (GTK_CONTAINER (dialog), 5);
    gtk_window_set_resizable (GTK_WINDOW (dialog), FALSE);

    root = gtk_widget_get_root (parent_view);
    if (GTK_IS_WINDOW (root))
        gtk_window_set_transient_for (GTK_WINDOW (dialog), GTK_WINDOW (root));
    gtk_window_set_modal (GTK_WINDOW (dialog), TRUE);

    GtkWidget *content = gtk_box_new (GTK_ORIENTATION_VERTICAL, 14);
    gtk_window_set_child (GTK_WINDOW (dialog), content);

    gtk_box_set_spacing (GTK_BOX (content), 14);

    hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 12);
    gtk_container_set_border_width (GTK_CONTAINER (hbox), 5);
    gtk_widget_set_visible (hbox, TRUE);
    gtk_box_pack_start (GTK_BOX (content), hbox, FALSE, FALSE, 0);

    image = gtk_image_new_from_icon_name ("dialog-question", GTK_ICON_SIZE_DIALOG);
    gtk_widget_set_halign (image, GTK_ALIGN_CENTER);
    gtk_widget_set_valign (image, GTK_ALIGN_START);
    gtk_widget_set_visible (image, TRUE);
    gtk_box_pack_start (GTK_BOX (hbox), image, FALSE, FALSE, 0);

    vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 12);
    gtk_box_pack_start (GTK_BOX (hbox), vbox, TRUE, TRUE, 0);
    gtk_widget_set_visible (vbox, TRUE);

    if (all)
    {
        prompt = _("Cannot move items to trash, do you want to delete them immediately?");
        detail = g_strdup_printf ("None of the %d selected items can be moved to the Trash", num_files);
    }
    else
    {
        prompt = _("Cannot move some items to trash, do you want to delete these immediately?");
        detail = g_strdup_printf ("%d of the selected items cannot be moved to the Trash", num_files);
    }

    str = g_strconcat ("<span weight=\"bold\" size=\"larger\">",
                       prompt, "</span>", NULL);
    label = gtk_label_new (str);
    gtk_label_set_use_markup (GTK_LABEL (label), TRUE);
    gtk_label_set_justify (GTK_LABEL (label), GTK_JUSTIFY_LEFT);
    gtk_label_set_line_wrap (GTK_LABEL (label), TRUE);
    gtk_label_set_xalign (GTK_LABEL (label), 0.0);
    gtk_box_pack_start (GTK_BOX (vbox), label, FALSE, FALSE, 0);
    gtk_widget_set_visible (label, TRUE);
    g_free (str);

    label = gtk_label_new (detail);
    gtk_label_set_justify (GTK_LABEL (label), GTK_JUSTIFY_LEFT);
    gtk_label_set_line_wrap (GTK_LABEL (label), TRUE);
    gtk_label_set_xalign (GTK_LABEL (label), 0.0);
    gtk_box_pack_start (GTK_BOX (vbox), label, FALSE, FALSE, 0);
    gtk_widget_set_visible (label, TRUE);
    g_free (detail);

    buttons = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 12);
    gtk_box_pack_end (GTK_BOX (content), buttons, FALSE, FALSE, 0);

    GtkWidget *cancel = gtk_button_new_with_label (_("_Cancel"));
    GtkWidget *delete = gtk_button_new_with_label (_("_Delete"));
    gtk_box_pack_start (GTK_BOX (buttons), cancel, FALSE, FALSE, 0);
    gtk_box_pack_start (GTK_BOX (buttons), delete, FALSE, FALSE, 0);

    data.window = dialog;
    data.loop = g_main_loop_new (NULL, FALSE);
    data.response = GTK_RESPONSE_CANCEL;

    g_signal_connect (cancel, "clicked", G_CALLBACK (confirm_cancel_clicked), &data);
    g_signal_connect (delete, "clicked", G_CALLBACK (confirm_delete_clicked), &data);

    gtk_widget_show (dialog);
    gtk_window_present (GTK_WINDOW (dialog));
    g_main_loop_run (data.loop);
    g_main_loop_unref (data.loop);
    gtk_widget_destroy (dialog);

    return data.response == GTK_RESPONSE_YES;
}

static void
trash_applet_class_init (TrashAppletClass *class)
{
  GObjectClass *gobject_class = G_OBJECT_CLASS (class);
  GtkWidgetClass *widget_class = GTK_WIDGET_CLASS (class);

  gobject_class->dispose = trash_applet_dispose;
  widget_class->size_allocate = trash_applet_size_allocate;
  /* GTK4 removed the button/key/drag class vfuncs; the equivalent
   * event controllers are installed in trash_applet_init(). */
}

static gboolean
trash_applet_factory (NexarisPanelApplet *applet,
                      const gchar *iid,
                      gpointer     data)
{
  gboolean retval = FALSE;

  if (!strcmp (iid, "TrashApplet"))
    {
      AtkObject *atk_obj;
      GtkActionGroup *action_group;

#ifndef ENABLE_IN_PROCESS
      g_set_application_name (_("Trash Applet"));
      gtk_window_set_default_icon_name ("user-trash");
#endif

      /* Set up the menu */
      action_group = gtk_action_group_new ("Trash Applet Actions");
      gtk_action_group_set_translation_domain (action_group, GETTEXT_PACKAGE);
      gtk_action_group_add_actions (action_group,
				    trash_applet_menu_actions,
				    G_N_ELEMENTS (trash_applet_menu_actions),
				    applet);
      nexarisapplets_panel_setup_menu_from_resource (applet,
                                                  GRESOURCE "trashapplet-menu.xml",
                                                  action_group);
      g_object_unref (action_group);

      atk_obj = gtk_widget_get_accessible (GTK_WIDGET (applet));

      if (GTK_IS_ACCESSIBLE (atk_obj)) {
          atk_object_set_name (atk_obj, _("Trash Applet"));
      }

      gtk_widget_set_visible (GTK_WIDGET (applet), TRUE);

      retval = TRUE;
  }

  return retval;
}

PANEL_APPLET_FACTORY ("TrashAppletFactory",
		      TRASH_TYPE_APPLET,
		      "TrashApplet",
		      trash_applet_factory,
		      NULL)
