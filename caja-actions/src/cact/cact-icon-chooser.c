/*
 * Caja Actions
 * A Caja extension which offers configurable context menu actions.
 *
 * Copyright (C) 2005 The GNOME Foundation
 * Copyright (C) 2006-2008 Frederic Ruaudel and others (see AUTHORS)
 * Copyright (C) 2009-2012 Pierre Wieser and others (see AUTHORS)
 *
 * Caja-Actions is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * Caja-Actions is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
 * General Public License for more details.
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

#include <core/na-gtk-utils.h>
#include <glib/gi18n.h>

#include "base-keysyms.h"
#include "cact-application.h"
#include "base-gtk-utils.h"
#include "cact-icon-chooser.h"

/* private class data
 */
struct _CactIconChooserClassPrivate {
	void *empty;						/* so that gcc -pedantic is happy */
};

/* private instance data
 */
struct _CactIconChooserPrivate {
	gboolean      dispose_has_run;
	BaseWindow   *main_window;
	const gchar  *initial_icon;
	gchar        *current_icon;
	GtkWidget    *path_preview;

	/* GTK4 models */
	GListStore   *context_store;
	GListStore   *icon_store;
	GtkListView  *context_view;
	GtkListView  *icon_view;
};

#define VIEW_ICON_DEFAULT_WIDTH			32
#define PREVIEW_ICON_WIDTH				64
#define CURRENT_ICON_SIZE				48	/* pixels */

static const gchar     *st_xmlui_filename = PKGUIDIR "/cact-icon-chooser.ui";
static const gchar     *st_toplevel_name  = "IconChooserDialog";
static const gchar     *st_wsp_name       = NA_IPREFS_ICON_CHOOSER_WSP;

static BaseDialogClass *st_parent_class   = NULL;

static GType         register_type( void );
static void          class_init( CactIconChooserClass *klass );
static void          instance_init( GTypeInstance *instance, gpointer klass );
static void          instance_constructed( GObject *dialog );
static void          instance_dispose( GObject *dialog );
static void          instance_finalize( GObject *dialog );

static void          on_base_initialize_gtk( CactIconChooser *editor, GtkDialog *toplevel, gpointer user_data );
static void          do_initialize_themed_icons( CactIconChooser *editor );
static void          do_initialize_icons_by_path( CactIconChooser *editor );
static void          on_base_initialize_window( CactIconChooser *editor, gpointer user_data );
static void          fillup_themed_icons( CactIconChooser *editor );
static void          fillup_icons_by_path( CactIconChooser *editor );
static void          on_base_show_widgets( CactIconChooser *editor, gpointer user_data );

static void          on_cancel_clicked( GtkButton *button, CactIconChooser *editor );
static void          on_ok_clicked( GtkButton *button, CactIconChooser *editor );
static void          on_dialog_cancel( BaseDialog *dialog );

static void          on_current_icon_changed( const CactIconChooser *editor );
static gboolean      on_destroy( GtkWidget *widget, gpointer user_data );
static gboolean      on_key_pressed( GtkEventController *controller, guint keyval, guint keycode, GdkModifierType state, CactIconChooser *editor );
static void          on_themed_context_selected( GtkSingleSelection *selection, guint position, CactIconChooser *editor );
static void          on_themed_icon_selected( GtkSingleSelection *selection, guint position, CactIconChooser *editor );
static void          on_themed_activated( GtkListView *list_view, guint position, CactIconChooser *editor );
static void          on_themed_apply_button_clicked( GtkButton *button, CactIconChooser *editor );
static void          on_themed_apply_triggered( CactIconChooser *editor );
static void          on_path_browse_clicked( GtkButton *button, CactIconChooser *editor );
static void          on_path_entry_changed( GtkEntry *entry, CactIconChooser *editor );
static void          on_path_file_selected( GObject *source, GAsyncResult *result, gpointer user_data );
static void          on_path_preview_update( CactIconChooser *editor );
static void          on_path_apply_button_clicked( GtkButton *button, CactIconChooser *editor );
static GListStore   *theme_context_load_icons( CactIconChooser *editor, const gchar *context );

