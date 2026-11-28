/* Marco interface for talking to GTK+ UI module */

/*
 * Copyright (C) 2002 Havoc Pennington
 * stock icon code Copyright (C) 2002 Jorn Baayen <jorn@nl.linux.org>
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License as
 * published by the Free Software Foundation; either version 2 of the
 * License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA
 * 02110-1301, USA.
 */

#include <config.h>
#include "prefs.h"
#include "ui.h"
#include "frames.h"
#include "util.h"
#include "menu.h"
#include "core.h"
#include "theme.h"

#include <string.h>
#include <stdlib.h>

#include <cairo-xlib.h>
#include <gio/gdesktopappinfo.h>


struct _MetaUI {
	Display* xdisplay;
	Screen* xscreen;
	MetaFrames* frames;

	/* For double-click tracking */
	guint button_click_number;
	Window button_click_window;
	int button_click_x;
	int button_click_y;
	guint32 button_click_time;
};

void meta_ui_init(int* argc, char*** argv)
{
	(void) argc;
	(void) argv;

	if (!gtk_init_check ())
	{
		meta_fatal ("Unable to open X display %s\n", g_getenv ("DISPLAY"));
	}
}

Display* meta_ui_get_display(void)
{
  /* GTK4 has no X event filter API, so the WM core can no longer share
   * GDK's X connection (both sides would race on XNextEvent). Give the
   * core its own connection; GDK keeps its own for GTK widgets
   * (menus, popups, icon themes).
   */
  static Display *wm_display = NULL;

  if (wm_display == NULL)
    {
      const char *display_name = g_getenv ("DISPLAY");

      wm_display = XOpenDisplay (display_name);
      if (wm_display == NULL)
        meta_fatal ("Unable to open X display %s for WM core\n",
                    display_name ? display_name : XDisplayName (NULL));
    }

  return wm_display;
}

/* GTK4 removed the GDK event filter API, so the WM core now reads X
 * events itself on a private connection (meta_ui_get_display) and
 * routes them to frames.c directly. The event-func registration API
 * is kept for ABI compatibility but is a no-op here.
 */

void
meta_ui_add_event_func (Display       *xdisplay,
                        MetaEventFunc  func,
                        gpointer       data)
{
}

void
meta_ui_remove_event_func (Display       *xdisplay,
                           MetaEventFunc  func,
                           gpointer       data)
{
}

MetaUI*
meta_ui_new (Display *xdisplay,
             Screen  *screen)
{
  MetaUI *ui;

  ui = g_new0 (MetaUI, 1);
  ui->xdisplay = xdisplay;
  ui->xscreen = screen;

  /* The MetaFrames widget is never mapped; it only exists to provide
   * style contexts and a Pango context for the frame windows, which
   * are plain X windows managed through the core event pump.
   */
  ui->frames = meta_frames_new (xdisplay);

  return ui;
}

void
meta_ui_free (MetaUI *ui)
{
  g_object_unref (ui->frames);
  g_free (ui);
}

gboolean
meta_ui_handle_frame_event (MetaUI *ui,
                            XEvent *xevent)
{
  return meta_frames_handle_event (ui->frames, xevent);
}

void
meta_ui_get_frame_borders (MetaUI *ui,
                           Window frame_xwindow,
                           MetaFrameBorders *borders)
{
  meta_frames_get_borders (ui->frames, frame_xwindow, borders);
}

void
meta_ui_get_corner_radiuses (MetaUI *ui,
                             Window  xwindow,
                             float  *top_left,
                             float  *top_right,
                             float  *bottom_left,
                             float  *bottom_right)
{
  meta_frames_get_corner_radiuses (ui->frames, xwindow,
                                   top_left, top_right,
                                   bottom_left, bottom_right);
}

static int
xvisual_depth (Display *xdisplay,
               Visual  *xvisual)
{
  XVisualInfo vinfo;
  XVisualInfo *vinfo_ret;
  int nitems = 0;
  int depth;

  memset (&vinfo, 0, sizeof (vinfo));
  vinfo.visualid = xvisual->visualid;

  vinfo_ret = XGetVisualInfo (xdisplay, VisualIDMask, &vinfo, &nitems);
  if (vinfo_ret == NULL || nitems == 0)
    return CopyFromParent;

  depth = vinfo_ret->depth;
  XFree (vinfo_ret);

  return depth;
}

