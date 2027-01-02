/*
 * Copyright (C) 2009 Red Hat, Inc.
 * Copyright (C) 2012-2021 nexaris  Developers
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General
 * Public License along with this library; if not, write to the
 * Free Software Foundation, Inc., 51 Franklin Street, Fifth Floor,
 * Boston, MA 02110-1301, USA.
 *
 * Author: David Zeuthen <davidz@redhat.com>
 */

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#define _GNU_SOURCE
#include <unistd.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <pwd.h>
#include <errno.h>

#include <glib/gi18n-lib.h>
#include <gtk/gtk.h>

#include "polkitnexarisauthenticationdialog.h"

#define RESPONSE_USER_SELECTED 1001

struct _PolkitNexarisAuthenticationDialogPrivate
{
  GtkWidget *user_combobox;
  GtkWidget *prompt_label;
  GtkWidget *password_entry;
  GtkWidget *auth_button;
  GtkWidget *cancel_button;
  GtkWidget *info_label;
  GtkWidget *grid_password;

  gchar *message;
  gchar *action_id;
  gchar *vendor;
  gchar *vendor_url;
  gchar *icon_name;
  PolkitDetails *details;

  gchar **users;
  gchar *selected_user;

  gboolean is_running;

  GListStore *store;
};

G_DEFINE_TYPE_WITH_PRIVATE (PolkitNexarisAuthenticationDialog, polkit_nexaris_authentication_dialog, GTK_TYPE_DIALOG);

enum {
  PROP_0,
  PROP_ACTION_ID,
  PROP_VENDOR,
  PROP_VENDOR_URL,
  PROP_ICON_NAME,
  PROP_MESSAGE,
  PROP_DETAILS,
  PROP_USERS,
  PROP_SELECTED_USER,
};

static void
user_dropdown_selected (GtkDropDown *dropdown,
                        GParamSpec  *pspec,
                        gpointer     user_data)
{
  PolkitNexarisAuthenticationDialog *dialog = POLKIT_Nexaris_AUTHENTICATION_DIALOG (user_data);
  guint selected;

  selected = gtk_drop_down_get_selected (dropdown);

  if (selected == GTK_INVALID_LIST_POSITION || selected == 0)
    {
      g_clear_pointer (&dialog->priv->selected_user, g_free);
      gtk_widget_set_sensitive (dialog->priv->prompt_label, FALSE);
      gtk_widget_set_sensitive (dialog->priv->password_entry, FALSE);
      gtk_widget_set_sensitive (dialog->priv->auth_button, FALSE);
      return;
    }

  {
    GListStore *store = dialog->priv->store;
    GObject *item = g_list_model_get_item (G_LIST_MODEL (store), selected);
    gchar *username = NULL;

    g_object_get (item, "username", &username, NULL);

    g_free (dialog->priv->selected_user);
    dialog->priv->selected_user = username;

    g_object_notify (G_OBJECT (dialog), "selected-user");

    gtk_dialog_response (GTK_DIALOG (dialog), RESPONSE_USER_SELECTED);

    gtk_widget_set_sensitive (dialog->priv->prompt_label, TRUE);
    gtk_widget_set_sensitive (dialog->priv->password_entry, TRUE);
    gtk_widget_set_sensitive (dialog->priv->auth_button, TRUE);

    g_object_unref (item);
  }
}

#if HAVE_ACCOUNTSSERVICE
static GdkPaintable *
get_user_icon (char *username)
{
  GError *error;
  GDBusConnection *connection;
  GVariant *find_user_result;
  GVariant *get_icon_result;
  GVariant *icon_result_variant;
  const gchar *user_path;
  const gchar *icon_filename;
  GdkPaintable *paintable = NULL;

  error = NULL;
  connection = g_bus_get_sync (G_BUS_TYPE_SYSTEM, NULL, &error);

  if (connection == NULL)
    {
      g_warning ("Unable to connect to system bus: %s", error->message);
      g_error_free (error);
      return NULL;
    }

  find_user_result = g_dbus_connection_call_sync (connection,
                                           "org.freedesktop.Accounts",
                                           "/org/freedesktop/Accounts",
                                           "org.freedesktop.Accounts",
                                           "FindUserByName",
                                           g_variant_new ("(s)",
                                           username),
                                           G_VARIANT_TYPE ("(o)"),
                                           G_DBUS_CALL_FLAGS_NONE,
                                           -1,
                                           NULL,
                                           &error);

  if (find_user_result == NULL)
    {
      g_warning ("Accounts couldn't find user: %s", error->message);
      g_error_free (error);
      g_object_unref (connection);
      return NULL;
    }

  user_path = g_variant_get_string (g_variant_get_child_value (find_user_result, 0),
                                    NULL);

  get_icon_result = g_dbus_connection_call_sync (connection,
                                                 "org.freedesktop.Accounts",
                                                 user_path,
                                                 "org.freedesktop.DBus.Properties",
                                                 "Get",
                                                 g_variant_new ("(ss)",
                                                                "org.freedesktop.Accounts.User",
                                                                "IconFile"),
                                                 G_VARIANT_TYPE ("(v)"),
                                                 G_DBUS_CALL_FLAGS_NONE,
                                                 -1,
                                                 NULL,
                                                 &error);

  g_variant_unref (find_user_result);

  if (get_icon_result == NULL)
    {
      g_warning ("Accounts couldn't find user icon: %s", error->message);
      g_error_free (error);
      g_object_unref (connection);
      return NULL;
    }

  g_variant_get_child (get_icon_result, 0, "v", &icon_result_variant);
  icon_filename = g_variant_get_string (icon_result_variant, NULL);

  if (icon_filename == NULL)
    {
      g_warning ("Accounts didn't return a valid filename for user icon");
    }
  else
    {
      paintable = gdk_texture_new_from_filename (icon_filename, &error);
      if (paintable == NULL)
        {
          g_warning ("Couldn't open user icon: %s", error->message);
          g_error_free (error);
        }
    }

  g_variant_unref (icon_result_variant);
  g_variant_unref (get_icon_result);
  g_object_unref (connection);

  return paintable;
}
#else
static GdkPaintable *
get_user_icon (char *username)
{
  GdkPaintable *paintable = NULL;
  struct passwd *passwd;

  passwd = getpwnam (username);
  if (passwd != NULL && passwd->pw_dir != NULL)
    {
      gchar *path;
      path = g_strdup_printf ("%s/.face", passwd->pw_dir);
      paintable = GDK_PAINTABLE (gdk_texture_new_from_filename (path, NULL));
      g_free (path);
    }

  return paintable;
}
#endif /* HAVE_ACCOUNTSSERVICE */

