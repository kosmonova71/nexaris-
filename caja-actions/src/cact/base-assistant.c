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

#include <glib.h>
#include <glib/gi18n.h>
#include <gtk/gtk.h>

#include "base-application.h"
#include "base-assistant.h"
#include "base-keysyms.h"

/* private class data
 */
struct _BaseAssistantClassPrivate {
	void *empty;						/* so that gcc -pedantic is happy */
};

/* private instance data
 */
struct _BaseAssistantPrivate {
	gboolean dispose_has_run;

	/* properties
	 */
	gboolean quit_on_escape;
	gboolean warn_on_escape;

	/* internals
	 */
	gboolean escape_key_pressed;

	/* GTK4 navigation: GtkAssistant is gone, pages live in a GtkStack and
	 * the assistant buttons are plain GtkButtons.
	 */
	GtkStack    *stack;
	GtkWidget  **pages;			/* page contents, in stack order */
	GtkStackPage **stack_pages;
	guint        n_pages;
	gboolean    *page_complete;
	guint        current_page;
	GtkWidget   *back_button;
	GtkWidget   *next_button;
	GtkWidget   *cancel_button;
	gulong       nav_handler_id;
};

/* instance properties
 */
enum {
	BASE_PROP_0,

	BASE_PROP_QUIT_ON_ESCAPE_ID,
	BASE_PROP_WARN_ON_ESCAPE_ID,

	BASE_PROP_N_PROPERTIES
};

static BaseWindowClass *st_parent_class = NULL;

static GType    register_type( void );
static void     class_init( BaseAssistantClass *klass );
static void     instance_init( GTypeInstance *instance, gpointer klass );
static void     instance_get_property( GObject *object, guint property_id, GValue *value, GParamSpec *spec );
static void     instance_set_property( GObject *object, guint property_id, const GValue *value, GParamSpec *spec );
static void     instance_constructed( GObject *window );
static void     instance_dispose( GObject *window );
static void     instance_finalize( GObject *window );

static void     on_base_initialize_window( BaseAssistant *window );
static int      do_run( BaseWindow *window );
static gboolean on_key_pressed_event( GtkWidget *widget, GdkKeyEvent *event, BaseAssistant *assistant );

static void     on_stack_child_notified( GtkStack *stack, GtkStackPage *page, BaseAssistant *window );
static void     update_nav_buttons( BaseAssistant *window );
static void     show_page( BaseAssistant *window, guint index );
static void     on_nav_back( BaseAssistant *window );
static void     on_nav_next( BaseAssistant *window );
static void     on_nav_cancel( BaseAssistant *window );
static void     do_close( BaseAssistant *window );

GType
base_assistant_get_type( void )
{
	static GType window_type = 0;

	if( !window_type ){
		window_type = register_type();
	}

	return( window_type );
}

static GType
register_type( void )
{
	static const gchar *thisfn = "base_assistant_register_type";
	GType type;

	static GTypeInfo info = {
		sizeof( BaseAssistantClass ),
		( GBaseInitFunc ) NULL,
		( GBaseFinalizeFunc ) NULL,
		( GClassInitFunc ) class_init,
		NULL,
		NULL,
		sizeof( BaseAssistant ),
		0,
		( GInstanceInitFunc ) instance_init
	};

	g_debug( "%s", thisfn );

	type = g_type_register_static( BASE_TYPE_WINDOW, "BaseAssistant", &info, 0 );

	return( type );
}

static void
class_init( BaseAssistantClass *klass )
{
	static const gchar *thisfn = "base_assistant_class_init";
	GObjectClass *object_class;
	BaseWindowClass *base_class;

	g_debug( "%s: klass=%p", thisfn, ( void * ) klass );

	st_parent_class = g_type_class_peek_parent( klass );

	object_class = G_OBJECT_CLASS( klass );
	object_class->constructed = instance_constructed;
	object_class->get_property = instance_get_property;
	object_class->set_property = instance_set_property;
	object_class->dispose = instance_dispose;
	object_class->finalize = instance_finalize;

	g_object_class_install_property( object_class, BASE_PROP_QUIT_ON_ESCAPE_ID,
			g_param_spec_boolean(
					BASE_PROP_QUIT_ON_ESCAPE,
					_( "Quit on Escape" ),
					_( "Should the assistant 'Quit' when the user hits Escape ?" ),
					FALSE,
					G_PARAM_CONSTRUCT | G_PARAM_STATIC_STRINGS | G_PARAM_READWRITE ));

	g_object_class_install_property( object_class, BASE_PROP_WARN_ON_ESCAPE_ID,
			g_param_spec_boolean(
					BASE_PROP_WARN_ON_ESCAPE,
					_( "Warn on Escape" ),
					_( "Should the user be asked to confirm when exiting the assistant via Escape ?" ),
					FALSE,
					G_PARAM_CONSTRUCT | G_PARAM_STATIC_STRINGS | G_PARAM_READWRITE ));

	base_class = BASE_WINDOW_CLASS( klass );
	base_class->run = do_run;

	klass->private = g_new0( BaseAssistantClassPrivate, 1 );
	klass->apply = NULL;
	klass->prepare = NULL;
}

