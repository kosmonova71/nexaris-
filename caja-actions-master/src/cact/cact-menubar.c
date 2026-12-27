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


#include <core/na-io-provider.h>
#include <core/na-iprefs.h>

#include "cact-application.h"
#include "cact-main-statusbar.h"
#include "cact-main-toolbar.h"
#include "cact-main-tab.h"
#include "cact-menubar-priv.h"
#include "cact-sort-buttons.h"
#include "cact-tree-view.h"

/* namespace of the menubar action group, as inserted into the toplevel window
 * (kept in sync with cact-main-toolbar.c)
 */
#define MENUBAR_GROUP_PREFIX "win."

/* private class data
 */
struct _CactMenubarClassPrivate {
	void *empty;						/* so that gcc -pedantic is happy */
};

/* private instance data is externalized in cact-menubar-priv.h
 * in order to be avaible to all cact-menubar-derived files.
 */

/* description of a regular (non stateful) menu action: its name in the
 * action group and the callback handling its activation
 */
typedef struct {
	const gchar *name;
	GCallback    callback;
}
	MenuActionDef;

/* regular actions, declared in cact-menubar-priv.h callbacks
 * (the View toolbar toggles are created by cact-main-toolbar.c and the
 * tabs positions are stateful actions created below)
 */
static const MenuActionDef menubar_actions[] = {

	{ "NewMenuItem",              G_CALLBACK( cact_menubar_file_on_new_menu ) },
	{ "NewActionItem",            G_CALLBACK( cact_menubar_file_on_new_action ) },
	{ "NewProfileItem",           G_CALLBACK( cact_menubar_file_on_new_profile ) },
	{ "SaveItem",                 G_CALLBACK( cact_menubar_file_on_save ) },
	{ "QuitItem",                 G_CALLBACK( cact_menubar_file_on_quit ) },

	{ "CutItem",                  G_CALLBACK( cact_menubar_edit_on_cut ) },
	{ "CopyItem",                 G_CALLBACK( cact_menubar_edit_on_copy ) },
	{ "PasteItem",                G_CALLBACK( cact_menubar_edit_on_paste ) },
	{ "PasteIntoItem",            G_CALLBACK( cact_menubar_edit_on_paste_into ) },
	{ "DuplicateItem",            G_CALLBACK( cact_menubar_edit_on_duplicate ) },
	{ "DeleteItem",               G_CALLBACK( cact_menubar_edit_on_delete ) },
	{ "ReloadActionsItem",        G_CALLBACK( cact_menubar_edit_on_reload ) },
	{ "PreferencesItem",          G_CALLBACK( cact_menubar_edit_on_prefererences ) },

	{ "ExpandAllItem",            G_CALLBACK( cact_menubar_view_on_expand_all ) },
	{ "CollapseAllItem",          G_CALLBACK( cact_menubar_view_on_collapse_all ) },

	{ "ImportItem",               G_CALLBACK( cact_menubar_tools_on_import ) },
	{ "ExportItem",               G_CALLBACK( cact_menubar_tools_on_export ) },

	{ "DumpSelectionItem",        G_CALLBACK( cact_menubar_maintainer_on_dump_selection ) },
	{ "BriefTreeStoreDumpItem",   G_CALLBACK( cact_menubar_maintainer_on_brief_tree_store_dump ) },
	{ "ListModifiedItems",        G_CALLBACK( cact_menubar_maintainer_on_list_modified_items ) },
	{ "DumpClipboard",            G_CALLBACK( cact_menubar_maintainer_on_dump_clipboard ) },
	{ "FunctionTest",             G_CALLBACK( cact_menubar_maintainer_on_test_function ) },

	{ "HelpItem",                 G_CALLBACK( cact_menubar_help_on_help ) },
	{ "AboutItem",                G_CALLBACK( cact_menubar_help_on_about ) },
};

/* tabs position actions, with the matching #GtkNotebookTabPos
 * (kept in sync with the GMenu built in build_main_menu)
 */
static const struct {
	const gchar *name;
	gboolean     default_state;
	GtkPositionType pos;
}
	tabs_actions[] = {
		{ "TabsPosLeftItem",   FALSE, GTK_POS_LEFT },
		{ "TabsPosRightItem",  FALSE, GTK_POS_RIGHT },
		{ "TabsPosTopItem",    FALSE, GTK_POS_TOP },
		{ "TabsPosBottomItem", FALSE, GTK_POS_BOTTOM },
	};

#define MENUBAR_PROP_STATUS_CONTEXT			"menubar-status-context"
#define MENUBAR_PROP_MAIN_STATUS_CONTEXT	"menubar-main-status-context"

/* signals
 */
enum {
	UPDATE_SENSITIVITIES,
	LAST_SIGNAL
};

static gint          st_signals[ LAST_SIGNAL ] = { 0 };
static GObjectClass *st_parent_class           = NULL;

