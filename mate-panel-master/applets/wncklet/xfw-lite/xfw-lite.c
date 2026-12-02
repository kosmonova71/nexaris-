/*
 * xfw-lite — minimal libxfce4windowing-compatible backend for the
 * wncklet Wayland applets, implemented over
 * wlr-foreign-toplevel-management-unstable-v1 (provided by wayfire)
 * plus a single dummy workspace (wayfire has no workspace protocol).
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */

#include <config.h>

#include <gtk/gtk.h>
#include <gdk/wayland/gdkwayland.h>
#include <gio/gdesktopappinfo.h>
#include <libxfce4windowing/libxfce4windowing.h>

#include "wlr-foreign-toplevel-management-unstable-v1-client-protocol.h"

#include <wayland-util.h>

/* zwlr_foreign_toplevel state bits (see protocol XML) */
#define ZWLR_STATE_MAXIMIZED  1
#define ZWLR_STATE_MINIMIZED  2
#define ZWLR_STATE_ACTIVATED  4
#define ZWLR_STATE_FULLSCREEN 8

/* ------------------------------------------------------------------ */
/* signal ids                                                           */
/* ------------------------------------------------------------------ */

enum {
	SCREEN_WINDOW_OPENED,
	SCREEN_WINDOW_CLOSED,
	SCREEN_ACTIVE_WINDOW_CHANGED,
	N_SCREEN_SIGNALS
};
static guint screen_signals[N_SCREEN_SIGNALS];

enum {
	WINDOW_STATE_CHANGED,
	WINDOW_NAME_CHANGED,
	WINDOW_ICON_CHANGED,
	N_WINDOW_SIGNALS
};
static guint window_signals[N_WINDOW_SIGNALS];

enum {
	APP_ICON_CHANGED,
	N_APP_SIGNALS
};
static guint app_signals[N_APP_SIGNALS];

enum {
	GROUP_ACTIVE_WORKSPACE_CHANGED,
	GROUP_WORKSPACE_ADDED,
	GROUP_WORKSPACE_REMOVED,
	N_GROUP_SIGNALS
};
static guint group_signals[N_GROUP_SIGNALS];

enum {
	MANAGER_GROUP_CREATED,
	MANAGER_GROUP_DESTROYED,
	MANAGER_WORKSPACE_CREATED,
	MANAGER_WORKSPACE_DESTROYED,
	N_MANAGER_SIGNALS
};
static guint manager_signals[N_MANAGER_SIGNALS];

/* forward declarations */
static void xfw_screen_add_window (XfwScreen *screen, XfwWindow *window);
static void xfw_screen_remove_window (XfwScreen *screen, XfwWindow *window);
static void xfw_screen_set_window_app_id (XfwScreen *screen, XfwWindow *window, const char *app_id);
static void xfw_screen_update_active (XfwScreen *screen);
static GdkPixbuf *xfw_gicon_to_pixbuf (GIcon *icon, int size);
static void xfw_window_finalize (GObject *object);
static void xfw_application_finalize (GObject *object);
static void xfw_workspace_finalize (GObject *object);
static void xfw_workspace_group_finalize (GObject *object);
static void xfw_workspace_manager_finalize (GObject *object);
static void xfw_screen_finalize (GObject *object);

/* XfwScreen properties */
enum {
	PROP_SCREEN_SHOW_DESKTOP = 1,
	N_SCREEN_PROPERTIES
};

#define XFW_TYPE_WINDOW (xfw_window_get_type ())
#define XFW_WINDOW(o) (G_TYPE_CHECK_INSTANCE_CAST ((o), XFW_TYPE_WINDOW, XfwWindow))
#define XFW_TYPE_APPLICATION (xfw_application_get_type ())
#define XFW_APPLICATION(o) (G_TYPE_CHECK_INSTANCE_CAST ((o), XFW_TYPE_APPLICATION, XfwApplication))
#define XFW_TYPE_WORKSPACE (xfw_workspace_get_type ())
#define XFW_WORKSPACE(o) (G_TYPE_CHECK_INSTANCE_CAST ((o), XFW_TYPE_WORKSPACE, XfwWorkspace))
#define XFW_TYPE_WORKSPACE_GROUP (xfw_workspace_group_get_type ())
#define XFW_WORKSPACE_GROUP(o) (G_TYPE_CHECK_INSTANCE_CAST ((o), XFW_TYPE_WORKSPACE_GROUP, XfwWorkspaceGroup))
#define XFW_TYPE_WORKSPACE_MANAGER (xfw_workspace_manager_get_type ())
#define XFW_WORKSPACE_MANAGER(o) (G_TYPE_CHECK_INSTANCE_CAST ((o), XFW_TYPE_WORKSPACE_MANAGER, XfwWorkspaceManager))
#define XFW_TYPE_SCREEN (xfw_screen_get_type ())
#define XFW_SCREEN(o) (G_TYPE_CHECK_INSTANCE_CAST ((o), XFW_TYPE_SCREEN, XfwScreen))

/* ------------------------------------------------------------------ */
/* XfwWindow                                                            */
/* ------------------------------------------------------------------ */

struct _XfwWindow {
	GObject parent;

	struct zwlr_foreign_toplevel_handle_v1 *handle;
	XfwScreen *screen;
	XfwApplication *app;

	char *title;
	char *app_id;
	guint states; /* zwlr state bitmask */
};

typedef struct {
	GObjectClass parent_class;
} XfwWindowClass;

G_DEFINE_TYPE (XfwWindow, xfw_window, G_TYPE_OBJECT)

enum {
	PROP_WINDOW_APPLICATION = 1,
	N_WINDOW_PROPERTIES
};