static GtkWidget    *create_label_row( GtkSignalListItemFactory *factory, GtkListItem *list_item, gpointer user_data );
static void          bind_label_row( GtkSignalListItemFactory *factory, GtkListItem *list_item, gpointer user_data );
static void          unbind_label_row( GtkSignalListItemFactory *factory, GtkListItem *list_item, gpointer user_data );

GType
cact_icon_chooser_get_type( void )
{
	static GType dialog_type = 0;

	if( !dialog_type ){
		dialog_type = register_type();
	}

	return( dialog_type );
}

static GType
register_type( void )
{
	static const gchar *thisfn = "cact_icon_chooser_register_type";
	GType type;

	static GTypeInfo info = {
		sizeof( CactIconChooserClass ),
		( GBaseInitFunc ) NULL,
		( GBaseFinalizeFunc ) NULL,
		( GClassInitFunc ) class_init,
		NULL,
		NULL,
		sizeof( CactIconChooser ),
		0,
		( GInstanceInitFunc ) instance_init
	};

	g_debug( "%s", thisfn );

	type = g_type_register_static( BASE_TYPE_DIALOG, "CactIconChooser", &info, 0 );

	return( type );
}

static void
class_init( CactIconChooserClass *klass )
{
	static const gchar *thisfn = "cact_icon_chooser_class_init";
	GObjectClass *object_class;
	BaseDialogClass *dialog_class;

	g_debug( "%s: klass=%p", thisfn, ( void * ) klass );

	st_parent_class = g_type_class_peek_parent( klass );

	object_class = G_OBJECT_CLASS( klass );
	object_class->constructed = instance_constructed;
	object_class->dispose = instance_dispose;
	object_class->finalize = instance_finalize;

	klass->private = g_new0( CactIconChooserClassPrivate, 1 );

	dialog_class = BASE_DIALOG_CLASS( klass );
	dialog_class->cancel = on_dialog_cancel;
}

static void
instance_init( GTypeInstance *instance, gpointer klass )
{
	static const gchar *thisfn = "cact_icon_chooser_instance_init";
	CactIconChooser *self;

	g_return_if_fail( CACT_IS_ICON_CHOOSER( instance ));

	g_debug( "%s: instance=%p (%s), klass=%p",
			thisfn, ( void * ) instance, G_OBJECT_TYPE_NAME( instance ), ( void * ) klass );

	self = CACT_ICON_CHOOSER( instance );

	self->private = g_new0( CactIconChooserPrivate, 1 );

	self->private->dispose_has_run = FALSE;
	self->private->context_store = NULL;
	self->private->icon_store = NULL;
	self->private->context_view = NULL;
	self->private->icon_view = NULL;
}

static void
instance_constructed( GObject *dialog )
{
	static const gchar *thisfn = "cact_icon_chooser_instance_constructed";
	CactIconChooserPrivate *priv;

	g_return_if_fail( CACT_IS_ICON_CHOOSER( dialog ));

	priv = CACT_ICON_CHOOSER( dialog )->private;

	if( !priv->dispose_has_run ){

		/* chain up to the parent class */
		if( G_OBJECT_CLASS( st_parent_class )->constructed ){
			G_OBJECT_CLASS( st_parent_class )->constructed( dialog );
		}

		g_debug( "%s: dialog=%p (%s)", thisfn, ( void * ) dialog, G_OBJECT_TYPE_NAME( dialog ));

		base_window_signal_connect(
				BASE_WINDOW( dialog ),
				G_OBJECT( dialog ),
				BASE_SIGNAL_INITIALIZE_GTK,
				G_CALLBACK( on_base_initialize_gtk ));

		base_window_signal_connect(
				BASE_WINDOW( dialog ),
				G_OBJECT( dialog ),
				BASE_SIGNAL_INITIALIZE_WINDOW,
				G_CALLBACK( on_base_initialize_window ));

		base_window_signal_connect(
				BASE_WINDOW( dialog ),
				G_OBJECT( dialog ),
				BASE_SIGNAL_SHOW_WIDGETS,
				G_CALLBACK( on_base_show_widgets ));
	}
}

