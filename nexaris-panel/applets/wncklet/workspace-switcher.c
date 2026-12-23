/* -*- Mode: C; tab-width: 8; indent-tabs-mode: nil; c-basic-offset: 8 -*- */
/*
 * libwnck based pager applet.
 * (C) 2001 Alexander Larsson
 * (C) 2001 Red Hat, Inc
 *
 * Authors: Alexander Larsson
 *
 */

#ifdef HAVE_CONFIG_H
	#include <config.h>
#endif

#include <string.h>

#include <nexaris-panel-applet.h>
#include <nexaris-panel-applet-gsettings.h>

#include <stdlib.h>

#include <glib/gi18n.h>
#include <gtk/gtk.h>
#include <gio/gio.h>

#ifdef HAVE_X11
#include <gdk/x11/gdkx.h>
#define WNCK_I_KNOW_THIS_IS_UNSTABLE
#include <libwnck/libwnck.h>
#endif /* HAVE_X11 */

#ifdef WNCKLET_HAVE_WAYLAND
#ifdef HAVE_GTK4
#include <gdk/wayland/gdkwayland.h>
#else
#include <gdk/gdkwayland.h>
#endif
#include "wayland-workspace.h"
#endif /* WNCKLET_HAVE_WAYLAND */

#include <libnexaris-desktop/nexaris-gsettings.h>

#include "workspace-switcher.h"

#include "wncklet.h"

/* even 16 is pretty darn dubious. */
#define MAX_REASONABLE_ROWS 16
#define DEFAULT_ROWS 1

#define WORKSPACE_SWITCHER_SCHEMA "org.nexaris.panel.applet.workspace-switcher"

#define NEVER_SENSITIVE "never_sensitive"
#define MARCO_GENERAL_SCHEMA "org.nexaris.Marco.general"
#define NUM_WORKSPACES "num-workspaces"
#define MARCO_WORKSPACES_SCHEMA "org.nexaris.Marco.workspace-names"
#define WORKSPACE_NAME "name-1"

#define WORKSPACE_SWITCHER_ICON "nexaris-panel-workspace-switcher"

/* Container for the WnckPager to work around the sizing issues we have in the
 * panel.  See
 * https://github.com/nexaris-desktop/nexaris-panel/issues/1230#issuecomment-1046235088 */

typedef struct _PagerContainer PagerContainer;
typedef GtkWidgetClass PagerContainerClass;

static GType pager_container_get_type (void);

#define PAGER_CONTAINER_TYPE (pager_container_get_type ())
#define PAGER_CONTAINER(obj) (G_TYPE_CHECK_INSTANCE_CAST ((obj), PAGER_CONTAINER_TYPE, PagerContainer))

struct _PagerContainer
{
	GtkWidget       parent_instance;
	GtkOrientation  orientation;
	int             size;
};

G_DEFINE_TYPE (PagerContainer, pager_container, GTK_TYPE_WIDGET)

static gboolean
queue_resize_tick_cb (GtkWidget      *widget,
                      GdkFrameClock *clock,
                      gpointer       user_data)
{
	(void) clock;
	(void) user_data;
	gtk_widget_queue_resize (widget);
	return G_SOURCE_REMOVE;
}

static GtkWidget *
pager_container_get_child (PagerContainer *self)
{
	return gtk_widget_get_first_child (GTK_WIDGET (self));
}

static void
pager_container_measure (GtkWidget      *widget,
                         GtkOrientation  orientation,
                         int             for_size,
                         int            *minimum,
                         int            *natural,
                         int            *minimum_baseline,
                         int            *natural_baseline)
{
	PagerContainer *self = PAGER_CONTAINER (widget);
	GtkWidget *child = pager_container_get_child (self);

	*minimum = *natural = 0;
	*minimum_baseline = *natural_baseline = -1;

	if (child == NULL)
		return;

	/* When measuring along the panel-thickness axis the size is fixed
	 * by the panel; otherwise measure the pager for the given size. */
	if (self->orientation == GTK_ORIENTATION_VERTICAL)
	{
		if (orientation == GTK_ORIENTATION_HORIZONTAL)
		{
			*minimum = *natural = self->size;
			return;
		}
		for_size = self->size;
	}
	else
	{
		if (orientation == GTK_ORIENTATION_VERTICAL)
		{
			*minimum = *natural = self->size;
			return;
		}
		for_size = self->size;
	}

	/* Measure the pager along the same axis that was requested; the
	 * panel-thickness axis already returned early above.  for_size is
	 * the thickness the pager will actually get. */
	{
		int child_min_baseline = -1;
		int child_nat_baseline = -1;

		gtk_widget_measure (child, orientation, for_size,
		                    minimum, natural,
		                    &child_min_baseline, &child_nat_baseline);

		/* Baselines are only meaningful for horizontal measures. */
		if (orientation == GTK_ORIENTATION_HORIZONTAL)
		{
			*minimum_baseline = child_min_baseline;
			*natural_baseline = child_nat_baseline;
		}
	}
}

static void
pager_container_size_allocate (GtkWidget *widget,
                               int        width,
                               int        height,
                               int        baseline)
{
	PagerContainer *self = PAGER_CONTAINER (widget);
	GtkWidget *child = pager_container_get_child (self);
	int size;

	size = (self->orientation == GTK_ORIENTATION_VERTICAL) ? width : height;
	size = MAX (size, 1);

	if (self->size != size)
	{
		self->size = size;
		/* tick callback (not g_idle_add) so the widget cannot be
		 * destroyed before the resize is queued */
		gtk_widget_add_tick_callback (GTK_WIDGET (self),
		                              queue_resize_tick_cb, NULL, NULL);
	}

	GTK_WIDGET_CLASS (pager_container_parent_class)->size_allocate (widget,
	                                                                width,
	                                                                height,
	                                                                baseline);

	if (child != NULL)
		gtk_widget_allocate (child, width, height, -1, NULL);
}