static guint
xfw_window_state_from_zwlr (guint states)
{
	guint ret = XFW_WINDOW_STATE_NONE;

	if (states & ZWLR_STATE_ACTIVATED)  ret |= XFW_WINDOW_STATE_ACTIVE;
	if (states & ZWLR_STATE_MINIMIZED)  ret |= XFW_WINDOW_STATE_MINIMIZED;
	if (states & ZWLR_STATE_MAXIMIZED)  ret |= XFW_WINDOW_STATE_MAXIMIZED;
	if (states & ZWLR_STATE_FULLSCREEN) ret |= XFW_WINDOW_STATE_FULLSCREEN;
	return ret;
}

static void
xfw_window_set_states (XfwWindow *window, guint new_states)
{
	guint old_xfw = xfw_window_state_from_zwlr (window->states);
	guint new_xfw;
	guint changed;

	window->states = new_states;
	new_xfw = xfw_window_state_from_zwlr (new_states);
	changed = old_xfw ^ new_xfw;
	if (changed)
		g_signal_emit (window, window_signals[WINDOW_STATE_CHANGED], 0,
		               changed, new_xfw);
}

static void
handle_title (void *data, struct zwlr_foreign_toplevel_handle_v1 *handle,
              const char *title)
{
	XfwWindow *window = data;

	g_free (window->title);
	window->title = g_strdup (title);
	g_signal_emit (window, window_signals[WINDOW_NAME_CHANGED], 0);
}

static void
handle_app_id (void *data, struct zwlr_foreign_toplevel_handle_v1 *handle,
               const char *app_id)
{
	XfwWindow *window = data;

	g_free (window->app_id);
	window->app_id = g_strdup (app_id);
	xfw_screen_set_window_app_id (window->screen, window, app_id);
	g_object_notify (G_OBJECT (window), "application");
	g_signal_emit (window, window_signals[WINDOW_ICON_CHANGED], 0);
}

static void
handle_output_enter (void *data, struct zwlr_foreign_toplevel_handle_v1 *handle,
                     struct wl_output *output)
{
}

static void
handle_output_leave (void *data, struct zwlr_foreign_toplevel_handle_v1 *handle,
                     struct wl_output *output)
{
}

static void
handle_state (void *data, struct zwlr_foreign_toplevel_handle_v1 *handle,
              struct wl_array *states)
{
	XfwWindow *window = data;
	uint32_t *s;
	guint new_states = 0;

	wl_array_for_each (s, states)
	{
		switch (*s)
		{
		case ZWLR_FOREIGN_TOPLEVEL_HANDLE_V1_STATE_MAXIMIZED:
			new_states |= ZWLR_STATE_MAXIMIZED;
			break;
		case ZWLR_FOREIGN_TOPLEVEL_HANDLE_V1_STATE_MINIMIZED:
			new_states |= ZWLR_STATE_MINIMIZED;
			break;
		case ZWLR_FOREIGN_TOPLEVEL_HANDLE_V1_STATE_ACTIVATED:
			new_states |= ZWLR_STATE_ACTIVATED;
			break;
		case ZWLR_FOREIGN_TOPLEVEL_HANDLE_V1_STATE_FULLSCREEN:
			new_states |= ZWLR_STATE_FULLSCREEN;
			break;
		}
	}

	xfw_window_set_states (window, new_states);
}

static void
handle_done (void *data, struct zwlr_foreign_toplevel_handle_v1 *handle)
{
}

static void
handle_closed (void *data, struct zwlr_foreign_toplevel_handle_v1 *handle)
{
	XfwWindow *window = data;

	xfw_screen_remove_window (window->screen, window);
}

static void
handle_parent (void *data, struct zwlr_foreign_toplevel_handle_v1 *handle,
               struct zwlr_foreign_toplevel_handle_v1 *parent)
{
}

static const struct zwlr_foreign_toplevel_handle_v1_listener handle_listener = {
	.title         = handle_title,
	.app_id        = handle_app_id,
	.output_enter  = handle_output_enter,
	.output_leave  = handle_output_leave,
	.state         = handle_state,
	.done          = handle_done,
	.closed        = handle_closed,
	.parent        = handle_parent,
};

static void
xfw_window_get_property (GObject *object, guint prop_id,
                         GValue *value, GParamSpec *pspec)
{
	XfwWindow *window = XFW_WINDOW (object);

	switch (prop_id)
	{
	case PROP_WINDOW_APPLICATION:
		g_value_set_object (value, window->app);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
		break;
	}
}

static void
xfw_window_class_init (XfwWindowClass *klass)
{
	GObjectClass *gobject_class = G_OBJECT_CLASS (klass);

	window_signals[WINDOW_STATE_CHANGED] =
		g_signal_new ("state-changed", XFW_TYPE_WINDOW, G_SIGNAL_RUN_LAST,
		              0, NULL, NULL, g_cclosure_marshal_generic,
		              G_TYPE_NONE, 2, G_TYPE_UINT, G_TYPE_UINT);
	window_signals[WINDOW_NAME_CHANGED] =
		g_signal_new ("name-changed", XFW_TYPE_WINDOW, G_SIGNAL_RUN_LAST,
		              0, NULL, NULL, g_cclosure_marshal_VOID__VOID,
		              G_TYPE_NONE, 0);
	window_signals[WINDOW_ICON_CHANGED] =
		g_signal_new ("icon-changed", XFW_TYPE_WINDOW, G_SIGNAL_RUN_LAST,
		              0, NULL, NULL, g_cclosure_marshal_VOID__VOID,
		              G_TYPE_NONE, 0);

	gobject_class->get_property = xfw_window_get_property;
	g_object_class_install_property (gobject_class, PROP_WINDOW_APPLICATION,
		g_param_spec_object ("application", NULL, NULL,
		                     XFW_TYPE_APPLICATION,
		                     G_PARAM_READABLE | G_PARAM_STATIC_STRINGS));

	gobject_class->finalize = xfw_window_finalize;
}

static void
xfw_window_init (XfwWindow *window)
{
}

