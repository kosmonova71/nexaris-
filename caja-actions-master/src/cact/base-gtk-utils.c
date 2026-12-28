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
#include <glib/gi18n.h>
#include <gio/gio.h>

#include <core/na-gtk-utils.h>
#include <core/na-settings.h>
#include <core/na-updater.h>

#include "base-gtk-utils.h"

#define DEFAULT_WIDTH		22

/**
 * base_gtk_utils_position_window:
 * @window: this #BaseWindow-derived window.
 * @wsp_name: the string which handles the window size and position in user preferences.
 *
 * Position the specified window on the screen.
 *
 * A window position is stored as a list of integers "x,y,width,height".
 */
void
base_gtk_utils_restore_window_position( const BaseWindow *window, const gchar *wsp_name )
{
	GtkWindow *toplevel;

	g_return_if_fail( BASE_IS_WINDOW( window ));
	g_return_if_fail( wsp_name && strlen( wsp_name ));

	toplevel = base_window_get_gtk_toplevel( window );
	g_return_if_fail( GTK_IS_WINDOW( toplevel ));

	na_gtk_utils_restore_window_position( toplevel, wsp_name );
}

/**
 * base_gtk_utils_save_window_position:
 * @window: this #BaseWindow-derived window.
 * @wsp_name: the string which handles the window size and position in user preferences.
 *
 * Save the size and position of the specified window.
 */
void
base_gtk_utils_save_window_position( const BaseWindow *window, const gchar *wsp_name )
{
	GtkWindow *toplevel;

	g_return_if_fail( BASE_IS_WINDOW( window ));
	g_return_if_fail( wsp_name && strlen( wsp_name ));

	toplevel = base_window_get_gtk_toplevel( window );
	g_return_if_fail( GTK_IS_WINDOW( toplevel ));

	na_gtk_utils_save_window_position( toplevel, wsp_name );
}

/**
 * base_gtk_utils_set_editable:
 * @widget: the #GtkWdiget.
 * @editable: whether the @widget is editable or not.
 *
 * Try to set a visual indication of whether the @widget is editable or not.
 *
 * Having a GtkWidget should be enough, but we also deal with a GtkTreeViewColumn.
 * So the most-bottom common ancestor is just GObject (since GtkObject having been
 * deprecated in Gtk+-3.0)
 */
void
base_gtk_utils_set_editable( GObject *widget, gboolean editable )
{
	na_gtk_utils_set_editable( widget, editable );
}

/**
 * base_gtk_utils_radio_set_initial_state:
 * @button: the #GtkRadioButton button which is initially active.
 * @handler: the corresponding "toggled" handler.
 * @user_data: the user data associated to the handler.
 * @editable: whether this radio button group is editable.
 * @sensitive: whether this radio button group is sensitive.
 *
 * This function should be called for the button which is initially active
 * inside of a radio button group when the radio group may happen to not be
 * editable.
 * This function should be called only once for the radio button group.
 *
 * It does the following operations:
 * - set the button as active
 * - set other buttons of the radio button group as icactive
 * - set all buttons of radio button group as @editable
 *
 * The initially active @button, along with its @handler, are recorded
 * as properties of the radio button group (actually as properties of each
 * radio button of the group), so that they can later be used to reset the
 * initial state.
 */
void
base_gtk_utils_radio_set_initial_state( GtkCheckButton *button,
		GCallback handler, void *user_data, gboolean editable, gboolean sensitive )
{
	na_gtk_utils_radio_set_initial_state( button, handler, user_data, editable, sensitive );
}

/**
 * base_gtk_utils_radio_reset_initial_state:
 * @button: the #GtkCheckButton being toggled.
 * @handler: the corresponding "toggled" handler.
 * @data: data associated with the @handler callback.
 *
 * When clicking on a read-only radio button, this function ensures that
 * the radio button is not modified. It may be called whether the radio
 * button group is editable or not (does nothing if group is actually
 * editable).
 */
void
base_gtk_utils_radio_reset_initial_state( GtkCheckButton *button, GCallback handler )
{
	na_gtk_utils_radio_reset_initial_state( button, handler );
}

