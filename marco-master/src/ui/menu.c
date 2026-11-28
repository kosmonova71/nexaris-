/* Marco window menu */

/*
 * Copyright (C) 2001 Havoc Pennington
 * Copyright (C) 2004 Rob Adams
 * Copyright (C) 2005 Elijah Newren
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
#include <glib/gi18n-lib.h>

#include <libmate-desktop/mate-image-menu-item.h>

#include <gdk/x11/gdkx.h>
#if GTK_CHECK_VERSION (4, 0, 0) && defined (GDK_WINDOWING_X11)
#include <gdk/x11/gdkx11display.h>
#endif
#include <stdio.h>
#include <string.h>
#include "menu.h"
#include "main.h"
#include "util.h"
#include "core.h"
#include "metaaccellabel.h"
#include "ui.h"

typedef struct _MenuItem MenuItem;
typedef struct _MenuData MenuData;

typedef enum {
	MENU_ITEM_SEPARATOR = 0,
	MENU_ITEM_NORMAL,
	MENU_ITEM_IMAGE,
	MENU_ITEM_CHECKBOX,
	MENU_ITEM_RADIOBUTTON,
	MENU_ITEM_WORKSPACE_LIST,
} MetaMenuItemType;

struct _MenuItem {
	MetaMenuOp op;
	MetaMenuItemType type;
	const char* stock_id;
	const gboolean checked;
	const char* label;
};

struct _MenuData {
	MetaWindowMenu* menu;
	MetaMenuOp op;
};

static void activate_cb(GtkWidget* menuitem, gpointer data);

static Display *
menu_xdisplay (void)
{
#if defined (GDK_WINDOWING_X11)
  return gdk_x11_display_get_xdisplay (gdk_display_get_default ());
#else
  return NULL;
#endif
}

static MenuItem menuitems[] = {
	/* Translators: Translate this string the same way as you do in libwnck! */
	{META_MENU_OP_MINIMIZE, MENU_ITEM_IMAGE, MARCO_STOCK_MINIMIZE, FALSE, N_("Mi_nimize")},
	/* Translators: Translate this string the same way as you do in libwnck! */
	{META_MENU_OP_MAXIMIZE, MENU_ITEM_IMAGE, MARCO_STOCK_MAXIMIZE, FALSE, N_("Ma_ximize")},
	/* Translators: Translate this string the same way as you do in libwnck! */
	{META_MENU_OP_UNMAXIMIZE, MENU_ITEM_IMAGE, MARCO_STOCK_RESTORE, FALSE, N_("Unma_ximize")},
	/* Translators: Translate this string the same way as you do in libwnck! */
	{META_MENU_OP_SHADE, MENU_ITEM_NORMAL, NULL, FALSE, N_("Roll _Up")},
	/* Translators: Translate this string the same way as you do in libwnck! */
	{META_MENU_OP_UNSHADE, MENU_ITEM_NORMAL, NULL, FALSE, N_("_Unroll")},
	/* Translators: Translate this string the same way as you do in libwnck! */
	{META_MENU_OP_MOVE, MENU_ITEM_NORMAL, NULL, FALSE, N_("_Move") },
	/* Translators: Translate this string the same way as you do in libwnck! */
	{META_MENU_OP_RESIZE, MENU_ITEM_NORMAL, NULL, FALSE, N_("_Resize")},
	/* Translators: Translate this string the same way as you do in libwnck! */
	{META_MENU_OP_RECOVER, MENU_ITEM_NORMAL, NULL, FALSE, N_("Move Titlebar On_screen")},
	{META_MENU_OP_WORKSPACES, MENU_ITEM_SEPARATOR, NULL, FALSE, NULL}, /* separator */
	/* Translators: Translate this string the same way as you do in libwnck! */
	{META_MENU_OP_ABOVE, MENU_ITEM_CHECKBOX, NULL, FALSE, N_("Always on _Top")},
	/* Translators: Translate this string the same way as you do in libwnck! */
	{META_MENU_OP_UNABOVE, MENU_ITEM_CHECKBOX, NULL, TRUE, N_("Always on _Top")},
	/* Translators: Translate this string the same way as you do in libwnck! */
	{META_MENU_OP_STICK, MENU_ITEM_RADIOBUTTON, NULL, FALSE, N_("_Always on Visible Workspace")},
	/* Translators: Translate this string the same way as you do in libwnck! */
	{META_MENU_OP_UNSTICK, MENU_ITEM_RADIOBUTTON, NULL, FALSE,  N_("_Only on This Workspace")},
	/* Translators: Translate this string the same way as you do in libwnck! */
	{META_MENU_OP_MOVE_LEFT, MENU_ITEM_NORMAL, NULL, FALSE, N_("Move to Workspace _Left")},
	/* Translators: Translate this string the same way as you do in libwnck! */
	{META_MENU_OP_MOVE_RIGHT, MENU_ITEM_NORMAL, NULL, FALSE, N_("Move to Workspace R_ight")},
	/* Translators: Translate this string the same way as you do in libwnck! */
	{META_MENU_OP_MOVE_UP, MENU_ITEM_NORMAL, NULL, FALSE, N_("Move to Workspace _Up")},
	/* Translators: Translate this string the same way as you do in libwnck! */
	{META_MENU_OP_MOVE_DOWN, MENU_ITEM_NORMAL, NULL, FALSE, N_("Move to Workspace _Down")},
	{0, MENU_ITEM_WORKSPACE_LIST, NULL, FALSE, NULL},
	{0, MENU_ITEM_SEPARATOR, NULL, FALSE, NULL}, /* separator */
	/* Translators: Translate this string the same way as you do in libwnck! */
	{META_MENU_OP_DELETE, MENU_ITEM_IMAGE, MARCO_STOCK_DELETE, FALSE, N_("_Close")}
};

