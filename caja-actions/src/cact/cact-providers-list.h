/*
 * Caja-Actions
 * A Caja extension which offers configurable context menu actions.
 *
 * Copyright (C) 2005 The GNOME Foundation
 * Copyright (C) 2006-2008 Frederic Ruaudel and others (see AUTHORS)
 * Copyright (C) 2009-2012 Pierre Wieser and others (see AUTHORS)
 *
 * Caja-Actions is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General  Public  License  as
 * published by the Free Software Foundation; either  version  2  of
 * the License, or (at your option) any later version.
 *
 * Caja-Actions is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even  the  implied  warranty  of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See  the  GNU
 * General Public License for more details.
 *
 * You should have received a copy of the GNU General Public  License
 * along with Caja-Actions; see the file  COPYING.  If  not,  see
 * <http://www.gnu.org/licenses/>.
 *
 * Authors:
 *   Frederic Ruaudel <grumz@grumz.net>
 *   Rodrigo Moya <rodrigo@Nexarisdb.org>
 *   Pierre Wieser <pwieser@trychlos.org>
 *   ... and many others (see AUTHORS)
 */

#ifndef __CACT_PROVIDERS_LIST_H__
#define __CACT_PROVIDERS_LIST_H__

/**
 * SECTION: cact_providers_list
 * @short_description: I/O providers list view management.
 * @include: cact/cact-providers-list.h
 *
 * GTK4 port: GtkTreeView / GtkListStore are removed. The list is now a
 * GtkListView backed by a GListStore of CactProvidersRow objects, rendered
 * through a GtkSignalListItemFactory.
 */

#include <gtk/gtk.h>

#include "base-window.h"

G_BEGIN_DECLS

void    cact_providers_list_create_model( GtkListView *listview );
void    cact_providers_list_init_view( BaseWindow *window, GtkListView *listview );
void    cact_providers_list_save( BaseWindow *window );
void    cact_providers_list_dispose( BaseWindow *window );

G_END_DECLS

#endif /* __CACT_PROVIDERS_LIST_H__ */