static void
pager_container_snapshot (GtkWidget   *widget,
                          GtkSnapshot *snapshot)
{
	PagerContainer *self = PAGER_CONTAINER (widget);
	GtkWidget *child = pager_container_get_child (self);

	if (child != NULL)
		gtk_widget_snapshot_child (widget, child, snapshot);
}

static void
pager_container_class_init (PagerContainerClass *self_class)
{
	GtkWidgetClass *widget_class;

	widget_class = GTK_WIDGET_CLASS (self_class);

	widget_class->measure = pager_container_measure;
	widget_class->size_allocate = pager_container_size_allocate;
	widget_class->snapshot = pager_container_snapshot;
}

static void
pager_container_init (PagerContainer *self)
{
}

static GtkWidget *
pager_container_new (GtkWidget     *child,
                     GtkOrientation orientation)
{
	PagerContainer *self;

	self = g_object_new (PAGER_CONTAINER_TYPE, NULL);
	if (child != NULL)
		gtk_widget_set_parent (child, GTK_WIDGET (self));

	self->orientation = orientation;

	return GTK_WIDGET (self);
}

static void
pager_container_set_orientation (PagerContainer *self,
                                 GtkOrientation  orientation)
{
	if (self->orientation == orientation)
		return;

	self->orientation = orientation;

	gtk_widget_queue_resize (GTK_WIDGET (self));
}

/* Pager applet itself */

typedef enum {
	PAGER_WM_MARCO,
	PAGER_WM_METACITY,
	PAGER_WM_COMPIZ,
	PAGER_WM_I3,
	PAGER_WM_XMONAD,
	PAGER_WM_UNKNOWN
} PagerWM;

typedef struct {
	GtkWidget* applet;

	GtkWidget* pager_container;
	GtkWidget* pager;

#ifdef HAVE_X11
	WnckHandle* wnck_handle;
	WnckScreen* screen;
#endif
#ifdef WNCKLET_HAVE_WAYLAND
	gboolean is_wayland;
#endif
	PagerWM wm;

	/* Properties: */
	GtkWidget* properties_dialog;
	GtkWidget* workspaces_frame;
	GtkWidget* workspace_names_label;
	GtkWidget* workspace_names_scroll;
	GtkWidget* display_workspaces_toggle;
	GtkWidget* wrap_workspaces_toggle;
	GtkWidget* all_workspaces_radio;
	GtkWidget* current_only_radio;
	GtkWidget* num_rows_spin;	       /* for vertical layout this is cols */
	GtkWidget* label_row_col;
	GtkWidget* num_workspaces_spin;
	GtkWidget* workspaces_tree;
	GtkStringList* workspaces_store;

	GtkOrientation orientation;
	int n_rows;				/* for vertical layout this is cols */
	gboolean display_names;			/* if to display names or content */
	gboolean display_all;
	gboolean wrap_workspaces;

	GSettings* settings;
} PagerData;

static void display_properties_help(GtkWidget* widget, PagerData* pager);
static void display_properties_dialog(GSimpleAction* action, GVariant* param, PagerData* pager);
static void display_help_dialog(GSimpleAction* action, GVariant* param, PagerData* pager);
static void display_about_dialog(GSimpleAction* action, GVariant* param, PagerData* pager);
static void destroy_pager(GtkWidget* widget, PagerData* pager);

#ifdef HAVE_X11
static void pager_update_wnck(PagerData* pager, WnckPager* wnck_pager)
{
	WnckPagerDisplayMode display_mode = WNCK_PAGER_DISPLAY_CONTENT;

	if (pager->display_names && (
		pager->wm == PAGER_WM_MARCO ||
		pager->wm == PAGER_WM_METACITY ||
		pager->wm == PAGER_WM_I3 ||
		pager->wm == PAGER_WM_XMONAD))
	{
		display_mode = WNCK_PAGER_DISPLAY_NAME;
	}

	wnck_pager_set_orientation(wnck_pager, pager->orientation);
	wnck_pager_set_n_rows(wnck_pager, pager->n_rows);
	wnck_pager_set_show_all(wnck_pager, pager->display_all);
	wnck_pager_set_display_mode(wnck_pager, display_mode);
	wnck_pager_set_wrap_on_scroll(wnck_pager, pager->wrap_workspaces);
}
#endif /* HAVE_X11 */

static void pager_update(PagerData* pager)
{
#ifdef HAVE_X11
	if (WNCK_IS_PAGER(pager->pager))
	{
		pager_update_wnck(pager, WNCK_PAGER(pager->pager));
	}
#endif /* HAVE_X11 */

#ifdef WNCKLET_HAVE_WAYLAND
	if (pager->is_wayland)
	{
		wayland_workspace_set_orientation(pager->pager, pager->orientation);
		wayland_workspace_set_rows(pager->pager, pager->n_rows);
		wayland_workspace_set_show_all(pager->pager, pager->display_all);
		wayland_workspace_set_show_names(pager->pager, pager->display_names);
	}
#endif /* WNCKLET_HAVE_WAYLAND */
}