/**
 * base_gtk_utils_toggle_set_initial_state:
 * @button: the #GtkToggleButton button.
 * @handler: the corresponding "toggled" handler.
 * @window: the toplevel #BaseWindow which embeds the button;
 *  it will be passed as user_data when connecting the signal.
 * @active: whether the check button is initially active (checked).
 * @editable: whether this radio button group is editable.
 * @sensitive: whether this radio button group is sensitive.
 *
 * This function should be called for a check button which may happen to be
 * read-only..
 *
 * It does the following operations:
 * - connect the 'toggled' handler to the button
 * - set the button as active or icactive depending of @active
 * - set the button as editable or not depending of @editable
 * - set the button as sensitive or not depending of @sensitive
 * - explictely triggers the 'toggled' handler
 */
void
base_gtk_utils_toggle_set_initial_state( BaseWindow *window,
		const gchar *button_name, GCallback handler,
		gboolean active, gboolean editable, gboolean sensitive )
{
	typedef void ( *toggle_handler )( GtkToggleButton *, BaseWindow * );
	GtkToggleButton *button;

	button = GTK_TOGGLE_BUTTON( base_window_get_widget( window, button_name ));

	if( button ){
		base_window_signal_connect( window, G_OBJECT( button ), "toggled", handler );

		g_object_set_data( G_OBJECT( button ), NA_TOGGLE_DATA_HANDLER, handler );
		g_object_set_data( G_OBJECT( button ), NA_TOGGLE_DATA_USER_DATA, window );
		g_object_set_data( G_OBJECT( button ), NA_TOGGLE_DATA_EDITABLE, GUINT_TO_POINTER( editable ));

		base_gtk_utils_set_editable( G_OBJECT( button ), editable );
		gtk_widget_set_sensitive( GTK_WIDGET( button ), sensitive );
		gtk_toggle_button_set_active( button, active );

		( *( toggle_handler ) handler )( button, window );
	}
}

/**
 * base_gtk_utils_toggle_reset_initial_state:
 * @button: the #GtkToggleButton check button.
 *
 * When clicking on a read-only check button, this function ensures that
 * the check button is not modified. It may be called whether the button
 * is editable or not (does nothing if button is actually editable).
 */
void
base_gtk_utils_toggle_reset_initial_state( GtkToggleButton *button )
{
	gboolean editable;
	GCallback handler;
	gpointer user_data;
	gboolean active;

	editable = ( gboolean ) GPOINTER_TO_UINT( g_object_get_data( G_OBJECT( button ), NA_TOGGLE_DATA_EDITABLE ));

	if( !editable ){
		active = gtk_toggle_button_get_active( button );
		handler = G_CALLBACK( g_object_get_data( G_OBJECT( button ), NA_TOGGLE_DATA_HANDLER ));
		user_data = g_object_get_data( G_OBJECT( button ), NA_TOGGLE_DATA_USER_DATA );

		g_signal_handlers_block_by_func(( gpointer ) button, handler, user_data );
		gtk_toggle_button_set_active( button, !active );
		g_signal_handlers_unblock_by_func(( gpointer ) button, handler, user_data );
	}
}

/**
 * base_gtk_utils_get_texture:
 * @name: either the name of a themed icon, or a filename.
 * @widget: the widget on which the image should be rendered.
 * @size: the desired size in pixels.
 *
 * Returns a #GdkTexture for the given name, or %NULL.
 */
GdkTexture *
base_gtk_utils_get_texture( const gchar *name, GtkWidget *widget, gint size )
{
	static const gchar *thisfn = "base_gtk_utils_get_texture";
	GdkTexture *texture = NULL;
	GError *error = NULL;
	GtkIconTheme *icon_theme;
	GtkIconPaintable *paintable;

	error = NULL;
	texture = NULL;

	if( name && strlen( name )){
		if( g_path_is_absolute( name )){
			texture = gdk_texture_new_from_filename( name, &error );
			if( error ){
				if( error->code != G_FILE_ERROR_NOENT ){
					g_warning( "%s: gdk_texture_new_from_filename: name=%s, error=%s (%d)", thisfn, name, error->message, error->code );
				}
				g_error_free( error );
				error = NULL;
				texture = NULL;
			}
		} else {
			icon_theme = gtk_icon_theme_get_for_display( gtk_widget_get_display( widget ));
			paintable = gtk_icon_theme_lookup_icon( icon_theme, name, NULL, size, 1, GTK_TEXT_DIR_NONE, 0 );
			if( paintable ){
				GFile *file = gtk_icon_paintable_get_file( paintable );
				if( file ){
					texture = gdk_texture_new_from_file( file, &error );
					if( error ){
						g_error_free( error );
						error = NULL;
						texture = NULL;
					}
				}
				g_object_unref( paintable );
			}
		}
	}

	return( texture );
}