static GType    register_type( void );
static void     class_init( CactMenubarClass *klass );
static void     instance_init( GTypeInstance *instance, gpointer klass );
static void     instance_dispose( GObject *application );
static void     instance_finalize( GObject *application );

static void     on_base_initialize_window( BaseWindow *window, gpointer user_data );
static void     on_context_popover_visible( GObject *popover, GParamSpec *pspec, BaseWindow *window );
static void     on_open_context_menu( BaseWindow *window, GdkEvent *event, const gchar *popup, gpointer user_data );
static void     on_tree_view_count_changed( BaseWindow *window, gboolean reset, gint menus, gint actions, gint profiles );
static void     on_tree_view_focus_in( BaseWindow *window, gpointer user_data );
static void     on_tree_view_focus_out( BaseWindow *window, gpointer user_data );
static void     on_tree_view_modified_status_changed( BaseWindow *window, gboolean is_modified, gpointer user_data );
static void     on_tree_view_selection_changed( BaseWindow *window, GList *selected, gpointer user_data );

static void     on_update_sensitivities( CactMenubar *bar, BaseWindow *window );

static void     add_regular_actions( GActionMap *group, BaseWindow *window );
static void     add_tabs_actions( GActionGroup *group, BaseWindow *window );
static GMenu  *build_main_menu( void );
static GMenu  *build_context_menu( void );

GType
cact_menubar_get_type( void )
{
	static GType type = 0;

	if( !type ){
		type = register_type();
	}

	return( type );
}

static GType
register_type( void )
{
	static const gchar *thisfn = "cact_menubar_register_type";
	GType type;

	static GTypeInfo info = {
		sizeof( CactMenubarClass ),
		( GBaseInitFunc ) NULL,
		( GBaseFinalizeFunc ) NULL,
		( GClassInitFunc ) class_init,
		NULL,
		NULL,
		sizeof( CactMenubar ),
		0,
		( GInstanceInitFunc ) instance_init
	};

	g_debug( "%s", thisfn );

	type = g_type_register_static( G_TYPE_OBJECT, "CactMenubar", &info, 0 );

	return( type );
}

static void
class_init( CactMenubarClass *klass )
{
	static const gchar *thisfn = "cact_menubar_class_init";
	GObjectClass *object_class;

	g_debug( "%s: klass=%p", thisfn, ( void * ) klass );

	st_parent_class = g_type_class_peek_parent( klass );

	object_class = G_OBJECT_CLASS( klass );
	object_class->dispose = instance_dispose;
	object_class->finalize = instance_finalize;

	/**
	 * CactMenubar::menubar-signal-update-sensitivities
	 *
	 * This signal is emitted by the CactMenubar object on itself when
	 * menu items sensitivities have to be refreshed.
	 *
	 * Signal arg.: None
	 *
	 * Handler prototype:
	 * void ( *handler )( CactMenubar *bar, gpointer user_data );
	 */
	st_signals[ UPDATE_SENSITIVITIES ] = g_signal_new(
			MENUBAR_SIGNAL_UPDATE_SENSITIVITIES,
			CACT_TYPE_MENUBAR,
			G_SIGNAL_RUN_LAST | G_SIGNAL_ACTION,
			0,					/* no default handler */
			NULL,
			NULL,
			g_cclosure_marshal_VOID__VOID,
			G_TYPE_NONE,
			0 );

	klass->private = g_new0( CactMenubarClassPrivate, 1 );
}

static void
instance_init( GTypeInstance *instance, gpointer klass )
{
	static const gchar *thisfn = "cact_menubar_instance_init";
	CactMenubar *self;

	g_return_if_fail( CACT_IS_MENUBAR( instance ));

	g_debug( "%s: instance=%p (%s), klass=%p",
			thisfn, ( void * ) instance, G_OBJECT_TYPE_NAME( instance ), ( void * ) klass );

	self = CACT_MENUBAR( instance );

	self->private = g_new0( CactMenubarPrivate, 1 );

	self->private->dispose_has_run = FALSE;
}

static void
instance_dispose( GObject *object )
{
	static const gchar *thisfn = "cact_menubar_instance_dispose";
	CactMenubarPrivate *priv;

	g_return_if_fail( CACT_IS_MENUBAR( object ));

	priv = CACT_MENUBAR( object )->private;

	if( !priv->dispose_has_run ){

		g_debug( "%s: object=%p (%s)",
				thisfn,
				( void * ) object, G_OBJECT_TYPE_NAME( object ));

		priv->dispose_has_run = TRUE;

		base_window_signal_disconnect(
				priv->window,
				priv->update_sensitivities_handler_id );

		g_clear_object( &priv->action_group );
		g_clear_object( &priv->sort_buttons );
		g_clear_object( &priv->context_popover );

		if( priv->menu_model ){
			g_object_unref( priv->menu_model );
			priv->menu_model = NULL;
		}
		if( priv->context_menu_model ){
			g_object_unref( priv->context_menu_model );
			priv->context_menu_model = NULL;
		}

		if( priv->selected_items ){
			g_list_free( priv->selected_items );
			priv->selected_items = NULL;
		}

		/* chain up to the parent class */
		if( G_OBJECT_CLASS( st_parent_class )->dispose ){
			G_OBJECT_CLASS( st_parent_class )->dispose( object );
		}
	}
}