typedef struct _UserItem {
  GObject parent_instance;
  gchar *name;
  gchar *username;
  GdkPaintable *icon;
} UserItem;

typedef struct _UserItemClass {
  GObjectClass parent_class;
} UserItemClass;

GType user_item_get_type (void);

G_DEFINE_TYPE (UserItem, user_item, G_TYPE_OBJECT)

#define USER_ITEM_TYPE (user_item_get_type ())
#define USER_ITEM(o)   (G_TYPE_CHECK_INSTANCE_CAST ((o), USER_ITEM_TYPE, UserItem))

enum {
  USER_ITEM_PROP_0,
  USER_ITEM_PROP_NAME,
  USER_ITEM_PROP_USERNAME,
  USER_ITEM_PROP_ICON,
  USER_ITEM_PROP_LAST
};

static GParamSpec *user_item_properties[USER_ITEM_PROP_LAST];

static void
user_item_set_property (GObject      *object,
                        guint         prop_id,
                        const GValue *value,
                        GParamSpec   *pspec)
{
  UserItem *item = USER_ITEM (object);

  switch (prop_id)
    {
    case USER_ITEM_PROP_NAME:
      g_clear_pointer (&item->name, g_free);
      item->name = g_value_dup_string (value);
      break;
    case USER_ITEM_PROP_USERNAME:
      g_clear_pointer (&item->username, g_free);
      item->username = g_value_dup_string (value);
      break;
    case USER_ITEM_PROP_ICON:
      g_clear_object (&item->icon);
      item->icon = g_value_dup_object (value);
      break;
    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
      break;
    }
}

static void
user_item_get_property (GObject    *object,
                        guint       prop_id,
                        GValue     *value,
                        GParamSpec *pspec)
{
  UserItem *item = USER_ITEM (object);

  switch (prop_id)
    {
    case USER_ITEM_PROP_NAME:
      g_value_set_string (value, item->name);
      break;
    case USER_ITEM_PROP_USERNAME:
      g_value_set_string (value, item->username);
      break;
    case USER_ITEM_PROP_ICON:
      g_value_set_object (value, item->icon);
      break;
    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
      break;
    }
}

static void
user_item_dispose (GObject *object)
{
  UserItem *item = USER_ITEM (object);

  g_clear_pointer (&item->name, g_free);
  g_clear_pointer (&item->username, g_free);
  g_clear_object (&item->icon);

  G_OBJECT_CLASS (user_item_parent_class)->dispose (object);
}

static void
user_item_class_init (UserItemClass *klass)
{
  GObjectClass *gobject_class = G_OBJECT_CLASS (klass);

  gobject_class->set_property = user_item_set_property;
  gobject_class->get_property = user_item_get_property;
  gobject_class->dispose = user_item_dispose;

  user_item_properties[USER_ITEM_PROP_NAME] =
    g_param_spec_string ("name", NULL, NULL, NULL,
                         G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS);
  user_item_properties[USER_ITEM_PROP_USERNAME] =
    g_param_spec_string ("username", NULL, NULL, NULL,
                         G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS);
  user_item_properties[USER_ITEM_PROP_ICON] =
    g_param_spec_object ("icon", NULL, NULL, GDK_TYPE_PAINTABLE,
                         G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS);
  g_object_class_install_properties (gobject_class, USER_ITEM_PROP_LAST,
                                     user_item_properties);
}

static void
user_item_init (UserItem *item)
{
}

static void
user_dropdown_setup (GtkSignalListItemFactory *factory,
                     GtkListItem              *list_item,
                     gpointer                  user_data)
{
  GtkWidget *box;
  GtkWidget *image;
  GtkWidget *label;

  box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
  gtk_widget_set_hexpand (box, TRUE);

  image = gtk_image_new ();
  gtk_widget_set_halign (image, GTK_ALIGN_START);
  gtk_widget_set_valign (image, GTK_ALIGN_CENTER);
  gtk_box_append (GTK_BOX (box), image);

  label = gtk_label_new (NULL);
  gtk_label_set_xalign (GTK_LABEL (label), 0.0);
  gtk_widget_set_hexpand (label, TRUE);
  gtk_widget_set_valign (label, GTK_ALIGN_CENTER);
  gtk_box_append (GTK_BOX (box), label);

  gtk_list_item_set_child (list_item, box);
}