static void
instance_init( GTypeInstance *instance, gpointer klass )
{
	static const gchar *thisfn = "base_assistant_instance_init";
	BaseAssistant *self;

	g_return_if_fail( BASE_IS_ASSISTANT( instance ));

	g_debug( "%s: instance=%p (%s), klass=%p",
			thisfn, ( void * ) instance, G_OBJECT_TYPE_NAME( instance ), ( void * ) klass );

	self = BASE_ASSISTANT( instance );

	self->private = g_new0( BaseAssistantPrivate, 1 );

	self->private->dispose_has_run = FALSE;
	self->private->quit_on_escape = FALSE;
	self->private->warn_on_escape = FALSE;
	self->private->escape_key_pressed = FALSE;
}

static void
instance_get_property( GObject *object, guint property_id, GValue *value, GParamSpec *spec )
{
	BaseAssistant *self;

	g_return_if_fail( BASE_IS_ASSISTANT( object ));

	self = BASE_ASSISTANT( object );

	if( !self->private->dispose_has_run ){

		switch( property_id ){
			case BASE_PROP_QUIT_ON_ESCAPE_ID:
				g_value_set_boolean( value, self->private->quit_on_escape );
				break;

			case BASE_PROP_WARN_ON_ESCAPE_ID:
				g_value_set_boolean( value, self->private->warn_on_escape );
				break;

			default:
				G_OBJECT_WARN_INVALID_PROPERTY_ID( object, property_id, spec );
				break;
		}
	}
}

static void
instance_set_property( GObject *object, guint property_id, const GValue *value, GParamSpec *spec )
{
	BaseAssistant *self;

	g_return_if_fail( BASE_IS_ASSISTANT( object ));

	self = BASE_ASSISTANT( object );

	if( !self->private->dispose_has_run ){

		switch( property_id ){
			case BASE_PROP_QUIT_ON_ESCAPE_ID:
				self->private->quit_on_escape = g_value_get_boolean( value );
				break;

			case BASE_PROP_WARN_ON_ESCAPE_ID:
				self->private->warn_on_escape = g_value_get_boolean( value );
				break;

			default:
				G_OBJECT_WARN_INVALID_PROPERTY_ID( object, property_id, spec );
				break;
		}
	}
}

static void
instance_constructed( GObject *window )
{
	static const gchar *thisfn = "base_assistant_instance_constructed";
	BaseAssistantPrivate *priv;

	g_return_if_fail( BASE_IS_ASSISTANT( window ));

	priv = BASE_ASSISTANT( window )->private;

	if( !priv->dispose_has_run ){

		/* chain up to the parent class */
		if( G_OBJECT_CLASS( st_parent_class )->constructed ){
			G_OBJECT_CLASS( st_parent_class )->constructed( window );
		}

		g_debug( "%s: window=%p (%s)", thisfn, ( void * ) window, G_OBJECT_TYPE_NAME( window ));

		base_window_signal_connect(
				BASE_WINDOW( window ),
				G_OBJECT( window ),
				BASE_SIGNAL_INITIALIZE_WINDOW,
				G_CALLBACK( on_base_initialize_window ));
	}
}

static void
instance_dispose( GObject *window )
{
	static const gchar *thisfn = "base_assistant_instance_dispose";
	BaseAssistantPrivate *priv;

	g_return_if_fail( BASE_IS_ASSISTANT( window ));

	priv = BASE_ASSISTANT( window )->private;

	if( !priv->dispose_has_run ){
		g_debug( "%s: window=%p (%s)", thisfn, ( void * ) window, G_OBJECT_TYPE_NAME( window  ));

		priv->dispose_has_run = TRUE;

		if( priv->stack && priv->nav_handler_id ){
			g_signal_handler_disconnect( priv->stack, priv->nav_handler_id );
			priv->nav_handler_id = 0;
		}

		/* chain up to the parent class */
		if( G_OBJECT_CLASS( st_parent_class )->dispose ){
			G_OBJECT_CLASS( st_parent_class )->dispose( window );
		}
	}
}

