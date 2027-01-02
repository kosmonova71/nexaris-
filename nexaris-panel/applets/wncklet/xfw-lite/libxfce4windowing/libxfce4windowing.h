/*
 * xfw-lite — minimal libxfce4windowing-compatible API for the wncklet
 * Wayland backend, implemented over wlr-foreign-toplevel-management
 * (which wayfire provides) plus a single dummy workspace.
 *
 * This is NOT libxfce4windowing: it implements only the subset of the
 * xfw API that nexaris-panel's wncklet Wayland backend uses, with the
 * same type/function/signal names so call sites compile unchanged.
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */

#ifndef __LIBXFCE4WINDOWING_H__
#define __LIBXFCE4WINDOWING_H__

#include <gdk/gdk.h>
#include <gdk-pixbuf/gdk-pixbuf.h>
#include <gio/gio.h>
#include <glib-object.h>

G_BEGIN_DECLS

typedef struct _XfwScreen XfwScreen;
typedef struct _XfwWindow XfwWindow;
typedef struct _XfwApplication XfwApplication;
typedef struct _XfwApplicationInstance XfwApplicationInstance;
typedef struct _XfwWorkspace XfwWorkspace;
typedef struct _XfwWorkspaceGroup XfwWorkspaceGroup;
typedef struct _XfwWorkspaceManager XfwWorkspaceManager;
typedef struct _XfwMonitor XfwMonitor;
typedef struct _XfwSeat XfwSeat;

typedef enum {
	XFW_WINDOWING_UNKNOWN = 0,
	XFW_WINDOWING_X11,
	XFW_WINDOWING_WAYLAND,
} XfwWindowing;

typedef enum {
	XFW_DIRECTION_UP = 0,
	XFW_DIRECTION_DOWN,
	XFW_DIRECTION_LEFT,
	XFW_DIRECTION_RIGHT,
} XfwDirection;

typedef enum {
	XFW_CLIENT_TYPE_APPLICATION = 1,
	XFW_CLIENT_TYPE_PAGER = 2,
} XfwClientType;

typedef enum {
	XFW_WINDOW_STATE_NONE = 0,
	XFW_WINDOW_STATE_ACTIVE = (1 << 0),
	XFW_WINDOW_STATE_MINIMIZED = (1 << 1),
	XFW_WINDOW_STATE_MAXIMIZED = (1 << 2),
	XFW_WINDOW_STATE_FULLSCREEN = (1 << 3),
	XFW_WINDOW_STATE_SKIP_PAGER = (1 << 4),
	XFW_WINDOW_STATE_SKIP_TASKLIST = (1 << 5),
	XFW_WINDOW_STATE_PINNED = (1 << 6),
	XFW_WINDOW_STATE_SHADED = (1 << 7),
	XFW_WINDOW_STATE_ABOVE = (1 << 8),
	XFW_WINDOW_STATE_BELOW = (1 << 9),
	XFW_WINDOW_STATE_URGENT = (1 << 10),
} XfwWindowState;

typedef enum {
	XFW_WINDOW_CAPABILITIES_NONE = 0,
	XFW_WINDOW_CAPABILITIES_CAN_MINIMIZE = (1 << 0),
	XFW_WINDOW_CAPABILITIES_CAN_UNMINIMIZE = (1 << 1),
	XFW_WINDOW_CAPABILITIES_CAN_MAXIMIZE = (1 << 2),
	XFW_WINDOW_CAPABILITIES_CAN_UNMAXIMIZE = (1 << 3),
	XFW_WINDOW_CAPABILITIES_CAN_FULLSCREEN = (1 << 4),
	XFW_WINDOW_CAPABILITIES_CAN_UNFULLSCREEN = (1 << 5),
	XFW_WINDOW_CAPABILITIES_CAN_SHADE = (1 << 6),
	XFW_WINDOW_CAPABILITIES_CAN_UNSHADE = (1 << 7),
	XFW_WINDOW_CAPABILITIES_CAN_MOVE = (1 << 8),
	XFW_WINDOW_CAPABILITIES_CAN_RESIZE = (1 << 9),
	XFW_WINDOW_CAPABILITIES_CAN_PLACE_ABOVE = (1 << 10),
	XFW_WINDOW_CAPABILITIES_CAN_UNPLACE_ABOVE = (1 << 11),
	XFW_WINDOW_CAPABILITIES_CAN_PLACE_BELOW = (1 << 12),
	XFW_WINDOW_CAPABILITIES_CAN_UNPLACE_BELOW = (1 << 13),
	XFW_WINDOW_CAPABILITIES_CAN_CHANGE_WORKSPACE = (1 << 14),
} XfwWindowCapabilities;