static void
user_dropdown_bind (GtkSignalListItemFactory *factory,
                    GtkListItem              *list_item,
                    gpointer                  user_data)
{
  GtkWidget *box;
  GtkWidget *image;
  GtkWidget *label;
  GObject *item;
  UserItem *user_item;
  GdkPaintable *icon;

  box = gtk_list_item_get_child (list_item);
  image = gtk_widget_get_first_child (GTK_WIDGET (box));
  label = gtk_widget_get_next_sibling (image);

  item = gtk_list_item_get_item (list_item);
  if (item == NULL)
    return;
  user_item = USER_ITEM (item);

  g_object_get (item, "icon", &icon, NULL);
  gtk_image_set_from_paintable (GTK_IMAGE (image), icon);
  g_clear_object (&icon);

  gtk_label_set_text (GTK_LABEL (label), user_item->name);
}

static void
create_user_combobox (PolkitNexarisAuthenticationDialog *dialog)
{
  int n, i, selected_index = 0;
  GtkDropDown *dropdown;
  GtkListItemFactory *factory;
  GListStore *store;
  UserItem *item;

  if (dialog->priv->store != NULL)
    return;

  dropdown = GTK_DROP_DOWN (dialog->priv->user_combobox);
  store = g_list_store_new (USER_ITEM_TYPE);
  dialog->priv->store = store;

  item = g_object_new (USER_ITEM_TYPE,
                       "name", _("Select user..."),
                       "username", NULL,
                       "icon", NULL,
                       NULL);
  g_list_store_append (store, item);
  g_object_unref (item);

  for (i = 0, n = 0; dialog->priv->users[n] != NULL; n++)
  {
      gchar *gecos;
      gchar *real_name;
      GdkPaintable *paintable = NULL;
      struct passwd *passwd;

      /* we're single threaded so this is fine */
      errno = 0;
      passwd = getpwnam (dialog->priv->users[n]);
      if (passwd == NULL)
        {
          g_warning ("Error doing getpwnam(\"%s\"): %s", dialog->priv->users[n], strerror (errno));
          continue;
        }

      if (passwd->pw_gecos != NULL)
        gecos = g_locale_to_utf8 (passwd->pw_gecos, -1, NULL, NULL, NULL);
      else
        gecos = NULL;

      if (gecos != NULL && strlen (gecos) > 0)
        {
          gchar *first_comma;
          first_comma = strchr (gecos, ',');
          if (first_comma != NULL)
            *first_comma = '\0';
        }
      if (gecos != NULL && strlen (gecos) > 0 && strcmp (gecos, dialog->priv->users[n]) != 0)
        real_name = g_strdup_printf (_("%s (%s)"), gecos, dialog->priv->users[n]);
       else
          real_name = g_strdup (dialog->priv->users[n]);
      g_free (gecos);

      paintable = get_user_icon (dialog->priv->users[n]);

      if (paintable == NULL)
        {
        GtkIconTheme *theme = gtk_icon_theme_get_default ();
        paintable = GDK_PAINTABLE (gtk_icon_theme_lookup_icon (theme,
                                                               "stock_person",
                                                               NULL,
                                                               16,
                                                               1,
                                                               GTK_TEXT_DIR_NONE,
                                                               GTK_ICON_LOOKUP_NONE));
        }

      item = g_object_new (USER_ITEM_TYPE,
                           "name", real_name,
                           "username", dialog->priv->users[n],
                           "icon", paintable,
                           NULL);
      g_list_store_append (store, item);
      g_object_unref (item);

      i++;
      if (passwd->pw_uid == getuid ())
        {
          selected_index = i;
          g_free (dialog->priv->selected_user);
          dialog->priv->selected_user = g_strdup (dialog->priv->users[n]);
        }

      g_free (real_name);
      g_clear_object (&paintable);
    }

  factory = gtk_signal_list_item_factory_new ();
  g_signal_connect (factory, "setup", G_CALLBACK (user_dropdown_setup), NULL);
  g_signal_connect (factory, "bind", G_CALLBACK (user_dropdown_bind), NULL);

  gtk_drop_down_set_factory (dropdown, GTK_LIST_ITEM_FACTORY (factory));
  g_object_unref (factory);

  gtk_drop_down_set_selected (dropdown, selected_index);

  g_signal_connect (GTK_WIDGET (dropdown),
                    "notify::selected",
                    G_CALLBACK (user_dropdown_selected),
                    dialog);
}

static GtkWidget *
get_image (PolkitNexarisAuthenticationDialog *dialog)
{
  GtkIconTheme *theme;
  GtkIconPaintable *paintable;
  GtkWidget *image;

  theme = gtk_icon_theme_get_default ();

  if (dialog->priv->icon_name == NULL || strlen (dialog->priv->icon_name) == 0)
    {
      image = gtk_image_new_from_icon_name ("dialog-password");
      return image;
    }

  paintable = gtk_icon_theme_lookup_icon (theme,
                                          dialog->priv->icon_name,
                                          NULL,
                                          48, 1,
                                          GTK_TEXT_DIR_NONE,
                                          GTK_ICON_LOOKUP_NONE);
  if (paintable == NULL)
    {
      g_warning ("No icon for themed icon with name '%s'", dialog->priv->icon_name);
      image = gtk_image_new_from_icon_name ("dialog-password");
      return image;
    }

  image = gtk_image_new_from_paintable (GDK_PAINTABLE (paintable));
  g_object_unref (paintable);

  return image;
}