static void update_properties_for_wm(PagerData* pager)
{
	switch (pager->wm)
	{
		case PAGER_WM_MARCO:
			if (pager->workspaces_frame)
				gtk_widget_set_visible (pager->workspaces_frame, TRUE);
			if (pager->workspace_names_label)
				gtk_widget_set_visible (pager->workspace_names_label, TRUE);
			if (pager->workspace_names_scroll)
				gtk_widget_set_visible (pager->workspace_names_scroll, TRUE);
			if (pager->display_workspaces_toggle)
				gtk_widget_set_visible (pager->display_workspaces_toggle, TRUE);
			break;
		case PAGER_WM_METACITY:
			if (pager->workspaces_frame)
				gtk_widget_set_visible (pager->workspaces_frame, TRUE);
			if (pager->workspace_names_label)
				gtk_widget_set_visible (pager->workspace_names_label, TRUE);
			if (pager->workspace_names_scroll)
				gtk_widget_set_visible (pager->workspace_names_scroll, TRUE);
			if (pager->display_workspaces_toggle)
				gtk_widget_set_visible (pager->display_workspaces_toggle, TRUE);
			break;
		case PAGER_WM_I3:
			if (pager->workspaces_frame)
				gtk_widget_set_visible (pager->workspaces_frame, TRUE);
			if (pager->num_workspaces_spin)
				gtk_widget_set_sensitive(pager->num_workspaces_spin, FALSE);
			if (pager->workspace_names_label)
				gtk_widget_set_visible (pager->workspace_names_label, FALSE);
			if (pager->workspace_names_scroll)
				gtk_widget_set_visible (pager->workspace_names_scroll, FALSE);
			if (pager->display_workspaces_toggle)
				gtk_widget_set_visible (pager->display_workspaces_toggle, TRUE);
			break;
		case PAGER_WM_XMONAD:
			if (pager->workspaces_frame)
				gtk_widget_set_visible (pager->workspaces_frame, TRUE);
			if (pager->num_workspaces_spin)
				gtk_widget_set_sensitive(pager->num_workspaces_spin, FALSE);
			if (pager->workspace_names_label)
				gtk_widget_set_visible (pager->workspace_names_label, FALSE);
			if (pager->workspace_names_scroll)
				gtk_widget_set_visible (pager->workspace_names_scroll, FALSE);
			if (pager->display_workspaces_toggle)
				gtk_widget_set_visible (pager->display_workspaces_toggle, TRUE);
			break;
		case PAGER_WM_COMPIZ:
			if (pager->workspaces_frame)
				gtk_widget_set_visible (pager->workspaces_frame, TRUE);
			if (pager->workspace_names_label)
				gtk_widget_set_visible (pager->workspace_names_label, FALSE);
			if (pager->workspace_names_scroll)
				gtk_widget_set_visible (pager->workspace_names_scroll, FALSE);
			if (pager->display_workspaces_toggle)
				gtk_widget_set_visible (pager->display_workspaces_toggle, FALSE);
			break;
		case PAGER_WM_UNKNOWN:
			if (pager->workspaces_frame)
				gtk_widget_set_visible (pager->workspaces_frame, FALSE);
			break;
		default:
			g_assert_not_reached();
	}

	if (pager->properties_dialog)
	        gtk_window_present (GTK_WINDOW (pager->properties_dialog));
}

#ifdef HAVE_X11
static void window_manager_changed(WnckScreen* screen, PagerData* pager)
{
	const char *wm_name = NULL;

	if (pager->screen)
	{
		wm_name = wnck_screen_get_window_manager_name (pager->screen);
	}

	if (!wm_name)
		pager->wm = PAGER_WM_UNKNOWN;
	else if (strcmp(wm_name, "Metacity (Marco)") == 0)
		pager->wm = PAGER_WM_MARCO;
	else if (strcmp(wm_name, "Metacity") == 0)
		pager->wm = PAGER_WM_METACITY;
	else if (strcmp(wm_name, "i3") == 0)
		pager->wm = PAGER_WM_I3;
	else if (strcmp(wm_name, "xmonad") == 0)
		pager->wm = PAGER_WM_XMONAD;
	else if (strcmp(wm_name, "Compiz") == 0)
		pager->wm = PAGER_WM_COMPIZ;
	else
		pager->wm = PAGER_WM_UNKNOWN;

	update_properties_for_wm(pager);
	pager_update(pager);
}
#endif /* HAVE_X11 */

static void applet_realized(NexarisPanelApplet* applet, PagerData* pager)
{
#ifdef HAVE_X11
	if (GDK_IS_X11_DISPLAY (gdk_display_get_default ()))
	{
		pager->screen = wncklet_get_screen(pager->wnck_handle, GTK_WIDGET(applet));
		wncklet_connect_while_alive(pager->screen, "window_manager_changed", G_CALLBACK(window_manager_changed), pager, pager->applet);
		window_manager_changed(pager->screen, pager);
		return;
	}
#endif /* HAVE_X11 */

#ifdef WNCKLET_HAVE_WAYLAND
	if (pager->is_wayland)
	{
		pager_update(pager);
	}
#endif /* WNCKLET_HAVE_WAYLAND */
}

static void applet_unrealized(NexarisPanelApplet* applet, PagerData* pager)
{
#ifdef HAVE_X11
	pager->screen = NULL;
#endif /* HAVE_X11 */
	pager->wm = PAGER_WM_UNKNOWN;
}

static void applet_change_orient(NexarisPanelApplet* applet, NexarisPanelAppletOrient orient, PagerData* pager)
{
	GtkOrientation new_orient;

	switch (orient)
	{
		case Nexaris_PANEL_APPLET_ORIENT_LEFT:
		case Nexaris_PANEL_APPLET_ORIENT_RIGHT:
			new_orient = GTK_ORIENTATION_VERTICAL;
			break;
		case Nexaris_PANEL_APPLET_ORIENT_UP:
		case Nexaris_PANEL_APPLET_ORIENT_DOWN:
		default:
			new_orient = GTK_ORIENTATION_HORIZONTAL;
			break;
	}

	if (new_orient == pager->orientation)
		return;

	pager->orientation = new_orient;
	pager_update(pager);

	pager_container_set_orientation(PAGER_CONTAINER(pager->pager_container), pager->orientation);

	if (pager->label_row_col)
		gtk_label_set_text(GTK_LABEL(pager->label_row_col), pager->orientation == GTK_ORIENTATION_HORIZONTAL ? _("rows") : _("columns"));
}