static void
xfw_window_finalize (GObject *object)
{
	XfwWindow *window = XFW_WINDOW (object);

	if (window->handle)
		zwlr_foreign_toplevel_handle_v1_destroy (window->handle);
	g_clear_object (&window->app);
	g_free (window->title);
	g_free (window->app_id);

	G_OBJECT_CLASS (xfw_window_parent_class)->finalize (object);
}

GdkPixbuf *
xfw_window_get_icon (XfwWindow *window, gint size, gint scale)
{
	GIcon *icon = window->app ? xfw_application_get_gicon (window->app)
	                          : g_themed_icon_new ("unknown");

	return xfw_gicon_to_pixbuf (icon, size * scale);
}

gboolean
xfw_window_icon_is_fallback (XfwWindow *window)
{
	return TRUE;
}

const gchar *
xfw_window_get_name (XfwWindow *window)
{
	return window->title ? window->title : "";
}

XfwWindowType
xfw_window_get_window_type (XfwWindow *window)
{
	return XFW_WINDOW_TYPE_NORMAL;
}

XfwWindowState
xfw_window_get_state (XfwWindow *window)
{
	return xfw_window_state_from_zwlr (window->states);
}

XfwWindowCapabilities
xfw_window_get_capabilities (XfwWindow *window)
{
	/* wlr-foreign-toplevel does not report capabilities; normal
	 * toplevels can do everything the pager UI exposes. */
	return XFW_WINDOW_CAPABILITIES_CAN_MINIMIZE |
	       XFW_WINDOW_CAPABILITIES_CAN_UNMINIMIZE |
	       XFW_WINDOW_CAPABILITIES_CAN_MAXIMIZE |
	       XFW_WINDOW_CAPABILITIES_CAN_UNMAXIMIZE |
	       XFW_WINDOW_CAPABILITIES_CAN_FULLSCREEN |
	       XFW_WINDOW_CAPABILITIES_CAN_UNFULLSCREEN |
	       XFW_WINDOW_CAPABILITIES_CAN_MOVE |
	       XFW_WINDOW_CAPABILITIES_CAN_RESIZE |
	       XFW_WINDOW_CAPABILITIES_CAN_PLACE_ABOVE |
	       XFW_WINDOW_CAPABILITIES_CAN_UNPLACE_ABOVE |
	       XFW_WINDOW_CAPABILITIES_CAN_CHANGE_WORKSPACE;
}

XfwScreen *
xfw_window_get_screen (XfwWindow *window)
{
	return window->screen;
}

XfwApplication *
xfw_window_get_application (XfwWindow *window)
{
	return window->app;
}

static gboolean
xfw_window_set_minmax (XfwWindow *window, gboolean set, gboolean maximized)
{
	if (!window->handle)
		return FALSE;

	if (maximized)
	{
		if (set)
			zwlr_foreign_toplevel_handle_v1_set_maximized (window->handle);
		else
			zwlr_foreign_toplevel_handle_v1_unset_maximized (window->handle);
	}
	else
	{
		if (set)
			zwlr_foreign_toplevel_handle_v1_set_minimized (window->handle);
		else
			zwlr_foreign_toplevel_handle_v1_unset_minimized (window->handle);
	}
	return TRUE;
}

gboolean
xfw_window_close (XfwWindow *window, guint64 event_timestamp, GError **error)
{
	if (!window->handle)
		return FALSE;
	zwlr_foreign_toplevel_handle_v1_close (window->handle);
	return TRUE;
}

gboolean
xfw_window_start_move (XfwWindow *window, GError **error)
{
	if (error)
		g_set_error (error, G_IO_ERROR, G_IO_ERROR_NOT_SUPPORTED,
		             "Window moving is not supported by this compositor");
	return FALSE;
}

gboolean
xfw_window_start_resize (XfwWindow *window, GError **error)
{
	if (error)
		g_set_error (error, G_IO_ERROR, G_IO_ERROR_NOT_SUPPORTED,
		             "Window resizing is not supported by this compositor");
	return FALSE;
}

gboolean
xfw_window_set_geometry (XfwWindow *window, const GdkRectangle *rect, GError **error)
{
	/* no wl_surface available to anchor the rectangle to */
	if (error)
		g_set_error (error, G_IO_ERROR, G_IO_ERROR_NOT_SUPPORTED,
		             "set_geometry is not supported on this compositor");
	return FALSE;
}

gboolean
xfw_window_set_button_geometry (XfwWindow *window, GdkSurface *relative_to,
                                const GdkRectangle *rect, GError **error)
{
	struct wl_surface *wl_surface = NULL;

	if (!window->handle || !rect)
		return FALSE;

	if (relative_to && GDK_IS_WAYLAND_SURFACE (relative_to))
		wl_surface = gdk_wayland_surface_get_wl_surface (relative_to);
	if (wl_surface == NULL)
		return TRUE; /* rectangle is only a hint; nothing to anchor it to */

	zwlr_foreign_toplevel_handle_v1_set_rectangle (window->handle, wl_surface,
	                                               rect->x, rect->y,
	                                               rect->width, rect->height);
	return TRUE;
}

gboolean
xfw_window_move_to_workspace (XfwWindow *window, XfwWorkspace *workspace, GError **error)
{
	/* single-workspace compositor: nothing to do */
	return TRUE;
}

gboolean
xfw_window_set_minimized (XfwWindow *window, gboolean is_minimized, GError **error)
{
	return xfw_window_set_minmax (window, is_minimized, FALSE);
}

gboolean
xfw_window_set_maximized (XfwWindow *window, gboolean is_maximized, GError **error)
{
	return xfw_window_set_minmax (window, is_maximized, TRUE);
}