static void
polkit_nexaris_authentication_dialog_set_property (GObject      *object,
                                                 guint         prop_id,
                                                 const GValue *value,
                                                 GParamSpec   *pspec)
{
  PolkitNexarisAuthenticationDialog *dialog = POLKIT_Nexaris_AUTHENTICATION_DIALOG (object);

  switch (prop_id)
    {
    case PROP_DETAILS:
      dialog->priv->details = g_value_dup_object (value);
      break;

    case PROP_ACTION_ID:
      dialog->priv->action_id = g_value_dup_string (value);
      break;

    case PROP_VENDOR:
      dialog->priv->vendor = g_value_dup_string (value);
      break;

    case PROP_VENDOR_URL:
      dialog->priv->vendor_url = g_value_dup_string (value);
      break;

    case PROP_ICON_NAME:
      dialog->priv->icon_name = g_value_dup_string (value);
      break;

    case PROP_MESSAGE:
      dialog->priv->message = g_value_dup_string (value);
      break;

    case PROP_USERS:
      dialog->priv->users = g_value_dup_boxed (value);
      break;

    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
      break;
    }
}

static void
polkit_nexaris_authentication_dialog_get_property (GObject    *object,
                                                 guint       prop_id,
                                                 GValue     *value,
                                                 GParamSpec *pspec)
{
  PolkitNexarisAuthenticationDialog *dialog = POLKIT_Nexaris_AUTHENTICATION_DIALOG (object);

  switch (prop_id)
    {
    case PROP_MESSAGE:
      g_value_set_string (value, dialog->priv->message);
      break;

    /* TODO: rest of the properties */

    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
      break;
    }
}

static GtkWidget *
add_row (GtkWidget *grid, int row, const char *label_text, GtkWidget *entry)
{
  GtkWidget *label;

  label = gtk_label_new_with_mnemonic (label_text);
  gtk_label_set_use_markup (GTK_LABEL (label), TRUE);
  gtk_label_set_xalign (GTK_LABEL (label), 1.0);
  gtk_label_set_yalign (GTK_LABEL (label), 0.5);

  gtk_widget_set_hexpand (label, FALSE);
  gtk_grid_attach (GTK_GRID (grid), label,
                   0, row, 1, 1);
  gtk_widget_set_hexpand (entry, TRUE);
  gtk_grid_attach (GTK_GRID (grid), entry,
                   1, row, 1, 1);
  gtk_label_set_mnemonic_widget (GTK_LABEL (label), entry);

  return label;
}

static void
action_id_activated (GtkLabel *url_label, gpointer user_data)
{
#if 0
  GError *error;
  DBusGConnection *bus;
  DBusGProxy *manager_proxy;

  error = NULL;
  bus = dbus_g_bus_get (DBUS_BUS_SESSION, &error);
  if (bus == NULL)
    {
      g_warning ("Couldn't connect to session bus: %s", error->message);
      g_error_free (error);
      goto out;
    }

  manager_proxy = dbus_g_proxy_new_for_name (bus,
                                             "org.nexaris.PolicyKit.AuthorizationManager",
                                             "/",
                                             "org.nexaris.PolicyKit.AuthorizationManager.SingleInstance");
  if (manager_proxy == NULL)
    {
      g_warning ("Could not construct manager_proxy object; bailing out");
      goto out;
    }

  if (!dbus_g_proxy_call (manager_proxy,
                          "ShowAction",
                          &error,
                          G_TYPE_STRING, gtk_label_get_current_uri (GTK_LABEL (url_label)),
                          G_TYPE_INVALID,
                          G_TYPE_INVALID))
    {
      if (error != NULL)
        {
          g_warning ("Failed to call into manager: %s", error->message);
          g_error_free (error);
        }
      else
        {
          g_warning ("Failed to call into manager");
        }
      goto out;
    }

out:
        ;
#endif
}

static void
polkit_nexaris_authentication_dialog_init (PolkitNexarisAuthenticationDialog *dialog)
{
  dialog->priv = polkit_nexaris_authentication_dialog_get_instance_private (dialog);
}

static void
polkit_nexaris_authentication_dialog_finalize (GObject *object)
{
  PolkitNexarisAuthenticationDialog *dialog;

  dialog = POLKIT_Nexaris_AUTHENTICATION_DIALOG (object);

  g_free (dialog->priv->message);
  g_free (dialog->priv->action_id);
  g_free (dialog->priv->vendor);
  g_free (dialog->priv->vendor_url);
  g_free (dialog->priv->icon_name);
  if (dialog->priv->details != NULL)
    g_object_unref (dialog->priv->details);

  g_strfreev (dialog->priv->users);
  g_free (dialog->priv->selected_user);

  if (dialog->priv->store != NULL)
    g_object_unref (dialog->priv->store);

  if (G_OBJECT_CLASS (polkit_nexaris_authentication_dialog_parent_class)->finalize != NULL)
    G_OBJECT_CLASS (polkit_nexaris_authentication_dialog_parent_class)->finalize (object);
}

static void
on_password_entry_activate (GtkEntry   *entry,
                            gpointer    user_data)
{
  PolkitNexarisAuthenticationDialog *dialog = POLKIT_Nexaris_AUTHENTICATION_DIALOG (user_data);

  gtk_widget_activate (dialog->priv->auth_button);
}

static GtkWidget*
polkit_nexaris_dialog_add_button (GtkDialog   *dialog,
                               const gchar *button_text,
                               const gchar *icon_name,
                                     gint   response_id)
{
  GtkWidget *button;

  button = gtk_button_new_with_mnemonic (button_text);
  gtk_button_set_image (GTK_BUTTON (button), gtk_image_new_from_icon_name (icon_name));

  gtk_button_set_use_underline (GTK_BUTTON (button), TRUE);
  gtk_style_context_add_class (gtk_widget_get_style_context (button), "text-button");
  gtk_widget_set_can_default (button, TRUE);
  gtk_widget_show (button);
  gtk_dialog_add_action_widget (GTK_DIALOG (dialog), button, response_id);

  return button;
}

