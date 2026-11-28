/* -*- mode: C; c-file-style: "gnu"; indent-tabs-mode: nil; -*- */

/* Marco tile-preview marks the area a window will *ehm* snap to */

/*
 * Copyright (C) 2010 Florian Müllner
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
 * Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA
 * 02111-1307, USA.
 */

#include <config.h>

#include <gtk/gtk.h>
#include <cairo.h>

#include "tile-preview.h"
#if GTK_CHECK_VERSION (4, 0, 0) && defined (GDK_WINDOWING_X11)
#include <gdk/x11/gdkx.h>
#endif
#include "core.h"
#include "types.h"
#include "core/screen-private.h"

#define OUTLINE_WIDTH 5  /* frame width in non-composite case */

struct _MetaTilePreview {
  GtkWidget     *preview_window;
  GtkWidget     *drawing_area;

  GdkRGBA       *preview_color;

  MetaRectangle  tile_rect;

  gboolean       has_alpha: 1;
};

static void
meta_tile_preview_draw (GtkDrawingArea *area,
                        cairo_t        *cr,
                        int             width,
                        int             height,
                        gpointer        user_data)
{
  MetaTilePreview *preview = user_data;

  cairo_set_line_width (cr, 1.0);

  if (preview->has_alpha)
    {
      /* Fill the preview area with a transparent color */
      gdk_cairo_set_source_rgba (cr, preview->preview_color);

      cairo_set_operator (cr, CAIRO_OPERATOR_SOURCE);
      cairo_paint (cr);

      /* Use the opaque color for the border */
      gdk_cairo_set_source_rgba (cr, preview->preview_color);
    }
  else
    {
      GdkRGBA black = {.0, .0, .0, 1.0};
      GdkRGBA white = {1.0, 1.0, 1.0, 1.0};

      /* GTK4 has no shape_combine_region(); draw only the outline
       * strokes and leave the interior transparent.
       */
      gdk_cairo_set_source_rgba (cr, &black);
      cairo_set_line_width (cr, OUTLINE_WIDTH);
      cairo_rectangle (cr,
                       OUTLINE_WIDTH / 2.0, OUTLINE_WIDTH / 2.0,
                       preview->tile_rect.width - OUTLINE_WIDTH - 1,
                       preview->tile_rect.height - OUTLINE_WIDTH - 1);
      cairo_stroke (cr);

      gdk_cairo_set_source_rgba (cr, &white);
      cairo_set_line_width (cr, 1.0);
      cairo_rectangle (cr,
                       OUTLINE_WIDTH - 0.5, OUTLINE_WIDTH - 0.5,
                       preview->tile_rect.width - 2 * (OUTLINE_WIDTH - 1) - 1,
                       preview->tile_rect.height - 2 * (OUTLINE_WIDTH - 1) - 1);
      cairo_stroke (cr);

      cairo_set_line_width (cr, 1.0);
      return;
    }

  cairo_rectangle (cr,
                   0.5, 0.5,
                   preview->tile_rect.width - 1,
                   preview->tile_rect.height - 1);

  if (preview->has_alpha) {
    cairo_fill_preserve (cr);
    cairo_set_source_rgba (cr, preview->preview_color->red, preview->preview_color->green, preview->preview_color->blue, 1.0);
  }

  cairo_stroke (cr);

  return;
}


/* GTK4 removed the widget style API used to query the selection color.
 * Use the traditional MATE/Adwaita accent approximation until a
 * libadapta-based color lookup is wired in.
 */
static void
tile_preview_init_color (MetaTilePreview *preview)
{
  preview->preview_color = g_new0 (GdkRGBA, 1);
  preview->preview_color->red   = 0.21;
  preview->preview_color->green = 0.51;
  preview->preview_color->blue  = 0.90;
  preview->preview_color->alpha = 0.4;
}