static void
instance_finalize( GObject *window )
{
	static const gchar *thisfn = "base_assistant_instance_finalize";
	BaseAssistantPrivate *priv;

	g_return_if_fail( BASE_IS_ASSISTANT( window ));

	g_debug( "%s: window=%p (%s)", thisfn, ( void * ) window, G_OBJECT_TYPE_NAME( window  ));

	priv = BASE_ASSISTANT( window )->private;

	g_free( priv->pages );
	g_free( priv->stack_pages );
	g_free( priv->page_complete );

	g_free( priv );

	/* chain call to parent class */
	if( G_OBJECT_CLASS( st_parent_class )->finalize ){
		G_OBJECT_CLASS( st_parent_class )->finalize( window );
	}
}

/*
 * Build the GtkStack navigation once the toplevel GtkWindow has been
 * loaded from the UI definition. The UI must contain a GtkStack named
 * "assistant-stack" and an action bar GtkBox named "assistant-actions".
 */
static void
on_base_initialize_window( BaseAssistant *window )
{
	static const gchar *thisfn = "base_assistant_on_base_initialize_window";
	BaseAssistantPrivate *priv;
	GtkWidget *stack_widget;
	GtkWidget *actions_widget;
	guint i = 0;

	g_return_if_fail( BASE_IS_ASSISTANT( window ));

	priv = BASE_ASSISTANT( window )->private;

	if( priv->dispose_has_run || priv->stack ){
		return;
	}

	g_debug( "%s: window=%p (%s)", thisfn, ( void * ) window, G_OBJECT_TYPE_NAME( window ));

	stack_widget = base_window_get_widget( BASE_WINDOW( window ), "assistant-stack" );
	actions_widget = base_window_get_widget( BASE_WINDOW( window ), "assistant-actions" );

	if( !GTK_IS_STACK( stack_widget ) || !GTK_IS_BOX( actions_widget )){
		g_warning( "%s: assistant UI is missing 'assistant-stack'/'assistant-actions'", thisfn );
		return;
	}

	priv->stack = GTK_STACK( stack_widget );
	priv->n_pages = 0;

	/* count the page widgets (direct children of the stack) */
	for( GtkWidget *ch = gtk_widget_get_first_child( stack_widget ); ch ; ch = gtk_widget_get_next_sibling( ch )){
		priv->n_pages += 1;
	}

	if( priv->n_pages == 0 ){
		g_warning( "%s: assistant stack has no pages", thisfn );
		return;
	}

	priv->pages = g_new0( GtkWidget *, priv->n_pages );
	priv->stack_pages = g_new0( GtkStackPage *, priv->n_pages );
	priv->page_complete = g_new0( gboolean, priv->n_pages );

	for( GtkWidget *ch = gtk_widget_get_first_child( stack_widget ); ch ; ch = gtk_widget_get_next_sibling( ch ), i++ ){
		priv->pages[i] = ch;
		priv->stack_pages[i] = gtk_stack_get_page( priv->stack, ch );
	}

	priv->page_complete[0] = TRUE;
	priv->current_page = 0;

	priv->back_button = gtk_button_new_with_label( _( "Back" ));
	priv->next_button = gtk_button_new_with_label( _( "Next" ));
	priv->cancel_button = gtk_button_new_with_label( _( "Cancel" ));

	gtk_box_append( GTK_BOX( actions_widget ), priv->back_button );
	gtk_box_append( GTK_BOX( actions_widget ), priv->next_button );
	gtk_box_append( GTK_BOX( actions_widget ), priv->cancel_button );

	gtk_widget_set_visible( priv->back_button, TRUE );
	gtk_widget_set_visible( priv->next_button, TRUE );
	gtk_widget_set_visible( priv->cancel_button, TRUE );

	g_signal_connect( priv->back_button, "clicked", G_CALLBACK( on_nav_back ), window );
	g_signal_connect( priv->next_button, "clicked", G_CALLBACK( on_nav_next ), window );
	g_signal_connect( priv->cancel_button, "clicked", G_CALLBACK( on_nav_cancel ), window );

	priv->nav_handler_id = g_signal_connect(
			priv->stack,
			"child-notified",
			G_CALLBACK( on_stack_child_notified ),
			window );

	/* deals with 'Esc' key */
	base_window_signal_connect(
			BASE_WINDOW( window ),
			G_OBJECT( base_window_get_gtk_toplevel( BASE_WINDOW( window ) )),
			"key-press-event",
			G_CALLBACK( on_key_pressed_event ));

	gtk_stack_set_visible_child( priv->stack, priv->pages[0] );
	update_nav_buttons( window );
}