typedef enum {
	XFW_WINDOW_TYPE_NORMAL = 0,
	XFW_WINDOW_TYPE_DESKTOP = 1,
	XFW_WINDOW_TYPE_DOCK = 2,
	XFW_WINDOW_TYPE_DIALOG = 3,
	XFW_WINDOW_TYPE_TOOLBAR = 4,
	XFW_WINDOW_TYPE_MENU = 5,
	XFW_WINDOW_TYPE_UTILITY = 6,
	XFW_WINDOW_TYPE_SPLASHSCREEN = 7,
} XfwWindowType;

typedef enum {
	XFW_WORKSPACE_CAPABILITIES_NONE = 0,
	XFW_WORKSPACE_CAPABILITIES_ACTIVATE = (1 << 0),
	XFW_WORKSPACE_CAPABILITIES_DEACTIVATE = (1 << 1),
	XFW_WORKSPACE_CAPABILITIES_REMOVE = (1 << 2),
	XFW_WORKSPACE_CAPABILITIES_ASSIGN = (1 << 3)
} XfwWorkspaceCapabilities;

typedef enum {
	XFW_WORKSPACE_STATE_NONE = 0,
	XFW_WORKSPACE_STATE_ACTIVE = (1 << 0),
	XFW_WORKSPACE_STATE_URGENT = (1 << 1),
	XFW_WORKSPACE_STATE_HIDDEN = (1 << 2),
	XFW_WORKSPACE_STATE_VIRTUAL = (1 << 3),
} XfwWorkspaceState;

typedef enum {
	XFW_WORKSPACE_GROUP_CAPABILITIES_NONE = 0,
	XFW_WORKSPACE_GROUP_CAPABILITIES_CREATE_WORKSPACE = (1 << 0),
	XFW_WORKSPACE_GROUP_CAPABILITIES_MOVE_VIEWPORT = (1 << 1),
	XFW_WORKSPACE_GROUP_CAPABILITIES_SET_LAYOUT = (1 << 2),
} XfwWorkspaceGroupCapabilities;

GType xfw_screen_get_type (void);
GType xfw_window_get_type (void);
GType xfw_application_get_type (void);
GType xfw_workspace_get_type (void);
GType xfw_workspace_group_get_type (void);
GType xfw_workspace_manager_get_type (void);
GType xfw_direction_get_type (void);
GType xfw_window_state_get_type (void);
GType xfw_window_capabilities_get_type (void);
GType xfw_window_type_get_type (void);
GType xfw_workspace_state_get_type (void);
GType xfw_workspace_capabilities_get_type (void);
GType xfw_workspace_group_capabilities_get_type (void);

void xfw_set_client_type (XfwClientType client_type);
XfwWindowing xfw_windowing_get (void);

