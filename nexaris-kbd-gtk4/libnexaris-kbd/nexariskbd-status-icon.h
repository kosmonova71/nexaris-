/* -*- Mode: C; tab-width: 8; indent-tabs-mode: nil; c-basic-offset: 8 -*-
 *
 * Copyright (C) 2025 Nexaris Developers
 *
 * GTK4 has no GtkStatusIcon.  This is a minimal StatusNotifierItem
 * implementation (org.kde.StatusNotifierItem over D-Bus) with a
 * dbusmenu-backed popup menu, API-compatible with the subset of
 * GtkStatusIcon used by nexaris-settings-daemon plugins.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA 02111-1307, USA.
 *
 */

#ifndef __NexarisKBD_STATUS_ICON_H__
#define __NexarisKBD_STATUS_ICON_H__

#include <glib-object.h>
#include <gdk-pixbuf/gdk-pixbuf.h>

G_BEGIN_DECLS

#define NexarisKBD_STATUS_ICON_TYPE (nexariskbd_status_icon_get_type ())
G_DECLARE_FINAL_TYPE (NexariskbdStatusIcon, nexariskbd_status_icon, NexarisKBD, STATUS_ICON, GObject)

typedef struct _NexariskbdStatusIconMenu      NexariskbdStatusIconMenu;
typedef struct _NexariskbdStatusIconMenuItem  NexariskbdStatusIconMenuItem;

NexariskbdStatusIcon *nexariskbd_status_icon_new (void);
NexariskbdStatusIcon *nexariskbd_status_icon_new_from_icon_name (const char *icon_name);

void     nexariskbd_status_icon_set_from_icon_name (NexariskbdStatusIcon *icon,
                                             const char    *icon_name);
void     nexariskbd_status_icon_set_from_pixbuf    (NexariskbdStatusIcon *icon,
                                             GdkPixbuf     *pixbuf);
void     nexariskbd_status_icon_set_name           (NexariskbdStatusIcon *icon,
                                             const char    *name);
void     nexariskbd_status_icon_set_tooltip_text   (NexariskbdStatusIcon *icon,
                                             const char    *tooltip_text);
void     nexariskbd_status_icon_set_visible        (NexariskbdStatusIcon *icon,
                                             gboolean        visible);
gboolean nexariskbd_status_icon_is_embedded        (NexariskbdStatusIcon *icon);
const char *nexariskbd_status_icon_get_icon_name   (NexariskbdStatusIcon *icon);

/* StatusNotifierItem "Status" property values */
typedef enum {
        NexarisKBD_STATUS_ICON_STATUS_PASSIVE        = 0,
        NexarisKBD_STATUS_ICON_STATUS_ACTIVE,
        NexarisKBD_STATUS_ICON_STATUS_NEEDS_ATTENTION
} NexariskbdStatusIconStatus;

void nexariskbd_status_icon_set_status (NexariskbdStatusIcon        *icon,
                                 NexariskbdStatusIconStatus   status);

/* Popup menus are exported over D-Bus (com.canonical.dbusmenu) and shown
 * by the StatusNotifierWatcher.  Build the menu inside the "popup-menu"
 * (or ContextMenu-driven) handler, then hand it to the icon. */

NexariskbdStatusIconMenu      *nexariskbd_status_icon_menu_new               (void);
NexariskbdStatusIconMenuItem  *nexariskbd_status_icon_menu_append            (NexariskbdStatusIconMenu      *menu,
                                                                const char             *label,
                                                                const char             *icon_name,
                                                                const char             *action);
NexariskbdStatusIconMenuItem  *nexariskbd_status_icon_menu_append_separator  (NexariskbdStatusIconMenu      *menu);
NexariskbdStatusIconMenuItem  *nexariskbd_status_icon_menu_append_checkable  (NexariskbdStatusIconMenu      *menu,
                                                                const char             *label,
                                                                const char             *icon_name,
                                                                const char             *action,
                                                                gboolean                checked,
                                                                gboolean                radio);
NexariskbdStatusIconMenu      *nexariskbd_status_icon_menu_item_submenu      (NexariskbdStatusIconMenuItem  *item);
void                    nexariskbd_status_icon_menu_item_set_checked  (NexariskbdStatusIconMenuItem  *item,
                                                                gboolean                checked);
void                    nexariskbd_status_icon_menu_item_set_sensitive(NexariskbdStatusIconMenuItem  *item,
                                                                gboolean                sensitive);
void                    nexariskbd_status_icon_menu_item_set_label    (NexariskbdStatusIconMenuItem  *item,
                                                                const char             *label);
void                    nexariskbd_status_icon_menu_free              (NexariskbdStatusIconMenu      *menu);

/* Attach a built menu; the icon takes a reference.  Pass NULL to clear. */
void nexariskbd_status_icon_set_menu (NexariskbdStatusIcon       *icon,
                               NexariskbdStatusIconMenu   *menu);

/* Signals on NexariskbdStatusIcon:
 *   "activate"              ()
 *   "secondary-activate"    ()
 *   "popup-menu"            (guint button, guint32 time)  -- button/time are 0,
 *                           the position is handled by the watcher
 *   "scroll"                (gint delta, const char *orientation)
 *   "menu-item-activated"   (const char *action)
 */

G_END_DECLS

#endif /* __NexarisKBD_STATUS_ICON_H__ */
