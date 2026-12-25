/* -*- Mode: C; tab-width: 8; indent-tabs-mode: nil; c-basic-offset: 8 -*-
 *
 * Copyright (C) 2025 Nexaris Developers
 *
 * GTK4 has no GtkStatusIcon.  This is a minimal StatusNotifierItem
 * implementation (org.kde.StatusNotifierItem over D-Bus) with a
 * dbusmenu-backed popup menu, API-compatible with the subset of
 * GtkStatusIcon used by GTK4 components.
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

#ifndef __NEXARIS_SNI_STATUS_ICON_H__
#define __NEXARIS_SNI_STATUS_ICON_H__

#include <glib-object.h>
#include <gdk-pixbuf/gdk-pixbuf.h>

G_BEGIN_DECLS

#define NEXARIS_SNI_TYPE_STATUS_ICON (nexaris_sni_status_icon_get_type ())
G_DECLARE_FINAL_TYPE (NexarisSniStatusIcon, nexaris_sni_status_icon, NEXARIS_SNI, STATUS_ICON, GObject)

typedef struct _NexarisSniStatusIconMenu      NexarisSniStatusIconMenu;
typedef struct _NexarisSniStatusIconMenuItem  NexarisSniStatusIconMenuItem;

NexarisSniStatusIcon *nexaris_sni_status_icon_new (void);
NexarisSniStatusIcon *nexaris_sni_status_icon_new_from_icon_name (const char *icon_name);

void     nexaris_sni_status_icon_set_from_icon_name (NexarisSniStatusIcon *icon,
                                             const char    *icon_name);
void     nexaris_sni_status_icon_set_from_pixbuf    (NexarisSniStatusIcon *icon,
                                             GdkPixbuf     *pixbuf);
void     nexaris_sni_status_icon_set_name           (NexarisSniStatusIcon *icon,
                                             const char    *name);
void     nexaris_sni_status_icon_set_tooltip_text   (NexarisSniStatusIcon *icon,
                                             const char    *tooltip_text);
void     nexaris_sni_status_icon_set_visible        (NexarisSniStatusIcon *icon,
                                             gboolean        visible);
gboolean nexaris_sni_status_icon_is_embedded        (NexarisSniStatusIcon *icon);
const char *nexaris_sni_status_icon_get_icon_name   (NexarisSniStatusIcon *icon);

/* StatusNotifierItem "Status" property values */
typedef enum {
        NEXARIS_SNI_STATUS_ICON_STATUS_PASSIVE        = 0,
        NEXARIS_SNI_STATUS_ICON_STATUS_ACTIVE,
        NEXARIS_SNI_STATUS_ICON_STATUS_NEEDS_ATTENTION
} NexarisSniStatusIconStatus;

void nexaris_sni_status_icon_set_status (NexarisSniStatusIcon        *icon,
                                 NexarisSniStatusIconStatus   status);

/* Popup menus are exported over D-Bus (com.canonical.dbusmenu) and shown
 * by the StatusNotifierWatcher.  Build the menu inside the "popup-menu"
 * (or ContextMenu-driven) handler, then hand it to the icon. */

NexarisSniStatusIconMenu      *nexaris_sni_status_icon_menu_new               (void);
NexarisSniStatusIconMenuItem  *nexaris_sni_status_icon_menu_append            (NexarisSniStatusIconMenu      *menu,
                                                                const char             *label,
                                                                const char             *icon_name,
                                                                const char             *action);
NexarisSniStatusIconMenuItem  *nexaris_sni_status_icon_menu_append_separator  (NexarisSniStatusIconMenu      *menu);
NexarisSniStatusIconMenuItem  *nexaris_sni_status_icon_menu_append_checkable  (NexarisSniStatusIconMenu      *menu,
                                                                const char             *label,
                                                                const char             *icon_name,
                                                                const char             *action,
                                                                gboolean                checked,
                                                                gboolean                radio);
NexarisSniStatusIconMenu      *nexaris_sni_status_icon_menu_item_submenu      (NexarisSniStatusIconMenuItem  *item);
void                    nexaris_sni_status_icon_menu_item_set_checked  (NexarisSniStatusIconMenuItem  *item,
                                                                gboolean                checked);
void                    nexaris_sni_status_icon_menu_item_set_sensitive(NexarisSniStatusIconMenuItem  *item,
                                                                gboolean                sensitive);
void                    nexaris_sni_status_icon_menu_item_set_label    (NexarisSniStatusIconMenuItem  *item,
                                                                const char             *label);
void                    nexaris_sni_status_icon_menu_free              (NexarisSniStatusIconMenu      *menu);

/* Attach a built menu; the icon takes a reference.  Pass NULL to clear. */
void nexaris_sni_status_icon_set_menu (NexarisSniStatusIcon       *icon,
                               NexarisSniStatusIconMenu   *menu);

/* Signals on NexarisSniStatusIcon:
 *   "activate"              ()
 *   "secondary-activate"    ()
 *   "popup-menu"            (guint button, guint32 time)  -- button/time are 0,
 *                           the position is handled by the watcher
 *   "scroll"                (gint delta, const char *orientation)
 *   "menu-item-activated"   (const char *action)
 */

G_END_DECLS

#endif /* __NEXARIS_SNI_STATUS_ICON_H__ */
