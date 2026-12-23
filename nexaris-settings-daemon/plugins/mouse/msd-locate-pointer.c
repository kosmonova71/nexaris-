/* msd-locate-pointer.c
 *
 * Copyright (C) 2008 Carlos Garnacho  <carlos@imendio.com>
 * Copyright (C) 2026 Nexaris Developer Andrew Power
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301, USA.
 */

#include <gtk/gtk.h>
#include "msd-timeline.h"
#include "msd-locate-pointer.h"

#include <gdk/gdkkeysyms.h>
#ifdef GDK_WINDOWING_X11
#include <gdk/x11/gdkx.h>
#include <X11/Xlib.h>
#include <X11/keysym.h>
#include <X11/Xatom.h>
#include <X11/extensions/Xfixes.h>
#include <X11/extensions/shapeconst.h>
#endif

#define ANIMATION_LENGTH 750
#define WINDOW_SIZE 101
#define N_CIRCLES 4

/* All circles are supposed to be moving when progress
 * reaches 0.5, and each of them are supposed to long
 * for half of the progress, hence the need of 0.5 to
 * get the circles interval, and the multiplication
 * by 2 to know a circle progress */
#define CIRCLES_PROGRESS_INTERVAL (0.5 / N_CIRCLES)
#define CIRCLE_PROGRESS(p) (MIN (1., ((gdouble) (p) * 2.)))

typedef struct MsdLocatePointerData MsdLocatePointerData;

struct MsdLocatePointerData
{
  MsdTimeline *timeline;
  GtkWindow *widget;
  GtkWidget *drawing;

  gdouble progress;
  int pending_x;
  int pending_y;
  gboolean position_pending;
};

static void
locate_pointer_paint (MsdLocatePointerData *data,
		      cairo_t              *cr)
{
  GdkRGBA color;
  gdouble progress, circle_progress;
  gint width, height, i;

  color.red = color.green = color.blue = 0.7;
  color.alpha = 0.;

  progress = data->progress;

  width = gtk_widget_get_width (data->drawing);
  height = gtk_widget_get_height (data->drawing);

  /* GTK4 has no style contexts; use the widget's theme color */
  gtk_widget_get_color (data->drawing, &color);
  if (color.alpha == 0.)
    {
      color.red = color.green = color.blue = 1.;
      color.alpha = 1.;
    }

  cairo_save (cr);
  cairo_set_operator (cr, CAIRO_OPERATOR_SOURCE);
  cairo_set_source_rgba (cr, 1., 1., 1., 0.);
  cairo_paint (cr);

  for (i = 0; i <= N_CIRCLES; i++)
    {
      if (progress < 0.)
	break;

      circle_progress = MIN (1., (progress * 2));
      progress -= CIRCLES_PROGRESS_INTERVAL;

      if (circle_progress >= 1.)
	continue;

      cairo_set_source_rgba (cr,
			     color.red,
			     color.green,
			     color.blue,
			     1 - circle_progress);
      cairo_arc (cr,
		     width / 2,
		     height / 2,
		     circle_progress * width / 2,
		     0, 2 * G_PI);

      cairo_fill (cr);
      cairo_stroke (cr);
    }

  cairo_restore (cr);
}

static gboolean
locate_pointer_draw_cb (GtkDrawingArea *area,
			cairo_t       *cr,
			gint           width,
			gint           height,
			gpointer       user_data)
{
  MsdLocatePointerData *data = user_data;

  (void) width;
  (void) height;

  locate_pointer_paint (data, cr);

  return FALSE;
}

/* GTK4 has no override-redirect windows: position the OSD window and
 * make it click-through using X11 on the window's surface. */