static void menu_closed(GtkWidget* widget, gpointer data)
{
	MetaWindowMenu *menu;

	menu = data;

	meta_frames_notify_menu_hide (menu->frames);

	(*menu->func)(
		menu,
		menu_xdisplay (),
		menu->client_xwindow,
		menu->timestamp,
		0, 0,
		menu->data);

	/* menu may now be freed */
}

static void activate_cb(GtkWidget* menuitem, gpointer data)
{
  MenuData* md;

  g_return_if_fail (GTK_IS_WIDGET (menuitem));

  md = data;

  meta_frames_notify_menu_hide (md->menu->frames);

	(*md->menu->func)(
		md->menu,
		menu_xdisplay (),
		md->menu->client_xwindow,
		md->menu->timestamp,
		md->op,
		GPOINTER_TO_INT(g_object_get_data(G_OBJECT(menuitem), "workspace")),
		md->menu->data);

  /* menu may now be freed */
}

/*
 * Given a Display and an index, get the workspace name and add any
 * accelerators. At the moment this means adding a _ if the name is of
 * the form "Workspace n" where n is less than 10, and escaping any
 * other '_'s so they do not create inadvertant accelerators.
 *
 * The calling code owns the string, and is reponsible to free the
 * memory after use.
 *
 * See also http://mail.gnome.org/archives/mate-i18n/2008-March/msg00380.html
 * which discusses possible i18n concerns.
 */
static char*
get_workspace_name_with_accel (Display *display,
                               Window   xroot,
                               int      index)
{
  const char *name;
  int number;
  int charcount=0;

  name = meta_core_get_workspace_name_with_index (display, xroot, index);

  g_assert (name != NULL);

  /*
   * If the name is of the form "Workspace x" where x is an unsigned
   * integer, insert a '_' before the number if it is less than 10 and
   * return it
   */
  number = 0;
  if (sscanf (name, _("Workspace %d%n"), &number, &charcount) != 0 &&
      *(name + charcount)=='\0')
    {
      char *new_name;

      /*
       * Above name is a pointer into the Workspace struct. Here we make
       * a copy copy so we can have our wicked way with it.
       */
      if (number == 10)
        new_name = g_strdup_printf (_("Workspace 1_0"));
      else
        new_name = g_strdup_printf (_("Workspace %s%d"),
                                    number < 10 ? "_" : "",
                                    number);
      return new_name;
    }
  else
    {
      /*
       * Otherwise this is just a normal name. Escape any _ characters so that
       * the user's workspace names do not get mangled.  If the number is less
       * than 10 we provide an accelerator.
       */
      char *new_name;
      const char *source;
      char *dest;

      /*
       * Assume the worst case, that every character is a _.  We also
       * provide memory for " (_#)"
       */
      new_name = g_malloc0 (strlen (name) * 2 + 6 + 1);

      /*
       * Now iterate down the strings, adding '_' to escape as we go
       */
      dest = new_name;
      source = name;
      while (*source != '\0')
        {
          if (*source == '_')
            *dest++ = '_';
          *dest++ = *source++;
        }

      /* People don't start at workspace 0, but workspace 1 */
      if (index < 9)
        {
          g_snprintf (dest, 6, " (_%d)", index + 1);
        }
      else if (index == 9)
        {
          g_snprintf (dest, 6, " (_0)");
        }

      return new_name;
    }
}