static void
instance_dispose( GObject *dialog )
{
	static const gchar *thisfn = "cact_icon_chooser_instance_dispose";
	CactIconChooser *self;
	guint pos;
	GtkWidget *paned;

	g_return_if_fail( CACT_IS_ICON_CHOOSER( dialog ));

	self = CACT_ICON_CHOOSER( dialog );

	if( !self->private->dispose_has_run ){
		g_debug( "%s: dialog=%p (%s)", thisfn, ( void * ) dialog, G_OBJECT_TYPE_NAME( dialog ));

		self->private->dispose_has_run = TRUE;

		paned = base_window_get_widget( BASE_WINDOW( self ), "IconPaned" );
		pos = gtk_paned_get_position( GTK_PANED( paned ));
		na_settings_set_uint( NA_IPREFS_ICON_CHOOSER_PANED, pos );

		/* chain up to the parent class */
		if( G_OBJECT_CLASS( st_parent_class )->dispose ){
			G_OBJECT_CLASS( st_parent_class )->dispose( dialog );
		}
	}
}

static void
instance_finalize( GObject *dialog )
{
	static const gchar *thisfn = "cact_icon_chooser_instance_finalize";
	CactIconChooser *self;

	g_return_if_fail( CACT_IS_ICON_CHOOSER( dialog ));

	self = CACT_ICON_CHOOSER( dialog );

	g_clear_object( &self->private->context_store );
	g_clear_object( &self->private->icon_store );

	g_free( self->private->current_icon );

	g_free( self->private );

	/* chain call to parent class */
	if( G_OBJECT_CLASS( st_parent_class )->finalize ){
		G_OBJECT_CLASS( st_parent_class )->finalize( dialog );
	}
}

/**
 * cact_icon_chooser_choose_icon:
 * @parent: the #BaseWindow parent of this dialog.
 * @icon_name: the current icon at startup.
 *
 * Initializes and runs the dialog.
 *
 * This dialog lets the user choose an icon, either as the name of a
 * themed icon, or as the path of an image.
 *
 * Returns: the selected icon, as a new string which should be g_free()
 * by the caller.
 */
gchar *
cact_icon_chooser_choose_icon( BaseWindow *parent, const gchar *icon_name )
{
	static const gchar *thisfn = "cact_icon_chooser_choose_icon";
	CactIconChooser *editor;
	gchar *new_name;

	g_return_val_if_fail( BASE_IS_WINDOW( parent ), NULL );

	g_debug( "%s: parent=%p, icon_name=%s", thisfn, ( void * ) parent, icon_name );

	editor = g_object_new( CACT_TYPE_ICON_CHOOSER,
			BASE_PROP_PARENT,         parent,
			BASE_PROP_XMLUI_FILENAME, st_xmlui_filename,
			BASE_PROP_TOPLEVEL_NAME,  st_toplevel_name,
			BASE_PROP_WSP_NAME,       st_wsp_name,
			NULL );

	editor->private->main_window = parent;
	editor->private->initial_icon = icon_name;

	new_name = g_strdup( editor->private->initial_icon );

	if( base_window_run( BASE_WINDOW( editor )) == GTK_RESPONSE_OK ){
		g_free( new_name );
		new_name = g_strdup( editor->private->current_icon );
	}

	g_object_unref( editor );

	return( new_name );
}

