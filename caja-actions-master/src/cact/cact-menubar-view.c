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

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include <string.h>

#include "cact-main-toolbar.h"
#include "cact-menubar-priv.h"

static void on_view_toolbar_activated( GAction *action, BaseWindow *window, int toolbar_id );

/**
 * cact_menubar_view_on_update_sensitivities:
 * @bar: this #CactMenubar object.
 *
 * Update sensitivity of items of the View menu.
 */
void
cact_menubar_view_on_update_sensitivities( const CactMenubar *bar )
{
	guint count_list;

	/* expand all/collapse all requires at least one item in the list */
	count_list = bar->private->count_menus + bar->private->count_actions + bar->private->count_profiles;
	cact_menubar_enable_item( bar, "ExpandAllItem", count_list > 0 );
	cact_menubar_enable_item( bar, "CollapseAllItem", count_list > 0 );
}

/**
 * cact_menubar_view_on_expand_all:
 * @action: the #GAction action.
 * @parameter: unused
 * @user_data: the #BaseWindow main window.
 *
 * Triggers View / Expand all item.
 */
void
cact_menubar_view_on_expand_all( GAction *action, GVariant *parameter, gpointer user_data )
{
	CactTreeView *items_view;
	BaseWindow *window = BASE_WINDOW( user_data );

	items_view = cact_main_window_get_items_view( CACT_MAIN_WINDOW( window ));
	cact_tree_view_expand_all( items_view );
}

/**
 * cact_menubar_view_on_collapse_all:
 * @action: the #GAction action.
 * @parameter: unused
 * @user_data: the #BaseWindow main window.
 *
 * Triggers View / Collapse all item.
 */
void
cact_menubar_view_on_collapse_all( GAction *action, GVariant *parameter, gpointer user_data )
{
	CactTreeView *items_view;
	BaseWindow *window = BASE_WINDOW( user_data );

	items_view = cact_main_window_get_items_view( CACT_MAIN_WINDOW( window ));
	cact_tree_view_collapse_all( items_view );
}

/**
 * cact_menubar_view_on_toolbar_file:
 * @action: the #GAction action.
 * @parameter: unused
 * @user_data: the #BaseWindow main window.
 *
 * Triggers View / Toolbar / File item.
 */
void
cact_menubar_view_on_toolbar_file( GAction *action, GVariant *parameter, gpointer user_data )
{
	BaseWindow *window = BASE_WINDOW( user_data );

	/*on_view_toolbar_activated( action, window, MENUBAR_IPREFS_FILE_TOOLBAR, "/ui/FileToolbar", MENUBAR_FILE_TOOLBAR_POS );*/
	on_view_toolbar_activated( action, window, MAIN_TOOLBAR_FILE_ID );
}

/**
 * cact_menubar_view_on_toolbar_edit:
 * @action: the #GAction action.
 * @parameter: unused
 * @user_data: the #BaseWindow main window.
 *
 * Triggers View / Toolbar / Edit item.
 */
void
cact_menubar_view_on_toolbar_edit( GAction *action, GVariant *parameter, gpointer user_data )
{
	BaseWindow *window = BASE_WINDOW( user_data );

	/*on_view_toolbar_activated( action, window, MENUBAR_IPREFS_EDIT_TOOLBAR, "/ui/EditToolbar", MENUBAR_EDIT_TOOLBAR_POS );*/
	on_view_toolbar_activated( action, window, MAIN_TOOLBAR_EDIT_ID );
}

/**
 * cact_menubar_view_on_toolbar_tools:
 * @action: the #GAction action.
 * @parameter: unused
 * @user_data: the #BaseWindow main window.
 *
 * Triggers View / Toolbar / Tools item.
 */
void
cact_menubar_view_on_toolbar_tools( GAction *action, GVariant *parameter, gpointer user_data )
{
	BaseWindow *window = BASE_WINDOW( user_data );

	/*on_view_toolbar_activated( action, window, MENUBAR_IPREFS_TOOLS_TOOLBAR, "/ui/ToolsToolbar", MENUBAR_TOOLS_TOOLBAR_POS );*/
	on_view_toolbar_activated( action, window, MAIN_TOOLBAR_TOOLS_ID );
}

/**
 * cact_menubar_view_on_toolbar_help:
 * @action: the #GAction action.
 * @parameter: unused
 * @user_data: the #BaseWindow main window.
 *
 * Triggers View / Toolbar / Help item.
 */
void
cact_menubar_view_on_toolbar_help( GAction *action, GVariant *parameter, gpointer user_data )
{
	BaseWindow *window = BASE_WINDOW( user_data );

	/*on_view_toolbar_activated( action, window, MENUBAR_IPREFS_HELP_TOOLBAR, "/ui/HelpToolbar", MENUBAR_HELP_TOOLBAR_POS );*/
	on_view_toolbar_activated( action, window, MAIN_TOOLBAR_HELP_ID );
}

static void
on_view_toolbar_activated( GAction *action, BaseWindow *window, int toolbar_id )
{
	gboolean is_active;

	BAR_WINDOW_VOID( window );

	is_active = g_variant_get_boolean( g_action_get_state( action ));
	cact_main_toolbar_activate( CACT_MAIN_WINDOW( window ), toolbar_id, is_active );
}

/*
 * When one of the actions handling the position of the notebook tabs is
 * activated/changed, the position is determined from the action name.
 * @action: the #GAction
 * @state: the new state (#GVariant)
 * @user_data: the #BaseWindow main window
 *
 * These are stateful boolean actions, so this is connected to their
 * "change-state" signal; a GMenu boolean action is driven this way and
 * not through "activate". Only the transition to TRUE is acted upon.
 */
void
cact_menubar_view_on_tabs_pos_changed( GAction *action, GVariant *state, gpointer user_data )
{
	BaseWindow *window = BASE_WINDOW( user_data );
	CactMenubar *bar = CACT_MENUBAR( g_object_get_data( G_OBJECT( window ), WINDOW_DATA_MENUBAR ));
	GtkNotebook *notebook;
	const gchar *name;

	if( !g_variant_get_boolean( state )){
		/* only the transition to TRUE selects a position */
		return;
	}

	notebook = GTK_NOTEBOOK( base_window_get_widget( BASE_WINDOW( window ), "MainNotebook" ));
	name = g_action_get_name( action );

	if( strcmp( name, "TabsPosLeftItem" ) == 0 ){
		gtk_notebook_set_tab_pos( notebook, GTK_POS_LEFT );
	} else if( strcmp( name, "TabsPosRightItem" ) == 0 ){
		gtk_notebook_set_tab_pos( notebook, GTK_POS_RIGHT );
	} else if( strcmp( name, "TabsPosTopItem" ) == 0 ){
		gtk_notebook_set_tab_pos( notebook, GTK_POS_TOP );
	} else if( strcmp( name, "TabsPosBottomItem" ) == 0 ){
		gtk_notebook_set_tab_pos( notebook, GTK_POS_BOTTOM );
	}

	/* make the group mutually exclusive: turn the others off
	 */
	if( bar && CACT_IS_MENUBAR( bar )){
		unsigned int i;
		for( i = 0 ; i < G_N_ELEMENTS( bar->private->tabs_actions ); ++i ){
			if( bar->private->tabs_actions[i] && g_action_get_name( G_ACTION( bar->private->tabs_actions[i] )) && strcmp( g_action_get_name( G_ACTION( bar->private->tabs_actions[i] )), name ) != 0 ){
				g_simple_action_set_state( G_SIMPLE_ACTION( bar->private->tabs_actions[i] ), g_variant_new_boolean( FALSE ));
			}
		}
	}
}