gboolean
xfw_window_set_fullscreen (XfwWindow *window, gboolean is_fullscreen, GError **error)
{
	if (!window->handle)
		return FALSE;
	if (is_fullscreen)
		zwlr_foreign_toplevel_handle_v1_set_fullscreen (window->handle, NULL);
	else
		zwlr_foreign_toplevel_handle_v1_unset_fullscreen (window->handle);
	return TRUE;
}

gboolean xfw_window_set_skip_pager    (XfwWindow *w, gboolean v, GError **e) { return TRUE; }
gboolean xfw_window_set_skip_tasklist (XfwWindow *w, gboolean v, GError **e) { return TRUE; }
gboolean xfw_window_set_pinned        (XfwWindow *w, gboolean v, GError **e) { return TRUE; }
gboolean xfw_window_set_shaded        (XfwWindow *w, gboolean v, GError **e) { return TRUE; }
gboolean xfw_window_set_above         (XfwWindow *w, gboolean v, GError **e) { return TRUE; }
gboolean xfw_window_set_below         (XfwWindow *w, gboolean v, GError **e) { return TRUE; }

#define WINDOW_IS_STATE(w, bit) (((w)->states & (bit)) != 0)

gboolean xfw_window_is_active     (XfwWindow *w) { return WINDOW_IS_STATE (w, ZWLR_STATE_ACTIVATED); }
gboolean xfw_window_is_minimized  (XfwWindow *w) { return WINDOW_IS_STATE (w, ZWLR_STATE_MINIMIZED); }
gboolean xfw_window_is_maximized  (XfwWindow *w) { return WINDOW_IS_STATE (w, ZWLR_STATE_MAXIMIZED); }
gboolean xfw_window_is_fullscreen (XfwWindow *w) { return WINDOW_IS_STATE (w, ZWLR_STATE_FULLSCREEN); }
gboolean xfw_window_is_skip_pager     (XfwWindow *w) { return FALSE; }
gboolean xfw_window_is_skip_tasklist  (XfwWindow *w) { return FALSE; }
gboolean xfw_window_is_pinned         (XfwWindow *w) { return FALSE; }
gboolean xfw_window_is_shaded         (XfwWindow *w) { return FALSE; }
gboolean xfw_window_is_above          (XfwWindow *w) { return FALSE; }
gboolean xfw_window_is_below          (XfwWindow *w) { return FALSE; }
gboolean xfw_window_is_urgent         (XfwWindow *w) { return FALSE; }

gboolean
xfw_window_is_on_workspace (XfwWindow *window, XfwWorkspace *workspace)
{
	return xfw_window_get_workspace (window) == workspace;
}

gboolean
xfw_window_is_in_viewport (XfwWindow *window, XfwWorkspace *workspace)
{
	return TRUE;
}

/* ------------------------------------------------------------------ */
/* XfwApplication                                                       */
/* ------------------------------------------------------------------ */

struct _XfwApplication {
	GObject parent;

	char *class_id;
	char *name;
	GIcon *gicon;
	GList *windows; /* XfwWindow* (not owned) */
};

typedef struct {
	GObjectClass parent_class;
} XfwApplicationClass;

G_DEFINE_TYPE (XfwApplication, xfw_application, G_TYPE_OBJECT)

enum {
	PROP_APP_NAME = 1,
	N_APP_PROPERTIES
};

static void
xfw_application_get_property (GObject *object, guint prop_id,
                              GValue *value, GParamSpec *pspec)
{
	XfwApplication *app = XFW_APPLICATION (object);

	switch (prop_id)
	{
	case PROP_APP_NAME:
		g_value_set_string (value, app->name);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
		break;
	}
}

static void
xfw_application_class_init (XfwApplicationClass *klass)
{
	GObjectClass *gobject_class = G_OBJECT_CLASS (klass);

	app_signals[APP_ICON_CHANGED] =
		g_signal_new ("icon-changed", XFW_TYPE_APPLICATION, G_SIGNAL_RUN_LAST,
		              0, NULL, NULL, g_cclosure_marshal_VOID__VOID,
		              G_TYPE_NONE, 0);

	gobject_class->get_property = xfw_application_get_property;
	g_object_class_install_property (gobject_class, PROP_APP_NAME,
		g_param_spec_string ("name", NULL, NULL, NULL,
		                     G_PARAM_READABLE | G_PARAM_STATIC_STRINGS));

	gobject_class->finalize = xfw_application_finalize;
}

static void
xfw_application_init (XfwApplication *app)
{
}

static void
xfw_application_finalize (GObject *object)
{
	XfwApplication *app = XFW_APPLICATION (object);

	g_free (app->class_id);
	g_free (app->name);
	g_clear_object (&app->gicon);

	G_OBJECT_CLASS (xfw_application_parent_class)->finalize (object);
}

const gchar *
xfw_application_get_class_id (XfwApplication *app)
{
	return app->class_id;
}

const gchar *
xfw_application_get_name (XfwApplication *app)
{
	return app->name ? app->name : "";
}

GIcon *
xfw_application_get_gicon (XfwApplication *app)
{
	return app->gicon;
}

GdkPixbuf *
xfw_application_get_icon (XfwApplication *app, gint size, gint scale)
{
	return xfw_gicon_to_pixbuf (app->gicon, size * scale);
}

gboolean
xfw_application_icon_is_fallback (XfwApplication *app)
{
	return TRUE;
}

GList *
xfw_application_get_windows (XfwApplication *app)
{
	return app->windows;
}

GList *
xfw_application_get_instances (XfwApplication *app)
{
	return NULL;
}

XfwApplicationInstance *
xfw_application_get_instance (XfwApplication *app, XfwWindow *window)
{
	return NULL;
}

gint
xfw_application_instance_get_pid (XfwApplicationInstance *instance)
{
	return 0;
}

const gchar *
xfw_application_instance_get_name (XfwApplicationInstance *instance)
{
	return "";
}

GList *
xfw_application_instance_get_windows (XfwApplicationInstance *instance)
{
	return NULL;
}