static void
on_base_initialize_gtk( CactIconChooser *editor, GtkDialog *toplevel, gpointer user_data )
{
	static const gchar *thisfn = "cact_icon_chooser_on_base_initialize_gtk";

	g_return_if_fail( CACT_IS_ICON_CHOOSER( editor ));

	if( !editor->private->dispose_has_run ){

		g_debug( "%s: dialog=%p, toplevel=%p, user_data=%p",
				thisfn, ( void * ) editor, ( void * ) toplevel, ( void * ) user_data );

		/* initialize the notebook
		 */
		do_initialize_themed_icons( editor );

		/* destroy event
		 * this is here that we are going to release our stores
		 */
		GtkWindow *dialog = base_window_get_gtk_toplevel( BASE_WINDOW( editor ));
		g_signal_connect( G_OBJECT( dialog ), "destroy", G_CALLBACK( on_destroy ), NULL );

		/* Escape key: we do not quit on Esc.
		 */
		GtkEventController *key_controller = gtk_event_controller_key_new();
		g_signal_connect( key_controller, "key-pressed",
				G_CALLBACK( on_key_pressed ), editor );
		gtk_widget_add_controller( GTK_WIDGET( dialog ), key_controller );
	}
}

/*
 * initialize the themed icon tab
 * first, the listview which handles the context list
 * each context carries a list store which handles the corresponding icons
 * this store is initialized the first time the context is selected
 */
static void
do_initialize_themed_icons( CactIconChooser *editor )
{
	CactIconChooserPrivate *priv = editor->private;
	GtkListView *context_view;
	GtkListView *icon_view;

	context_view = GTK_LIST_VIEW( base_window_get_widget( BASE_WINDOW( editor ), "ThemedTreeView" ));
	priv->context_view = context_view;

	priv->context_store = g_list_store_new( G_TYPE_STRING );
	GtkSingleSelection *context_sel = gtk_single_selection_new( G_LIST_MODEL( priv->context_store ));
	gtk_list_view_set_model( context_view, GTK_SELECTION_MODEL( context_sel ));

	/* factory for context rows (simple labels) */
	GtkSignalListItemFactory *context_factory = (GtkSignalListItemFactory *) gtk_signal_list_item_factory_new();
	g_signal_connect( context_factory, "setup", G_CALLBACK( create_label_row ), NULL );
	g_signal_connect( context_factory, "bind", G_CALLBACK( bind_label_row ), NULL );
	g_signal_connect( context_factory, "unbind", G_CALLBACK( unbind_label_row ), NULL );
	gtk_list_view_set_factory( GTK_LIST_VIEW( context_view ), GTK_LIST_ITEM_FACTORY( context_factory ));
	g_object_unref( context_factory );

	/* GTK4 has no icon theme contexts: expose the default theme only */
	g_list_store_append( priv->context_store, g_strdup( "default" ));

	/* connect context selection signal */
	GtkSelectionModel *csm = NULL;
	g_object_get( context_view, "selection-model", &csm, NULL );
	GtkSingleSelection *context_selection = GTK_SINGLE_SELECTION( csm );
	g_signal_connect( context_selection, "selected-changed",
			G_CALLBACK( on_themed_context_selected ), editor );
	gtk_single_selection_set_selected( context_selection, 0 );

	icon_view = GTK_LIST_VIEW( base_window_get_widget( BASE_WINDOW( editor ), "ThemedIconView" ));
	priv->icon_view = icon_view;

	priv->icon_store = NULL;

	base_window_signal_connect_by_name(
			BASE_WINDOW( editor ),
			"ThemedApplyButton",
			"clicked",
			G_CALLBACK( on_themed_apply_button_clicked ));
}

static void
do_initialize_icons_by_path( CactIconChooser *editor )
{
	/* FileChooser entry is a GtkEntry, already set up in the .ui */
}