static void
instance_finalize( GObject *instance )
{
	static const gchar *thisfn = "cact_menubar_instance_finalize";
	CactMenubar *self;

	g_return_if_fail( CACT_IS_MENUBAR( instance ));

	g_debug( "%s: instance=%p (%s)", thisfn, ( void * ) instance, G_OBJECT_TYPE_NAME( instance ));

	self = CACT_MENUBAR( instance );

	g_free( self->private );

	/* chain call to parent class */
	if( G_OBJECT_CLASS( st_parent_class )->finalize ){
		G_OBJECT_CLASS( st_parent_class )->finalize( instance );
	}
}

/**
 * cact_menubar_new:
 * @window: the window which embeds the menubar, usually the #CactMainWindow.
 *
 * The created menubar attachs itself to the @window; it also connect a weak
 * reference to this same @window, thus automatically g_object_unref() -ing
 * itself at @window finalization time.
 *
 * The menubar also takes advantage of #BaseWindow messages to initialize
 * its Gtk widgets.
 *
 * Returns: a new #CactMenubar object.
 */
CactMenubar *
cact_menubar_new( BaseWindow *window )
{
	CactMenubar *bar;

	g_return_val_if_fail( BASE_IS_WINDOW( window ), NULL );

	bar = g_object_new( CACT_TYPE_MENUBAR, NULL );

	bar->private->window = window;
	bar->private->sort_buttons = cact_sort_buttons_new( window );

	base_window_signal_connect(
			window,
			G_OBJECT( window ),
			BASE_SIGNAL_INITIALIZE_WINDOW,
			G_CALLBACK( on_base_initialize_window ));

	g_object_set_data( G_OBJECT( window ), WINDOW_DATA_MENUBAR, bar );

	return( bar );
}

/*
 * Add all the regular (non stateful) actions to @group.
 */
static void
add_regular_actions( GActionMap *group, BaseWindow *window )
{
	unsigned int i;

	for( i = 0 ; i < G_N_ELEMENTS( menubar_actions ); ++i ){

		GSimpleAction *action = g_simple_action_new( menubar_actions[i].name, NULL );
		g_signal_connect( G_OBJECT( action ), "activate",
				menubar_actions[i].callback, window );
		g_action_map_add_action( G_ACTION_MAP( group ), G_ACTION( action ));
		g_object_unref( action );
	}
}

/*
 * Add the stateful boolean actions selecting the notebook tabs position to
 * @group. Each is connected to "change-state" so that a GMenu boolean item
 * drives it; see cact_menubar_view_on_tabs_pos_changed().
 */
static void
add_tabs_actions( GActionGroup *group, BaseWindow *window )
{
	unsigned int i;
	CactMenubar *bar = CACT_MENUBAR( g_object_get_data( G_OBJECT( window ), WINDOW_DATA_MENUBAR ));

	g_return_if_fail( CACT_IS_MENUBAR( bar ));

	for( i = 0 ; i < G_N_ELEMENTS( tabs_actions ); ++i ){

		GSimpleAction *action = g_simple_action_new_stateful( tabs_actions[i].name, G_VARIANT_TYPE_BOOLEAN,
				g_variant_new_boolean( tabs_actions[i].default_state ));
		g_signal_connect( G_OBJECT( action ), "change-state",
				G_CALLBACK( cact_menubar_view_on_tabs_pos_changed ), window );
		g_action_map_add_action( G_ACTION_MAP( group ), G_ACTION( action ));
		g_object_set_data( G_OBJECT( action ), "tabs-pos", GINT_TO_POINTER( tabs_actions[i].pos ));
		bar->private->tabs_actions[ i ] = action;
		bar->private->tabs_positions[ i ] = tabs_actions[i].pos;
		g_object_unref( action );
	}
}

/*
 * Build the main menubar #GMenu model. The action group must already contain
 * all actions referenced here (regular actions plus the toolbar toggles added
 * by cact_main_toolbar_init() and the tabs actions).
 */
