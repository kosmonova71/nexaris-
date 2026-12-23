/*
 * Copyright (C) 1997 - 2000 The Free Software Foundation
 * Copyright (C) 2000 Helix Code, Inc.
 * Copyright (C) 2000 Eazel, Inc.
 * Copyright (C) 2004 Red Hat Inc.
 * Copyright (C) 2026 Nexaris Developer Andrew Power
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

#ifndef __MENU_H__
#define __MENU_H__

#include "panel-widget.h"
#include "applet.h"
#include <gio/gio.h>

#ifdef __cplusplus
extern "C" {
#endif

/* PanelMenuItem: GtkButton subclass implementing the GtkMenuItem-like
 * API the panel menus use (label, image, accel, submenu, check state).
 * Exported so menu item widgets can subclass it. */
typedef struct _PanelMenuItem        PanelMenuItem;
typedef struct _PanelMenuItemClass   PanelMenuItemClass;
typedef struct _PanelMenuItemPrivate PanelMenuItemPrivate;

#define PANEL_TYPE_MENU_ITEM (panel_menu_item_get_type ())
#define PANEL_MENU_ITEM(obj) \
	(G_TYPE_CHECK_INSTANCE_CAST ((obj), PANEL_TYPE_MENU_ITEM, PanelMenuItem))
#define PANEL_IS_MENU_ITEM(obj) \
	(G_TYPE_CHECK_INSTANCE_TYPE ((obj), PANEL_TYPE_MENU_ITEM))

struct _PanelMenuItem {
	GtkButton parent;
	PanelMenuItemPrivate *priv;
};

struct _PanelMenuItemClass {
	GtkButtonClass parent_class;
};

GType		panel_menu_item_get_type	(void) G_GNUC_CONST;

void		setup_menuitem		  (GtkWidget        *menuitem,
					   GtkIconSize       icon_size,
					   GtkWidget        *pixmap,
					   const char       *title);
void            setup_menuitem_with_icon (GtkWidget         *menuitem,
					  GtkIconSize       icon_size,
					  GIcon             *gicon,
					  const char        *image_filename,
					  const char        *title);

GtkWidget      *create_empty_menu         (void);
GtkWidget      *create_applications_menu  (const char  *menu_file,
					   const char  *menu_path,
					   gboolean    always_show_image);
GtkWidget      *create_main_menu          (PanelWidget *panel);

void		setup_internal_applet_drag (GtkWidget             *menuitem,
					    PanelActionButtonType  type);
void            setup_uri_drag             (GtkWidget  *menuitem,
					    const char *uri,
					    const char *icon,
						GdkDragAction action);

GtkWidget *	panel_create_menu              (void);

/* GTK4 widget-menu compat (GtkPopover + GtkButton based) */
GtkWidget *	panel_menu_new                  (void);
GtkWidget *	panel_menu_box                  (GtkWidget *menu);
void		panel_menu_shell_append       (GtkWidget *menu,
						   GtkWidget *item);
GList *		panel_menu_get_children       (GtkWidget *menu);
GtkWidget *	panel_menu_item_new            (void);
GtkWidget *	panel_menu_item_new_with_mnemonic (const char *label);
GtkWidget *	panel_check_menu_item_new_with_mnemonic (const char *label);
GtkWidget *	panel_separator_menu_item_new  (void);
void		panel_menu_item_set_submenu    (GtkWidget *item,
						   GtkWidget *submenu);
GtkWidget *	panel_menu_item_get_submenu    (GtkWidget *item);
void		panel_menu_item_set_label      (GtkWidget *item,
						   const char *label);
const char *	panel_menu_item_get_label      (GtkWidget *item);
void		panel_check_menu_item_set_active (GtkWidget *item,
						    gboolean   active);
gboolean	panel_check_menu_item_get_active (GtkWidget *item);
void		panel_menu_item_set_image      (GtkWidget *item,
						   GtkWidget *image);
void		panel_menu_item_set_accel_label (GtkWidget *item,
						    const char *accel);
void		panel_menu_popup_at_widget     (GtkWidget *menu,
						   GtkWidget *widget,
						   GdkGravity widget_anchor,
						   GdkGravity menu_anchor,
						   const GdkRectangle *rect);
void		panel_menu_popup_at_point      (GtkWidget *menu,
						   GtkWidget *widget,
						   double x, double y);
void		panel_menu_popdown             (GtkWidget *menu);
GtkWidget *	panel_menu_get_attach_widget   (GtkWidget *menu);
void		panel_menu_attach_to_widget    (GtkWidget *menu,
						   GtkWidget *widget);
void		panel_menu_set_screen          (GtkWidget *menu,
						   GdkDisplay *display);
void		panel_menu_item_set_drag_uri   (GtkWidget *item,
						   const char *uri,
						   const char *icon_name);

GtkWidget *	panel_image_menu_item_new      (void);

GdkPixbuf *	panel_make_menu_icon (GtkIconTheme *icon_theme,
				      const char   *icon,
				      const char   *fallback,
				      int           size,
				      gboolean     *long_operation);

GdkDisplay      *menuitem_to_screen   (GtkWidget *menuitem);
PanelWidget    *menu_get_panel       (GtkWidget *menu);
GtkWidget      *add_menu_separator   (GtkWidget *menu);

gboolean menu_dummy_button_press_event (GtkWidget      *menuitem,
					GdkEvent       *event);

#ifdef __cplusplus
}
#endif

#endif /* __MENU_H__ */