static void
position_locate_pointer_window (MsdLocatePointerData *data)
{
#ifdef GDK_WINDOWING_X11
  GdkDisplay *display;
  GdkSurface *surface;
  Display *xdpy;
  Window xid;

  if (!data->position_pending)
    return;

  data->position_pending = FALSE;

  display = gtk_widget_get_display (GTK_WIDGET (data->widget));
  surface = gtk_native_get_surface (GTK_NATIVE (data->widget));
  if (surface == NULL || !GDK_IS_X11_SURFACE (surface))
    return;

  xid = gdk_x11_surface_get_xid (surface);
  xdpy = GDK_DISPLAY_XDISPLAY (display);

  XMoveResizeWindow (xdpy, xid,
                     data->pending_x - WINDOW_SIZE / 2,
                     data->pending_y - WINDOW_SIZE / 2,
                     WINDOW_SIZE, WINDOW_SIZE);

  /* keep above + out of taskbar/pager */
  {
    Atom state = XInternAtom (xdpy, "_NET_WM_STATE", False);
    Atom above = XInternAtom (xdpy, "_NET_WM_STATE_ABOVE", False);
    Atom skip_taskbar = XInternAtom (xdpy, "_NET_WM_STATE_SKIP_TASKBAR", False);
    Atom skip_pager = XInternAtom (xdpy, "_NET_WM_STATE_SKIP_PAGER", False);
    Atom states[3];
    int n = 0;

    states[n++] = above;
    states[n++] = skip_taskbar;
    states[n++] = skip_pager;
    XChangeProperty (xdpy, xid, state,
                     XA_ATOM, 32, PropModeReplace,
                     (unsigned char *) states, n);
  }

  /* clicks pass through the overlay */
  {
    XserverRegion empty = XFixesCreateRegion (xdpy, NULL, 0);

    XFixesSetWindowShapeRegion (xdpy, xid, ShapeInput, 0, 0, empty);
    XFixesDestroyRegion (xdpy, empty);
  }
#endif /* GDK_WINDOWING_X11 */
}

static void
pointer_position (int *x, int *y)
{
#ifdef GDK_WINDOWING_X11
  GdkDisplay *display = gdk_display_get_default ();

  if (GDK_IS_X11_DISPLAY (display)) {
    Window root = XDefaultRootWindow (GDK_DISPLAY_XDISPLAY (display));
    Window child;
    int rx, ry, wx, wy;
    unsigned int mask;

    XQueryPointer (GDK_DISPLAY_XDISPLAY (display), root,
                   &root, &child, &rx, &ry, &wx, &wy, &mask);
    *x = rx;
    *y = ry;
    return;
  }
#endif /* GDK_WINDOWING_X11 */
  *x = *y = 0;
}

static void
timeline_frame_cb (MsdTimeline *timeline G_GNUC_UNUSED,
		   gdouble      progress,
		   gpointer     user_data)
{
  MsdLocatePointerData *data = (MsdLocatePointerData *) user_data;
  int cursor_x, cursor_y;

  if (gdk_display_is_composited (gtk_widget_get_display (GTK_WIDGET (data->widget))))
    {
      gtk_widget_queue_draw (data->drawing);
      data->progress = progress;
    }
  else if (progress >= data->progress + CIRCLES_PROGRESS_INTERVAL)
    {
      /* only invalidate window each circle interval */
      gtk_widget_queue_draw (data->drawing);
      data->progress += CIRCLES_PROGRESS_INTERVAL;
    }

  pointer_position (&cursor_x, &cursor_y);

#ifdef GDK_WINDOWING_X11
  data->pending_x = cursor_x;
  data->pending_y = cursor_y;
  position_locate_pointer_window (data);
#endif /* GDK_WINDOWING_X11 */
}

static void
timeline_finished_cb (MsdTimeline *timeline G_GNUC_UNUSED,
		      gpointer     user_data)
{
  MsdLocatePointerData *data = (MsdLocatePointerData *) user_data;

  /* hide window */
  gtk_widget_set_visible (GTK_WIDGET (data->widget), FALSE);
}