static GMenu *
build_main_menu( void )
{
	GMenu *main, *file, *edit, *view, *toolbars, *notebook, *tools, *maintainer, *help;
	GMenuItem *item;

	main = g_menu_new();

	/* File */
	file = g_menu_new();
	g_menu_append( file, N_( "_New menu" ), MENUBAR_GROUP_PREFIX "NewMenuItem" );
	g_menu_append( file, N_( "_New action" ), MENUBAR_GROUP_PREFIX "NewActionItem" );
	g_menu_append( file, N_( "New _profile" ), MENUBAR_GROUP_PREFIX "NewProfileItem" );
	g_menu_append( file, N_( "_Save" ), MENUBAR_GROUP_PREFIX "SaveItem" );
	g_menu_append( file, NULL, NULL );							/* separator */
	g_menu_append( file, N_( "_Quit" ), MENUBAR_GROUP_PREFIX "QuitItem" );
	item = g_menu_item_new( N_( "_File" ), NULL );
	g_menu_item_set_submenu( item, G_MENU_MODEL( file ));
	g_menu_append_item( main, item );

	/* Edit */
	edit = g_menu_new();
	g_menu_append( edit, N_( "Cu_t" ), MENUBAR_GROUP_PREFIX "CutItem" );
	g_menu_append( edit, N_( "_Copy" ), MENUBAR_GROUP_PREFIX "CopyItem" );
	g_menu_append( edit, N_( "_Paste" ), MENUBAR_GROUP_PREFIX "PasteItem" );
	g_menu_append( edit, N_( "Paste _into" ), MENUBAR_GROUP_PREFIX "PasteIntoItem" );
	g_menu_append( edit, N_( "D_uplicate" ), MENUBAR_GROUP_PREFIX "DuplicateItem" );
	g_menu_append( edit, N_( "_Delete" ), MENUBAR_GROUP_PREFIX "DeleteItem" );
	g_menu_append( edit, NULL, NULL );							/* separator */
	g_menu_append( edit, N_( "_Reload the items" ), MENUBAR_GROUP_PREFIX "ReloadActionsItem" );
	g_menu_append( edit, NULL, NULL );							/* separator */
	g_menu_append( edit, N_( "_Preferences" ), MENUBAR_GROUP_PREFIX "PreferencesItem" );
	item = g_menu_item_new( N_( "_Edit" ), NULL );
	g_menu_item_set_submenu( item, G_MENU_MODEL( edit ));
	g_menu_append_item( main, item );

	/* View (with Toolbars and Notebook tabs submenus) */
	view = g_menu_new();
	g_menu_append( view, N_( "_Expand all" ), MENUBAR_GROUP_PREFIX "ExpandAllItem" );
	g_menu_append( view, N_( "_Collapse all" ), MENUBAR_GROUP_PREFIX "CollapseAllItem" );
	g_menu_append( view, NULL, NULL );							/* separator */

	toolbars = g_menu_new();
	g_menu_append( toolbars, N_( "_File" ), MENUBAR_GROUP_PREFIX "ViewFileToolbarItem" );
	g_menu_append( toolbars, N_( "_Edit" ), MENUBAR_GROUP_PREFIX "ViewEditToolbarItem" );
	g_menu_append( toolbars, N_( "_Tools" ), MENUBAR_GROUP_PREFIX "ViewToolsToolbarItem" );
	g_menu_append( toolbars, N_( "_Help" ), MENUBAR_GROUP_PREFIX "ViewHelpToolbarItem" );
	item = g_menu_item_new( N_( "_Toolbars" ), NULL );
	g_menu_item_set_submenu( item, G_MENU_MODEL( toolbars ));
	g_menu_append_item( view, item );

	notebook = g_menu_new();
	g_menu_append( notebook, N_( "On the _left" ), MENUBAR_GROUP_PREFIX "TabsPosLeftItem" );
	g_menu_append( notebook, N_( "On the _right" ), MENUBAR_GROUP_PREFIX "TabsPosRightItem" );
	g_menu_append( notebook, N_( "On the _top" ), MENUBAR_GROUP_PREFIX "TabsPosTopItem" );
	g_menu_append( notebook, N_( "On the _bottom" ), MENUBAR_GROUP_PREFIX "TabsPosBottomItem" );
	item = g_menu_item_new( N_( "Notebook _tabs" ), NULL );
	g_menu_item_set_submenu( item, G_MENU_MODEL( notebook ));
	g_menu_append_item( view, item );

	item = g_menu_item_new( N_( "_View" ), NULL );
	g_menu_item_set_submenu( item, G_MENU_MODEL( view ));
	g_menu_append_item( main, item );

	/* Tools */
	tools = g_menu_new();
	g_menu_append( tools, N_( "_Import assistant..." ), MENUBAR_GROUP_PREFIX "ImportItem" );
	g_menu_append( tools, N_( "E_xport assistant..." ), MENUBAR_GROUP_PREFIX "ExportItem" );
	item = g_menu_item_new( N_( "_Tools" ), NULL );
	g_menu_item_set_submenu( item, G_MENU_MODEL( tools ));
	g_menu_append_item( main, item );

#ifdef NA_MAINTAINER_MODE
	/* Maintainer (only built in maintainer mode) */
	maintainer = g_menu_new();
	g_menu_append( maintainer, N_( "_Dump the selection" ), MENUBAR_GROUP_PREFIX "DumpSelectionItem" );
	g_menu_append( maintainer, N_( "_Brief tree store dump" ), MENUBAR_GROUP_PREFIX "BriefTreeStoreDumpItem" );
	g_menu_append( maintainer, N_( "_List modified items" ), MENUBAR_GROUP_PREFIX "ListModifiedItems" );
	g_menu_append( maintainer, N_( "_Dump the clipboard" ), MENUBAR_GROUP_PREFIX "DumpClipboard" );
	g_menu_append( maintainer, N_( "_Test a function" ), MENUBAR_GROUP_PREFIX "FunctionTest" );
	item = g_menu_item_new( N_( "_Maintainer" ), NULL );
	g_menu_item_set_submenu( item, G_MENU_MODEL( maintainer ));
	g_menu_append_item( main, item );
#endif

	/* Help */
	help = g_menu_new();
	g_menu_append( help, N_( "Contents" ), MENUBAR_GROUP_PREFIX "HelpItem" );
	g_menu_append( help, NULL, NULL );							/* separator */
	g_menu_append( help, N_( "_About" ), MENUBAR_GROUP_PREFIX "AboutItem" );
	item = g_menu_item_new( N_( "_Help" ), NULL );
	g_menu_item_set_submenu( item, G_MENU_MODEL( help ));
	g_menu_append_item( main, item );

	return main;
}