MetaTilePreview *
meta_tile_preview_new (void)
{
  MetaTilePreview *preview;

  preview = g_new (MetaTilePreview, 1);

  preview->preview_window = gtk_window_new ();
  gtk_window_set_decorated (GTK_WINDOW (preview->preview_window), FALSE);
  gtk_window_set_resizable (GTK_WINDOW (preview->preview_window), FALSE);

  preview->drawing_area = gtk_drawing_area_new ();
  gtk_drawing_area_set_draw_func (GTK_DRAWING_AREA (preview->drawing_area),
                                  meta_tile_preview_draw, preview, NULL);
  gtk_window_set_child (GTK_WINDOW (preview->preview_window),
                        preview->drawing_area);

  tile_preview_init_color (preview);

  preview->tile_rect.x = preview->tile_rect.y = 0;
  preview->tile_rect.width = preview->tile_rect.height = 0;

  return preview;
}

void
meta_tile_preview_free (MetaTilePreview *preview)
{
  gtk_window_destroy (GTK_WINDOW (preview->preview_window));

  if (preview->preview_color)
    gdk_rgba_free (preview->preview_color);

  g_free (preview);
}

static Window
tile_preview_xid (MetaTilePreview *preview)
{
#if defined (GDK_WINDOWING_X11)
  GdkSurface *surface;

  if (preview->preview_window == NULL ||
      !gtk_widget_get_realized (preview->preview_window))
    return None;

  surface = gtk_native_get_surface (GTK_NATIVE (preview->preview_window));
  if (GDK_IS_X11_SURFACE (surface))
    return gdk_x11_surface_get_xid (surface);
#endif
  return None;
}

static void
tile_preview_move_resize (MetaTilePreview *preview)
{
#if defined (GDK_WINDOWING_X11)
  GdkSurface *surface;

  if (preview->preview_window == NULL ||
      !gtk_widget_get_realized (preview->preview_window))
    return;

  surface = gtk_native_get_surface (GTK_NATIVE (preview->preview_window));
  if (GDK_IS_X11_SURFACE (surface))
    {
      Display *xdpy = gdk_x11_display_get_xdisplay (gdk_display_get_default ());
      Window xid = gdk_x11_surface_get_xid (surface);
      XMoveResizeWindow (xdpy, xid,
                         preview->tile_rect.x, preview->tile_rect.y,
                         preview->tile_rect.width, preview->tile_rect.height);
      XFlush (xdpy);
    }
#else
  (void) preview;
#endif /* GDK_WINDOWING_X11 */
}

void
meta_tile_preview_show (MetaTilePreview *preview,
                        MetaRectangle   *tile_rect,
                        MetaScreen      *screen)
{
  gint scale;

  scale = gtk_widget_get_scale_factor (preview->preview_window);
  tile_rect->x /= scale;
  tile_rect->y /= scale;
  tile_rect->width /= scale;
  tile_rect->height /= scale;

  if (gtk_widget_get_visible (preview->preview_window)
      && preview->tile_rect.x == tile_rect->x
      && preview->tile_rect.y == tile_rect->y
      && preview->tile_rect.width == tile_rect->width
      && preview->tile_rect.height == tile_rect->height)
    return; /* nothing to do */

  {
    Window xid = tile_preview_xid (preview);
#if defined (GDK_WINDOWING_X11)
    if (xid != None)
      meta_core_lower_beneath_focus_window (
          gdk_x11_display_get_xdisplay (gdk_display_get_default ()),
          xid, GDK_CURRENT_TIME);
#endif
  }

  gtk_drawing_area_set_content_width (GTK_DRAWING_AREA (preview->drawing_area),
                                      tile_rect->width);
  gtk_drawing_area_set_content_height (GTK_DRAWING_AREA (preview->drawing_area),
                                       tile_rect->height);

  gtk_widget_set_visible (preview->drawing_area, TRUE);
  if (!gtk_widget_get_visible (preview->preview_window))
    gtk_window_present (GTK_WINDOW (preview->preview_window));

  preview->tile_rect = *tile_rect;

  tile_preview_move_resize (preview);

#if HAVE_COMPOSITE_EXTENSIONS
  preview->has_alpha = meta_screen_is_cm_selected (screen);
#else
  preview->has_alpha = FALSE;
#endif

  if (preview->drawing_area)
    gtk_widget_queue_draw (preview->drawing_area);
}

void
meta_tile_preview_hide (MetaTilePreview *preview)
{
  gtk_widget_set_visible (preview->preview_window, FALSE);
}