static void
set_background_none (Display *xdisplay,
                     Window   xwindow)
{
  XSetWindowAttributes attrs;

  attrs.background_pixmap = None;
  XChangeWindowAttributes (xdisplay, xwindow,
                           CWBackPixmap, &attrs);
}

Window
meta_ui_create_frame_window (MetaUI *ui,
                             Display *xdisplay,
                             Visual *xvisual,
		     gint x,
		     gint y,
		     gint width,
		     gint height)
{
  XSetWindowAttributes attrs;
  Window xwindow;
  Visual *visual;
  int depth;
  unsigned long valuemask;
  int screen = DefaultScreen (xdisplay);

  /* Frame windows are plain X windows parented to the root window;
   * they are drawn by frames.c via cairo-xlib and driven by the core
   * event pump, not by GDK.
   */
  if (!xvisual)
    {
      visual = CopyFromParent;
      depth = CopyFromParent;
    }
  else
    {
      visual = xvisual;
      depth = xvisual_depth (xdisplay, xvisual);
    }

  memset (&attrs, 0, sizeof (attrs));

  /* frame.c is going to replace the event mask immediately, but
   * we still have to set it here so the X server delivers events.
   */
  attrs.event_mask =
    ExposureMask | ButtonPressMask | ButtonReleaseMask |
    PointerMotionMask | EnterWindowMask | LeaveWindowMask |
    FocusChangeMask;
  attrs.background_pixmap = None;
  attrs.border_pixmap = None;
  attrs.override_redirect = FALSE;

  valuemask = CWEventMask | CWBackPixmap | CWBorderPixmap |
              CWOverrideRedirect;

  xwindow = XCreateWindow (xdisplay,
                           RootWindow (xdisplay, screen),
                           x, y, width, height, 0,
                           depth, InputOutput,
                           visual,
                           valuemask, &attrs);

  set_background_none (xdisplay, xwindow);

  meta_frames_manage_window (ui->frames, xwindow);

  return xwindow;
}

void
meta_ui_destroy_frame_window (MetaUI *ui,
			      Window  xwindow)
{
  meta_frames_unmanage_window (ui->frames, xwindow);
}

void
meta_ui_move_resize_frame (MetaUI *ui,
			   Window frame,
			   int x,
			   int y,
			   int width,
			   int height)
{
  meta_frames_move_resize_frame (ui->frames, frame, x, y, width, height);
}

void
meta_ui_map_frame   (MetaUI *ui,
                     Window  xwindow)
{
  XMapWindow (ui->xdisplay, xwindow);
}

void
meta_ui_unmap_frame (MetaUI *ui,
                     Window  xwindow)
{
  XUnmapWindow (ui->xdisplay, xwindow);
}

void
meta_ui_update_frame_style (MetaUI *ui,
                            Window  xwindow)
{
  meta_frames_update_frame_style (ui->frames, xwindow);
}

void
meta_ui_repaint_frame (MetaUI *ui,
                       Window xwindow)
{
  meta_frames_repaint_frame (ui->frames, xwindow);
}

void
meta_ui_apply_frame_shape  (MetaUI      *ui,
                            MetaDisplay *display,
                            Window       xwindow,
                            int          new_window_width,
                            int          new_window_height,
                            gboolean     window_has_shape)
{
  meta_frames_apply_shapes (ui->frames, display, xwindow,
                            new_window_width, new_window_height,
                            window_has_shape);
}

cairo_region_t *
meta_ui_get_frame_bounds (MetaUI *ui,
                          Window  xwindow,
                          int     window_width,
                          int     window_height)
{
  return meta_frames_get_frame_bounds (ui->frames,
                                       xwindow,
                                       window_width,
                                       window_height);
}

void
meta_ui_queue_frame_draw (MetaUI *ui,
                          Window xwindow)
{
  meta_frames_queue_draw (ui->frames, xwindow);
}

void
meta_ui_set_frame_title (MetaUI     *ui,
                         Window      xwindow,
                         const char *title)
{
  meta_frames_set_title (ui->frames, xwindow, title);
}