/*
 * Build the TreeContext popup #GMenu model.
 */
static GMenu *
build_context_menu( void )
{
	GMenu *menu;

	menu = g_menu_new();
	g_menu_append( menu, N_( "New _menu" ), MENUBAR_GROUP_PREFIX "NewMenuItem" );
	g_menu_append( menu, N_( "_New action" ), MENUBAR_GROUP_PREFIX "NewActionItem" );
	g_menu_append( menu, N_( "New _profile" ), MENUBAR_GROUP_PREFIX "NewProfileItem" );
	g_menu_append( menu, NULL, NULL );							/* separator */
	g_menu_append( menu, N_( "Cu_t" ), MENUBAR_GROUP_PREFIX "CutItem" );
	g_menu_append( menu, N_( "_Copy" ), MENUBAR_GROUP_PREFIX "CopyItem" );
	g_menu_append( menu, N_( "_Paste" ), MENUBAR_GROUP_PREFIX "PasteItem" );
	g_menu_append( menu, N_( "Paste _into" ), MENUBAR_GROUP_PREFIX "PasteIntoItem" );
	g_menu_append( menu, N_( "D_uplicate" ), MENUBAR_GROUP_PREFIX "DuplicateItem" );
	g_menu_append( menu, N_( "_Delete" ), MENUBAR_GROUP_PREFIX "DeleteItem" );
	g_menu_append( menu, NULL, NULL );							/* separator */
	g_menu_append( menu, N_( "_Import assistant..." ), MENUBAR_GROUP_PREFIX "ImportItem" );
	g_menu_append( menu, N_( "E_xport assistant..." ), MENUBAR_GROUP_PREFIX "ExportItem" );
	g_menu_append( menu, NULL, NULL );							/* separator */
	g_menu_append( menu, N_( "_Preferences" ), MENUBAR_GROUP_PREFIX "PreferencesItem" );
	g_menu_append( menu, N_( "_About" ), MENUBAR_GROUP_PREFIX "AboutItem" );

	return menu;
}