static void
polkit_nexaris_authentication_dialog_constructed (GObject *object)
{
  PolkitNexarisAuthenticationDialog *dialog;
  GtkWidget *hbox;
  GtkWidget *main_vbox;
  GtkWidget *vbox;
  GtkWidget *grid_password;
  GtkWidget *details_expander;
  GtkWidget *details_vbox;
  GtkWidget *grid;
  GtkWidget *label;
  GtkWidget *image;
  GtkWidget *content_area;
  gboolean have_user_combobox;
  gchar *s;
  guint rows;

  dialog = POLKIT_Nexaris_AUTHENTICATION_DIALOG (object);

  if (G_OBJECT_CLASS (polkit_nexaris_authentication_dialog_parent_class)->constructed != NULL)
    G_OBJECT_CLASS (polkit_nexaris_authentication_dialog_parent_class)->constructed (object);

  have_user_combobox = FALSE;

  dialog->priv->cancel_button = polkit_nexaris_dialog_add_button (GTK_DIALOG (dialog),
                                                               _("_Cancel"),
                                                               "process-stop",
                                                               GTK_RESPONSE_CANCEL);

  dialog->priv->auth_button = gtk_dialog_add_button (GTK_DIALOG (dialog),
                                                     _("_Authenticate"),
                                                     GTK_RESPONSE_OK);

  gtk_dialog_set_default_response (GTK_DIALOG (dialog), GTK_RESPONSE_OK);

  content_area = gtk_dialog_get_content_area (GTK_DIALOG (dialog));

  nexariscc_compat_dialog_setup_defaults (GTK_WINDOW (dialog), TRUE, 480, -1);
  nexariscc_compat_dialog_style_content (content_area);
  gtk_window_set_icon_name (GTK_WINDOW (dialog), "dialog-password");

  hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 12);
  gtk_container_set_border_width (GTK_CONTAINER (hbox), 5);
  gtk_box_pack_start (GTK_BOX (content_area), hbox, TRUE, TRUE, 0);

  image = get_image (dialog);
  gtk_widget_set_halign (image, GTK_ALIGN_CENTER);
  gtk_widget_set_valign (image, GTK_ALIGN_START);
  gtk_box_pack_start (GTK_BOX (hbox), image, FALSE, FALSE, 0);

  main_vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 10);
  gtk_box_pack_start (GTK_BOX (hbox), main_vbox, TRUE, TRUE, 0);

  /* main message */
  label = gtk_label_new (NULL);
  s = g_strdup_printf ("<big><b>%s</b></big>", dialog->priv->message);
  gtk_label_set_markup (GTK_LABEL (label), s);
  g_free (s);

  gtk_label_set_xalign (GTK_LABEL (label), 0.0);
  gtk_label_set_yalign (GTK_LABEL (label), 0.5);
  gtk_label_set_line_wrap (GTK_LABEL (label), TRUE);
  gtk_label_set_max_width_chars (GTK_LABEL (label), 50);
  gtk_box_pack_start (GTK_BOX (main_vbox), label, FALSE, FALSE, 0);

  /* secondary message */
  label = gtk_label_new (NULL);
  if (g_strv_length (dialog->priv->users) > 1)
    {
          gtk_label_set_markup (GTK_LABEL (label),
                                _("An application is attempting to perform an action that requires privileges. "
                                  "Authentication as one of the users below is required to perform this action."));
    }
  else
    {
      if (strcmp (g_get_user_name (), dialog->priv->users[0]) == 0)
        {
          gtk_label_set_markup (GTK_LABEL (label),
                                _("An application is attempting to perform an action that requires privileges. "
                                  "Authentication is required to perform this action."));
        }
      else
        {
          gtk_label_set_markup (GTK_LABEL (label),
                                _("An application is attempting to perform an action that requires privileges. "
                                  "Authentication as the super user is required to perform this action."));
        }
    }

  gtk_label_set_xalign (GTK_LABEL (label), 0.0);
  gtk_label_set_yalign (GTK_LABEL (label), 0.5);
  gtk_label_set_line_wrap (GTK_LABEL (label), TRUE);
  gtk_label_set_max_width_chars (GTK_LABEL (label), 50);
  gtk_box_pack_start (GTK_BOX (main_vbox), label, FALSE, FALSE, 0);

  /* user combobox */
  if (g_strv_length (dialog->priv->users) > 1)
    {
      label = gtk_label_new_with_mnemonic (_("_User:"));
      gtk_label_set_xalign (GTK_LABEL (label), 0.0);
      gtk_box_pack_start (GTK_BOX (main_vbox), label, FALSE, FALSE, 0);

      dialog->priv->user_combobox = gtk_drop_down_new (NULL, NULL);
      gtk_box_pack_start (GTK_BOX (main_vbox), GTK_WIDGET (dialog->priv->user_combobox), FALSE, FALSE, 0);
      gtk_label_set_mnemonic_widget (GTK_LABEL (label), dialog->priv->user_combobox);

      create_user_combobox (dialog);

      have_user_combobox = TRUE;
    }
  else
    {
      dialog->priv->selected_user = g_strdup (dialog->priv->users[0]);
    }

  /* password entry */
  vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);
  gtk_box_pack_start (GTK_BOX (main_vbox), vbox, FALSE, FALSE, 0);

  grid_password = gtk_grid_new ();
  gtk_grid_set_column_spacing (GTK_GRID (grid_password), 12);
  gtk_grid_set_row_spacing (GTK_GRID (grid_password), 6);
  gtk_box_pack_start (GTK_BOX (vbox), grid_password, FALSE, FALSE, 0);
  dialog->priv->password_entry = gtk_entry_new ();
  gtk_entry_set_visibility (GTK_ENTRY (dialog->priv->password_entry), FALSE);
  dialog->priv->prompt_label = add_row (grid_password, 0, _("_Password:"), dialog->priv->password_entry);

  g_signal_connect (dialog->priv->password_entry, "activate",
                    G_CALLBACK (on_password_entry_activate),
                    dialog);

  dialog->priv->grid_password = grid_password;
  /* initially never show the password entry stuff; we'll toggle it on/off so it's
   * only shown when prompting for a password */
  gtk_widget_set_no_show_all (dialog->priv->grid_password, TRUE);

  /* A label for showing PAM_TEXT_INFO and PAM_TEXT_ERROR messages */
  label = gtk_label_new (NULL);
  gtk_label_set_line_wrap (GTK_LABEL (label), TRUE);
  gtk_box_pack_start (GTK_BOX (vbox), label, FALSE, FALSE, 0);
  dialog->priv->info_label = label;

  /* Details */
  details_expander = gtk_expander_new_with_mnemonic (_("<small><b>_Details</b></small>"));
  gtk_expander_set_use_markup (GTK_EXPANDER (details_expander), TRUE);
  gtk_box_pack_start (GTK_BOX (content_area), details_expander, FALSE, FALSE, 0);

  details_vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 10);
  gtk_container_add (GTK_CONTAINER (details_expander), details_vbox);

  grid = gtk_grid_new ();
  gtk_widget_set_margin_start (grid, 20);
  gtk_grid_set_column_spacing (GTK_GRID (grid), 12);
  gtk_grid_set_row_spacing (GTK_GRID (grid), 6);
  gtk_box_pack_start (GTK_BOX (details_vbox), grid, FALSE, FALSE, 0);

  /* TODO: sort keys? */
  rows = 0;
  if (dialog->priv->details != NULL)
    {
      guint n;
      gchar **keys;

      keys = polkit_details_get_keys (dialog->priv->details);
      for (n = 0; keys[n] != NULL; n++)
        {
          const gchar *key = keys[n];
          const gchar *value;

          value = polkit_details_lookup (dialog->priv->details, key);

          label = gtk_label_new (NULL);
          s = g_strdup_printf ("<small>%s</small>", value);
          gtk_label_set_markup (GTK_LABEL (label), s);
          g_free (s);

          gtk_label_set_xalign (GTK_LABEL (label), 0.0);
          gtk_label_set_yalign (GTK_LABEL (label), 1.0);

          s = g_strdup_printf ("<small><b>%s:</b></small>", key);
          add_row (grid, rows, s, label);
          g_free (s);

          rows++;
        }
      g_strfreev (keys);
    }

  /* --- */

  label = gtk_label_new (NULL);
  gtk_label_set_use_markup (GTK_LABEL (label), TRUE);
  s = g_strdup_printf ("<small><a href=\"%s\">%s</a></small>",
                       dialog->priv->action_id,
                       dialog->priv->action_id);
  gtk_label_set_markup (GTK_LABEL (label), s);
  g_free (s);

  gtk_label_set_xalign (GTK_LABEL (label), 0.0);
  gtk_label_set_yalign (GTK_LABEL (label), 1.0);

  add_row (grid, rows++, _("<small><b>Action:</b></small>"), label);
  g_signal_connect (label, "activate-link", G_CALLBACK (action_id_activated), NULL);

  s = g_strdup_printf (_("Click to edit %s"), dialog->priv->action_id);
  gtk_widget_set_tooltip_markup (label, s);
  g_free (s);

  /* --- */

  label = gtk_label_new (NULL);
  gtk_label_set_use_markup (GTK_LABEL (label), TRUE);
  s = g_strdup_printf ("<small><a href=\"%s\">%s</a></small>",
                       dialog->priv->vendor_url,
                       dialog->priv->vendor);
  gtk_label_set_markup (GTK_LABEL (label), s);
  g_free (s);

  gtk_label_set_xalign (GTK_LABEL (label), 0.0);
  gtk_label_set_yalign (GTK_LABEL (label), 1.0);

  add_row (grid, rows++, _("<small><b>Vendor:</b></small>"), label);

  s = g_strdup_printf (_("Click to open %s"), dialog->priv->vendor_url);
  gtk_widget_set_tooltip_markup (label, s);
  g_free (s);

  /* Disable password entry and authenticate until have a user selected */
  if (have_user_combobox && gtk_drop_down_get_selected (GTK_DROP_DOWN (dialog->priv->user_combobox)) == 0)
    {
      gtk_widget_set_sensitive (dialog->priv->prompt_label, FALSE);
      gtk_widget_set_sensitive (dialog->priv->password_entry, FALSE);
      gtk_widget_set_sensitive (dialog->priv->auth_button, FALSE);
    }

  gtk_widget_realize (GTK_WIDGET (dialog));

}