static void
on_base_initialize_window( CactIconChooser *editor, gpointer user_data )
{
	static const gchar *thisfn = "cact_icon_chooser_on_base_initialize_window";
	guint pos;
	GtkWidget *paned;

	g_return_if_fail( CACT_IS_ICON_CHOOSER( editor ));

	if( !editor->private->dispose_has_run ){

		g_debug( "%s: dialog=%p, user_data=%p", thisfn, ( void * ) editor, ( void * ) user_data );

		pos = na_settings_get_uint( NA_IPREFS_ICON_CHOOSER_PANED, NULL, NULL );
		if( pos ){
			paned = base_window_get_widget( BASE_WINDOW( editor ), "IconPaned" );
			gtk_paned_set_position( GTK_PANED( paned ), pos );
		}

		/* setup the initial icon
		 */
		editor->private->current_icon = g_strdup( editor->private->initial_icon );
		on_current_icon_changed( editor );

		/* fillup the icon stores
		 */
		fillup_themed_icons( editor );
		fillup_icons_by_path( editor );

		/* OK/Cancel buttons
		 */
		base_window_signal_connect_by_name(
				BASE_WINDOW( editor ),
				"CancelButton",
				"clicked",
				G_CALLBACK( on_cancel_clicked ));

		base_window_signal_connect_by_name(
				BASE_WINDOW( editor ),
				"OKButton",
				"clicked",
				G_CALLBACK( on_ok_clicked ));
	}
}

static void
fillup_themed_icons( CactIconChooser *editor )
{
	CactIconChooserPrivate *priv = editor->private;
	GtkListView *icon_view = GTK_LIST_VIEW( base_window_get_widget( BASE_WINDOW( editor ), "ThemedIconView" ));

	/* catch double-click / Enter activation */
	g_signal_connect( icon_view, "activate",
			G_CALLBACK( on_themed_activated ), editor );

	base_window_signal_connect_by_name(
			BASE_WINDOW( editor ),
			"ThemedApplyButton",
			"clicked",
			G_CALLBACK( on_themed_apply_button_clicked ));
}

static void
fillup_icons_by_path( CactIconChooser *editor )
{
	GtkWidget *entry;
	GtkWidget *browse;

	entry = base_window_get_widget( BASE_WINDOW( editor ), "PathEntry" );
	gtk_accessible_update_property (GTK_ACCESSIBLE (entry),
					GTK_ACCESSIBLE_PROPERTY_LABEL,
					_("Icon file path"),
					-1);
	browse = base_window_get_widget( BASE_WINDOW( editor ), "PathBrowseButton" );

	editor->private->path_preview = base_window_get_widget( BASE_WINDOW( editor ), "PathPreview" );

	gtk_editable_set_text( GTK_EDITABLE( entry ),
			editor->private->current_icon ? editor->private->current_icon : "" );
	on_path_preview_update( editor );

	g_signal_connect( browse, "clicked", G_CALLBACK( on_path_browse_clicked ), editor );
	g_signal_connect( entry, "changed", G_CALLBACK( on_path_entry_changed ), editor );

	base_window_signal_connect_by_name(
			BASE_WINDOW( editor ),
			"PathApplyButton",
			"clicked",
			G_CALLBACK( on_path_apply_button_clicked ));
}

static void
on_base_show_widgets( CactIconChooser *editor, gpointer user_data )
{
	static const gchar *thisfn = "cact_icon_chooser_on_base_show_widgets";
	GtkWidget *about_button;

	g_return_if_fail( CACT_IS_ICON_CHOOSER( editor ));

	if( !editor->private->dispose_has_run ){

		g_debug( "%s: dialog=%p, user_data=%p", thisfn, ( void * ) editor, ( void * ) user_data );

		/* hide about button not used here
		 */
		about_button = base_window_get_widget( BASE_WINDOW( editor ), "AboutButton" );
		gtk_widget_set_visible( about_button, FALSE );
	}
}