static MsdLocatePointerData *
msd_locate_pointer_data_new (void)
{
  MsdLocatePointerData *data;

  data = g_new0 (MsdLocatePointerData, 1);

  data->widget = GTK_WINDOW (gtk_window_new ());
  gtk_window_set_decorated (data->widget, FALSE);
  gtk_window_set_default_size (data->widget, WINDOW_SIZE, WINDOW_SIZE);
  gtk_window_set_resizable (data->widget, FALSE);

  data->drawing = gtk_drawing_area_new ();
  gtk_widget_set_hexpand (data->drawing, TRUE);
  gtk_widget_set_vexpand (data->drawing, TRUE);
  gtk_window_set_child (data->widget, data->drawing);

  /* GTK4 removed the "draw" signal; use the drawing area's draw func. */
  gtk_drawing_area_set_draw_func (GTK_DRAWING_AREA (data->drawing),
                                  (GtkDrawingAreaDrawFunc) locate_pointer_draw_cb,
                                  data, NULL);
  g_signal_connect (data->widget, "map",
		    G_CALLBACK (position_locate_pointer_window), data);

  data->timeline = msd_timeline_new (ANIMATION_LENGTH);
  g_signal_connect (data->timeline, "frame",
		    G_CALLBACK (timeline_frame_cb), data);
  g_signal_connect (data->timeline, "finished",
		    G_CALLBACK (timeline_finished_cb), data);

  return data;
}

void
msd_locate_pointer (GdkDisplay *display G_GNUC_UNUSED)
{
  static MsdLocatePointerData *data = NULL;

  if (data == NULL)
    {
      data = msd_locate_pointer_data_new ();
    }

  msd_timeline_pause (data->timeline);
  msd_timeline_rewind (data->timeline);

  data->progress = 0.;

  {
    int cursor_x, cursor_y;

    pointer_position (&cursor_x, &cursor_y);

    data->pending_x = cursor_x;
    data->pending_y = cursor_y;
    data->position_pending = TRUE;
  }

  gtk_window_present (data->widget);

  msd_timeline_start (data->timeline);
}

#ifdef GDK_WINDOWING_X11
/* GTK4 has no Gdk event filters: a private X connection grabs the
 * Control keys with a synchronous keyboard grab and a helper thread
 * performs the XAllowEvents dance, marshaling the actual locate-pointer
 * call to the main context. */

#define KEYBOARD_GROUP_SHIFT 13
#define KEYBOARD_GROUP_MASK ((1 << 13) | (1 << 14))

static gboolean
locate_pointer_deliver_cb (gpointer user_data)
{
  msd_locate_pointer (gdk_display_get_default ());
  return G_SOURCE_REMOVE;
}

static int
translate_key_event (Display *dpy, XKeyEvent *xkey, guint *keyval_out)
{
  guint keyval;
  gint group;

  group = (xkey->state & KEYBOARD_GROUP_MASK) >> KEYBOARD_GROUP_SHIFT;

  if (!gdk_display_translate_key (gdk_display_get_default (),
                                   xkey->keycode,
                                   xkey->state,
                                   group,
                                   &keyval, NULL, NULL, NULL))
    return FALSE;

  *keyval_out = keyval;
  return TRUE;
}

