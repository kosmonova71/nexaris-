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

#ifndef __MSD_STATUS_ICON_H__
#define __MSD_STATUS_ICON_H__

#include <glib-object.h>
#include <gdk-pixbuf/gdk-pixbuf.h>

G_BEGIN_DECLS

#define MSD_TYPE_STATUS_ICON (msd_status_icon_get_type ())
G_DECLARE_FINAL_TYPE (MsdStatusIcon, msd_status_icon, MSD, STATUS_ICON, GObject)

typedef struct _MsdStatusIconMenu      MsdStatusIconMenu;
typedef struct _MsdStatusIconMenuItem  MsdStatusIconMenuItem;

MsdStatusIcon *msd_status_icon_new (void);
MsdStatusIcon *msd_status_icon_new_from_icon_name (const char *icon_name);

void     msd_status_icon_set_from_icon_name (MsdStatusIcon *icon,
                                             const char    *icon_name);
void     msd_status_icon_set_from_pixbuf    (MsdStatusIcon *icon,
                                             GdkPixbuf     *pixbuf);
void     msd_status_icon_set_name           (MsdStatusIcon *icon,
                                             const char    *name);
void     msd_status_icon_set_tooltip_text   (MsdStatusIcon *icon,
                                             const char    *tooltip_text);
void     msd_status_icon_set_visible        (MsdStatusIcon *icon,
                                             gboolean        visible);
gboolean msd_status_icon_is_embedded        (MsdStatusIcon *icon);
const char *msd_status_icon_get_icon_name   (MsdStatusIcon *icon);

/* StatusNotifierItem "Status" property values */
typedef enum {
        MSD_STATUS_ICON_STATUS_PASSIVE        = 0,
        MSD_STATUS_ICON_STATUS_ACTIVE,
        MSD_STATUS_ICON_STATUS_NEEDS_ATTENTION
} MsdStatusIconStatus;

void msd_status_icon_set_status (MsdStatusIcon        *icon,
                                 MsdStatusIconStatus   status);

/* Popup menus are exported over D-Bus (com.canonical.dbusmenu) and shown
 * by the StatusNotifierWatcher.  Build the menu inside the "popup-menu"
 * (or ContextMenu-driven) handler, then hand it to the icon. */

MsdStatusIconMenu      *msd_status_icon_menu_new               (void);
MsdStatusIconMenuItem  *msd_status_icon_menu_append            (MsdStatusIconMenu      *menu,
                                                                const char             *label,
                                                                const char             *icon_name,
                                                                const char             *action);
MsdStatusIconMenuItem  *msd_status_icon_menu_append_separator  (MsdStatusIconMenu      *menu);
MsdStatusIconMenuItem  *msd_status_icon_menu_append_checkable  (MsdStatusIconMenu      *menu,
                                                                const char             *label,
                                                                const char             *icon_name,
                                                                const char             *action,
                                                                gboolean                checked,
                                                                gboolean                radio);
MsdStatusIconMenu      *msd_status_icon_menu_item_submenu      (MsdStatusIconMenuItem  *item);
void                    msd_status_icon_menu_item_set_checked  (MsdStatusIconMenuItem  *item,
                                                                gboolean                checked);
void                    msd_status_icon_menu_item_set_sensitive(MsdStatusIconMenuItem  *item,
                                                                gboolean                sensitive);
void                    msd_status_icon_menu_item_set_label    (MsdStatusIconMenuItem  *item,
                                                                const char             *label);
void                    msd_status_icon_menu_free              (MsdStatusIconMenu      *menu);

/* Attach a built menu; the icon takes a reference.  Pass NULL to clear. */
void msd_status_icon_set_menu (MsdStatusIcon       *icon,
                               MsdStatusIconMenu   *menu);

/* Signals on MsdStatusIcon:
 *   "activate"              ()
 *   "secondary-activate"    ()
 *   "popup-menu"            (guint button, guint32 time)  -- button/time are 0,
 *                           the position is handled by the watcher
 *   "scroll"                (gint delta, const char *orientation)
 *   "menu-item-activated"   (const char *action)
 */

G_END_DECLS

#endif /* __MSD_STATUS_ICON_H__ */