static GtkWidget *
menu_item_label_new (const char *text)
{
  return meta_accel_label_new_with_mnemonic (text);
}

static void
menu_item_append_label (GtkWidget *button, const char *text)
{
  GtkWidget *label = menu_item_label_new (text);
  gtk_widget_set_hexpand (label, TRUE);
  gtk_widget_set_halign (label, GTK_ALIGN_START);
  gtk_button_set_child (GTK_BUTTON (button), label);
}

static GtkWidget*
menu_item_new(MenuItem* menuitem, int workspace_id)
{
	unsigned int key;
	MetaVirtualModifier mods;
	const char* i18n_label;
	GtkWidget* mi;

	if (menuitem->type == MENU_ITEM_NORMAL)
	{
		mi = gtk_button_new ();
		gtk_widget_add_css_class (mi, "flat");
	}
	else if (menuitem->type == MENU_ITEM_IMAGE)
	{
		GtkWidget *image = gtk_image_new_from_icon_name (menuitem->stock_id);
		GtkWidget *box;

		gtk_image_set_pixel_size (GTK_IMAGE (image), 16);
		mi = gtk_button_new ();
		gtk_widget_add_css_class (mi, "flat");

		box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
		gtk_box_append (GTK_BOX (box), image);
		g_object_set_data (G_OBJECT (mi), "content-box", box);
		gtk_button_set_child (GTK_BUTTON (mi), box);
	}
	else if (menuitem->type == MENU_ITEM_CHECKBOX ||
	         menuitem->type == MENU_ITEM_RADIOBUTTON)
	{
		mi = gtk_check_button_new ();
	}
	else if (menuitem->type == MENU_ITEM_WORKSPACE_LIST)
	{
		return NULL;
	}
	else
	{
		return gtk_separator_new (GTK_ORIENTATION_HORIZONTAL);
	}

	i18n_label = _(menuitem->label);
	meta_core_get_menu_accelerator (menuitem->op, workspace_id, &key, &mods);

	if (menuitem->type == MENU_ITEM_CHECKBOX ||
	    menuitem->type == MENU_ITEM_RADIOBUTTON)
	{
		GtkWidget *label = menu_item_label_new (i18n_label);
		gtk_widget_set_hexpand (label, TRUE);
		gtk_widget_set_halign (label, GTK_ALIGN_START);
		gtk_check_button_set_child (GTK_CHECK_BUTTON (mi), label);
		gtk_check_button_set_active (GTK_CHECK_BUTTON (mi), menuitem->checked);
	}
	else
	{
		GtkWidget *box = g_object_get_data (G_OBJECT (mi), "content-box");
		GtkWidget *label;

		label = menu_item_label_new (i18n_label);
		gtk_widget_set_hexpand (label, TRUE);
		gtk_widget_set_halign (label, GTK_ALIGN_START);

		if (box != NULL)
			gtk_box_append (GTK_BOX (box), label);
		else
			gtk_button_set_child (GTK_BUTTON (mi), label);

		meta_accel_label_set_accelerator (META_ACCEL_LABEL (label), key, mods);
		return mi;
	}

	{
		GtkWidget *label = gtk_check_button_get_child (GTK_CHECK_BUTTON (mi));
		meta_accel_label_set_accelerator (META_ACCEL_LABEL (label), key, mods);
	}

	return mi;
}


