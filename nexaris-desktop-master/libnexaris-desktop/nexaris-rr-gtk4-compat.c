/* nexaris-rr-gtk4-compat.c - no-op implementations of GTK2 X11 window APIs
 * that GTK4 removed. Window filters cannot exist in GTK4, so these
 * functions deliberately do nothing.
 */

#include "nexaris-rr-gtk4-compat.h"

void
gdk_window_add_filter (GdkWindow *window, GdkFilterFunc func, gpointer data)
{
        (void) window;
        (void) func;
        (void) data;
}

void
gdk_window_remove_filter (GdkWindow *window, GdkFilterFunc func, gpointer data)
{
        (void) window;
        (void) func;
        (void) data;
}

guint
gdk_window_get_events (GdkWindow *window)
{
        (void) window;
        return 0;
}

void
gdk_window_set_events (GdkWindow *window, gulong events)
{
        (void) window;
        (void) events;
}

guint
gdk_x11_register_standard_event_type (GdkDisplay *display,
                                      guint    base,
                                      guint    first_event)
{
        (void) display;
        (void) base;
        (void) first_event;
        return 0;
}