/* XfwScreen */
XfwScreen *xfw_screen_get_default (void);
GList *xfw_screen_get_windows (XfwScreen *screen);
GList *xfw_screen_get_windows_stacked (XfwScreen *screen);
XfwWindow *xfw_screen_get_active_window (XfwScreen *screen);
XfwWorkspaceManager *xfw_screen_get_workspace_manager (XfwScreen *screen);
GList *xfw_screen_get_seats (XfwScreen *screen);
GList *xfw_screen_get_monitors (XfwScreen *screen);
gboolean xfw_screen_get_show_desktop (XfwScreen *screen);
const gchar *xfw_screen_get_keyboard_layout (XfwScreen *screen);
guint xfw_screen_get_keyboard_layout_count (XfwScreen *screen);
const gchar *xfw_screen_get_keyboard_layout_at (XfwScreen *screen, guint index);
void xfw_screen_set_keyboard_layout_async (XfwScreen *screen, guint index,
                                           GCancellable *cancellable,
                                           GAsyncReadyCallback callback,
                                           gpointer user_data);
gboolean xfw_screen_set_keyboard_layout_async_finish (GAsyncResult *res,
                                                      GError **error);
void xfw_screen_set_show_desktop_async (XfwScreen *screen, gboolean show,
                                        GCancellable *cancellable,
                                        GAsyncReadyCallback callback,
                                        gpointer user_data);
gboolean xfw_screen_set_show_desktop_async_finish (GAsyncResult *res,
                                                   GError **error);

/* XfwWindow */
const gchar *xfw_window_get_name (XfwWindow *window);
GdkPixbuf *xfw_window_get_icon (XfwWindow *window, gint size, gint scale);
GIcon *xfw_window_get_gicon (XfwWindow *window);
gboolean xfw_window_icon_is_fallback (XfwWindow *window);
XfwWindowType xfw_window_get_window_type (XfwWindow *window);
XfwWindowState xfw_window_get_state (XfwWindow *window);
XfwWindowCapabilities xfw_window_get_capabilities (XfwWindow *window);
XfwScreen *xfw_window_get_screen (XfwWindow *window);
XfwWorkspace *xfw_window_get_workspace (XfwWindow *window);
XfwApplication *xfw_window_get_application (XfwWindow *window);
gboolean xfw_window_activate (XfwWindow *window, XfwSeat *seat, guint64 event_timestamp, GError **error);
gboolean xfw_window_close (XfwWindow *window, guint64 event_timestamp, GError **error);
gboolean xfw_window_start_move (XfwWindow *window, GError **error);
gboolean xfw_window_start_resize (XfwWindow *window, GError **error);
gboolean xfw_window_set_geometry (XfwWindow *window, const GdkRectangle *rect, GError **error);
gboolean xfw_window_set_button_geometry (XfwWindow *window, GdkSurface *relative_to, const GdkRectangle *rect, GError **error);
void xfw_window_move_to_workspace_async (XfwWindow *window,
                                         XfwWorkspace *workspace,
                                         GCancellable *cancellable,
                                         GAsyncReadyCallback callback,
                                         gpointer user_data);
gboolean xfw_window_move_to_workspace_async_finish (GAsyncResult *res,
                                                    GError **error);
gboolean xfw_window_set_minimized (XfwWindow *window, gboolean is_minimized, GError **error);
gboolean xfw_window_set_maximized (XfwWindow *window, gboolean is_maximized, GError **error);
gboolean xfw_window_set_fullscreen (XfwWindow *window, gboolean is_fullscreen, GError **error);
gboolean xfw_window_set_skip_pager (XfwWindow *window, gboolean is_skip_pager, GError **error);
gboolean xfw_window_set_skip_tasklist (XfwWindow *window, gboolean is_skip_tasklist, GError **error);
void xfw_window_set_pinned_async (XfwWindow *window, gboolean is_pinned,
                                  GCancellable *cancellable,
                                  GAsyncReadyCallback callback,
                                  gpointer user_data);
gboolean xfw_window_set_pinned_async_finish (GAsyncResult *res, GError **error);
gboolean xfw_window_set_shaded (XfwWindow *window, gboolean is_shaded, GError **error);
void xfw_window_set_above_async (XfwWindow *window, gboolean is_above,
                                 GCancellable *cancellable,
                                 GAsyncReadyCallback callback,
                                 gpointer user_data);