/* ------------------------------------------------------------------ */
/* XfwWorkspace / Group / Manager                                       */
/* ------------------------------------------------------------------ */

struct _XfwWorkspace {
	GObject parent;
	XfwWorkspaceGroup *group;
};

typedef struct {
	GObjectClass parent_class;
} XfwWorkspaceClass;

G_DEFINE_TYPE (XfwWorkspace, xfw_workspace, G_TYPE_OBJECT)

static void
xfw_workspace_class_init (XfwWorkspaceClass *klass)
{
	GObjectClass *gobject_class = G_OBJECT_CLASS (klass);
	gobject_class->finalize = xfw_workspace_finalize;
}

static void
xfw_workspace_init (XfwWorkspace *ws)
{
}

static void
xfw_workspace_finalize (GObject *object)
{
	XfwWorkspace *ws = XFW_WORKSPACE (object);
	g_clear_object (&ws->group);
	G_OBJECT_CLASS (xfw_workspace_parent_class)->finalize (object);
}

const gchar *
xfw_workspace_get_id (XfwWorkspace *ws)
{
	return "1";
}

const gchar *
xfw_workspace_get_name (XfwWorkspace *ws)
{
	return NULL;
}

XfwWorkspaceCapabilities
xfw_workspace_get_capabilities (XfwWorkspace *ws)
{
	return XFW_WORKSPACE_CAPABILITIES_ACTIVATE;
}

XfwWorkspaceState
xfw_workspace_get_state (XfwWorkspace *ws)
{
	return XFW_WORKSPACE_STATE_ACTIVE;
}

guint
xfw_workspace_get_number (XfwWorkspace *ws)
{
	return 1;
}

XfwWorkspaceGroup *
xfw_workspace_get_workspace_group (XfwWorkspace *ws)
{
	return ws->group;
}

XfwWorkspace *
xfw_workspace_get_neighbor (XfwWorkspace *ws, XfwDirection direction)
{
	return NULL;
}

gboolean
xfw_workspace_activate (XfwWorkspace *ws, GError **error)
{
	return TRUE;
}

struct _XfwWorkspaceGroup {
	GObject parent;
	XfwWorkspaceManager *manager;
	XfwWorkspace *workspace;
	GList *workspaces;
};

typedef struct {
	GObjectClass parent_class;
} XfwWorkspaceGroupClass;

G_DEFINE_TYPE (XfwWorkspaceGroup, xfw_workspace_group, G_TYPE_OBJECT)

static void
xfw_workspace_group_class_init (XfwWorkspaceGroupClass *klass)
{
	GObjectClass *gobject_class = G_OBJECT_CLASS (klass);

	group_signals[GROUP_ACTIVE_WORKSPACE_CHANGED] =
		g_signal_new ("active-workspace-changed", XFW_TYPE_WORKSPACE_GROUP,
		              G_SIGNAL_RUN_LAST, 0, NULL, NULL,
		              g_cclosure_marshal_VOID__OBJECT,
		              G_TYPE_NONE, 1, XFW_TYPE_WORKSPACE);
	group_signals[GROUP_WORKSPACE_ADDED] =
		g_signal_new ("workspace-added", XFW_TYPE_WORKSPACE_GROUP,
		              G_SIGNAL_RUN_LAST, 0, NULL, NULL,
		              g_cclosure_marshal_VOID__OBJECT,
		              G_TYPE_NONE, 1, XFW_TYPE_WORKSPACE);
	group_signals[GROUP_WORKSPACE_REMOVED] =
		g_signal_new ("workspace-removed", XFW_TYPE_WORKSPACE_GROUP,
		              G_SIGNAL_RUN_LAST, 0, NULL, NULL,
		              g_cclosure_marshal_VOID__OBJECT,
		              G_TYPE_NONE, 1, XFW_TYPE_WORKSPACE);

	gobject_class->finalize = xfw_workspace_group_finalize;
}

static void
xfw_workspace_group_init (XfwWorkspaceGroup *group)
{
}

static void
xfw_workspace_group_finalize (GObject *object)
{
	XfwWorkspaceGroup *group = XFW_WORKSPACE_GROUP (object);

	g_list_free (group->workspaces);
	g_clear_object (&group->workspace);
	g_clear_object (&group->manager);

	G_OBJECT_CLASS (xfw_workspace_group_parent_class)->finalize (object);
}

XfwWorkspaceGroupCapabilities
xfw_workspace_group_get_capabilities (XfwWorkspaceGroup *group)
{
	return XFW_WORKSPACE_GROUP_CAPABILITIES_NONE;
}

guint
xfw_workspace_group_get_workspace_count (XfwWorkspaceGroup *group)
{
	return 1;
}

GList *
xfw_workspace_group_list_workspaces (XfwWorkspaceGroup *group)
{
	return group->workspaces;
}

XfwWorkspace *
xfw_workspace_group_get_active_workspace (XfwWorkspaceGroup *group)
{
	return group->workspace;
}

XfwWorkspaceManager *
xfw_workspace_group_get_workspace_manager (XfwWorkspaceGroup *group)
{
	return group->manager;
}

struct _XfwWorkspaceManager {
	GObject parent;
	XfwWorkspaceGroup *group;
	GList *groups;
	GList *workspaces;
};

typedef struct {
	GObjectClass parent_class;
} XfwWorkspaceManagerClass;

G_DEFINE_TYPE (XfwWorkspaceManager, xfw_workspace_manager, G_TYPE_OBJECT)

