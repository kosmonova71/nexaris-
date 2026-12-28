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

#ifndef __CACT_MENUBAR_PRIV_H__
#define __CACT_MENUBAR_PRIV_H__

/*
 * SECTION: cact-menubar-priv
 * @title: CactMenubarPrivate
 * @short_description: The Menubar private data definition
 * @include: cact-menubar-priv.h
 *
 * This file should only be included by cact-menubar -derived files.
 */

#include <core/na-updater.h>

#include "cact-menubar.h"
#include "cact-sort-buttons.h"

#include <gio/gio.h>

G_BEGIN_DECLS

struct _CactMenubarPrivate {
	/*< private >*/
	gboolean         dispose_has_run;

	/* set at instanciation time
	 */
	BaseWindow      *window;
	gulong			 update_sensitivities_handler_id;

	/* set at initialization time
	 */
	NAUpdater       *updater;
	CactSortButtons *sort_buttons;
	GActionGroup    *action_group;
	gboolean         is_level_zero_writable;
	gboolean         has_writable_providers;

	/* set when the selection changes
	 */
	guint            count_selected;
	GList           *selected_items;
	gboolean         is_parent_writable;		/* new menu/new action/paste menu or action */
	gboolean         enable_new_profile;		/* new profile/paste a profile */
	gboolean         is_action_writable;
	gboolean         are_parents_writable;		/* duplicate */
	gboolean         are_items_writable;		/* cut/delete */

	/* set when the count of modified or deleted NAObjectItem changes
	 * or when the lever zero is changed
	 */
	gboolean         is_tree_modified;

	/* set on focus in/out
	 */
	gboolean         treeview_has_focus;

	/* opening a contextual popup menu
	 */
	gboolean         context_menu_open;
	gulong           context_menu_visible_handler_id;

	/* set when total count of items changes
	 */
	gint             count_menus;
	gint             count_actions;
	gint             count_profiles;
	gboolean         have_exportables;

	/* notebook tabs position radio actions
	 */
	GSimpleAction   *tabs_actions[ 4 ];
	guint            tabs_positions[ 4 ];

	/* *** */
	gint            selected_menus;
	gint            selected_actions;
	gint            selected_profiles;
	gint            clipboard_menus;
	gint            clipboard_actions;
	gint            clipboard_profiles;
	/* *** */

	/* GMenu models (main menubar and context popup) built by the menubar
	 */
	GMenuModel *menu_model;
	GMenuModel *context_menu_model;
	GtkPopover *context_popover;
};

/* Signal emitted by the CactMenubar object on itself
 */
#define MENUBAR_SIGNAL_UPDATE_SENSITIVITIES		"menubar-signal-update-sensitivities"

/* Convenience macros to get a CactMenubar from a BaseWindow
 */
#define WINDOW_DATA_MENUBAR						"window-data-menubar"

#define BAR_WINDOW_VOID( window ) \
		g_return_if_fail( BASE_IS_WINDOW( window )); \
		CactMenubar *bar = ( CactMenubar * ) g_object_get_data( G_OBJECT( window ), WINDOW_DATA_MENUBAR ); \
		g_return_if_fail( CACT_IS_MENUBAR( bar ));

#define BAR_WINDOW_VALUE( window, value ) \
		g_return_val_if_fail( BASE_IS_WINDOW( window ), value ); \
		CactMenubar *bar = ( CactMenubar * ) g_object_get_data( G_OBJECT( window ), WINDOW_DATA_MENUBAR ); \
		g_return_val_if_fail( CACT_IS_MENUBAR( bar ), value );

/* These functions should only be called from a cact-menubar-derived file
 */
void cact_menubar_enable_item                        ( const CactMenubar *bar, const gchar *name, gboolean enabled );

void cact_menubar_edit_on_update_sensitivities       ( const CactMenubar *bar );

void cact_menubar_edit_on_cut                        ( GAction *action, GVariant *parameter, gpointer user_data );
void cact_menubar_edit_on_copy                       ( GAction *action, GVariant *parameter, gpointer user_data );
void cact_menubar_edit_on_paste                      ( GAction *action, GVariant *parameter, gpointer user_data );
void cact_menubar_edit_on_paste_into                 ( GAction *action, GVariant *parameter, gpointer user_data );
void cact_menubar_edit_on_duplicate                  ( GAction *action, GVariant *parameter, gpointer user_data );
void cact_menubar_edit_on_delete                     ( GAction *action, GVariant *parameter, gpointer user_data );
void cact_menubar_edit_on_reload                     ( GAction *action, GVariant *parameter, gpointer user_data );
void cact_menubar_edit_on_prefererences              ( GAction *action, GVariant *parameter, gpointer user_data );

void cact_menubar_file_initialize                    (       CactMenubar *bar );
void cact_menubar_file_on_update_sensitivities       ( const CactMenubar *bar );

void cact_menubar_file_on_new_menu                   ( GAction *action, GVariant *parameter, gpointer user_data );
void cact_menubar_file_on_new_action                 ( GAction *action, GVariant *parameter, gpointer user_data );
void cact_menubar_file_on_new_profile                ( GAction *action, GVariant *parameter, gpointer user_data );
void cact_menubar_file_on_save                       ( GAction *action, GVariant *parameter, gpointer user_data );
void cact_menubar_file_on_quit                       ( GAction *action, GVariant *parameter, gpointer user_data );

void cact_menubar_file_save_items                    ( BaseWindow *window );

void cact_menubar_help_on_update_sensitivities       ( const CactMenubar *bar );

void cact_menubar_help_on_help                       ( GAction *action, GVariant *parameter, gpointer user_data );
void cact_menubar_help_on_about                      ( GAction *action, GVariant *parameter, gpointer user_data );

void cact_menubar_maintainer_on_update_sensitivities ( const CactMenubar *bar );

void cact_menubar_maintainer_on_dump_selection       ( GAction *action, GVariant *parameter, gpointer user_data );
void cact_menubar_maintainer_on_brief_tree_store_dump( GAction *action, GVariant *parameter, gpointer user_data );
void cact_menubar_maintainer_on_list_modified_items  ( GAction *action, GVariant *parameter, gpointer user_data );
void cact_menubar_maintainer_on_dump_clipboard       ( GAction *action, GVariant *parameter, gpointer user_data );
void cact_menubar_maintainer_on_test_function        ( GAction *action, GVariant *parameter, gpointer user_data );

void cact_menubar_tools_on_update_sensitivities      ( const CactMenubar *bar );

void cact_menubar_tools_on_import                    ( GAction *action, GVariant *parameter, gpointer user_data );
void cact_menubar_tools_on_export                    ( GAction *action, GVariant *parameter, gpointer user_data );

void cact_menubar_view_on_update_sensitivities       ( const CactMenubar *bar );

void cact_menubar_view_on_expand_all                 ( GAction *action, GVariant *parameter, gpointer user_data );
void cact_menubar_view_on_collapse_all               ( GAction *action, GVariant *parameter, gpointer user_data );
void cact_menubar_view_on_toolbar_file               ( GAction *action, GVariant *parameter, gpointer user_data );
void cact_menubar_view_on_toolbar_edit               ( GAction *action, GVariant *parameter, gpointer user_data );
void cact_menubar_view_on_toolbar_tools              ( GAction *action, GVariant *parameter, gpointer user_data );
void cact_menubar_view_on_toolbar_help               ( GAction *action, GVariant *parameter, gpointer user_data );

void cact_menubar_view_on_tabs_pos_changed           ( GAction *action, GVariant *state, gpointer user_data );

G_END_DECLS

#endif /* __CACT_MENUBAR_PRIV_H__ */
