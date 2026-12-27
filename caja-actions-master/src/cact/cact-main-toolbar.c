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

#include "cact-application.h"
#include "cact-main-toolbar.h"
#include "cact-main-window.h"
#include "cact-menubar-priv.h"

/* namespace of the menubar action group, as inserted into the toplevel window
 */
#define MENU_GROUP_PREFIX "win."

typedef struct {
	int      id;
	gchar   *prefs_key;
	gboolean displayed_per_default;
	gchar   *ui_item;
}
	ToolbarProps;

static ToolbarProps toolbar_props[] = {
		{ MAIN_TOOLBAR_FILE_ID , NA_IPREFS_MAIN_TOOLBAR_FILE_DISPLAY,   TRUE, "ViewFileToolbarItem" },
		{ MAIN_TOOLBAR_EDIT_ID , NA_IPREFS_MAIN_TOOLBAR_EDIT_DISPLAY,  FALSE, "ViewEditToolbarItem" },
		{ MAIN_TOOLBAR_TOOLS_ID, NA_IPREFS_MAIN_TOOLBAR_TOOLS_DISPLAY, FALSE, "ViewToolsToolbarItem" },
		{ MAIN_TOOLBAR_HELP_ID , NA_IPREFS_MAIN_TOOLBAR_HELP_DISPLAY,   TRUE, "ViewHelpToolbarItem" }
};

/* toolbar items (action names) displayed in each toolbar, terminated by NULL
 */
static const gchar *file_toolbar_items[]  = { "NewActionItem", "SaveItem", "QuitItem", NULL };
static const gchar *edit_toolbar_items[]  = { "CutItem", "CopyItem", "PasteItem", "DeleteItem", "ReloadActionsItem", "PreferencesItem", NULL };
static const gchar *tools_toolbar_items[] = { "ImportItem", NULL };
static const gchar *help_toolbar_items[]  = { "HelpItem", "AboutItem", NULL };

static const gchar **st_toolbar_items[] = {
		file_toolbar_items,
		edit_toolbar_items,
		tools_toolbar_items,
		help_toolbar_items
};

/* defines the relative position of the main toolbars
 * that is: they are listed here in the order they should be displayed
 */
static int toolbar_pos[] = {
		MAIN_TOOLBAR_FILE_ID,
		MAIN_TOOLBAR_EDIT_ID,
		MAIN_TOOLBAR_TOOLS_ID,
		MAIN_TOOLBAR_HELP_ID
};

/* toolbar widgets, indexed by toolbar id - 1
 */
static GtkWidget *st_toolbars[ 4 ] = { NULL, NULL, NULL, NULL };

static void          init_toolbar( BaseWindow *window, GActionGroup *group, int toolbar_id );
static void          on_toolbar_toggle_activated( GAction *action, GVariant *parameter, gpointer user_data );
static void          reorder_toolbars( GtkWidget *hbox, int toolbar_id, GtkWidget *handle );
static void          fill_toolbar( GtkWidget *toolbar, const gchar **items );
static ToolbarProps *get_toolbar_properties( int toolbar_id );

/**
 * cact_main_toolbar_init:
 * @window: this #CactMainWindow window.
 *
 * Setup the initial display of the standard main toolbars.
 *
 * This actually only setup the initial state of the toggle options in
 * View > Toolbars menu; when an option is activated, this will trigger
 * the 'on_toolbar_toggle_activated()' which will actually display the
 * toolbar.
 */
void
cact_main_toolbar_init( BaseWindow *window, GActionGroup *group )
{
	static const gchar *thisfn = "cact_main_toolbar_init";
	int i;

	g_debug( "%s: window=%p, group=%p", thisfn, ( void * ) window, ( void * ) group );

	for( i = 0 ; i < G_N_ELEMENTS( toolbar_pos ) ; ++i ){
		init_toolbar( window, group, toolbar_pos[i] );
	}
}