static void
on_cancel_clicked( GtkButton *button, CactIconChooser *editor )
{
	(void) button;
	GtkWindow *toplevel = base_window_get_gtk_toplevel( BASE_WINDOW( editor ));
	gtk_window_close( toplevel );
}

static void
on_ok_clicked( GtkButton *button, CactIconChooser *editor )
{
	(void) button;
	GtkWindow *toplevel = base_window_get_gtk_toplevel( BASE_WINDOW( editor ));
	gtk_window_close( toplevel );
}

static void
on_dialog_cancel( BaseDialog *dialog )
{
	static const gchar *thisfn = "cact_icon_chooser_on_dialog_cancel";
	CactIconChooser *editor;

	g_return_if_fail( CACT_IS_ICON_CHOOSER( dialog ));

	editor = CACT_ICON_CHOOSER( dialog );

	if( !editor->private->dispose_has_run ){
		g_debug( "%s: dialog=%p", thisfn, ( void * ) dialog );

		g_free( editor->private->current_icon );
		editor->private->current_icon = g_strdup( editor->private->initial_icon );
	}
}

/*
 * display at the top of the dialog the icon addressed in @icon
 * this is this icon which will be returned if the user validates
 * this dialog
 */
static void
on_current_icon_changed( const CactIconChooser *editor )
{
	GtkImage *image;
	gchar *icon_label;
	GtkLabel *label;

	image = GTK_IMAGE( base_window_get_widget( BASE_WINDOW( editor ), "IconImage" ));
	base_gtk_utils_render( editor->private->current_icon, image, CURRENT_ICON_SIZE );

	if( editor->private->current_icon ){
		if( g_path_is_absolute( editor->private->current_icon )){
			icon_label = g_filename_to_utf8( editor->private->current_icon, -1, NULL, NULL, NULL );
		} else {
			icon_label = g_strdup( editor->private->current_icon );
		}
		label = GTK_LABEL( base_window_get_widget( BASE_WINDOW( editor ), "IconLabel" ));
		gtk_label_set_label( label, icon_label );
		g_free( icon_label );
	}
}

static gboolean
on_destroy( GtkWidget *widget, gpointer user_data )
{
	static const gchar *thisfn = "cact_icon_chooser_on_destroy";
	CactIconChooser *editor = CACT_ICON_CHOOSER( user_data );

	(void) widget;

	g_debug( "%s: destroying", thisfn );

	/* clear the various models */
	if( editor->private->context_store ){
		g_list_store_remove_all( editor->private->context_store );
		g_clear_object( &editor->private->context_store );
	}
	if( editor->private->icon_store ){
		g_list_store_remove_all( editor->private->icon_store );
		g_clear_object( &editor->private->icon_store );
	}

	return( FALSE );
}

static gboolean
on_key_pressed( GtkEventController *controller, guint keyval, guint keycode, GdkModifierType state, CactIconChooser *editor )
{
	(void) controller;
	(void) keycode;
	(void) state;

	g_return_val_if_fail( CACT_IS_ICON_CHOOSER( editor ), FALSE );

	if( !editor->private->dispose_has_run ){

		/* inhibit Escape key */
		if( keyval == CACT_KEY_Escape ){
			return( TRUE );
		}
	}

	return( FALSE );
}