static void applet_change_background(NexarisPanelApplet* applet, NexarisPanelAppletBackgroundType type, GdkRGBA* color, cairo_pattern_t *pattern, PagerData* pager)
{
#ifdef HAVE_X11
	if (WNCK_IS_PAGER(pager->pager))
	{
		wnck_pager_set_shadow_type (WNCK_PAGER (pager->pager),
		        type == PANEL_NO_BACKGROUND ? 0 : 1 /* GTK_SHADOW_IN */);
	}
#endif /* HAVE_X11 */
}




static void num_rows_changed(GSettings* settings, gchar* key, PagerData* pager)
{
	int n_rows;
	int ws_count = MAX_REASONABLE_ROWS;

#ifdef HAVE_X11
	if (pager->screen)
		ws_count = wnck_screen_get_workspace_count (pager->screen);
#endif /* HAVE_X11 */

#ifdef WNCKLET_HAVE_WAYLAND
	if (pager->is_wayland)
		ws_count = wayland_workspace_get_count (pager->pager);
#endif /* WNCKLET_HAVE_WAYLAND */

	n_rows = CLAMP (g_settings_get_int (settings, key),
	                1,
	                MIN (ws_count,
	                     MAX_REASONABLE_ROWS));

	pager->n_rows = n_rows;
	pager_update(pager);

	if (pager->num_rows_spin && gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(pager->num_rows_spin)) != n_rows)
		gtk_spin_button_set_value(GTK_SPIN_BUTTON(pager->num_rows_spin), pager->n_rows);
}

static void display_workspace_names_changed(GSettings* settings, gchar* key, PagerData* pager)
{
	gboolean value = FALSE; /* Default value */

	value = g_settings_get_boolean (settings, key);

	pager->display_names = g_settings_get_boolean (settings, key);

	pager_update(pager);

	if (pager->display_workspaces_toggle && gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(pager->display_workspaces_toggle)) != value)
	{
		gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pager->display_workspaces_toggle), value);
	}
}

static void all_workspaces_changed(GSettings* settings, gchar* key, PagerData* pager)
{
	gboolean value = g_settings_get_boolean (settings, key);

	pager->display_all = value;
	pager_update(pager);

	if (pager->all_workspaces_radio)
	{
		if (gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(pager->all_workspaces_radio)) != value)
		{
			if (value)
			{
				gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pager->all_workspaces_radio), TRUE);
			}
			else
			{
				gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pager->current_only_radio), TRUE);
			}
		}

		if (!g_object_get_data(G_OBJECT(pager->num_rows_spin), NEVER_SENSITIVE))
			gtk_widget_set_sensitive(pager->num_rows_spin, value);
	}
}

static void wrap_workspaces_changed(GSettings* settings, gchar* key, PagerData* pager)
{
	gboolean value = FALSE; /* Default value */

	value = g_settings_get_boolean (settings, key);

	pager->wrap_workspaces = value;

	if (pager->wrap_workspaces_toggle && gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(pager->wrap_workspaces_toggle)) != value)
	{
		gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pager->wrap_workspaces_toggle), value);
	}
}

static void setup_gsettings(PagerData* pager)
{
	pager->settings = nexaris_panel_applet_settings_new (Nexaris_PANEL_APPLET (pager->applet), WORKSPACE_SWITCHER_SCHEMA);

	g_signal_connect (pager->settings,
					  "changed::num-rows",
					  G_CALLBACK (num_rows_changed),
					  pager);
	g_signal_connect (pager->settings,
					  "changed::display-workspace-names",
					  G_CALLBACK (display_workspace_names_changed),
					  pager);
	g_signal_connect (pager->settings,
					  "changed::display-all-workspaces",
					  G_CALLBACK (all_workspaces_changed),
					  pager);
	g_signal_connect (pager->settings,
					  "changed::wrap-workspaces",
					  G_CALLBACK (wrap_workspaces_changed),
					  pager);

}