static void
xfw_workspace_manager_class_init (XfwWorkspaceManagerClass *klass)
{
	GObjectClass *gobject_class = G_OBJECT_CLASS (klass);

	manager_signals[MANAGER_GROUP_CREATED] =
		g_signal_new ("workspace-group-created", XFW_TYPE_WORKSPACE_MANAGER,
		              G_SIGNAL_RUN_LAST, 0, NULL, NULL,
		              g_cclosure_marshal_VOID__OBJECT,
		              G_TYPE_NONE, 1, XFW_TYPE_WORKSPACE_GROUP);
	manager_signals[MANAGER_GROUP_DESTROYED] =
		g_signal_new ("workspace-group-destroyed", XFW_TYPE_WORKSPACE_MANAGER,
		              G_SIGNAL_RUN_LAST, 0, NULL, NULL,
		              g_cclosure_marshal_VOID__OBJECT,
		              G_TYPE_NONE, 1, XFW_TYPE_WORKSPACE_GROUP);
	manager_signals[MANAGER_WORKSPACE_CREATED] =
		g_signal_new ("workspace-created", XFW_TYPE_WORKSPACE_MANAGER,
		              G_SIGNAL_RUN_LAST, 0, NULL, NULL,
		              g_cclosure_marshal_VOID__OBJECT,
		              G_TYPE_NONE, 1, XFW_TYPE_WORKSPACE);
	manager_signals[MANAGER_WORKSPACE_DESTROYED] =
		g_signal_new ("workspace-destroyed", XFW_TYPE_WORKSPACE_MANAGER,
		              G_SIGNAL_RUN_LAST, 0, NULL, NULL,
		              g_cclosure_marshal_VOID__OBJECT,
		              G_TYPE_NONE, 1, XFW_TYPE_WORKSPACE);

	gobject_class->finalize = xfw_workspace_manager_finalize;
}

static void
xfw_workspace_manager_init (XfwWorkspaceManager *manager)
{
}

static void
xfw_workspace_manager_finalize (GObject *object)
{
	XfwWorkspaceManager *manager = XFW_WORKSPACE_MANAGER (object);

	g_list_free (manager->groups);
	g_list_free (manager->workspaces);
	g_clear_object (&manager->group);

	G_OBJECT_CLASS (xfw_workspace_manager_parent_class)->finalize (object);
}

GList *
xfw_workspace_manager_list_workspace_groups (XfwWorkspaceManager *manager)
{
	return manager->groups;
}

GList *
xfw_workspace_manager_list_workspaces (XfwWorkspaceManager *manager)
{
	return manager->workspaces;
}

/* ------------------------------------------------------------------ */
/* XfwScreen                                                            */
/* ------------------------------------------------------------------ */

struct _XfwScreen {
	GObject parent;

	struct wl_display *wl_display; /* borrowed from GDK */
	struct wl_registry *registry;
	struct zwlr_foreign_toplevel_manager_v1 *toplevel_manager;
	struct wl_seat *wl_seat;

	GList *windows; /* XfwWindow* (owned) */
	XfwWindow *active_window; /* not owned */
	XfwWorkspaceManager *workspace_manager;
	GHashTable *apps; /* app_id -> XfwApplication* */
};

typedef struct {
	GObjectClass parent_class;
} XfwScreenClass;

G_DEFINE_TYPE (XfwScreen, xfw_screen, G_TYPE_OBJECT)

static XfwScreen *default_screen = NULL;

static void
registry_global (void *data, struct wl_registry *registry, uint32_t name,
                 const char *interface, uint32_t version)
{
	XfwScreen *screen = data;

	if (strcmp (interface, zwlr_foreign_toplevel_manager_v1_interface.name) == 0)
	{
		screen->toplevel_manager = wl_registry_bind (
			registry, name, &zwlr_foreign_toplevel_manager_v1_interface,
			MIN (version, 3));
	}
	else if (strcmp (interface, wl_seat_interface.name) == 0 &&
	         screen->wl_seat == NULL)
	{
		screen->wl_seat = wl_registry_bind (registry, name,
		                                     &wl_seat_interface, 1);
	}
}

static void
registry_global_remove (void *data, struct wl_registry *registry, uint32_t name)
{
}

static const struct wl_registry_listener registry_listener = {
	.global = registry_global,
	.global_remove = registry_global_remove,
};

static void
screen_state_changed_cb (XfwWindow *window, guint changed, guint new_state,
                         XfwScreen *screen)
{
	if (changed & XFW_WINDOW_STATE_ACTIVE)
		xfw_screen_update_active (screen);
}

static void
toplevel_manager_toplevel (void *data,
                            struct zwlr_foreign_toplevel_manager_v1 *manager,
                            struct zwlr_foreign_toplevel_handle_v1 *handle)
{
	XfwScreen *screen = data;
	XfwWindow *window;

	window = g_object_new (XFW_TYPE_WINDOW, NULL);
	window->handle = handle;
	window->screen = screen;
	zwlr_foreign_toplevel_handle_v1_add_listener (handle, &handle_listener,
	                                              window);
	g_signal_connect (window, "state-changed",
	                  G_CALLBACK (screen_state_changed_cb), screen);

	xfw_screen_add_window (screen, window);
}

static void
toplevel_manager_finished (void *data,
                           struct zwlr_foreign_toplevel_manager_v1 *manager)
{
}

static const struct zwlr_foreign_toplevel_manager_v1_listener
	toplevel_manager_listener = {
		.toplevel = toplevel_manager_toplevel,
		.finished = toplevel_manager_finished,
	};

static void
xfw_screen_add_window (XfwScreen *screen, XfwWindow *window)
{
	screen->windows = g_list_append (screen->windows, window);
	g_signal_emit (screen, screen_signals[SCREEN_WINDOW_OPENED], 0, window);
}

static void
xfw_screen_remove_window (XfwScreen *screen, XfwWindow *window)
{
	if (g_list_find (screen->windows, window) == NULL)
		return;

	screen->windows = g_list_remove (screen->windows, window);
	xfw_screen_update_active (screen);
	g_signal_emit (screen, screen_signals[SCREEN_WINDOW_CLOSED], 0, window);
	g_object_unref (window);
}