MetaWindowMenu*
meta_ui_window_menu_new  (MetaUI             *ui,
                          Window              client_xwindow,
                          MetaMenuOp          ops,
                          MetaMenuOp          insensitive,
                          unsigned long       active_workspace,
                          int                 n_workspaces,
                          MetaWindowMenuFunc  func,
                          gpointer            data)
{
  return meta_window_menu_new (ui->frames,
                               ops, insensitive,
                               client_xwindow,
                               active_workspace,
                               n_workspaces,
                               func, data);
}

void
meta_ui_window_menu_popup (MetaWindowMenu     *menu,
                           int                 root_x,
                           int                 root_y,
                           int                 button,
                           guint32             timestamp)
{
  meta_window_menu_popup (menu, root_x, root_y, button, timestamp);
}

void
meta_ui_window_menu_free (MetaWindowMenu *menu)
{
  meta_window_menu_free (menu);
}

GdkPixbuf*
meta_gdk_pixbuf_get_from_pixmap (GdkPixbuf   *dest,
                                 Pixmap       xpixmap,
                                 int          src_x,
                                 int          src_y,
                                 int          dest_x,
                                 int          dest_y,
                                 int          width,
                                 int          height)
{
  cairo_surface_t *surface;
  Display *display;
  Window root_return;
  int x_ret, y_ret;
  unsigned int w_ret, h_ret, bw_ret, depth_ret;
  XWindowAttributes attrs;
  GdkPixbuf *retval;

  /* The pixmaps we read belong to the WM core connection. */
  display = meta_ui_get_display ();

  if (!XGetGeometry (display, xpixmap, &root_return,
                     &x_ret, &y_ret, &w_ret, &h_ret, &bw_ret, &depth_ret))
    return NULL;

  if (depth_ret == 1)
    {
      surface = cairo_xlib_surface_create_for_bitmap (display,
                                                      xpixmap,
                                                      ScreenOfDisplay (display, DefaultScreen (display)),
                                                      w_ret,
                                                      h_ret);
    }
  else
    {
      if (!XGetWindowAttributes (display, root_return, &attrs))
        return NULL;

      surface = cairo_xlib_surface_create (display,
                                           xpixmap,
                                           attrs.visual,
                                           w_ret, h_ret);
    }

  retval = gdk_pixbuf_get_from_surface (surface,
                                        src_x,
                                        src_y,
                                        width,
                                        height);
  cairo_surface_destroy (surface);

  return retval;
}

void
meta_ui_push_delay_exposes (MetaUI *ui)
{
  meta_frames_push_delay_exposes (ui->frames);
}

void
meta_ui_pop_delay_exposes  (MetaUI *ui)
{
  meta_frames_pop_delay_exposes (ui->frames);
}

static GdkPixbuf *
icon_paintable_to_pixbuf (GtkIconPaintable *paintable,
                          int               size,
                          int               scale)
{
  GFile *file;
  GdkPixbuf *pixbuf = NULL;
  const char *path;

  file = gtk_icon_paintable_get_file (paintable);
  g_object_unref (paintable);

  if (file == NULL)
    return NULL;

  path = g_file_get_path (file);
  if (path != NULL)
    pixbuf = gdk_pixbuf_new_from_file_at_scale (path,
                                                size * scale,
                                                size * scale,
                                                TRUE,
                                                NULL);
  g_object_unref (file);

  return pixbuf;
}

static GtkIconTheme *
meta_ui_icon_theme (void)
{
  return gtk_icon_theme_get_for_display (gdk_display_get_default ());
}

static GdkPixbuf *
load_default_window_icon (int size, int scale)
{
  GtkIconTheme *theme = meta_ui_icon_theme ();
  const char *icon_name;
  GtkIconPaintable *paintable;

  if (gtk_icon_theme_has_icon (theme, META_DEFAULT_ICON_NAME))
    icon_name = META_DEFAULT_ICON_NAME;
  else
    icon_name = "image-missing";

  paintable = gtk_icon_theme_lookup_icon (theme, icon_name, NULL,
                                          size, scale,
                                          GTK_TEXT_DIR_LTR,
                                          GTK_ICON_LOOKUP_NONE);

  return icon_paintable_to_pixbuf (paintable, size, scale);
}