gboolean workspace_switcher_applet_fill(NexarisPanelApplet* applet)
{
	PagerData* pager;
	GSimpleActionGroup *actions;
	GSimpleAction *action;
	GMenu *menu;

	pager = g_new0(PagerData, 1);

	pager->applet = GTK_WIDGET(applet);

	nexaris_panel_applet_set_flags(Nexaris_PANEL_APPLET(pager->applet), Nexaris_PANEL_APPLET_EXPAND_MINOR);

	setup_gsettings(pager);

	pager->n_rows = g_settings_get_int(pager->settings, "num-rows");

	pager->n_rows = CLAMP(pager->n_rows, 1, MAX_REASONABLE_ROWS);

	pager->display_names = g_settings_get_boolean(pager->settings, "display-workspace-names");

	pager->wrap_workspaces = g_settings_get_boolean(pager->settings, "wrap-workspaces");

	pager->display_all = g_settings_get_boolean(pager->settings, "display-all-workspaces");

	switch (nexaris_panel_applet_get_orient(applet))
	{
		case Nexaris_PANEL_APPLET_ORIENT_LEFT:
		case Nexaris_PANEL_APPLET_ORIENT_RIGHT:
			pager->orientation = GTK_ORIENTATION_VERTICAL;
			break;
		case Nexaris_PANEL_APPLET_ORIENT_UP:
		case Nexaris_PANEL_APPLET_ORIENT_DOWN:
		default:
			pager->orientation = GTK_ORIENTATION_HORIZONTAL;
			break;
	}

#ifdef HAVE_X11
	if (GDK_IS_X11_DISPLAY (gdk_display_get_default ()))
	{
		pager->wnck_handle = wnck_handle_new(WNCK_CLIENT_TYPE_PAGER);
		pager->pager = wnck_pager_new_with_handle(pager->wnck_handle);
		wnck_pager_set_shadow_type(WNCK_PAGER(pager->pager), 1 /* GTK_SHADOW_IN */);
	}
	else
#endif /* HAVE_X11 */

#ifdef WNCKLET_HAVE_WAYLAND
	if (GDK_IS_WAYLAND_DISPLAY (gdk_display_get_default ()))
	{
		pager->is_wayland = TRUE;
		pager->pager = wayland_workspace_new();
	}
	else
#endif /* WNCKLET_HAVE_WAYLAND */

	{
		pager->pager = gtk_label_new ("[Pager not supported on this platform]");
	}

	pager->wm = PAGER_WM_UNKNOWN;

	gtk_widget_add_css_class (GTK_WIDGET (applet), "wnck-applet");
	gtk_widget_add_css_class (pager->pager, "wnck-pager");

	g_signal_connect (pager->pager, "destroy",
	                  G_CALLBACK (destroy_pager),
	                  pager);

	pager->pager_container = pager_container_new(pager->pager, pager->orientation);
	gtk_widget_set_parent (pager->pager_container, pager->applet);

	g_signal_connect (pager->applet, "realize",
	                  G_CALLBACK (applet_realized),
	                  pager);
	g_signal_connect (pager->applet, "unrealize",
	                  G_CALLBACK (applet_unrealized),
	                  pager);
	g_signal_connect (pager->applet, "change-orient",
	                  G_CALLBACK (applet_change_orient),
	                  pager);
	g_signal_connect (pager->applet, "change-background",
	                  G_CALLBACK (applet_change_background),
	                  pager);
	actions = g_simple_action_group_new ();

	if (!nexaris_panel_applet_get_locked_down(Nexaris_PANEL_APPLET(pager->applet)))
	{
		action = g_simple_action_new ("preferences", NULL);
		g_signal_connect (action, "activate",
		                  G_CALLBACK (display_properties_dialog), pager);
		g_action_map_add_action (G_ACTION_MAP (actions), G_ACTION (action));
		g_object_unref (action);
	}

	action = g_simple_action_new ("help", NULL);
	g_signal_connect (action, "activate",
	                  G_CALLBACK (display_help_dialog), pager);
	g_action_map_add_action (G_ACTION_MAP (actions), G_ACTION (action));
	g_object_unref (action);

	action = g_simple_action_new ("about", NULL);
	g_signal_connect (action, "activate",
	                  G_CALLBACK (display_about_dialog), pager);
	g_action_map_add_action (G_ACTION_MAP (actions), G_ACTION (action));
	g_object_unref (action);

	gtk_widget_insert_action_group (GTK_WIDGET (pager->applet), "pager", G_ACTION_GROUP (actions));

	menu = g_menu_new ();
	if (g_action_group_has_action (G_ACTION_GROUP (actions), "preferences"))
		g_menu_append (menu, _("_Preferences"), "pager.preferences");
	g_menu_append (menu, _("_Help"), "pager.help");
	g_menu_append (menu, _("_About"), "pager.about");
	nexaris_panel_applet_setup_menu (Nexaris_PANEL_APPLET (pager->applet), G_MENU_MODEL (menu));
	g_object_unref (menu);
	g_object_unref (actions);

	gtk_widget_set_visible (pager->pager, TRUE);
	gtk_widget_set_visible (pager->pager_container, TRUE);
	gtk_widget_set_visible (pager->applet, TRUE);

	return TRUE;
}

static void display_help_dialog(GSimpleAction* action, GVariant* param, PagerData* pager)
{
	wncklet_display_help(pager->applet, "nexaris-user-guide", "overview-workspaces", WORKSPACE_SWITCHER_ICON);
}

static void display_about_dialog(GSimpleAction* action, GVariant* param, PagerData* pager)
{
	static const gchar* authors[] = {
		"Perberos <perberos@gmail.com>",
		"Steve Zesch <stevezesch2@gmail.com>",
		"Stefano Karapetsas <stefano@karapetsas.com>",
		"Alexander Larsson <alla@lysator.liu.se>",
		NULL
	};

	const char* documenters[] = {
		"John Fleck <jfleck@inkstain.net>",
		"Sun GNOME Documentation Team <gdocteam@sun.com>",
		NULL
	};

	GtkWidget *about = g_object_new (GTK_TYPE_ABOUT_DIALOG,
		"program-name", _("Workspace Switcher"),
		"title", _("About Workspace Switcher"),
		"authors", authors,
		"comments", _("The Workspace Switcher shows you a small version of your workspaces that lets you manage your windows."),
		"copyright", _("Copyright \xc2\xa9 2002 Red Hat, Inc.\n"
                               "Copyright \xc2\xa9 2011 Perberos\n"
                               "Copyright \xc2\xa9 2012-2021 Nexaris developers"),
		"documenters", documenters,
		"icon-name", WORKSPACE_SWITCHER_ICON,
		"logo-icon-name", WORKSPACE_SWITCHER_ICON,
		"translator-credits", _("translator-credits"),
		"version", VERSION,
		"website", PACKAGE_URL,
		NULL);

	g_signal_connect_swapped (about, "response",
	                          G_CALLBACK (gtk_window_destroy), about);
	gtk_window_present (GTK_WINDOW (about));
}

static void wrap_workspaces_toggled(GtkToggleButton* button, PagerData* pager)
{
	g_settings_set_boolean(pager->settings, "wrap-workspaces", gtk_toggle_button_get_active(button));
}

static void display_workspace_names_toggled(GtkToggleButton* button, PagerData* pager)
{
	g_settings_set_boolean(pager->settings, "display-workspace-names", gtk_toggle_button_get_active(button));
}