static void
on_themed_context_selected( GtkSingleSelection *selection, guint position, CactIconChooser *editor )
{
	(void) selection;
	(void) position;

	CactIconChooserPrivate *priv = editor->private;
	GtkListView *icon_view = priv->icon_view;

	/* load icons for the default (only) context */
	if( priv->icon_store ){
		g_list_store_remove_all( priv->icon_store );
	} else {
		priv->icon_store = g_list_store_new( G_TYPE_STRING );
	}

	GListStore *new_icons = theme_context_load_icons( editor, "default" );
	guint n = g_list_model_get_n_items( G_LIST_MODEL( new_icons ));
	for( guint i = 0 ; i < n ; i++ ){
		gpointer item = g_list_model_get_item( G_LIST_MODEL( new_icons ), i );
		g_list_store_append( priv->icon_store, item );
		g_object_unref( item );
	}
	g_object_unref( new_icons );

	GtkSingleSelection *icon_sel = gtk_single_selection_new( G_LIST_MODEL( priv->icon_store ));
	gtk_list_view_set_model( icon_view, GTK_SELECTION_MODEL( icon_sel ));

	/* connect selection signal after model is set */
	GtkSelectionModel *ism = NULL;
	g_object_get( icon_view, "selection-model", &ism, NULL );
	GtkSingleSelection *icon_selection = GTK_SINGLE_SELECTION( ism );
	g_signal_connect( icon_selection, "selected-changed",
			G_CALLBACK( on_themed_icon_selected ), editor );
	g_signal_connect( icon_view, "activate",
			G_CALLBACK( on_themed_activated ), editor );
}

static void
on_themed_icon_selected( GtkSingleSelection *selection, guint position, CactIconChooser *editor )
{
	(void) selection;

	GtkWidget *preview_image, *preview_label;
	const gchar *label = NULL;

	if( position != GTK_INVALID_LIST_POSITION && editor->private->icon_store ){
		label = (const gchar *) g_list_model_get_item( G_LIST_MODEL( editor->private->icon_store ), position );
	}

	preview_image = base_window_get_widget( BASE_WINDOW( editor ), "ThemedIconImage" );
	if( label ){
		gtk_image_set_from_icon_name( GTK_IMAGE( preview_image ), label );
	} else {
		gtk_image_set_from_paintable( GTK_IMAGE( preview_image ), NULL );
	}
	preview_label = base_window_get_widget( BASE_WINDOW( editor ), "ThemedIconName" );
	if( label ){
		gtk_label_set_text( GTK_LABEL( preview_label ), label );
	} else {
		gtk_label_set_text( GTK_LABEL( preview_label ), "" );
	}
}

static void
on_themed_activated( GtkListView *list_view, guint position, CactIconChooser *editor )
{
	(void) list_view;
	(void) position;
	on_themed_apply_triggered( editor );
}

static void
on_themed_apply_button_clicked( GtkButton *button, CactIconChooser *editor )
{
	(void) button;
	on_themed_apply_triggered( editor );
}

static void
on_themed_apply_triggered( CactIconChooser *editor )
{
	GtkWidget *icon_label;
	const gchar *icon_name;

	icon_label = base_window_get_widget( BASE_WINDOW( editor ), "ThemedIconName" );
	icon_name = gtk_label_get_text( GTK_LABEL( icon_label ));

	g_free( editor->private->current_icon );
	editor->private->current_icon = g_strdup( icon_name );
	on_current_icon_changed( editor );
}

static void
on_path_preview_update( CactIconChooser *editor )
{
	const gchar *name;
	GtkWidget *preview;

	preview = editor->private->path_preview;
	if( !preview ){
		return;
	}

	name = gtk_editable_get_text( GTK_EDITABLE( base_window_get_widget( BASE_WINDOW( editor ), "PathEntry" )));

	if( name && *name ){
		if( g_path_is_absolute( name )){
			GdkTexture *texture = gdk_texture_new_from_filename( name, NULL );
			if( texture ){
				gtk_image_set_from_paintable( GTK_IMAGE( preview ), GDK_PAINTABLE( texture ));
				g_object_unref( texture );
				return;
			}
		} else {
			gtk_image_set_from_icon_name( GTK_IMAGE( preview ), name );
			return;
		}
	}

	gtk_image_set_from_paintable( GTK_IMAGE( preview ), NULL );
}

static void
on_path_entry_changed( GtkEntry *entry, CactIconChooser *editor )
{
	(void) entry;
	on_path_preview_update( editor );
}