static void
on_stack_child_notified( GtkStack *stack, GtkStackPage *page, BaseAssistant *window )
{
	BaseAssistantPrivate *priv;
	guint i;

	g_return_if_fail( BASE_IS_ASSISTANT( window ));

	priv = BASE_ASSISTANT( window )->private;

	if( priv->dispose_has_run ){
		return;
	}

	for( i = 0 ; i < priv->n_pages ; i++ ){
		if( priv->stack_pages[i] == page ){
			priv->current_page = i;
			break;
		}
	}

	update_nav_buttons( window );

	if( BASE_ASSISTANT_GET_CLASS( window )->prepare ){
		BASE_ASSISTANT_GET_CLASS( window )->prepare( window, priv->current_page );
	}
}

static void
update_nav_buttons( BaseAssistant *window )
{
	static const gchar *thisfn = "base_assistant_update_nav_buttons";
	BaseAssistantPrivate *priv;
	const gchar *label;

	g_return_if_fail( BASE_IS_ASSISTANT( window ));

	priv = BASE_ASSISTANT( window )->private;

	if( priv->dispose_has_run || !priv->stack ){
		return;
	}

	g_debug( "%s: page=%u of %u", thisfn, priv->current_page, priv->n_pages );

	gtk_widget_set_sensitive( priv->back_button, priv->current_page > 0 );

	if( priv->current_page + 1 >= priv->n_pages ){
		label = _( "Close" );
		gtk_widget_set_sensitive( priv->next_button, TRUE );
		gtk_widget_set_visible( priv->cancel_button, FALSE );
	} else {
		label = ( priv->current_page + 1 == priv->n_pages - 1 )
				? _( "Finish" )
				: _( "Next" );
		gtk_widget_set_sensitive( priv->next_button,
				priv->page_complete[priv->current_page] );
		gtk_widget_set_visible( priv->cancel_button, TRUE );
	}

	gtk_button_set_label( GTK_BUTTON( priv->next_button ), label );
}

static void
show_page( BaseAssistant *window, guint index )
{
	BaseAssistantPrivate *priv;

	g_return_if_fail( BASE_IS_ASSISTANT( window ));

	priv = BASE_ASSISTANT( window )->private;

	if( priv->dispose_has_run || !priv->stack ){
		return;
	}

	if( index >= priv->n_pages ){
		return;
	}

	gtk_stack_set_visible_child( priv->stack, priv->pages[index] );
}

static void
on_nav_back( BaseAssistant *window )
{
	BaseAssistantPrivate *priv;

	g_return_if_fail( BASE_IS_ASSISTANT( window ));

	priv = BASE_ASSISTANT( window )->private;

	if( !priv->stack || priv->dispose_has_run ){
		return;
	}

	if( priv->current_page > 0 ){
		show_page( window, priv->current_page - 1 );
	}
}

static void
on_nav_next( BaseAssistant *window )
{
	BaseAssistantPrivate *priv;

	g_return_if_fail( BASE_IS_ASSISTANT( window ));

	priv = BASE_ASSISTANT( window )->private;

	if( !priv->stack || priv->dispose_has_run ){
		return;
	}

	if( priv->current_page + 1 >= priv->n_pages ){
		do_close( window );
		return;
	}

	if( priv->current_page + 1 == priv->n_pages - 1 ){
		/* the confirm page: apply and move to the summary page */
		if( BASE_ASSISTANT_GET_CLASS( window )->apply ){
			BASE_ASSISTANT_GET_CLASS( window )->apply( window );
		}
		show_page( window, priv->n_pages - 1 );
		return;
	}

	if( priv->page_complete[priv->current_page] ){
		show_page( window, priv->current_page + 1 );
	}
}

static void
on_nav_cancel( BaseAssistant *window )
{
	static const gchar *thisfn = "base_assistant_on_nav_cancel";
	BaseAssistantPrivate *priv;
	gboolean ok = TRUE;
	gchar *msg;

	g_return_if_fail( BASE_IS_ASSISTANT( window ));

	priv = BASE_ASSISTANT( window )->private;

	if( priv->dispose_has_run ){
		return;
	}

	g_debug( "%s: window=%p", thisfn, ( void * ) window );

	if( priv->warn_on_escape && priv->escape_key_pressed ){

		msg = g_strdup( _( "Are you sure you want to quit this assistant ?" ));
		ok = base_window_display_yesno_dlg( BASE_WINDOW( window ), msg, NULL );
		g_free( msg );
	}

	priv->escape_key_pressed = FALSE;

	if( ok ){
		do_close( window );
	}
}