static void all_workspaces_toggled(GtkToggleButton* button, PagerData* pager)
{
	g_settings_set_boolean(pager->settings, "display-all-workspaces", gtk_toggle_button_get_active(button));
}

static void num_rows_value_changed(GtkSpinButton* button, PagerData* pager)
{
	g_settings_set_int(pager->settings, "num-rows", gtk_spin_button_get_value_as_int(button));
}

static const char *get_workspace_name(PagerData* pager, int workspace_index)
{
#ifdef HAVE_X11
	if (pager->screen)
	{
		WnckWorkspace *workspace = wnck_screen_get_workspace(pager->screen, workspace_index);
		return wnck_workspace_get_name(workspace);
	}
#endif /* HAVE_X11 */

#ifdef WNCKLET_HAVE_WAYLAND
	if (pager->is_wayland)
	{
		return wayland_workspace_get_name(pager->pager, workspace_index);
	}
#endif /* WNCKLET_HAVE_WAYLAND */

	/* Fallback */
	return "workspace";
}

static void
workspace_name_commit (GtkWidget *entry, PagerData *pager)
{
#ifdef HAVE_X11
	if (pager->screen)
	{
		int idx = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (entry), "ws-index"));
		const gchar *new_text = gtk_editable_get_text (GTK_EDITABLE (entry));
		WnckWorkspace *workspace = wnck_screen_get_workspace (pager->screen, idx);

		if (workspace != NULL)
		{
			gchar *temp_name = g_strdup (new_text);

			wnck_workspace_change_name (workspace, g_strstrip (temp_name));

			g_free (temp_name);
		}
		else
		{
			g_warning ("Edited name of workspace %d which no longer exists", idx);
		}
	}
#endif
}

static void
workspace_name_focus_leave (GtkEventControllerFocus *controller,
                            PagerData               *pager)
{
	workspace_name_commit (gtk_event_controller_get_widget (
	                               GTK_EVENT_CONTROLLER (controller)), pager);
}

static void
workspaces_item_setup (GtkListItemFactory *factory,
                       GtkListItem        *item,
                       gpointer            user_data)
{
	PagerData *pager = user_data;
	GtkWidget *entry = gtk_entry_new ();
	GtkEventController *focus;

	gtk_widget_set_hexpand (entry, TRUE);
	gtk_list_item_set_child (item, entry);

	g_signal_connect (entry, "activate",
	                  G_CALLBACK (workspace_name_commit), pager);

	focus = gtk_event_controller_focus_new ();
	g_signal_connect (focus, "leave",
	                  G_CALLBACK (workspace_name_focus_leave), pager);
	gtk_widget_add_controller (entry, focus);
}

static void
workspaces_item_bind (GtkListItemFactory *factory,
                      GtkListItem        *item,
                      gpointer            user_data)
{
	const char *name = gtk_list_item_get_item (item);
	GtkWidget  *entry = gtk_list_item_get_child (item);

	gtk_editable_set_text (GTK_EDITABLE (entry), name);
	g_object_set_data (G_OBJECT (entry), "ws-index",
	                   GINT_TO_POINTER (gtk_list_item_get_position (item)));
}

static void
workspaces_list_refresh (PagerData *pager)
{
	GtkStringList     *store;
	GtkSingleSelection *selection;
	int                i, nr_ws = 1;

#ifdef HAVE_X11
	if (pager->screen)
		nr_ws = wnck_screen_get_workspace_count (pager->screen);
#endif /* HAVE_X11 */

#ifdef WNCKLET_HAVE_WAYLAND
	if (pager->is_wayland)
		nr_ws = wayland_workspace_get_count (pager->pager);
#endif /* WNCKLET_HAVE_WAYLAND */

	if (nr_ws == 0)
		nr_ws = 1;

	if (!pager->workspaces_tree)
		return;

	store = gtk_string_list_new (NULL);
	for (i = 0; i < nr_ws; i++)
		gtk_string_list_append (store, get_workspace_name (pager, i));

	selection = gtk_single_selection_new (G_LIST_MODEL (store));
	gtk_list_view_set_model (GTK_LIST_VIEW (pager->workspaces_tree),
	                         GTK_SELECTION_MODEL (selection));
	g_object_unref (selection);

	g_set_object (&pager->workspaces_store, store);
	g_object_unref (store);
}

static void update_workspaces_model(PagerData* pager)
{
	int nr_ws = 1;

#ifdef HAVE_X11
	if (pager->screen)
		nr_ws = wnck_screen_get_workspace_count (pager->screen);
#endif /* HAVE_X11 */

#ifdef WNCKLET_HAVE_WAYLAND
	if (pager->is_wayland)
		nr_ws = wayland_workspace_get_count (pager->pager);
#endif /* WNCKLET_HAVE_WAYLAND */

	if (nr_ws == 0)
		nr_ws = 1;

	if (pager->properties_dialog)
	{
		if (nr_ws != gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(pager->num_workspaces_spin)))
			gtk_spin_button_set_value(GTK_SPIN_BUTTON(pager->num_workspaces_spin), nr_ws);

		workspaces_list_refresh (pager);
	}
}

#ifdef HAVE_X11
static void workspace_renamed(WnckWorkspace* space, PagerData* pager)
{
	g_return_if_fail(WNCK_IS_WORKSPACE(space));

	workspaces_list_refresh (pager);
}

static void workspace_created(WnckScreen* screen, WnckWorkspace* space, PagerData* pager)
{
	g_return_if_fail(WNCK_IS_SCREEN(screen));

	update_workspaces_model(pager);

	wncklet_connect_while_alive(space, "name_changed", G_CALLBACK(workspace_renamed), pager, pager->properties_dialog);
}