static void
on_base_initialize_window( BaseWindow *window, gpointer user_data )
{
	static const gchar *thisfn = "cact_menubar_on_base_initialize_window";
	GtkWidget *menubar, *vbox, *toplevel;
	CactApplication *application;
	guint tabs_pos;

	BAR_WINDOW_VOID( window );

	if( !bar->private->dispose_has_run ){

		g_debug( "%s: window=%p (%s), user_data=%p",
				thisfn,
				( void * ) window, G_OBJECT_TYPE_NAME( window ),
				( void * ) user_data );

		/* create the action group, insert the regular actions, the tabs
		 * actions and the toolbar toggles, build the menu models and
		 * install everything on the toplevel window under the "win"
		 * namespace.
		 */
		bar->private->action_group = G_ACTION_GROUP( g_simple_action_group_new() );
		g_debug( "%s: action_group=%p", thisfn, ( void * ) bar->private->action_group );

		add_regular_actions( G_ACTION_MAP( bar->private->action_group ), window );
		add_tabs_actions( bar->private->action_group, window );

		/* create the toolbar toggles (View*ToolbarItem) before building the
		 * main menu, which references them
		 */
		cact_main_toolbar_init( window, bar->private->action_group );

		application = CACT_APPLICATION( base_window_get_application( bar->private->window ));
		bar->private->updater = cact_application_get_updater( application );
		bar->private->is_level_zero_writable = na_updater_is_level_zero_writable( bar->private->updater );
		bar->private->has_writable_providers =
				( na_io_provider_find_writable_io_provider( NA_PIVOT( bar->private->updater )) != NULL );

		g_debug( "%s: na_updater_is_level_zero_writable=%s, na_io_provider_find_writable_io_provider=%s",
				thisfn,
				bar->private->is_level_zero_writable ? "True":"False",
				bar->private->has_writable_providers ? "True":"False" );

		/* build the menu models (the toolbar toggles must exist first,
		 * hence cact_main_toolbar_init() before build_main_menu())
		 */
		bar->private->menu_model = G_MENU_MODEL( build_main_menu() );
		bar->private->context_menu_model = G_MENU_MODEL( build_context_menu() );

		/* install the action group into the toplevel as "win" and show the
		 * main menubar (GtkPopoverMenuBar is the GTK4 replacement for
		 * GtkMenuBar, packed where the old GtkMenuBar used to go)
		 */
		toplevel = GTK_WIDGET( base_window_get_gtk_toplevel( window ) );
		gtk_widget_insert_action_group( GTK_WIDGET( toplevel ), "win", bar->private->action_group );

		menubar = gtk_popover_menu_bar_new_from_model( bar->private->menu_model );
		vbox = base_window_get_widget( window, "MenubarVBox" );
		gtk_box_append( GTK_BOX( vbox ), menubar );

		/* the context popup, shown on right click */
		bar->private->context_popover = GTK_POPOVER( gtk_popover_menu_new_from_model( bar->private->context_menu_model ) );
		g_signal_connect( G_OBJECT( bar->private->context_popover ), "notify::visible",
				G_CALLBACK( on_context_popover_visible ), window );

		/* connect to all signal which may have an influence on the menu
		 * items sensitivity
		 */
		base_window_signal_connect(
				window,
				G_OBJECT( window ),
				MAIN_SIGNAL_CONTEXT_MENU,
				G_CALLBACK( on_open_context_menu ));

		base_window_signal_connect(
				window,
				G_OBJECT( window ),
				TREE_SIGNAL_COUNT_CHANGED,
				G_CALLBACK( on_tree_view_count_changed ));

		base_window_signal_connect(
				window,
				G_OBJECT( window ),
				TREE_SIGNAL_FOCUS_IN,
				G_CALLBACK( on_tree_view_focus_in ));

		base_window_signal_connect(
				window,
				G_OBJECT( window ),
				TREE_SIGNAL_FOCUS_OUT,
				G_CALLBACK( on_tree_view_focus_out ));

		base_window_signal_connect(
				window,
				G_OBJECT( window ),
				TREE_SIGNAL_MODIFIED_STATUS_CHANGED,
				G_CALLBACK( on_tree_view_modified_status_changed ));

		base_window_signal_connect(
				window,
				G_OBJECT( window ),
				MAIN_SIGNAL_SELECTION_CHANGED,
				G_CALLBACK( on_tree_view_selection_changed ));

		bar->private->update_sensitivities_handler_id =
				base_window_signal_connect(
						window,
						G_OBJECT( bar ),
						MENUBAR_SIGNAL_UPDATE_SENSITIVITIES,
						G_CALLBACK( on_update_sensitivities ));

		cact_menubar_file_initialize( bar );

		/* restore the notebook tabs position from preferences */
		tabs_pos = na_iprefs_get_tabs_pos( NULL );
		switch( tabs_pos ){
			case GTK_POS_LEFT:   g_simple_action_set_state( G_SIMPLE_ACTION( bar->private->tabs_actions[ 0 ]), g_variant_new_boolean( TRUE )); break;
			case GTK_POS_RIGHT:  g_simple_action_set_state( G_SIMPLE_ACTION( bar->private->tabs_actions[ 1 ]), g_variant_new_boolean( TRUE )); break;
			case GTK_POS_TOP:    g_simple_action_set_state( G_SIMPLE_ACTION( bar->private->tabs_actions[ 2 ]), g_variant_new_boolean( TRUE )); break;
			case GTK_POS_BOTTOM: g_simple_action_set_state( G_SIMPLE_ACTION( bar->private->tabs_actions[ 3 ]), g_variant_new_boolean( TRUE )); break;
		}
	}
}

/*
 * Keep the "context menu open" flag in sync with the context popover, so
 * that items like Copy are also available from the context menu.
 */
static void
on_context_popover_visible( GObject *popover, GParamSpec *pspec, BaseWindow *window )
{
	static const gchar *thisfn = "cact_menubar_on_context_popover_visible";

	BAR_WINDOW_VOID( window );

	bar = CACT_MENUBAR( g_object_get_data( G_OBJECT( window ), WINDOW_DATA_MENUBAR ));

	if( !bar->private->dispose_has_run ){
		bar->private->context_menu_open = gtk_widget_get_visible( GTK_WIDGET( popover ));
		g_signal_emit_by_name( bar, MENUBAR_SIGNAL_UPDATE_SENSITIVITIES );
	}
}

/*
 * Opens the TreeContext popup menu (the only context menu used by the
 * application), anchored to the toplevel window.
 */