static void
init_toolbar( BaseWindow *window, GActionGroup *group, int toolbar_id )
{
	ToolbarProps *props;
	gboolean is_active;
	GSimpleAction *action;
	GtkWidget *toolbar;

	props = get_toolbar_properties( toolbar_id );
	if( !props ){
		return;
	}

	is_active = na_settings_get_boolean( props->prefs_key, NULL, NULL );

	action = g_simple_action_new_stateful( props->ui_item, G_VARIANT_TYPE_BOOLEAN, g_variant_new_boolean( is_active ));
	g_signal_connect( G_OBJECT( action ), "change-state", G_CALLBACK( on_toolbar_toggle_activated ), window );
	g_action_map_add_action( G_ACTION_MAP( group ), G_ACTION( action ));
	g_object_set_data( G_OBJECT( action ), "toolbar-id", GINT_TO_POINTER( toolbar_id ));

	toolbar = gtk_box_new( GTK_ORIENTATION_HORIZONTAL, 2 );
	gtk_widget_set_hexpand( toolbar, TRUE );
	fill_toolbar( toolbar, st_toolbar_items[ toolbar_id - 1 ]);

	st_toolbars[ toolbar_id - 1 ] = toolbar;

	if( is_active ){
		cact_main_toolbar_activate( CACT_MAIN_WINDOW( window ), toolbar_id, TRUE );
	}
}

static void
on_toolbar_toggle_activated( GAction *action, GVariant *state, gpointer user_data )
{
	BaseWindow *window = BASE_WINDOW( user_data );
	int toolbar_id;
	gboolean new_active;
	GtkWidget *toolbar;

	g_return_if_fail( G_IS_ACTION( action ));
	g_return_if_fail( CACT_IS_MAIN_WINDOW( window ));

	toolbar_id = GPOINTER_TO_INT( g_object_get_data( G_OBJECT( action ), "toolbar-id" ));
	new_active = g_variant_get_boolean( state );

	g_simple_action_set_state( G_SIMPLE_ACTION( action ), g_variant_new_boolean( new_active ));

	toolbar = st_toolbars[ toolbar_id - 1 ];
	cact_main_toolbar_activate( CACT_MAIN_WINDOW( window ), toolbar_id, new_active );
}

/**
 * cact_main_toolbar_activate:
 * @window: this #CactMainWindow.
 * @toolbar_id: the id of the activated toolbar.
 * @active: whether this toolbar is activated or not.
 *
 * Activate or desactivate the toolbar.
 *
 * pwi 2013-09-07
 * GtkHandleBox has been deprecated starting with Gtk 3.4 and there is
 * no replacement (see https://developer.gnome.org/gtk3/stable/GtkHandleBox.html).
 * So exit floating toolbars :(
 */
void
cact_main_toolbar_activate( CactMainWindow *window, int toolbar_id, gboolean active )
{
	static const gchar *thisfn = "cact_main_toolbar_activate";
	ToolbarProps *props;
	GtkWidget *toolbar, *hbox;

	props = get_toolbar_properties( toolbar_id );
	if( !props ){
		return;
	}

	toolbar = st_toolbars[ toolbar_id - 1 ];
	g_debug( "%s: toolbar=%p, id=%d, active=%s", thisfn, ( void * ) toolbar, toolbar_id, active ? "True":"False" );
	hbox = base_window_get_widget( BASE_WINDOW( window ), "ToolbarHBox" );

	if( active ){
		gtk_box_append( GTK_BOX( hbox ), toolbar );
		gtk_widget_set_hexpand( toolbar, TRUE );
		reorder_toolbars( hbox, toolbar_id, toolbar );
		gtk_widget_set_visible( toolbar, TRUE );

	} else {
		gtk_box_remove( GTK_BOX( hbox ), toolbar );
	}
	na_settings_set_boolean( props->prefs_key, active );
}

/*
 * @hbox: the GtkBox container
 * @toolbar_id: toolbar identifier
 * @handle: hbox child, the GtkToolbar itself
 *
 * reposition the newly activated toolbar in handle
 * so that the relative positions of toolbars are respected in hbox
 */