static void
polkit_nexaris_authentication_dialog_class_init (PolkitNexarisAuthenticationDialogClass *klass)
{
  GObjectClass *gobject_class = G_OBJECT_CLASS (klass);

  gobject_class->finalize = polkit_nexaris_authentication_dialog_finalize;
  gobject_class->get_property = polkit_nexaris_authentication_dialog_get_property;
  gobject_class->set_property = polkit_nexaris_authentication_dialog_set_property;
  gobject_class->constructed  = polkit_nexaris_authentication_dialog_constructed;

  g_object_class_install_property (gobject_class,
                                   PROP_DETAILS,
                                   g_param_spec_object ("details",
                                                        NULL,
                                                        NULL,
                                                        POLKIT_TYPE_DETAILS,
                                                        G_PARAM_READWRITE |
                                                        G_PARAM_CONSTRUCT_ONLY |
                                                        G_PARAM_STATIC_NAME |
                                                        G_PARAM_STATIC_NICK |
                                                        G_PARAM_STATIC_BLURB));

  g_object_class_install_property (gobject_class,
                                   PROP_ACTION_ID,
                                   g_param_spec_string ("action-id",
                                                        NULL,
                                                        NULL,
                                                        NULL,
                                                        G_PARAM_READWRITE |
                                                        G_PARAM_CONSTRUCT_ONLY |
                                                        G_PARAM_STATIC_NAME |
                                                        G_PARAM_STATIC_NICK |
                                                        G_PARAM_STATIC_BLURB));

  g_object_class_install_property (gobject_class,
                                   PROP_VENDOR,
                                   g_param_spec_string ("vendor",
                                                        NULL,
                                                        NULL,
                                                        NULL,
                                                        G_PARAM_READWRITE |
                                                        G_PARAM_CONSTRUCT_ONLY |
                                                        G_PARAM_STATIC_NAME |
                                                        G_PARAM_STATIC_NICK |
                                                        G_PARAM_STATIC_BLURB));

  g_object_class_install_property (gobject_class,
                                   PROP_VENDOR_URL,
                                   g_param_spec_string ("vendor-url",
                                                        NULL,
                                                        NULL,
                                                        NULL,
                                                        G_PARAM_READWRITE |
                                                        G_PARAM_CONSTRUCT_ONLY |
                                                        G_PARAM_STATIC_NAME |
                                                        G_PARAM_STATIC_NICK |
                                                        G_PARAM_STATIC_BLURB));

  g_object_class_install_property (gobject_class,
                                   PROP_ICON_NAME,
                                   g_param_spec_string ("icon-name",
                                                        NULL,
                                                        NULL,
                                                        NULL,
                                                        G_PARAM_READWRITE |
                                                        G_PARAM_CONSTRUCT_ONLY |
                                                        G_PARAM_STATIC_NAME |
                                                        G_PARAM_STATIC_NICK |
                                                        G_PARAM_STATIC_BLURB));

  g_object_class_install_property (gobject_class,
                                   PROP_MESSAGE,
                                   g_param_spec_string ("message",
                                                        NULL,
                                                        NULL,
                                                        NULL,
                                                        G_PARAM_READWRITE |
                                                        G_PARAM_CONSTRUCT_ONLY |
                                                        G_PARAM_STATIC_NAME |
                                                        G_PARAM_STATIC_NICK |
                                                        G_PARAM_STATIC_BLURB));

  g_object_class_install_property (gobject_class,
                                   PROP_USERS,
                                   g_param_spec_boxed ("users",
                                                       NULL,
                                                       NULL,
                                                       G_TYPE_STRV,
                                                       G_PARAM_READWRITE |
                                                       G_PARAM_CONSTRUCT_ONLY |
                                                       G_PARAM_STATIC_NAME |
                                                       G_PARAM_STATIC_NICK |
                                                       G_PARAM_STATIC_BLURB));

  g_object_class_install_property (gobject_class,
                                   PROP_SELECTED_USER,
                                   g_param_spec_string ("selected-user",
                                                        NULL,
                                                        NULL,
                                                        NULL,
                                                        G_PARAM_READABLE |
                                                        G_PARAM_STATIC_NAME |
                                                        G_PARAM_STATIC_NICK |
                                                        G_PARAM_STATIC_BLURB));
}