static void
on_open_context_menu( BaseWindow *window, GdkEvent *event, const gchar *popup, gpointer user_data )
{
	static const gchar *thisfn = "cact_menubar_on_open_context_menu";
	GtkWindow *toplevel;

	BAR_WINDOW_VOID( window );

	g_debug( "%s: popup=%s", thisfn, popup ? popup : "(null)" );

	if( bar->private->context_popover ){
		toplevel = base_window_get_gtk_toplevel( window );
		gtk_widget_set_parent( GTK_WIDGET( bar->private->context_popover ), GTK_WIDGET( toplevel ) );
		gtk_popover_popup( bar->private->context_popover );
	}
}

/*
 * when the tree view is refilled, update our internal counters so
 * that we are knowing if we have some exportables
 */
static void
on_tree_view_count_changed( BaseWindow *window, gboolean reset, gint menus, gint actions, gint profiles )
{
	static const gchar *thisfn = "cact_menubar_on_tree_view_count_changed";
	gchar *status;

	BAR_WINDOW_VOID( window );

	g_debug( "%s: window=%p, reset=%s, menus=%d, actions=%d, profiles=%d",
			thisfn, ( void * ) window, reset ? "True":"False", menus, actions, profiles );

	if( reset ){
		bar->private->count_menus = menus;
		bar->private->count_actions = actions;
		bar->private->count_profiles = profiles;

	} else {
		bar->private->count_menus += menus;
		bar->private->count_actions += actions;
		bar->private->count_profiles += profiles;
	}

	bar->private->have_exportables = ( bar->private->count_menus + bar->private->count_actions > 0 );

	/* Translators: note the space at the beginning of the sentence */
	status = g_strdup_printf(
			_( " %d menu(s), %d action(s), %d profile(s) are currently loaded" ),
			bar->private->count_menus, bar->private->count_actions, bar->private->count_profiles );
	cact_main_statusbar_display_status( CACT_MAIN_WINDOW( window ), MENUBAR_PROP_MAIN_STATUS_CONTEXT, status );
	g_free( status );

	g_signal_emit_by_name( bar, MENUBAR_SIGNAL_UPDATE_SENSITIVITIES );
}

static void
on_tree_view_focus_in( BaseWindow *window, gpointer user_data )
{
	BAR_WINDOW_VOID( window );

	g_debug( "cact_menubar_on_tree_view_focus_in" );

	bar->private->treeview_has_focus = TRUE;
	g_signal_emit_by_name( bar, MENUBAR_SIGNAL_UPDATE_SENSITIVITIES );
}

static void
on_tree_view_focus_out( BaseWindow *window, gpointer user_data )
{
	BAR_WINDOW_VOID( window );

	g_debug( "cact_menubar_on_tree_view_focus_out" );

	bar->private->treeview_has_focus = FALSE;
	g_signal_emit_by_name( bar, MENUBAR_SIGNAL_UPDATE_SENSITIVITIES );
}

/*
 * the count of modified NAObjectItem has changed
 */
static void
on_tree_view_modified_status_changed( BaseWindow *window, gboolean is_modified, gpointer user_data )
{
	static const gchar *thisfn = "cact_menubar_on_tree_view_modified_status_changed";

	g_debug( "%s: window=%p, is_modified=%s, user_data=%p",
			thisfn, ( void * ) window, is_modified ? "True":"False", ( void * ) user_data );

	BAR_WINDOW_VOID( window );

	if( !bar->private->dispose_has_run ){

		bar->private->is_tree_modified = is_modified;
		g_signal_emit_by_name( bar, MENUBAR_SIGNAL_UPDATE_SENSITIVITIES );
	}
}

/*
 * when the selection changes in the tree view, see what is selected
 *
 * It happens that this function is triggered after all tabs have already
 * dealt with the MAIN_SIGNAL_SELECTION_CHANGED signal
 *
 * We are trying to precompute here all indicators which are needed to
 * make actions sensitive. As a multiple selection may have multiple
 * sort of indicators, we assure here that at least one item will be a
 * valid candidate to the target action, the action taking care itself
 * of applying to valid candidates, and rejecting the others.
 */