static void
reorder_toolbars( GtkWidget *hbox, int toolbar_id, GtkWidget *handle )
{
	int this_canonic_rel_pos;
	int i;
	GtkWidget *child;
	int pos;
	int canonic_pos;

	this_canonic_rel_pos = 0;
	for( i = 0 ; i < G_N_ELEMENTS( toolbar_pos ); ++ i ){
		if( toolbar_pos[i] == toolbar_id ){
			this_canonic_rel_pos = i;
			break;
		}
	}
	g_object_set_data( G_OBJECT( handle ), "toolbar-canonic-pos", GINT_TO_POINTER( this_canonic_rel_pos ));

	pos = 0;
	child = gtk_widget_get_first_child( hbox );
	while( child ){
		canonic_pos = GPOINTER_TO_INT( g_object_get_data( G_OBJECT( child ), "toolbar-canonic-pos" ));
		if( canonic_pos >= this_canonic_rel_pos ){
			break;
		}
		pos += 1;
		child = gtk_widget_get_next_sibling( child );
	}

	gtk_box_remove( GTK_BOX( hbox ), handle );
	if( pos > 0 ){
		GtkWidget *prev = gtk_widget_get_first_child( hbox );
		int i2;
		for( i2 = 1 ; i2 < pos && prev ; ++i2 ){
			prev = gtk_widget_get_next_sibling( prev );
		}
		gtk_box_insert_child_after( GTK_BOX( hbox ), handle, prev );
	} else {
		gtk_box_prepend( GTK_BOX( hbox ), handle );
	}
}

static const gchar *
icon_for_action( const gchar *action )
{
	if( strcmp( action, "NewActionItem" ) == 0 ){ return "document-new"; }
	if( strcmp( action, "SaveItem" ) == 0 ){ return "document-save"; }
	if( strcmp( action, "QuitItem" ) == 0 ){ return "application-exit"; }
	if( strcmp( action, "CutItem" ) == 0 ){ return "edit-cut"; }
	if( strcmp( action, "CopyItem" ) == 0 ){ return "edit-copy"; }
	if( strcmp( action, "PasteItem" ) == 0 ){ return "edit-paste"; }
	if( strcmp( action, "DeleteItem" ) == 0 ){ return "edit-delete"; }
	if( strcmp( action, "ReloadActionsItem" ) == 0 ){ return "view-refresh"; }
	if( strcmp( action, "PreferencesItem" ) == 0 ){ return "preferences-desktop"; }
	if( strcmp( action, "ImportItem" ) == 0 ){ return "emblem-downloads"; }
	if( strcmp( action, "HelpItem" ) == 0 ){ return "help-browser"; }
	if( strcmp( action, "AboutItem" ) == 0 ){ return "help-about"; }
	return NULL;
}

static void
fill_toolbar( GtkWidget *toolbar, const gchar **items )
{
	int i;

	for( i = 0 ; items && items[i] ; ++i ){
		GtkWidget *item;
		const gchar *icon_name = icon_for_action( items[i] );
		char *action_name = g_strconcat( MENU_GROUP_PREFIX, items[i], NULL );

		item = gtk_button_new_from_icon_name( icon_name ? icon_name : "applications-other" );
		gtk_actionable_set_action_name( GTK_ACTIONABLE( item ), action_name );
		gtk_box_append( GTK_BOX( toolbar ), item );
		g_free( action_name );
	}
}

static ToolbarProps *
get_toolbar_properties( int toolbar_id )
{
	static const gchar *thisfn = "cact_main_toolbar_get_toolbar_properties";
	ToolbarProps *props;
	int i;

	props = NULL;

	for( i = 0 ; i < G_N_ELEMENTS( toolbar_props ) && props == NULL ; ++i ){
		if( toolbar_props[i].id == toolbar_id ){
			props = &toolbar_props[i];
		}
	}

	if( !props ){
		g_warning( "%s: unable to find toolbar properties for id=%d", thisfn, toolbar_id );
	}

	return( props );
}