/**
 * polkit_nexaris_authentication_dialog_new:
 *
 * Yada yada yada...
 *
 * Returns: A new password dialog.
 **/
GtkWidget *
polkit_nexaris_authentication_dialog_new (const gchar    *action_id,
                                        const gchar    *vendor,
                                        const gchar    *vendor_url,
                                        const gchar    *icon_name,
                                        const gchar    *message_markup,
                                        PolkitDetails  *details,
                                        gchar         **users)
{
  PolkitNexarisAuthenticationDialog *dialog;
  GtkWindow *window;

  dialog = g_object_new (POLKIT_Nexaris_TYPE_AUTHENTICATION_DIALOG,
                         "action-id", action_id,
                         "vendor", vendor,
                         "vendor-url", vendor_url,
                         "icon-name", icon_name,
                         "message", message_markup,
                         "details", details,
                         "users", users,
                         NULL);

  window = GTK_WINDOW (dialog);

  gtk_window_set_position (window, GTK_WIN_POS_CENTER);
  gtk_window_set_modal (window, TRUE);
  gtk_window_set_resizable (window, TRUE);
  gtk_window_set_keep_above (window, TRUE);
  gtk_window_set_title (window, _("Authenticate"));
  /* Window close is handled by the authenticator's "close-request"
   * handler, which cancels the pending authentication. */

  return GTK_WIDGET (dialog);
}

/**
 * polkit_nexaris_authentication_dialog_indicate_error:
 * @dialog: the auth dialog
 *
 * Call this function to indicate an authentication error; typically shakes the window
 **/
