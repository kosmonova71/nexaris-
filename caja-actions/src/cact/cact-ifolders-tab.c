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

#include <glib/gi18n.h>
#include <string.h>

#include <api/na-core-utils.h>
#include <api/na-object-api.h>

#include "base-window.h"
#include "base-gtk-utils.h"
#include "cact-application.h"
#include "cact-main-tab.h"
#include "cact-match-list.h"
#include "cact-ifolders-tab.h"

/* private interface data
 */
struct _CactIFoldersTabInterfacePrivate {
	void *empty;						/* so that gcc -pedantic is happy */
};

/* the identifier of this notebook page in the Match dialog
 */
#define ITAB_NAME						"folders"

static guint st_initializations = 0;	/* interface initialization count */

static GType   register_type( void );
static void    interface_base_init( CactIFoldersTabInterface *klass );
static void    interface_base_finalize( CactIFoldersTabInterface *klass );

static void    on_base_initialize_gtk( CactIFoldersTab *instance, GtkWindow *toplevel, gpointer user_data );
static void    on_base_initialize_window( CactIFoldersTab *instance, gpointer user_data );

static void    on_main_selection_changed( CactIFoldersTab *instance, GList *selected_items, gpointer user_data );

static void    on_browse_folder_clicked( GtkButton *button, BaseWindow *window );
static GSList *get_folders( void *context );
static void    set_folders( void *context, GSList *filters );

static void    on_instance_finalized( gpointer user_data, CactIFoldersTab *instance );

GType
cact_ifolders_tab_get_type( void )
{
	static GType iface_type = 0;

	if( !iface_type ){
		iface_type = register_type();
	}

	return( iface_type );
}

static GType
register_type( void )
{
	static const gchar *thisfn = "cact_ifolders_tab_register_type";
	GType type;

	static const GTypeInfo info = {
		sizeof( CactIFoldersTabInterface ),
		( GBaseInitFunc ) interface_base_init,
		( GBaseFinalizeFunc ) interface_base_finalize,
		NULL,
		NULL,
		NULL,
		0,
		0,
		NULL
	};

	g_debug( "%s", thisfn );

	type = g_type_register_static( G_TYPE_INTERFACE, "CactIFoldersTab", &info, 0 );

	g_type_interface_add_prerequisite( type, BASE_TYPE_WINDOW );

	return( type );
}

static void
interface_base_init( CactIFoldersTabInterface *klass )
{
	static const gchar *thisfn = "cact_ifolders_tab_interface_base_init";

	if( !st_initializations ){

		g_debug( "%s: klass=%p", thisfn, ( void * ) klass );

		klass->private = g_new0( CactIFoldersTabInterfacePrivate, 1 );
	}

	st_initializations += 1;
}

static void
interface_base_finalize( CactIFoldersTabInterface *klass )
{
	static const gchar *thisfn = "cact_ifolders_tab_interface_base_finalize";

	st_initializations -= 1;

	if( !st_initializations ){

		g_debug( "%s: klass=%p", thisfn, ( void * ) klass );

		g_free( klass->private );
	}
}

/**
 * cact_ifolders_tab_init:
 * @instance: this #CactIFoldersTab instance.
 *
 * Initialize the interface
 * Connect to #BaseWindow signals
 */
void
cact_ifolders_tab_init( CactIFoldersTab *instance )
{
	static const gchar *thisfn = "cact_ifolders_tab_init";

	g_return_if_fail( CACT_IS_IFOLDERS_TAB( instance ));

	g_debug( "%s: instance=%p (%s)",
			thisfn,
			( void * ) instance, G_OBJECT_TYPE_NAME( instance ));

	base_window_signal_connect(
			BASE_WINDOW( instance ),
			G_OBJECT( instance ),
			BASE_SIGNAL_INITIALIZE_GTK,
			G_CALLBACK( on_base_initialize_gtk ));

	base_window_signal_connect(
			BASE_WINDOW( instance ),
			G_OBJECT( instance ),
			BASE_SIGNAL_INITIALIZE_WINDOW,
			G_CALLBACK( on_base_initialize_window ));

	cact_main_tab_init( CACT_MAIN_WINDOW( instance ), TAB_FOLDERS );

	g_object_weak_ref( G_OBJECT( instance ), ( GWeakNotify ) on_instance_finalized, NULL );
}

