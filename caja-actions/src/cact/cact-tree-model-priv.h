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

/**
 * SECTION: cact_tree_model
 * @short_description: #CactTreeModel private data definition.
 * @include: cact/cact-tree-model-priv.h
 */

#ifndef __CACT_TREE_MODEL_PRIV_H__
#define __CACT_TREE_MODEL_PRIV_H__

#include "base-window.h"
#include "cact-clipboard.h"

G_BEGIN_DECLS

/* private instance data
 */
struct _CactTreeModelPrivate {
	gboolean       dispose_has_run;

	/* data set at instanciation time
	 */
	BaseWindow    *window;
	guint          mode;
	CactClipboard *clipboard;

	/* the model chain (owned by the GtkListView via references)
	 */
	GListStore    *store;
	GtkFilterListModel *filter_model;
	GtkSortListModel   *sort_model;
	GtkSelectionModel *selection;

	/* runtime data
	 */
	gboolean       drag_has_profiles;
};

#define TREE_MODEL_STATUSBAR_CONTEXT	"cact-tree-model-statusbar-context"

/* GTK4 DnD uses GtkDropTarget / GtkDragSource instead of GtkTreeDragDest /
 * GtkTreeDragSource. These are stubs pending full DnD porting.
 */

/* gboolean       cact_tree_model_dnd_idrag_dest_drag_data_received( GtkDropTarget *drop_target, GdkDrop *drop, const GValue *value, guint x, guint y, guint time ); */
/* gboolean       cact_tree_model_dnd_idrag_dest_drop_possible( GtkDropTarget *drop_target, const GdkContentFormats *formats, guint x, guint y ); */

/* GdkDragAction  cact_tree_model_dnd_imulti_drag_source_get_drag_actions( GtkDragSource *drag_source ); */
/* GdkContentFormats *cact_tree_model_dnd_imulti_drag_source_get_formats( GtkDragSource *drag_source ); */
/* void           cact_tree_model_dnd_imulti_drag_source_prepare( GtkDragSource *drag_source, double x, double y, gpointer data ); */

/* void           cact_tree_model_dnd_on_drag_begin( GtkWidget *widget, GdkDragContext *context, BaseWindow *window ); */
/*gboolean       on_drag_motion( GtkWidget *widget, GdkDragContext *context, gint x, gint y, guint time, BaseWindow *window );*/
/*gboolean       on_drag_drop( GtkWidget *widget, GdkDragContext *context, gint x, gint y, guint time, BaseWindow *window );*/
/* void           cact_tree_model_dnd_on_drag_end( GtkWidget *widget, GdkDragContext *context, BaseWindow *window ); */

G_END_DECLS

#endif /* __CACT_TREE_MODEL_PRIV_H__ */
