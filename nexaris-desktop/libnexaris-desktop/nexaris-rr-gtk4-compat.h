/* nexaris-rr-gtk4-compat.h - GTK4 compatibility shims for the RandR port
 *
 * GTK4 removed several X11-era APIs that the upstream NexarisRR code uses:
 * GdkWindow, GDK_WINDOW_XID, the window filter API (gdk_window_add_filter,
 * gdk_window_remove_filter, gdk_window_set_events), gdk_x11_register_standard_event_type,
 * and GdkScreen/GDK_TYPE_SCREEN. This header provides type aliases and
 * macros so the ported sources compile; the removed window-filter helpers
 * are stubbed out in nexaris-rr-gtk4-compat.c (GTK4 has no window filters).
 */

#ifndef Nexaris_RR_GTK4_COMPAT_H
#define Nexaris_RR_GTK4_COMPAT_H

#include <gdk/gdk.h>
#include <gdk/x11/gdkx.h>
#include <X11/Xlib.h>

/* GdkWindow was removed in GTK4; GdkSurface is the equivalent. */
#ifndef GdkWindow
typedef GdkSurface GdkWindow;
#endif

/* GTK3 GDK_WINDOW_XID -> GTK4 surface xid (X11 backend). */
#ifndef GDK_WINDOW_XID
#define GDK_WINDOW_XID(surface) (gdk_x11_surface_get_xid ((GdkSurface *) (surface)))
#endif

/* GdkFilterReturn, removed with the window filter API. */
#ifndef GdkFilterReturn
typedef enum {
    GDK_FILTER_CONTINUE,
    GDK_FILTER_REMOVE
} GdkFilterReturn;
#endif

/* GdkXEvent was removed; XEvent is the underlying type. */
#ifndef GdkXEvent
typedef XEvent GdkXEvent;
#endif

/* GdkFilterFunc, removed with the window filter API. */
#ifndef GdkFilterFunc
typedef GdkWindow *(*GdkFilterFunc) (GdkWindow *window,
                                     GdkEvent *event,
                                     gpointer data);
#endif

/* gdk_screen_get_display()/gdk_screen_get_root_window() were removed;
 * GdkScreen is an alias for GdkDisplay in the GTK4 port of nexaris-rr.h. */
#define gdk_screen_get_display(screen) ((GdkDisplay *) (screen))
#define gdk_screen_get_root_window(screen) ((GdkWindow *) NULL)

/* Declarations of the removed window-filter helpers; implemented as
 * no-ops in nexaris-rr-gtk4-compat.c. */
void gdk_window_add_filter (GdkWindow *window, GdkFilterFunc func, gpointer data);
void gdk_window_remove_filter (GdkWindow *window, GdkFilterFunc func, gpointer data);
guint gdk_window_get_events (GdkWindow *window);
void gdk_window_set_events (GdkWindow *window, gulong events);
guint gdk_x11_register_standard_event_type (GdkDisplay *display,
                                            guint    base,
                                            guint    first_event);

#endif /* Nexaris_RR_GTK4_COMPAT_H */

/* gdk_x11_display_get_xdisplay() replacement for the old
 * GDK_DISPLAY_GET_XDISPLAY_REPLACEMENT macro. */
#ifndef GDK_DISPLAY_GET_XDISPLAY_REPLACEMENT
#define GDK_DISPLAY_GET_XDISPLAY_REPLACEMENT(dpy) \
	((Display *) gdk_x11_display_get_xdisplay ((GdkDisplay *) (dpy)))
#endif