static void
xfw_screen_update_active (XfwScreen *screen)
{
	XfwWindow *new_active = NULL;
	XfwWindow *previous;
	GList *l;

	for (l = screen->windows; l != NULL; l = l->next)
	{
		XfwWindow *w = l->data;
		if (xfw_window_is_active (w))
		{
			new_active = w;
			break;
		}
	}

	if (new_active == screen->active_window)
		return;

	previous = screen->active_window;
	screen->active_window = new_active;
	g_signal_emit (screen, screen_signals[SCREEN_ACTIVE_WINDOW_CHANGED], 0,
	               previous);
}

static XfwApplication *
screen_get_app_for_id (XfwScreen *screen, const char *app_id)
{
	XfwApplication *app;
	g_autoptr (GAppInfo) info = NULL;
	g_autofree char *desktop_id = NULL;

	if (!app_id || !*app_id)
		return NULL;

	app = g_hash_table_lookup (screen->apps, app_id);
	if (app)
		return app;

	app = g_object_new (XFW_TYPE_APPLICATION, NULL);
	app->class_id = g_strdup (app_id);

	info = (GAppInfo *) g_desktop_app_info_new (app_id);
	if (!info)
	{
		desktop_id = g_strconcat (app_id, ".desktop", NULL);
		info = (GAppInfo *) g_desktop_app_info_new (desktop_id);
	}
	if (info)
	{
		const char *name = g_app_info_get_name (info);
		GIcon *icon;

		if (name)
			app->name = g_strdup (name);
		icon = g_app_info_get_icon (info);
		if (icon)
			g_set_object (&app->gicon, icon);
	}
	if (!app->name)
		app->name = g_strdup (app_id);
	if (!app->gicon)
		app->gicon = g_themed_icon_new ("application-x-executable");

	g_hash_table_insert (screen->apps, app->class_id, app);
	g_object_notify (G_OBJECT (app), "name");
	return app;
}

static void
xfw_screen_set_window_app_id (XfwScreen *screen, XfwWindow *window,
                              const char *app_id)
{
	XfwApplication *app = screen_get_app_for_id (screen, app_id);

	if (window->app == app)
		return;

	if (window->app)
		window->app->windows = g_list_remove (window->app->windows, window);

	g_set_object (&window->app, app);
	if (app)
	{
		app->windows = g_list_append (app->windows, window);
		g_signal_emit (app, app_signals[APP_ICON_CHANGED], 0);
	}
}

static void
xfw_screen_get_property (GObject *object, guint prop_id,
                         GValue *value, GParamSpec *pspec)
{
	switch (prop_id)
	{
	case PROP_SCREEN_SHOW_DESKTOP:
		g_value_set_boolean (value, FALSE);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
		break;
	}
}

static void
xfw_screen_class_init (XfwScreenClass *klass)
{
	GObjectClass *gobject_class = G_OBJECT_CLASS (klass);

	screen_signals[SCREEN_WINDOW_OPENED] =
		g_signal_new ("window-opened", XFW_TYPE_SCREEN, G_SIGNAL_RUN_LAST,
		              0, NULL, NULL, g_cclosure_marshal_VOID__OBJECT,
		              G_TYPE_NONE, 1, XFW_TYPE_WINDOW);
	screen_signals[SCREEN_WINDOW_CLOSED] =
		g_signal_new ("window-closed", XFW_TYPE_SCREEN, G_SIGNAL_RUN_LAST,
		              0, NULL, NULL, g_cclosure_marshal_VOID__OBJECT,
		              G_TYPE_NONE, 1, XFW_TYPE_WINDOW);
	screen_signals[SCREEN_ACTIVE_WINDOW_CHANGED] =
		g_signal_new ("active-window-changed", XFW_TYPE_SCREEN,
		              G_SIGNAL_RUN_LAST, 0, NULL, NULL,
		              g_cclosure_marshal_VOID__OBJECT,
		              G_TYPE_NONE, 1, XFW_TYPE_WINDOW);

	gobject_class->get_property = xfw_screen_get_property;
	g_object_class_install_property (gobject_class, PROP_SCREEN_SHOW_DESKTOP,
		g_param_spec_boolean ("show-desktop", NULL, NULL, FALSE,
		                      G_PARAM_READABLE | G_PARAM_STATIC_STRINGS));

	gobject_class->finalize = xfw_screen_finalize;
}

static void
xfw_screen_init (XfwScreen *screen)
{
	screen->apps = g_hash_table_new_full (g_str_hash, g_str_equal,
	                                      NULL, g_object_unref);
}

static void
xfw_screen_finalize (GObject *object)
{
	XfwScreen *screen = XFW_SCREEN (object);

	g_list_free_full (screen->windows, g_object_unref);
	g_hash_table_destroy (screen->apps);
	g_clear_object (&screen->workspace_manager);

	if (screen->toplevel_manager)
		zwlr_foreign_toplevel_manager_v1_destroy (screen->toplevel_manager);
	if (screen->wl_seat)
		wl_seat_destroy (screen->wl_seat);
	if (screen->registry)
		wl_registry_destroy (screen->registry);
	/* wl_display is owned by GDK: do not disconnect it */

	G_OBJECT_CLASS (xfw_screen_parent_class)->finalize (object);
}