static void
on_tree_view_selection_changed( BaseWindow *window, GList *selected, gpointer user_data )
{
	static const gchar *thisfn = "cact_menubar_on_tree_view_selection_changed";
	NAObject *first;
	NAObject *selected_action;
	NAObject *row, *parent;
	GList *is;

	BAR_WINDOW_VOID( window );

	g_debug( "%s: selected_items=%p (count=%d)", thisfn, ( void * ) selected, g_list_length( selected ));

	/* count the items
	 */
	bar->private->count_selected = g_list_length( selected );

	if( selected ){
		na_object_item_count_items( selected, &bar->private->selected_menus, &bar->private->selected_actions, &bar->private->selected_profiles, FALSE );
		g_debug( "%s: selected_menus=%d, selected_actions=%d, selected_profiles=%d",
				thisfn,
				bar->private->selected_menus, bar->private->selected_actions, bar->private->selected_profiles );
	}

	/* take a ref of the list of selected items
	 */
	if( bar->private->selected_items ){
		g_list_free( bar->private->selected_items );
	}
	bar->private->selected_items = g_list_copy( selected );

	/* check if the parent of the first selected item is writable
	 * (File: New menu/New action)
	 * (Edit: Paste menu or action)
	 */
	first = NULL;
	if( selected ){
		first = ( NAObject *) selected->data;
		if( NA_IS_OBJECT_PROFILE( first )){
			first = NA_OBJECT( na_object_get_parent( first ));
		}
		first = ( NAObject * ) na_object_get_parent( first );
	}
	if( first ){
		bar->private->is_parent_writable = na_object_is_finally_writable( first, NULL );
		g_debug( "%s: parent of first selected is not null: is_parent_writable=%s",
				thisfn, bar->private->is_parent_writable ? "True":"False" );
	} else {
		bar->private->is_parent_writable = bar->private->is_level_zero_writable;
		g_debug( "%s: first selected is at level zero: is_level_zero_writable=%s",
				thisfn, bar->private->is_level_zero_writable ? "True":"False" );
	}

	/* check is only an action is selected, or only profile(s) of a same action
	 * (File: New profile)
	 * (Edit: Paste a profile)
	 */
	bar->private->enable_new_profile = TRUE;
	selected_action = NULL;
	for( is = selected ; is ; is = is->next ){

		if( NA_IS_OBJECT_MENU( is->data )){
			bar->private->enable_new_profile = FALSE;
			break;

		} else if( NA_IS_OBJECT_ACTION( is->data )){
			if( !selected_action ){
				selected_action = NA_OBJECT( is->data );
			} else {
				bar->private->enable_new_profile = FALSE;
				break;
			}

		} else if( NA_IS_OBJECT_PROFILE( is->data )){
			first = NA_OBJECT( na_object_get_parent( is->data ));
			if( !selected_action ){
				selected_action = first;
			} else if( selected_action != first ){
				bar->private->enable_new_profile = FALSE;
				break;
			}
		}
	}
	if( selected_action ){
		bar->private->is_action_writable = na_object_is_finally_writable( selected_action, NULL );
	} else {
		bar->private->enable_new_profile = FALSE;
	}

	/* check that selection is not empty and that each selected item is writable
	 * and that all parents are writable
	 * if some selection is at level zero, then it must be writable
	 * (Edit: Cut/Delete)
	 */
	if( selected ){
		bar->private->are_parents_writable = TRUE;
		bar->private->are_items_writable = TRUE;
		for( is = selected ; is ; is = is->next ){
			row = ( NAObject * ) is->data;
			if( NA_IS_OBJECT_PROFILE( row )){
				row = NA_OBJECT( na_object_get_parent( row ));
			}
			gchar *label = na_object_get_label( row );
			gboolean writable = na_object_is_finally_writable( row, NULL );
			g_debug( "%s: label=%s, writable=%s", thisfn, label, writable ? "True":"False" );
			g_free( label );
			bar->private->are_items_writable &= writable;
			parent = ( NAObject * ) na_object_get_parent( row );
			if( parent ){
				bar->private->are_parents_writable &= na_object_is_finally_writable( parent, NULL );
			} else {
				bar->private->are_parents_writable &= bar->private->is_level_zero_writable;
			}
		}
	}

	g_signal_emit_by_name( bar, MENUBAR_SIGNAL_UPDATE_SENSITIVITIES );
}

static void
on_update_sensitivities( CactMenubar *bar, BaseWindow *window )
{
	static const gchar *thisfn = "cact_menubar_on_update_sensitivities";

	g_debug( "%s: bar=%p, window=%p", thisfn, ( void * ) bar, ( void * ) window );

	cact_menubar_file_on_update_sensitivities( bar );
	cact_menubar_edit_on_update_sensitivities( bar );
	cact_menubar_view_on_update_sensitivities( bar );
	cact_menubar_tools_on_update_sensitivities( bar );
	cact_menubar_maintainer_on_update_sensitivities( bar );
	cact_menubar_help_on_update_sensitivities( bar );
}

/**
 * cact_menubar_enable_item:
 * @bar: this #CactMenubar instance.
 * @name: the name of the item in a menu.
 * @enabled: whether this item should be enabled or not.
 *
 * Enable/disable an item in an menu. The @name is the action name without
 * the "win." namespace prefix, as used by the action group.
 */
void
cact_menubar_enable_item( const CactMenubar *bar, const gchar *name, gboolean enabled )
{
	GAction *action;

	if( !bar->private->dispose_has_run ){

		action = g_action_map_lookup_action( G_ACTION_MAP( bar->private->action_group ), name );
		if( action ){
			g_simple_action_set_enabled( G_SIMPLE_ACTION( action ), enabled );
		}
	}
}

/**
 * cact_menubar_save_items:
 * @window: the #BaseWindow
 */
void
cact_menubar_save_items( BaseWindow *window )
{
	cact_menubar_file_save_items( window );
}