static void
do_close( BaseAssistant *window )
{
	static const gchar *thisfn = "base_assistant_do_close";

	g_debug( "%s: window=%p", thisfn, ( void * ) window );

	g_object_unref( window );
}

/*
 * run the assistant.
 *
 * GTK4 has no gtk_main(): the GtkApplication main loop (started by
 * base_application_run_with_args) drives the assistant, which is shown by
 * base_window_init()/show_widgets.
 */
static int
do_run( BaseWindow *window )
{
	static const gchar *thisfn = "base_assistant_do_run";
	int code;

	g_return_val_if_fail( BASE_IS_ASSISTANT( window ), BASE_EXIT_CODE_PROGRAM );

	code = BASE_EXIT_CODE_INIT_WINDOW;

	if( !BASE_ASSISTANT( window )->private->dispose_has_run ){
		g_debug( "%s: window=%p (%s)", thisfn,
				( void * ) window, G_OBJECT_TYPE_NAME( window ));
		code = BASE_EXIT_CODE_OK;
	}

	return( code );
}

static gboolean
on_key_pressed_event( GtkWidget *widget, GdkKeyEvent *event, BaseAssistant *assistant )
{
	gboolean stop = FALSE;

	g_return_val_if_fail( BASE_IS_ASSISTANT( assistant ), FALSE );

	if( !assistant->private->dispose_has_run ){

		if( gdk_key_event_get_keyval( ( GdkEvent * ) event ) == CACT_KEY_Escape && assistant->private->quit_on_escape ){

			assistant->private->escape_key_pressed = TRUE;
			on_nav_cancel( assistant );
			stop = TRUE;
		}
	}

	return( stop );
}

/*
 * base_assistant_get_page:
 * @window: this #BaseAssistant instance.
 * @index:  the zero-based page index.
 *
 * Returns: the page widget shown in the assistant's #GtkStack, or %NULL.
 */
GtkWidget *
base_assistant_get_page( BaseAssistant *window, guint index )
{
	BaseAssistantPrivate *priv;

	g_return_val_if_fail( BASE_IS_ASSISTANT( window ), NULL );

	priv = BASE_ASSISTANT( window )->private;

	if( priv->dispose_has_run || !priv->pages || index >= priv->n_pages ){
		return( NULL );
	}

	return( priv->pages[index] );
}

/*
 * base_assistant_set_page_complete:
 * @window: this #BaseAssistant instance.
 * @page:   a page previously returned by #base_assistant_get_page.
 * @complete: whether the page is complete.
 */
void
base_assistant_set_page_complete( BaseAssistant *window, GtkWidget *page, gboolean complete )
{
	static const gchar *thisfn = "base_assistant_set_page_complete";
	BaseAssistantPrivate *priv;
	guint i;

	g_return_if_fail( BASE_IS_ASSISTANT( window ));

	priv = BASE_ASSISTANT( window )->private;

	if( priv->dispose_has_run || !priv->page_complete ){
		return;
	}

	for( i = 0 ; i < priv->n_pages ; i++ ){
		if( priv->pages[i] == page ){
			priv->page_complete[i] = complete;
			update_nav_buttons( window );
			return;
		}
	}

	g_warning( "%s: page %p is not part of the assistant", thisfn, ( void * ) page );
}

/*
 * base_assistant_get_current_page:
 * @window: this #BaseAssistant instance.
 *
 * Returns: the zero-based index of the visible page, or %GUINT_MAX if the
 * assistant is not initialized.
 */
guint
base_assistant_get_current_page( BaseAssistant *window )
{
	BaseAssistantPrivate *priv;

	g_return_val_if_fail( BASE_IS_ASSISTANT( window ), G_MAXUINT );

	priv = BASE_ASSISTANT( window )->private;

	if( priv->dispose_has_run || !priv->stack ){
		return( G_MAXUINT );
	}

	return( priv->current_page );
}

/*
 * base_assistant_update_buttons_state:
 * @window: this #BaseAssistant instance.
 */
void
base_assistant_update_buttons_state( BaseAssistant *window )
{
	g_return_if_fail( BASE_IS_ASSISTANT( window ));

	update_nav_buttons( window );
}

/*
 * base_assistant_get_stack:
 * @window: this #BaseAssistant instance.
 *
 * Returns: the #GtkStack holding the assistant pages, or %NULL.
 */
GtkStack *
base_assistant_get_stack( BaseAssistant *window )
{
	BaseAssistantPrivate *priv;

	g_return_val_if_fail( BASE_IS_ASSISTANT( window ), NULL );

	priv = BASE_ASSISTANT( window )->private;

	if( priv->dispose_has_run ){
		return( NULL );
	}

	return( priv->stack );
}