static void workspace_destroyed(WnckScreen* screen, WnckWorkspace* space, PagerData* pager)
{
	g_return_if_fail(WNCK_IS_SCREEN(screen));
	update_workspaces_model(pager);
}
#endif /* HAVE_X11 */

static void
on_num_workspaces_value_changed (GtkSpinButton *button,
                                 PagerData     *pager)
{
#ifdef HAVE_X11
	if (pager->screen)
	{
		int workspace_count = gtk_spin_button_get_value_as_int (button);
		wnck_screen_change_workspace_count(pager->screen, workspace_count);
		if (workspace_count < pager->n_rows)
			g_settings_set_int (pager->settings, "num-rows", workspace_count);
	}
#endif /* HAVE_X11 */
}

static void workspaces_tree_focus_leave(GtkEventControllerFocus* controller, PagerData* pager)
{
	GtkWidget *treeview = gtk_event_controller_get_widget (GTK_EVENT_CONTROLLER (controller));

	gtk_selection_model_unselect_all(gtk_list_view_get_model(GTK_LIST_VIEW(treeview)));
}

static void properties_dialog_destroyed(GtkWidget* widget, PagerData* pager)
{
	pager->properties_dialog = NULL;
	pager->workspaces_frame = NULL;
	pager->workspace_names_label = NULL;
	pager->workspace_names_scroll = NULL;
	pager->display_workspaces_toggle = NULL;
	pager->wrap_workspaces_toggle = NULL;
	pager->all_workspaces_radio = NULL;
	pager->current_only_radio = NULL;
	pager->num_rows_spin = NULL;
	pager->label_row_col = NULL;
	pager->num_workspaces_spin = NULL;
	pager->workspaces_tree = NULL;
	pager->workspaces_store = NULL;
}

static gboolean delete_event(GtkWidget* widget, gpointer data)
{
	gtk_window_destroy(GTK_WINDOW(widget));
	return TRUE;
}

static void close_dialog(GtkWidget* button, gpointer data)
{
	PagerData* pager = data;

	gtk_window_destroy(GTK_WINDOW(pager->properties_dialog));
}

#define WID(s) GTK_WIDGET(gtk_builder_get_object(builder, s))

static void
setup_sensitivity(PagerData* pager, GtkBuilder* builder, const char* wid1, const char* wid2, const char* wid3, GSettings* settings, const char* key)
{
	GtkWidget* w;

	if ((settings != NULL) && g_settings_is_writable(settings, key))
	{
		return;
	}

	w = WID(wid1);
	g_assert(w != NULL);
	g_object_set_data(G_OBJECT(w), NEVER_SENSITIVE, GINT_TO_POINTER(1));
	gtk_widget_set_sensitive(w, FALSE);

	if (wid2 != NULL)
	{
		w = WID(wid2);
		g_assert(w != NULL);
		g_object_set_data(G_OBJECT(w), NEVER_SENSITIVE, GINT_TO_POINTER(1));
		gtk_widget_set_sensitive(w, FALSE);
	}

	if (wid3 != NULL)
	{
		w = WID(wid3);
		g_assert(w != NULL);
		g_object_set_data(G_OBJECT(w), NEVER_SENSITIVE, GINT_TO_POINTER(1));
		gtk_widget_set_sensitive(w, FALSE);
	}
}

static void setup_dialog(GtkBuilder* builder, PagerData* pager)
{
	gboolean value;
	GSettings *marco_general_settings = NULL;
	GSettings *marco_workspaces_settings = NULL;

	if (nexaris_gsettings_schema_exists(MARCO_GENERAL_SCHEMA))
		marco_general_settings = g_settings_new (MARCO_GENERAL_SCHEMA);
	if (nexaris_gsettings_schema_exists(MARCO_WORKSPACES_SCHEMA))
		marco_workspaces_settings = g_settings_new (MARCO_WORKSPACES_SCHEMA);

	pager->workspaces_frame = WID("workspaces_frame");
	pager->workspace_names_label = WID("workspace_names_label");
	pager->workspace_names_scroll = WID("workspace_names_scroll");

	pager->display_workspaces_toggle = WID("workspace_name_toggle");
	setup_sensitivity(pager, builder, "workspace_name_toggle", NULL, NULL, pager->settings, "display-workspace-names" /* key */);

	pager->wrap_workspaces_toggle = WID("workspace_wrap_toggle");
	setup_sensitivity(pager, builder, "workspace_wrap_toggle", NULL, NULL, pager->settings, "wrap-workspaces" /* key */);

	pager->all_workspaces_radio = WID("all_workspaces_radio");
	pager->current_only_radio = WID("current_only_radio");
	setup_sensitivity(pager, builder, "all_workspaces_radio", "current_only_radio", "label_row_col", pager->settings, "display-all-workspaces" /* key */);

	pager->num_rows_spin = WID("num_rows_spin");
	pager->label_row_col = WID("label_row_col");
	setup_sensitivity(pager, builder, "num_rows_spin", NULL, NULL, pager->settings, "num-rows" /* key */);

	pager->num_workspaces_spin = WID("num_workspaces_spin");
	setup_sensitivity(pager, builder, "num_workspaces_spin", NULL, NULL, marco_general_settings, NUM_WORKSPACES /* key */);

	pager->workspaces_tree = WID("workspaces_tree_view");
	setup_sensitivity(pager, builder, "workspaces_tree_view", NULL, NULL, marco_workspaces_settings, WORKSPACE_NAME /* key */);

	if (marco_general_settings != NULL)
		g_object_unref (marco_general_settings);
	if (marco_workspaces_settings != NULL)
		g_object_unref (marco_workspaces_settings);

	/* Wrap workspaces: */
	if (pager->wrap_workspaces_toggle)
	{
		/* make sure the toggle button resembles the value of wrap_workspaces */
		gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pager->wrap_workspaces_toggle), pager->wrap_workspaces);
	}

	g_signal_connect (pager->wrap_workspaces_toggle, "toggled",
	                  (GCallback) wrap_workspaces_toggled,
	                  pager);

	/* Display workspace names: */

	g_signal_connect (pager->display_workspaces_toggle, "toggled",
	                  (GCallback) display_workspace_names_toggled,
	                  pager);

	value = pager->display_names;

	gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pager->display_workspaces_toggle), value);

	/* Display all workspaces: */
	g_signal_connect (pager->all_workspaces_radio, "toggled",
	                  (GCallback) all_workspaces_toggled,
	                  pager);

	if (pager->display_all)
	{
		gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pager->all_workspaces_radio), TRUE);

		if (!g_object_get_data(G_OBJECT(pager->num_rows_spin), NEVER_SENSITIVE))
		{
			gtk_widget_set_sensitive(pager->num_rows_spin, TRUE);
		}
	}
	else
	{
		gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pager->current_only_radio), TRUE);
		gtk_widget_set_sensitive(pager->num_rows_spin, FALSE);
	}

	/* Num rows: */
	g_signal_connect (pager->num_rows_spin, "value-changed", G_CALLBACK (num_rows_value_changed), pager);

	gtk_spin_button_set_value(GTK_SPIN_BUTTON(pager->num_rows_spin), pager->n_rows);
	gtk_label_set_text(GTK_LABEL(pager->label_row_col), pager->orientation == GTK_ORIENTATION_HORIZONTAL ? _("rows") : _("columns"));

	g_signal_connect(pager->properties_dialog, "destroy", G_CALLBACK(properties_dialog_destroyed), pager);
	g_signal_connect(pager->properties_dialog, "close-request", G_CALLBACK(delete_event), pager);
	g_signal_connect_swapped(WID("help_button"), "clicked",
	                         G_CALLBACK(display_properties_help), pager);

	g_signal_connect(WID("done_button"), "clicked", (GCallback) close_dialog, pager);