/**
 * base_gtk_utils_render:
 * @name: the name of the file or an icon, or %NULL.
 * @widget: the widget on which the image should be rendered.
 * @size: the desired size in pixels.
 *
 * Displays the (maybe themed) image on the given widget.
 */
void
base_gtk_utils_render( const gchar *name, GtkImage *widget, gint size )
{
	static const gchar *thisfn = "base_gtk_utils_render";
	GdkTexture *texture = NULL;
	gint width = DEFAULT_WIDTH;
	gint height = DEFAULT_HEIGHT;

	g_debug( "%s: name=%s, widget=%p, size=%d", thisfn, name, ( void * ) widget, size );

	if( name ){
		texture = base_gtk_utils_get_texture( name, GTK_WIDGET( widget ), size );
	} else {
		texture = gdk_texture_new_from_filename( PKGUIDIR "/transparent.png", NULL );
		if( !texture )
			texture = gdk_texture_new_from_filename( PKGUIDIR "/missing-image.png", NULL );
	}

	if( texture ){
		gtk_image_set_from_paintable( widget, GDK_PAINTABLE( texture ));
		g_object_unref( texture );
	}
}

/**
 * base_gtk_utils_select_file:
 * @window: the #BaseWindow which will be the parent of the dialog box.
 * @title: the title of the dialog box.
 * @wsp_name: the name of the dialog box in Preferences to read/write
 *  its size and position.
 * @entry: the #GtkEntry which is associated with the selected file.
 * @entry_name: the name of the entry in Preferences to be read/written.
 *
 * Opens a #GtkFileChooserDialog and let the user choose an existing file
 * -> choose and display an existing file name
 * -> record the dirname URI.
 *
 * If the user validates its selection, the chosen file pathname will be
 * written in the @entry #GtkEntry, while the corresponding dirname
 * URI will be written as @entry_name in Preferences.
 */
void
base_gtk_utils_select_file( BaseWindow *window,
				const gchar *title, const gchar *wsp_name,
				GtkWidget *entry, const gchar *entry_name )
{
	base_gtk_utils_select_file_with_preview(
			window, title, wsp_name, entry, entry_name, NULL );
	}


typedef struct {
	BaseWindow *window;
	GtkWidget *entry;
	const gchar *entry_name;
} SelectFileData;

static void
select_file_response_cb( GObject *source, GAsyncResult *result, gpointer user_data )
{
	SelectFileData *data = user_data;
	GError *error = NULL;
	GtkFileDialog *dialog = GTK_FILE_DIALOG( source );
	GFile *file = gtk_file_dialog_open_finish( dialog, result, &error );

	g_object_unref( dialog );

	if( !file ){
		g_clear_error( &error );
		g_free( data );
		return;
	}

	gchar *path = g_file_get_path( file );
	if( path && data->entry )
		gtk_editable_set_text( GTK_EDITABLE( data->entry ), path );

	GFile *parent = g_file_get_parent( file );
	if( parent ){
		gchar *uri = g_file_get_uri( parent );
		if( uri ){
			na_settings_set_string( data->entry_name, uri );
			g_free( uri );
		}
		g_object_unref( parent );
	}

	g_free( path );
	g_object_unref( file );
	g_free( data );
}

static void
select_dir_response_cb( GObject *source, GAsyncResult *result, gpointer user_data )
{
	SelectFileData *data = user_data;
	GError *error = NULL;
	GtkFileDialog *dialog = GTK_FILE_DIALOG( source );
	GFile *file = gtk_file_dialog_select_folder_finish( dialog, result, &error );

	g_object_unref( dialog );

	if( !file ){
		g_clear_error( &error );
		g_free( data );
		return;
	}

	gchar *path = g_file_get_path( file );
	if( path && data->entry )
		gtk_editable_set_text( GTK_EDITABLE( data->entry ), path );

	gchar *uri = g_file_get_uri( file );
	if( uri ){
		na_settings_set_string( data->entry_name, uri );
		g_free( uri );
	}

	g_free( path );
	g_object_unref( file );
	g_free( data );
}