GdkPixbuf*
meta_ui_get_default_window_icon (MetaUI *ui)
{
  static GdkPixbuf *default_icon = NULL;
  static int icon_size = 0;
  int current_icon_size = meta_prefs_get_icon_size();

  int scale;
  if (default_icon == NULL || current_icon_size != icon_size)
    {
      scale = 1; /* X11 frame windows have no toolkit scale factor */
      default_icon = load_default_window_icon (current_icon_size, scale);
      g_assert (default_icon);
      icon_size = current_icon_size;
    }

  g_object_ref (G_OBJECT (default_icon));

  return default_icon;
}

GdkPixbuf*
meta_ui_get_default_mini_icon (MetaUI *ui)
{
  static GdkPixbuf *default_icon = NULL;
  int scale;

  if (default_icon == NULL)
    {
      scale = 1; /* X11 frame windows have no toolkit scale factor */
      default_icon = load_default_window_icon (META_MINI_ICON_WIDTH, scale);
      g_assert (default_icon);
    }

  g_object_ref (G_OBJECT (default_icon));

  return default_icon;
}

static GdkPixbuf *
load_window_icon_from_desktop_id (char *desktop_id, int size, int scale)
{
  GtkIconTheme *theme = meta_ui_icon_theme ();
  GdkPixbuf *pixbuf = NULL;

  GDesktopAppInfo *info;
  GIcon *gicon;
  GtkIconPaintable *paintable;

  if (desktop_id == NULL || !g_str_has_suffix (desktop_id, ".desktop"))
    return NULL;

  info = g_desktop_app_info_new (desktop_id);
  if (info == NULL)
    return NULL;

  gicon = g_app_info_get_icon (G_APP_INFO (info));
  if (gicon != NULL)
    {
      paintable = gtk_icon_theme_lookup_by_gicon (theme, gicon,
                                                size, scale,
                                                GTK_TEXT_DIR_LTR,
                                                GTK_ICON_LOOKUP_FORCE_SYMBOLIC);
      if (paintable)
        pixbuf = icon_paintable_to_pixbuf (paintable, size, scale);
    }

  g_object_unref (info);

  return pixbuf;
}

GdkPixbuf*
meta_ui_get_window_icon_from_desktop_id (MetaUI *ui, char *desktop_id)
{
  int scale;
  int size;

  scale = 1; /* X11 frame windows have no toolkit scale factor */
  size = meta_prefs_get_icon_size() / scale;

  return load_window_icon_from_desktop_id (desktop_id, size, scale);
}

GdkPixbuf*
meta_ui_get_mini_icon_from_desktop_id (MetaUI *ui, char *desktop_id)
{
  int scale;
  int size;

  scale = 1; /* X11 frame windows have no toolkit scale factor */
  size = META_MINI_ICON_WIDTH / scale;

  return load_window_icon_from_desktop_id (desktop_id, size, scale);
}

gboolean
meta_ui_window_should_not_cause_focus (Display *xdisplay,
                                       Window   xwindow)
{
  XWindowAttributes attrs;

  /* We shouldn't cause focus if we're an override redirect
   * toplevel which is not foreign: that is exactly the class of
   * windows GTK4 popups/menus use, and what GDK used to report
   * as GDK_WINDOW_TEMP.
   */
  if (!XGetWindowAttributes (xdisplay, xwindow, &attrs))
    return FALSE;

  if (!attrs.override_redirect)
    return FALSE;

  {
    Window root_win, parent, *children = NULL;
    unsigned int nchildren;

    if (!XQueryTree (xdisplay, xwindow, &root_win, &parent,
                     &children, &nchildren))
      return FALSE;
    if (children)
      XFree (children);

    return parent == root_win;
  }
}

void
meta_ui_theme_get_frame_borders (MetaUI           *ui,
                                 MetaFrameType     type,
                                 MetaFrameFlags    flags,
                                 MetaFrameBorders *borders)
{
  int text_height;
  PangoFontDescription *free_font_desc = NULL;
  PangoContext *context;
  const PangoFontDescription *font_desc;

  if (meta_ui_have_a_theme ())
    {
      context = gtk_widget_get_pango_context (GTK_WIDGET (ui->frames));
      font_desc = meta_prefs_get_titlebar_font ();

      if (!font_desc)
        {
          free_font_desc = meta_gtk_widget_get_font_desc (GTK_WIDGET (ui->frames),
                                                          1.0,
                                                          NULL);
          font_desc = (const PangoFontDescription *) free_font_desc;
        }

      text_height = meta_pango_font_desc_get_text_height (font_desc, context);

      meta_theme_get_frame_borders (meta_theme_get_current (),
                                    type, text_height, flags,
                                    borders);

      if (free_font_desc)
        pango_font_description_free (free_font_desc);
    }
  else
    {
      meta_frame_borders_clear (borders);
    }

}