static void
on_base_initialize_gtk( CactIFoldersTab *instance, GtkWindow *toplevel, void *user_data )
{
	static const gchar *thisfn = "cact_ifolders_tab_on_base_initialize_gtk";

	g_return_if_fail( CACT_IS_IFOLDERS_TAB( instance ));

	g_debug( "%s: instance=%p (%s), toplevel=%p, user_data=%p",
			thisfn,
			( void * ) instance, G_OBJECT_TYPE_NAME( instance ),
			( void * ) toplevel,
			( void * ) user_data );

	cact_match_list_init_with_args(
			BASE_WINDOW( instance ),
			ITAB_NAME,
			TAB_FOLDERS,
			base_window_get_widget( BASE_WINDOW( instance ), "FoldersTreeView" ),
			base_window_get_widget( BASE_WINDOW( instance ), "AddFolderButton" ),
			base_window_get_widget( BASE_WINDOW( instance ), "RemoveFolderButton" ),
			( pget_filters ) get_folders,
			( pset_filters ) set_folders,
			NULL,
			NULL,
			MATCH_LIST_MUST_MATCH_ONE_OF,
			_( "Folder filter" ),
			TRUE );
}

static void
on_base_initialize_window( CactIFoldersTab *instance, void *user_data )
{
	static const gchar *thisfn = "cact_ifolders_tab_on_base_initialize_window";
	GtkWidget *button;

	g_return_if_fail( CACT_IS_IFOLDERS_TAB( instance ));

	g_debug( "%s: instance=%p (%s), user_data=%p",
			thisfn,
			( void * ) instance, G_OBJECT_TYPE_NAME( instance ),
			( void * ) user_data );

	base_window_signal_connect(
			BASE_WINDOW( instance ),
			G_OBJECT( instance ),
			MAIN_SIGNAL_SELECTION_CHANGED,
			G_CALLBACK( on_main_selection_changed ));

	button = base_window_get_widget( BASE_WINDOW( instance ), "FolderBrowseButton" );
	base_window_signal_connect(
			BASE_WINDOW( instance ),
			G_OBJECT( button ),
			"clicked",
			G_CALLBACK( on_browse_folder_clicked ));
}

static void
on_main_selection_changed( CactIFoldersTab *instance, GList *selected_items, gpointer user_data )
{
	NAIContext *context;
	gboolean editable;
	gboolean enable_tab;
	GtkWidget *button;

	g_object_get( G_OBJECT( instance ),
			MAIN_PROP_CONTEXT, &context, MAIN_PROP_EDITABLE, &editable,
			NULL );

	enable_tab = ( context != NULL );
	cact_main_tab_enable_page( CACT_MAIN_WINDOW( instance ), TAB_FOLDERS, enable_tab );

	button = base_window_get_widget( BASE_WINDOW( instance ), "FolderBrowseButton" );
	base_gtk_utils_set_editable( G_OBJECT( button ), editable );
}

static void
on_folder_selected( GObject *source, GAsyncResult *result, gpointer user_data )
{
	BaseWindow *window = user_data;
	GtkFileDialog *dialog = GTK_FILE_DIALOG( source );
	GError *error = NULL;
	GFile *file;
	gchar *path;
	gchar *uri;

	file = gtk_file_dialog_select_folder_finish( dialog, result, &error );
	if( !file ){
		if( error ){
			g_warning( "%s", error->message );
			g_error_free( error );
		}
		return;
	}

	path = g_file_get_path( file );
	if( path ){
		uri = g_filename_to_uri( path, NULL, NULL );
		na_settings_set_string( NA_IPREFS_FOLDER_CHOOSER_URI, uri );
		g_free( uri );
		cact_match_list_insert_row( window, ITAB_NAME, path, FALSE, FALSE );
		g_free( path );
	}
	g_object_unref( file );
}

static void
on_browse_folder_clicked( GtkButton *button, BaseWindow *window )
{
	GtkWindow *toplevel = base_window_get_gtk_toplevel( window );
	GtkFileDialog *dialog = gtk_file_dialog_new();

	gtk_file_dialog_set_title( dialog, _( "Select a folder" ) );
	gtk_file_dialog_set_modal( dialog, TRUE );
	gtk_file_dialog_set_accept_label( dialog, _( "Select" ) );
	gtk_file_dialog_select_folder( dialog, toplevel, NULL, on_folder_selected, window );

	base_gtk_utils_restore_window_position( window, NA_IPREFS_FOLDER_CHOOSER_WSP );
	base_gtk_utils_save_window_position( window, NA_IPREFS_FOLDER_CHOOSER_WSP );
}

static GSList *
get_folders( void *context )
{
	return( na_object_get_folders( context ));
}

static void
set_folders( void *context, GSList *filters )
{
	na_object_set_folders( context, filters );
}

static void
on_instance_finalized( gpointer user_data, CactIFoldersTab *instance )
{
	static const gchar *thisfn = "cact_ifolders_tab_on_instance_finalized";

	g_debug( "%s: instance=%p, user_data=%p", thisfn, ( void * ) instance, ( void * ) user_data );
}