static gpointer
locate_pointer_events_thread (gpointer user_data)
{
  Display *dpy = user_data;
  int fd = ConnectionNumber (dpy);
  struct timeval tv;
  fd_set fds;

  for (;;) {
    FD_ZERO (&fds);
    FD_SET (fd, &fds);
    tv.tv_sec = 0;
    tv.tv_usec = 100 * 1000;
    if (select (fd + 1, &fds, NULL, NULL, &tv) <= 0)
      continue;

    while (XPending (dpy) > 0) {
      XEvent xevent;

      XNextEvent (dpy, &xevent);

      if (xevent.xany.type == KeyPress || xevent.xany.type == KeyRelease)
        {
          guint keyval;

          if (!translate_key_event (dpy, &xevent.xkey, &keyval))
            continue;

          if (keyval == GDK_KEY_Control_L || keyval == GDK_KEY_Control_R)
            {
              if (xevent.xany.type == KeyRelease)
                {
                  XAllowEvents (dpy, AsyncKeyboard, xevent.xkey.time);
                  g_main_context_invoke (NULL, locate_pointer_deliver_cb, NULL);
                }
              else
                {
                  XAllowEvents (dpy, SyncKeyboard, xevent.xkey.time);
                }
            }
          else
            {
              XAllowEvents (dpy, ReplayKeyboard, xevent.xkey.time);
              XUngrabButton (dpy, AnyButton, AnyModifier, xevent.xany.window);
              XUngrabKeyboard (dpy, xevent.xkey.time);
            }
        }
      else if (xevent.xany.type == ButtonPress)
        {
          XAllowEvents (dpy, ReplayPointer, xevent.xbutton.time);
          XUngrabButton (dpy, AnyButton, AnyModifier, xevent.xany.window);
          XUngrabKeyboard (dpy, xevent.xbutton.time);
        }
    }
  }

  return NULL;
}

static void
set_locate_pointer (void)
{
  GdkKeymapKey *keys;
  GdkDisplay *display;
  Display *xdpy;
  int n_keys;
  gboolean has_entries = FALSE;
  static const guint keyvals[] = { GDK_KEY_Control_L, GDK_KEY_Control_R };
  unsigned int i, j;
  Window xroot;

  display = gdk_display_get_default ();

  if (!GDK_IS_X11_DISPLAY (display))
    return;

  xdpy = XOpenDisplay (DisplayString (GDK_DISPLAY_XDISPLAY (display)));
  if (xdpy == NULL)
    return;

  xroot = XDefaultRootWindow (xdpy);

  /* receive the grabbed-key events on our private connection */
  {
    XWindowAttributes atts;

    XGetWindowAttributes (xdpy, xroot, &atts);
    XSelectInput (xdpy, xroot,
                  atts.your_event_mask |
                  KeyPressMask | KeyReleaseMask | ButtonPressMask);
  }

  for (i = 0; i < G_N_ELEMENTS (keyvals); ++i)
    {
      if (gdk_display_map_keyval (display,
                                   keyvals[i],
                                   &keys,
                                   &n_keys))
        {
          has_entries = TRUE;
          for (j = 0; j < n_keys; ++j)
            {
              XGrabKey (xdpy,
                        keys[j].keycode,
                        0,
                        xroot,
                        False,
                        GrabModeAsync,
                        GrabModeSync);
              XGrabKey (xdpy,
                        keys[j].keycode,
                        LockMask,
                        xroot,
                        False,
                        GrabModeAsync,
                        GrabModeSync);
              XGrabKey (xdpy,
                        keys[j].keycode,
                        Mod2Mask,
                        xroot,
                        False,
                        GrabModeAsync,
                        GrabModeSync);
              XGrabKey (xdpy,
                        keys[j].keycode,
                        Mod4Mask,
                        xroot,
                        False,
                        GrabModeAsync,
                        GrabModeSync);
            }
          g_free (keys);
        }
    }

  if (has_entries)
    {
      GThread *thread = g_thread_new ("msd-locate-pointer-events",
                                      locate_pointer_events_thread,
                                      xdpy);

      (void) thread; /* runs for the lifetime of the process */
    }
  else
    {
      XCloseDisplay (xdpy);
    }
}
#endif /* GDK_WINDOWING_X11 */

int
main (int argc, char *argv[])
{
#ifdef GDK_WINDOWING_X11
  gtk_init ();
#else
  (void) argc;
  (void) argv;
#endif

#ifdef GDK_WINDOWING_X11
  set_locate_pointer ();

  {
    g_autoptr(GMainLoop) loop = g_main_loop_new (NULL, FALSE);

    g_main_loop_run (loop);
  }
#endif

  return 0;
}