void
meta_ui_set_current_theme (const char *name,
                           gboolean    force_reload)
{
  meta_theme_set_current (name, force_reload);
  meta_invalidate_default_icons ();
}

gboolean
meta_ui_have_a_theme (void)
{
  return meta_theme_get_current () != NULL;
}

/* GTK4's GdkModifierType no longer has MOD1-MOD5 or RELEASE bits, so
 * gtk_accelerator_parse() cannot express all of MATE's virtual
 * modifiers. Parse the accelerator string ourselves instead; the
 * syntax is the same one gtk_accelerator_name() produced
 * ("<Control><Alt>F1", "Mod4+Left", ...).
 */

typedef struct
{
  const char          *name;
  MetaVirtualModifier  mask;
} AccelModifierName;

static const AccelModifierName accel_modifier_names[] =
{
  { "shift",    META_VIRTUAL_SHIFT_MASK    },
  { "control",  META_VIRTUAL_CONTROL_MASK  },
  { "primary",  META_VIRTUAL_CONTROL_MASK  },
  { "mod1",     META_VIRTUAL_ALT_MASK      },
  { "alt",      META_VIRTUAL_ALT_MASK      },
  { "mod2",     META_VIRTUAL_MOD2_MASK     },
  { "mod3",     META_VIRTUAL_MOD3_MASK     },
  { "mod4",     META_VIRTUAL_MOD4_MASK     },
  { "mod5",     META_VIRTUAL_MOD5_MASK     },
  { "super",    META_VIRTUAL_SUPER_MASK    },
  { "hyper",    META_VIRTUAL_HYPER_MASK    },
  { "meta",     META_VIRTUAL_META_MASK     },
  /* "lock" is ignored, matching the old code */
};

static gboolean
accel_token_is_modifier (const char          *token,
                         MetaVirtualModifier *mask)
{
  gsize i;

  for (i = 0; i < G_N_ELEMENTS (accel_modifier_names); i++)
    {
      if (g_ascii_strcasecmp (token, accel_modifier_names[i].name) == 0)
        {
          *mask |= accel_modifier_names[i].mask;
          return TRUE;
        }
    }

  if (g_ascii_strcasecmp (token, "lock") == 0)
    return TRUE;

  return FALSE;
}

static gboolean
meta_ui_accelerator_parse_virtual (const char          *accel,
                                   guint               *keysym,
                                   MetaVirtualModifier *mask)
{
  char *copy, *p, *token, *saveptr = NULL;
  const char *key_name = NULL;
  gboolean ok = FALSE;

  *keysym = 0;
  *mask = 0;

  /* Turn "<Control><Alt>F1" / "Mod4+Left" into plain tokens */
  copy = g_strdup (accel);
  for (p = copy; *p; p++)
    {
      if (*p == '<' || *p == '>' || *p == '+')
        *p = ' ';
    }

  for (token = strtok_r (copy, " \t", &saveptr);
       token != NULL;
       token = strtok_r (NULL, " \t", &saveptr))
    {
      MetaVirtualModifier token_mask = 0;

      if (g_ascii_strcasecmp (token, "release") == 0)
        goto out; /* the old code rejected RELEASE too */

      if (accel_token_is_modifier (token, &token_mask))
        {
          *mask |= token_mask;
          continue;
        }

      if (key_name != NULL)
        goto out; /* more than one non-modifier token */

      key_name = token;
    }

  if (key_name != NULL)
    {
      *keysym = gdk_keyval_from_name (key_name);
      ok = *keysym != GDK_KEY_VoidSymbol;
    }

out:
  g_free (copy);
  return ok;
}

gboolean
meta_ui_parse_accelerator (const char          *accel,
                           unsigned int        *keysym,
                           unsigned int        *keycode,
                           MetaVirtualModifier *mask)
{
  guint gdk_sym = 0;

  *keysym = 0;
  *keycode = 0;
  *mask = 0;

  if (!accel[0] || strcmp (accel, "disabled") == 0)
    return TRUE;

  if (accel[0] == '0' && accel[1] == 'x')
    {
      *keycode = (guint) strtoul (accel, NULL, 16);
      return *keycode != 0;
    }

  if (!meta_ui_accelerator_parse_virtual (accel, &gdk_sym, mask))
    return FALSE;

  *keysym = gdk_sym;
  return TRUE;
}