XfwScreen *
xfw_screen_get_default (void)
{
	GdkDisplay *display;
	struct wl_display *wl_display;

	if (default_screen)
		return g_object_ref (default_screen);

	display = gdk_display_get_default ();
	if (!display || !GDK_IS_WAYLAND_DISPLAY (display))
		return NULL;

	wl_display = gdk_wayland_display_get_wl_display (display);
	if (!wl_display)
		return NULL;

	default_screen = g_object_new (XFW_TYPE_SCREEN, NULL);
	default_screen->wl_display = wl_display;
	default_screen->registry = wl_display_get_registry (wl_display);
	wl_registry_add_listener (default_screen->registry, &registry_listener,
	                          default_screen);
	wl_display_roundtrip (wl_display);

	if (default_screen->toplevel_manager == NULL)
	{
		/* compositor lacks wlr-foreign-toplevel-management:
		 * report as unsupported */
		g_object_unref (default_screen);
		default_screen = NULL;
		return NULL;
	}

	zwlr_foreign_toplevel_manager_v1_add_listener (
		default_screen->toplevel_manager, &toplevel_manager_listener,
		default_screen);
	wl_display_roundtrip (wl_display);

	/* wayfire exposes no workspace protocol: provide a single
	 * always-active dummy workspace */
	default_screen->workspace_manager =
		g_object_new (XFW_TYPE_WORKSPACE_MANAGER, NULL);
	default_screen->workspace_manager->group =
		g_object_new (XFW_TYPE_WORKSPACE_GROUP, NULL);
	default_screen->workspace_manager->group->manager =
		default_screen->workspace_manager;
	default_screen->workspace_manager->group->workspace =
		g_object_new (XFW_TYPE_WORKSPACE, NULL);
	default_screen->workspace_manager->group->workspace->group =
		default_screen->workspace_manager->group;
	default_screen->workspace_manager->group->workspaces =
		g_list_append (default_screen->workspace_manager->group->workspaces,
		               default_screen->workspace_manager->group->workspace);
	default_screen->workspace_manager->groups =
		g_list_append (default_screen->workspace_manager->groups,
		               default_screen->workspace_manager->group);
	default_screen->workspace_manager->workspaces =
		g_list_append (default_screen->workspace_manager->workspaces,
		               default_screen->workspace_manager->group->workspace);

	return g_object_ref (default_screen);
}

GList *
xfw_screen_get_windows (XfwScreen *screen)
{
	return screen->windows;
}

GList *
xfw_screen_get_windows_stacked (XfwScreen *screen)
{
	return screen->windows;
}

XfwWindow *
xfw_screen_get_active_window (XfwScreen *screen)
{
	return screen->active_window;
}

XfwWorkspaceManager *
xfw_screen_get_workspace_manager (XfwScreen *screen)
{
	return screen->workspace_manager;
}

GList *
xfw_screen_get_seats (XfwScreen *screen)
{
	return NULL;
}

GList *
xfw_screen_get_monitors (XfwScreen *screen)
{
	return NULL;
}

gboolean
xfw_screen_get_show_desktop (XfwScreen *screen)
{
	return FALSE;
}

gboolean
xfw_screen_set_show_desktop (XfwScreen *screen, gboolean show)
{
	/* wlr-foreign-toplevel has no show-desktop request */
	return FALSE;
}

gboolean
xfw_window_activate (XfwWindow *window, XfwSeat *seat, guint64 event_timestamp, GError **error)
{
	struct wl_seat *wl_seat = window->screen ? window->screen->wl_seat : NULL;

	if (!window->handle || !wl_seat)
		return FALSE;

	zwlr_foreign_toplevel_handle_v1_activate (window->handle, wl_seat);
	return TRUE;
}

/* defined after all types are complete */
GIcon *
xfw_window_get_gicon (XfwWindow *window)
{
	if (window->app && window->app->gicon)
		return window->app->gicon;
	return g_themed_icon_new ("unknown");
}

XfwWorkspace *
xfw_window_get_workspace (XfwWindow *window)
{
	XfwWorkspaceManager *manager;

	if (!window->screen)
		return NULL;
	manager = window->screen->workspace_manager;
	return manager && manager->group ? manager->group->workspace : NULL;
}

/* ------------------------------------------------------------------ */
/* misc                                                                 */
/* ------------------------------------------------------------------ */

static XfwClientType client_type = XFW_CLIENT_TYPE_APPLICATION;

void
xfw_set_client_type (XfwClientType type)
{
	client_type = type;
}

XfwWindowing
xfw_windowing_get (void)
{
	return XFW_WINDOWING_WAYLAND;
}

static GdkPixbuf *
xfw_gicon_to_pixbuf (GIcon *icon, int size)
{
	GtkWidget *window;
	GtkWidget *image;
	GtkSnapshot *snapshot;
	GskRenderNode *node;
	GskRenderer *renderer;
	GdkTexture *texture;
	GdkPixbuf *pixbuf;
	graphene_rect_t viewport;

	if (icon == NULL || size <= 0)
		return NULL;

	/* Render the icon through a GtkImage inside a realized but
	 * unmapped window, then snapshot it into a texture. */
	window = gtk_window_new ();
	gtk_window_set_decorated (GTK_WINDOW (window), FALSE);
	gtk_window_set_resizable (GTK_WINDOW (window), FALSE);
	image = gtk_image_new ();
	gtk_image_set_from_gicon (GTK_IMAGE (image), icon);
	gtk_image_set_pixel_size (GTK_IMAGE (image), size);
	gtk_window_set_child (GTK_WINDOW (window), image);

	gtk_widget_realize (window);
	gtk_widget_allocate (window, size, size, -1, NULL);

	snapshot = gtk_snapshot_new ();
	gtk_widget_snapshot_child (window, image, snapshot);
	node = gtk_snapshot_free_to_node (snapshot);

	renderer = gsk_cairo_renderer_new ();
	viewport = GRAPHENE_RECT_INIT (0, 0, size, size);
	texture = gsk_renderer_render_texture (renderer, node, &viewport);

	G_GNUC_BEGIN_IGNORE_DEPRECATIONS
	pixbuf = texture ? gdk_pixbuf_get_from_texture (texture) : NULL;
	G_GNUC_END_IGNORE_DEPRECATIONS

	g_clear_object (&texture);
	g_clear_object (&node);
	g_clear_object (&renderer);
	gtk_widget_unrealize (window);
	g_object_unref (window);

	return pixbuf;
}