gboolean xfw_window_set_above_async_finish (GAsyncResult *res, GError **error);
void xfw_window_set_below_async (XfwWindow *window, gboolean is_below,
                                 GCancellable *cancellable,
                                 GAsyncReadyCallback callback,
                                 gpointer user_data);
gboolean xfw_window_set_below_async_finish (GAsyncResult *res, GError **error);
gboolean xfw_window_is_active (XfwWindow *window);
gboolean xfw_window_is_minimized (XfwWindow *window);
gboolean xfw_window_is_maximized (XfwWindow *window);
gboolean xfw_window_is_fullscreen (XfwWindow *window);
gboolean xfw_window_is_skip_pager (XfwWindow *window);
gboolean xfw_window_is_skip_tasklist (XfwWindow *window);
gboolean xfw_window_is_pinned (XfwWindow *window);
gboolean xfw_window_is_shaded (XfwWindow *window);
gboolean xfw_window_is_above (XfwWindow *window);
gboolean xfw_window_is_below (XfwWindow *window);
gboolean xfw_window_is_urgent (XfwWindow *window);
gboolean xfw_window_is_on_workspace (XfwWindow *window, XfwWorkspace *workspace);
gboolean xfw_window_is_in_viewport (XfwWindow *window, XfwWorkspace *workspace);

/* XfwApplication */
const gchar *xfw_application_get_class_id (XfwApplication *app);
const gchar *xfw_application_get_name (XfwApplication *app);
GdkPixbuf *xfw_application_get_icon (XfwApplication *app, gint size, gint scale);
GIcon *xfw_application_get_gicon (XfwApplication *app);
gboolean xfw_application_icon_is_fallback (XfwApplication *app);
GList *xfw_application_get_windows (XfwApplication *app);
GList *xfw_application_get_instances (XfwApplication *app);
XfwApplicationInstance *xfw_application_get_instance (XfwApplication *app, XfwWindow *window);
gint xfw_application_instance_get_pid (XfwApplicationInstance *instance);
const gchar *xfw_application_instance_get_name (XfwApplicationInstance *instance);
GList *xfw_application_instance_get_windows (XfwApplicationInstance *instance);

/* XfwWorkspace */
const gchar *xfw_workspace_get_id (XfwWorkspace *workspace);
const gchar *xfw_workspace_get_name (XfwWorkspace *workspace);
XfwWorkspaceCapabilities xfw_workspace_get_capabilities (XfwWorkspace *workspace);
XfwWorkspaceState xfw_workspace_get_state (XfwWorkspace *workspace);
guint xfw_workspace_get_number (XfwWorkspace *workspace);
XfwWorkspaceGroup *xfw_workspace_get_workspace_group (XfwWorkspace *workspace);
void xfw_workspace_activate_async (XfwWorkspace *workspace,
                                   GCancellable *cancellable,
                                   GAsyncReadyCallback callback,
                                   gpointer user_data);
gboolean xfw_workspace_activate_async_finish (GAsyncResult *res,
                                              GError **error);
XfwWorkspace *xfw_workspace_get_neighbor (XfwWorkspace *workspace, XfwDirection direction);

/* XfwWorkspaceGroup */
XfwWorkspaceGroupCapabilities xfw_workspace_group_get_capabilities (XfwWorkspaceGroup *group);
guint xfw_workspace_group_get_workspace_count (XfwWorkspaceGroup *group);
GList *xfw_workspace_group_list_workspaces (XfwWorkspaceGroup *group);
XfwWorkspace *xfw_workspace_group_get_active_workspace (XfwWorkspaceGroup *group);
XfwWorkspaceManager *xfw_workspace_group_get_workspace_manager (XfwWorkspaceGroup *group);

/* XfwWorkspaceManager */
GList *xfw_workspace_manager_list_workspace_groups (XfwWorkspaceManager *manager);
GList *xfw_workspace_manager_list_workspaces (XfwWorkspaceManager *manager);

G_END_DECLS

#endif /* __LIBXFCE4WINDOWING_H__ */