/* Caller responsible for freeing return string of meta_ui_accelerator_name! */
gchar*
meta_ui_accelerator_name  (unsigned int        keysym,
                           MetaVirtualModifier mask)
{
  static const struct { MetaVirtualModifier mask; const char *name; } emit[] =
  {
    { META_VIRTUAL_SHIFT_MASK,   "Shift"   },
    { META_VIRTUAL_CONTROL_MASK, "Control" },
    { META_VIRTUAL_ALT_MASK,     "Mod1"    },
    { META_VIRTUAL_MOD2_MASK,    "Mod2"    },
    { META_VIRTUAL_MOD3_MASK,    "Mod3"    },
    { META_VIRTUAL_MOD4_MASK,    "Mod4"    },
    { META_VIRTUAL_MOD5_MASK,    "Mod5"    },
    { META_VIRTUAL_SUPER_MASK,   "Super"   },
    { META_VIRTUAL_HYPER_MASK,   "Hyper"   },
    { META_VIRTUAL_META_MASK,    "Meta"    },
  };
  GString *name;
  guint i;
  const char *key_name;

  if (keysym == 0 && mask == 0)
    return g_strdup ("disabled");

  name = g_string_new (NULL);

  for (i = 0; i < G_N_ELEMENTS (emit); i++)
    {
      if (mask & emit[i].mask)
        g_string_append_printf (name, "<%s>", emit[i].name);
    }

  if (keysym != 0)
    {
      key_name = gdk_keyval_name (keysym);
      if (key_name == NULL)
        g_string_append_printf (name, "0x%04x", keysym);
      else
        g_string_append (name, key_name);
    }

  if (name->len == 0)
    {
      g_string_free (name, TRUE);
      return g_strdup ("disabled");
    }

  return g_string_free (name, FALSE);
}

gboolean
meta_ui_parse_modifier (const char          *accel,
                        MetaVirtualModifier *mask)
{
  guint keysym = 0;

  *mask = 0;

  if (accel == NULL || !accel[0] || strcmp (accel, "disabled") == 0)
    return TRUE;

  if (!meta_ui_accelerator_parse_virtual (accel, &keysym, mask))
    return FALSE;

  /* a modifier-only accelerator has no keysym */
  return keysym == 0;
}

gboolean
meta_ui_window_is_widget (MetaUI *ui,
                          Window  xwindow)
{
  XWindowAttributes attrs;

  /* GTK4 has no per-window user data; GTK widgets/popups live in
   * override-redirect windows, while frame windows and managed
   * clients are not override-redirect.
   */
  if (!XGetWindowAttributes (ui->xdisplay, xwindow, &attrs))
    return FALSE;

  return attrs.override_redirect;
}

/* stock icon code Copyright (C) 2002 Jorn Baayen <jorn@nl.linux.org> */

typedef struct {
	char* stock_id;
	const guint8* icon_data;
} MetaStockIcon;

int meta_ui_get_drag_threshold(MetaUI* ui)
{
	int threshold = 8;
	GtkSettings* settings = gtk_widget_get_settings(GTK_WIDGET(ui->frames));

	if (g_object_class_find_property (G_OBJECT_GET_CLASS (settings),
	                                  "gtk-dnd-drag-threshold"))
		g_object_get(G_OBJECT(settings), "gtk-dnd-drag-threshold", &threshold, NULL);

	return threshold;
}

MetaUIDirection meta_ui_get_direction(void)
{
	if (gtk_widget_get_default_direction() == GTK_TEXT_DIR_RTL)
	{
		return META_UI_DIRECTION_RTL;
	}

	return META_UI_DIRECTION_LTR;
}

GdkPixbuf *meta_ui_get_pixbuf_from_surface (cairo_surface_t *surface)
{
	gint width;
	gint height;

	width = cairo_xlib_surface_get_width (surface);
	height = cairo_xlib_surface_get_height (surface);

	return gdk_pixbuf_get_from_surface (surface, 0, 0, width, height);
}