void
polkit_nexaris_authentication_dialog_indicate_error (PolkitNexarisAuthenticationDialog *dialog)
{
  int x, y;
  int n;
  int diff;

  /* TODO: detect compositing manager and do fancy stuff here */

  gtk_window_get_position (GTK_WINDOW (dialog), &x, &y);

  for (n = 0; n < 10; n++)
    {
      if (n % 2 == 0)
        diff = -15;
      else
        diff = 15;

      gtk_window_move (GTK_WINDOW (dialog), x + diff, y);

      while (g_main_context_pending (g_main_context_default ()))
        {
          g_main_context_iteration (NULL, TRUE);
        }

      g_usleep (10000);
    }

  gtk_window_move (GTK_WINDOW (dialog), x, y);
}

/**
 * polkit_nexaris_authentication_dialog_run_until_user_is_selected:
 * @dialog: A #PolkitNexarisAuthenticationDialog.
 *
 * Runs @dialog in a recursive main loop until a user have been selected.
 *
 * If there is only one element in the the users array (which is set upon construction) or
 * an user has already been selected, this function returns immediately with the return
 * value %TRUE.
 *
 * Returns: %TRUE if a user is selected (use polkit_nexaris_dialog_get_selected_user() to obtain the user) or
 *          %FALSE if the dialog was cancelled.
 **/
gboolean
polkit_nexaris_authentication_dialog_run_until_user_is_selected (PolkitNexarisAuthenticationDialog *dialog)
{
  gboolean ret;
  gint response;

  ret = FALSE;

  if (dialog->priv->selected_user != NULL)
    {
      ret = TRUE;
      goto out;
    }

  dialog->priv->is_running = TRUE;

  response = gtk_dialog_run (GTK_DIALOG (dialog));

  dialog->priv->is_running = FALSE;

  if (response == RESPONSE_USER_SELECTED)
    ret = TRUE;

 out:
  return ret;
}

/**
 * polkit_nexaris_authentication_dialog_run_until_response_for_prompt:
 * @dialog: A #PolkitNexarisAuthenticationDialog.
 * @prompt: The prompt to present the user with.
 * @echo_chars: Whether characters should be echoed in the password entry box.
 * @was_cancelled: Set to %TRUE if the dialog was cancelled.
 * @new_user_selected: Set to %TRUE if another user was selected.
 *
 * Runs @dialog in a recursive main loop until a response to @prompt have been obtained from the user.
 *
 * Returns: The response (free with g_free()) or %NULL if one of @was_cancelled or @new_user_selected
 *          has been set to %TRUE.
 **/
gchar *
polkit_nexaris_authentication_dialog_run_until_response_for_prompt (PolkitNexarisAuthenticationDialog *dialog,
                                                                  const gchar           *prompt,
                                                                  gboolean               echo_chars,
                                                                  gboolean              *was_cancelled,
                                                                  gboolean              *new_user_selected)
{
  gint response;
  gchar *ret;

  gtk_label_set_text_with_mnemonic (GTK_LABEL (dialog->priv->prompt_label), prompt);
  gtk_entry_set_visibility (GTK_ENTRY (dialog->priv->password_entry), echo_chars);
  gtk_entry_set_text (GTK_ENTRY (dialog->priv->password_entry), "");
  gtk_widget_grab_focus (dialog->priv->password_entry);

  ret = NULL;

  if (was_cancelled != NULL)
    *was_cancelled = FALSE;

  if (new_user_selected != NULL)
    *new_user_selected = FALSE;

  dialog->priv->is_running = TRUE;

  gtk_widget_set_no_show_all (dialog->priv->grid_password, FALSE);
  gtk_widget_set_visible (dialog->priv->grid_password, TRUE);

  response = gtk_dialog_run (GTK_DIALOG (dialog));

  gtk_widget_hide (dialog->priv->grid_password);
  gtk_widget_set_no_show_all (dialog->priv->grid_password, TRUE);

  dialog->priv->is_running = FALSE;

  if (response == GTK_RESPONSE_OK)
    {
      ret = g_strdup (gtk_entry_get_text (GTK_ENTRY (dialog->priv->password_entry)));
    }
  else if (response == RESPONSE_USER_SELECTED)
    {
      if (new_user_selected != NULL)
        *new_user_selected = TRUE;
    }
  else
    {
      if (was_cancelled != NULL)
        *was_cancelled = TRUE;
    }

  return ret;
}

/**
 * polkit_nexaris_authentication_dialog_get_selected_user:
 * @dialog: A #PolkitNexarisAuthenticationDialog.
 *
 * Gets the currently selected user.
 *
 * Returns: The currently selected user (free with g_free()) or %NULL if no user is currently selected.
 **/
gchar *
polkit_nexaris_authentication_dialog_get_selected_user (PolkitNexarisAuthenticationDialog *dialog)
{
  return g_strdup (dialog->priv->selected_user);
}

void
polkit_nexaris_authentication_dialog_set_info_message (PolkitNexarisAuthenticationDialog *dialog,
                                                     const gchar                     *info_markup)
{
  gtk_label_set_markup (GTK_LABEL (dialog->priv->info_label), info_markup);
}

/**
 * polkit_nexaris_authentication_dialog_cancel:
 * @dialog: A #PolkitNexarisAuthenticationDialog.
 *
 * Cancels the dialog if it is currenlty running.
 *
 * Returns: %TRUE if the dialog was running.
 **/
gboolean
polkit_nexaris_authentication_dialog_cancel (PolkitNexarisAuthenticationDialog *dialog)
{
  if (!dialog->priv->is_running)
    return FALSE;

  gtk_dialog_response (GTK_DIALOG (dialog), GTK_RESPONSE_CANCEL);

  return TRUE;
}