#ifdef HAVE_X11
	if (pager->screen)
	{
		int i, nr_ws;
		gtk_spin_button_set_value(GTK_SPIN_BUTTON(pager->num_workspaces_spin), wnck_screen_get_workspace_count(pager->screen));
		wncklet_connect_while_alive(pager->screen, "workspace_created", G_CALLBACK(workspace_created), pager, pager->properties_dialog);
		wncklet_connect_while_alive(pager->screen, "workspace_destroyed", G_CALLBACK(workspace_destroyed), pager, pager->properties_dialog);

		nr_ws = wnck_screen_get_workspace_count(pager->screen);

		for (i = 0; i < nr_ws; i++)
		{
			wncklet_connect_while_alive(G_OBJECT(wnck_screen_get_workspace(pager->screen, i)), "name_changed", G_CALLBACK(workspace_renamed), pager, pager->properties_dialog);
		}
	}
#endif /* HAVE_X11 */

	g_signal_connect (pager->num_workspaces_spin, "value-changed",
	                  G_CALLBACK (on_num_workspaces_value_changed),
	                  pager);

	{
		GtkEventController *focus = gtk_event_controller_focus_new ();
		g_signal_connect (focus, "leave",
		                  G_CALLBACK (workspaces_tree_focus_leave),
		                  pager);
		gtk_widget_add_controller (pager->workspaces_tree, focus);
	}

	{
		GtkListItemFactory *factory = gtk_signal_list_item_factory_new ();

		g_signal_connect (factory, "setup",
		                  G_CALLBACK (workspaces_item_setup), pager);
		g_signal_connect (factory, "bind",
		                  G_CALLBACK (workspaces_item_bind), pager);
		gtk_list_view_set_factory (GTK_LIST_VIEW (pager->workspaces_tree), factory);
		g_object_unref (factory);
	}

	update_workspaces_model(pager);

	update_properties_for_wm(pager);
}

static void display_properties_help(GtkWidget* widget, PagerData* pager)
{
	wncklet_display_help(widget, "nexaris-user-guide", "overview-workspaces", WORKSPACE_SWITCHER_ICON);
}

static void display_properties_dialog(GSimpleAction* action, GVariant* param, PagerData* pager)
{
	if (pager->properties_dialog == NULL)
	{
		GtkBuilder* builder;

		builder = gtk_builder_new();
		gtk_builder_set_translation_domain(builder, GETTEXT_PACKAGE);
		gtk_builder_add_from_resource (builder, WNCKLET_RESOURCE_PATH "workspace-switcher.ui", NULL);

		pager->properties_dialog = WID("pager_properties_dialog");

		g_object_add_weak_pointer(G_OBJECT(pager->properties_dialog), (gpointer*) &pager->properties_dialog);

		setup_dialog(builder, pager);

		g_object_unref(builder);
	}

	gtk_window_set_icon_name(GTK_WINDOW(pager->properties_dialog), WORKSPACE_SWITCHER_ICON);
	gtk_window_set_display(GTK_WINDOW(pager->properties_dialog), gtk_widget_get_display(pager->applet));
	gtk_window_present(GTK_WINDOW(pager->properties_dialog));
}

static void destroy_pager(GtkWidget* widget, PagerData* pager)
{
	g_signal_handlers_disconnect_by_data (pager->settings, pager);

	g_object_unref (pager->settings);

	if (pager->properties_dialog)
		gtk_window_destroy(GTK_WINDOW(pager->properties_dialog));

#ifdef HAVE_X11
	g_clear_object(&pager->wnck_handle);
#endif

#ifdef WNCKLET_HAVE_WAYLAND
	/* The Wayland pager widget cleanup is handled by the
	 * destroy notify on the outer_box's g_object_set_data */
#endif

	g_free(pager);
}