static GtkWidget *
menu_popover_new (void)
{
  GtkWidget *popover = gtk_popover_new ();
  GtkWidget *scrolled = gtk_scrolled_window_new ();
  GtkWidget *box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);

  gtk_scrolled_window_set_policy (GTK_SCROLLED_WINDOW (scrolled),
                                  GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
  gtk_scrolled_window_set_propagate_natural_width (GTK_SCROLLED_WINDOW (scrolled), TRUE);
  gtk_scrolled_window_set_child (GTK_SCROLLED_WINDOW (scrolled), box);
  gtk_popover_set_child (GTK_POPOVER (popover), scrolled);

  return popover;
}

static GtkWidget *
menu_box_of (GtkWidget *popover)
{
  GtkWidget *scrolled = gtk_popover_get_child (GTK_POPOVER (popover));
  return gtk_scrolled_window_get_child (GTK_SCROLLED_WINDOW (scrolled));
}

MetaWindowMenu*
meta_window_menu_new   (MetaFrames         *frames,
                        MetaMenuOp          ops,
                        MetaMenuOp          insensitive,
                        Window              client_xwindow,
                        unsigned long       active_workspace,
                        int                 n_workspaces,
                        MetaWindowMenuFunc  func,
                        gpointer            data)
{
  int i;
  MetaWindowMenu *menu;

  /* FIXME: Modifications to 'ops' should happen in meta_window_show_menu */
  if (n_workspaces < 2)
    ops &= ~(META_MENU_OP_STICK | META_MENU_OP_UNSTICK | META_MENU_OP_WORKSPACES);
  else if (n_workspaces == 2)
    /* #151183: If we only have two workspaces, disable the menu listing them. */
    ops &= ~(META_MENU_OP_WORKSPACES);

  menu = g_new (MetaWindowMenu, 1);
  menu->frames = frames;
  menu->client_xwindow = client_xwindow;
  menu->func = func;
  menu->data = data;
  menu->ops = ops;
  menu->insensitive = insensitive;
  menu->timestamp = 0;

  menu->menu = menu_popover_new ();
  gtk_widget_set_parent (menu->menu, GTK_WIDGET (frames));

  for (i = 0; i < (int) G_N_ELEMENTS (menuitems); i++)
    {
      MenuItem menuitem = menuitems[i];
      if (ops & menuitem.op || menuitem.op == 0)
        {
          GtkWidget *mi;

          mi = menu_item_new (&menuitem, -1);

          /* Set the activeness of radiobuttons. */
          if (GTK_IS_CHECK_BUTTON (mi))
            {
              gboolean active = FALSE;
              switch (menuitem.op)
                {
                case META_MENU_OP_STICK:
                  active = active_workspace == 0xFFFFFFFF;
                  break;
                case META_MENU_OP_UNSTICK:
                  active = active_workspace != 0xFFFFFFFF;
                  break;
                default:
                  break;
                }
              gtk_check_button_set_active (GTK_CHECK_BUTTON (mi), active);
            }

          if (menuitem.type == MENU_ITEM_WORKSPACE_LIST)
            {
              if (ops & META_MENU_OP_WORKSPACES)
                {
                  Display *display;
                  Window xroot;
                  GtkWidget *submenu;
                  GtkWidget *sub_button;
                  int j;

                  MenuItem to_another_workspace = {
                    0, MENU_ITEM_NORMAL,
                    NULL, FALSE,
                    N_("Move to Another _Workspace")
                  };

                  meta_verbose ("Creating %d-workspace menu current space %lu\n",
                      n_workspaces, active_workspace);

                  display = menu_xdisplay ();
#if defined (GDK_WINDOWING_X11)
                  if (display != NULL)
                    xroot = DefaultRootWindow (display);
                  else
                    xroot = 0;
#else
                  xroot = 0;
#endif

                  /* submenu is a popover toggled by a button */
                  sub_button = gtk_button_new ();
                  gtk_widget_add_css_class (sub_button, "flat");
                  menu_item_append_label (sub_button,
                                          _(to_another_workspace.label));
                  gtk_box_append (GTK_BOX (menu_box_of (menu->menu)), sub_button);

                  submenu = menu_popover_new ();
                  gtk_widget_set_parent (submenu, sub_button);
                  gtk_popover_set_position (GTK_POPOVER (submenu), GTK_POS_RIGHT);

                  {
                    GtkWidget *arrow = gtk_image_new_from_icon_name ("go-next");
                    gtk_image_set_pixel_size (GTK_IMAGE (arrow), 12);
                    {
                      GtkWidget *content = gtk_button_get_child (GTK_BUTTON (sub_button));
                      gtk_box_append (GTK_BOX (content), arrow);
                    }
                  }

                  g_signal_connect_swapped (sub_button, "clicked",
                                            G_CALLBACK (gtk_popover_popup),
                                            submenu);
                  g_assert (mi==NULL);
                  mi = NULL;

                  for (j = 0; j < n_workspaces; j++)
                    {
                      char *label;
                      MenuData *md;
                      unsigned int key;
                      MetaVirtualModifier mods;
                      MenuItem moveitem;
                      GtkWidget *submi;

                      meta_core_get_menu_accelerator (META_MENU_OP_WORKSPACES,
                          j + 1,
                          &key, &mods);

                      label = get_workspace_name_with_accel (display, xroot, j);

                      moveitem.type = MENU_ITEM_NORMAL;
                      moveitem.op = META_MENU_OP_WORKSPACES;
                      moveitem.label = label;
                      submi = menu_item_new (&moveitem, j + 1);

                      g_free (label);

                      if ((active_workspace == (unsigned)j) && (ops & META_MENU_OP_UNSTICK))
                        gtk_widget_set_sensitive (submi, FALSE);

                      md = g_new (MenuData, 1);

                      md->menu = menu;
                      md->op = META_MENU_OP_WORKSPACES;

                      g_object_set_data (G_OBJECT (submi),
                          "workspace",
                          GINT_TO_POINTER (j));

                      g_signal_connect_data (G_OBJECT (submi),
                          "clicked",
                          G_CALLBACK (activate_cb),
                          md,
                          (GClosureNotify) g_free, 0);

                      gtk_box_append (GTK_BOX (menu_box_of (submenu)), submi);
                    }
                  }
                else
                  meta_verbose ("not creating workspace menu\n");
            }
          else if (menuitem.type != MENU_ITEM_SEPARATOR)
            {
              MenuData *md;
              unsigned int key;
              MetaVirtualModifier mods;

              meta_core_get_menu_accelerator (menuitems[i].op, -1,
                                              &key, &mods);

              if (insensitive & menuitem.op)
                gtk_widget_set_sensitive (mi, FALSE);

              md = g_new (MenuData, 1);

              md->menu = menu;
              md->op = menuitem.op;

              g_signal_connect_data (G_OBJECT (mi),
                                     "clicked",
                                     G_CALLBACK (activate_cb),
                                     md,
                                     (GClosureNotify) g_free, 0);
            }

          if (mi)
            {
              gtk_box_append (GTK_BOX (menu_box_of (menu->menu)), mi);
            }
        }
    }

  g_signal_connect (menu->menu, "closed",
                    G_CALLBACK (menu_closed), menu);

  return menu;
}

void meta_window_menu_popup(MetaWindowMenu* menu, int root_x, int root_y, int button, guint32 timestamp)
{
	GdkDevice *pointer;
	GdkSeat *seat;
	GdkDisplay *display;
	GdkSurface *surface = NULL;
	double sx = 0, sy = 0;
	GdkRectangle rect;

	menu->timestamp = timestamp;

	display = gtk_widget_get_display (menu->menu);
	seat = gdk_display_get_default_seat (display);
	pointer = gdk_seat_get_pointer (seat);
	if (pointer != NULL)
		surface = gdk_device_get_surface_at_position (pointer, &sx, &sy);

	rect.x = (int) sx;
	rect.y = (int) sy;
	rect.width = 1;
	rect.height = 1;

	gtk_popover_set_pointing_to (GTK_POPOVER (menu->menu), &rect);
	gtk_popover_popup (GTK_POPOVER (menu->menu));

	if (!gtk_widget_get_visible (menu->menu))
		meta_warning("GtkPopover failed to grab the pointer\n");
}

void meta_window_menu_free(MetaWindowMenu* menu)
{
	gtk_widget_unparent (menu->menu);
	g_free(menu);
}