static void
on_path_file_selected( GObject *source, GAsyncResult *result, gpointer user_data )
{
	CactIconChooser *editor = user_data;
	GtkFileDialog *dialog = GTK_FILE_DIALOG( source );
	GError *error = NULL;
	GFile *file;
	gchar *path;

	file = gtk_file_dialog_open_finish( dialog, result, &error );
	if( !file ){
		if( error ){
			g_warning( "%s: %s", "cact_icon_chooser_on_path_file_selected", error->message );
			g_error_free( error );
		}
		return;
	}

	path = g_file_get_path( file );
	if( path ){
		gtk_editable_set_text( GTK_EDITABLE( base_window_get_widget( BASE_WINDOW( editor ), "PathEntry" )), path );
		g_free( path );
		on_path_preview_update( editor );
	}
	g_object_unref( file );
}

static void
on_path_browse_clicked( GtkButton *button, CactIconChooser *editor )
{
	(void) button;
	GtkWindow *toplevel = base_window_get_gtk_toplevel( BASE_WINDOW( editor ));
	GtkFileDialog *dialog = gtk_file_dialog_new();

	gtk_file_dialog_set_title( dialog, N_( "Select icon" ) );
	gtk_file_dialog_set_modal( dialog, TRUE );
	gtk_file_dialog_open( dialog, GTK_WINDOW( toplevel ), NULL, on_path_file_selected, editor );
}

static void
on_path_apply_button_clicked( GtkButton *button, CactIconChooser *editor )
{
	(void) button;
	const gchar *name = gtk_editable_get_text( GTK_EDITABLE( base_window_get_widget( BASE_WINDOW( editor ), "PathEntry" )));

	/* this is a filename in the character set specified by the G_FILENAME_ENCODING
	 * environment variable
	 */
	g_free( editor->private->current_icon );
	editor->private->current_icon = name ? g_strdup( name ) : NULL;
	on_current_icon_changed( editor );
	on_path_preview_update( editor );
}

static GListStore *
theme_context_load_icons( CactIconChooser *editor, const gchar *context )
{
	static const gchar *thisfn = "cact_icon_chooser_theme_context_load_icons";
	GtkIconTheme *icon_theme;
	GListStore *store;

	(void) context;
	(void) editor;

	g_debug( "%s: context=%s", thisfn, context );

	icon_theme = gtk_icon_theme_get_for_display( gdk_display_get_default() );
	store = g_list_store_new( G_TYPE_STRING );
	gchar **icons = gtk_icon_theme_get_icon_names( icon_theme );

	for( gchar **ic = icons ; *ic ; ++ic ){
		const gchar *icon_name = *ic;
		g_list_store_append( store, g_strdup( icon_name ));
	}

	g_debug( "%s: %d icons in store=%p", thisfn, g_strv_length( icons ), ( void * ) store );
	g_strfreev( icons );

	return( store );
}

/* --- list item factory for GtkListView rows --- */

static GtkWidget *
create_label_row( GtkSignalListItemFactory *factory, GtkListItem *list_item, gpointer user_data )
{
	(void) factory;
	(void) user_data;
	GtkWidget *label = gtk_label_new( NULL );
	gtk_label_set_xalign( GTK_LABEL( label ), 0.0 );
	gtk_widget_set_hexpand( label, TRUE );
	gtk_list_item_set_child( list_item, label );
	return( label );
}

static void
bind_label_row( GtkSignalListItemFactory *factory, GtkListItem *list_item, gpointer user_data )
{
	(void) factory;
	(void) user_data;
	GtkWidget *label = gtk_list_item_get_child( list_item );
	gpointer item = gtk_list_item_get_item( list_item );
	gtk_label_set_label( GTK_LABEL( label ), (const gchar *) item );
}

static void
unbind_label_row( GtkSignalListItemFactory *factory, GtkListItem *list_item, gpointer user_data )
{
	(void) factory;
	(void) user_data;
	(void) list_item;
}