/**
 * base_gtk_utils_select_file_with_preview:
 * @window: the #BaseWindow which will be the parent of the dialog box.
 * @title: the title of the dialog box.
 * @wsp_name: the name of the dialog box in Preferences to read/write
 *  its size and position.
 * @entry: the #GtkEntry which is associated with the selected file.
 * @entry_name: the name of the entry in Preferences to be read/written.
 * @update_preview_cb: the callback function in charge of updating the
 *  preview widget. May be NULL.
 *
 * Opens a #GtkFileDialog and let the user choose an existing file
 * -> choose and display an existing file name
 * -> record the dirname URI.
 *
 * If the user validates its selection, the chosen file pathname will be
 * written in the @entry #GtkEntry, while the corresponding dirname
 * URI will be written as @entry_name in Preferences.
 */
void
base_gtk_utils_select_file_with_preview( BaseWindow *window,
				const gchar *title, const gchar *wsp_name,
				GtkWidget *entry, const gchar *entry_name,
				GCallback update_preview_cb )
{
	GtkWindow *toplevel;
	GtkFileDialog *dialog;
	SelectFileData *data;

	( void ) wsp_name;
	( void ) update_preview_cb;

	g_return_if_fail( BASE_IS_WINDOW( window ));
	g_return_if_fail( title && strlen( title ));
	g_return_if_fail( entry_name && strlen( entry_name ));

	toplevel = base_window_get_gtk_toplevel( window );
	g_return_if_fail( GTK_IS_WINDOW( toplevel ));

	dialog = gtk_file_dialog_new ();
	gtk_file_dialog_set_title( dialog, title );

	data = g_new0( SelectFileData, 1 );
	data->window = window;
	data->entry = entry;
	data->entry_name = entry_name;

	gtk_file_dialog_open( dialog, toplevel, NULL, select_file_response_cb, data );
}

/**
 * base_gtk_utils_select_dir:
 * @window: the #BaseWindow which will be the parent of the dialog box.
 * @title: the title of the dialog box.
 * @wsp_name: the name of the dialog box in Preferences to read/write
 *  its size and position.
 * @entry: the #GtkEntry which is associated with the field.
 * @entry_name: the name of the entry in Preferences to be read/written.
 * @default_dir_uri: the URI of the directory which should be set in there is
 *  not yet any preference (see @entry_name)
 *
 * Opens a #GtkFileDialog and let the user choose an existing directory
 * -> choose and display an existing dir name
 * -> record the dirname URI of this dir name.
 *
 * If the user validates its selection, the chosen file pathname will be
 * written in the @entry #GtkEntry, while the corresponding dirname
 * URI will be written as @entry_name in Preferences.
 */
void
base_gtk_utils_select_dir( BaseWindow *window,
				const gchar *title, const gchar *wsp_name,
				GtkWidget *entry, const gchar *entry_name )
{
	GtkWindow *toplevel;
	GtkFileDialog *dialog;
	SelectFileData *data;
	GFile *folder = NULL;

	( void ) wsp_name;

	g_return_if_fail( BASE_IS_WINDOW( window ));
	g_return_if_fail( title && strlen( title ));
	g_return_if_fail( entry_name && strlen( entry_name ));

	toplevel = base_window_get_gtk_toplevel( window );
	g_return_if_fail( GTK_IS_WINDOW( toplevel ));

	dialog = gtk_file_dialog_new ();
	gtk_file_dialog_set_title( dialog, title );

	{
		gboolean found;
		gchar *saved = na_settings_get_string( entry_name, &found, NULL );
		if( found && saved ){
			folder = g_file_new_for_uri( saved );
			g_free( saved );
		}
	}
	if( folder ){
		gtk_file_dialog_set_initial_folder( dialog, folder );
		g_object_unref( folder );
	}

	data = g_new0( SelectFileData, 1 );
	data->window = window;
	data->entry = entry;
	data->entry_name = entry_name;

	gtk_file_dialog_select_folder( dialog, toplevel, NULL, select_dir_response_cb, data );
}

