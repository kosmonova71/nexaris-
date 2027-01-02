/* nexaris-gtk4-stubs.c - GTK4 stub implementations for libnexaris-desktop
 *
 * The GTK4 build (-Dgtk4=true) is experimental. Several libnexaris-desktop
 * modules are still written against GTK3-only APIs (GdkScreen, GtkMenuItem,
 * GtkDialog, X11 RandR bindings, custom GtkWidget vfuncs that changed in
 * GTK4). Until they are properly ported, this file provides compile-only
 * stub implementations of their public API so that dependent components
 * can be built and linked against libnexaris-desktop.
 *
 * None of the functionality here is real: widgets are empty, RandR queries
 * fail, and background/crossfade operations are no-ops.
 *
 * Copyright (C) 2026 nexaris  Developers
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the
 * Free Software Foundation, Inc., 59 Temple Place - Suite 330,
 * Boston, MA 02111-1307, USA.
 */

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include <glib.h>
#include <gdk/gdk.h>
#include <gtk/gtk.h>
#include <gio/gio.h>

#define Nexaris_DESKTOP_USE_UNSTABLE_API
#include "nexaris-bg.h"
#include "nexaris-hsv.h"
#include "nexaris-colorsel.h"
#include "nexaris-colorseldialog.h"
#include "nexaris-image-menu-item.h"
#include "nexaris-rr.h"
#include "nexaris-rr-config.h"
#include "nexaris-rr-labeler.h"

/* ------------------------------------------------------------------ */
/* NexarisBG                                                              */
/* ------------------------------------------------------------------ */

struct _NexarisBG
{
	GObject parent_instance;

	char            *filename;
	NexarisBGPlacement  placement;
	NexarisBGColorType  color_type;
	GdkRGBA          primary;
	GdkRGBA          secondary;
	gboolean         draw_background;
	guint            picture_opacity;
};

struct _NexarisBGClass
{
	GObjectClass parent_class;
};

enum {
	CHANGED,
	TRANSITIONED,
	LAST_SIGNAL
};

static guint nexaris_bg_signals[LAST_SIGNAL];

G_DEFINE_TYPE (NexarisBG, nexaris_bg, G_TYPE_OBJECT)

static void
nexaris_bg_init (NexarisBG *bg)
{
	bg->placement = Nexaris_BG_PLACEMENT_ZOOMED;
	bg->color_type = Nexaris_BG_COLOR_SOLID;
	bg->draw_background = TRUE;
	bg->picture_opacity = 100;
}

static void
nexaris_bg_finalize (GObject *object)
{
	NexarisBG *bg = Nexaris_BG (object);

	g_free (bg->filename);
	G_OBJECT_CLASS (nexaris_bg_parent_class)->finalize (object);
}

static void
nexaris_bg_class_init (NexarisBGClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS (klass);

	object_class->finalize = nexaris_bg_finalize;

	nexaris_bg_signals[CHANGED] =
		g_signal_new ("changed",
			      G_TYPE_FROM_CLASS (klass),
			      G_SIGNAL_RUN_LAST,
			      0, NULL, NULL,
			      g_cclosure_marshal_VOID__VOID,
			      G_TYPE_NONE, 0);
	nexaris_bg_signals[TRANSITIONED] =
		g_signal_new ("transitioned",
			      G_TYPE_FROM_CLASS (klass),
			      G_SIGNAL_RUN_LAST,
			      0, NULL, NULL,
			      g_cclosure_marshal_VOID__VOID,
			      G_TYPE_NONE, 0);
}

static gboolean
nexaris_bg_settings_equal (NexarisBG    *bg,
			const char *filename,
			NexarisBGPlacement placement,
			NexarisBGColorType color_type,
			const GdkRGBA *primary,
			const GdkRGBA *secondary,
			gboolean draw_background,
			guint picture_opacity)
{
	return g_strcmp0 (bg->filename, filename) == 0 &&
	       bg->placement == placement &&
	       bg->color_type == color_type &&
	       gdk_rgba_equal (&bg->primary, primary) &&
	       gdk_rgba_equal (&bg->secondary, secondary) &&
	       bg->draw_background == draw_background &&
	       bg->picture_opacity == picture_opacity;
}

static void
nexaris_bg_apply (NexarisBG          *bg,
	       const char       *filename,
	       NexarisBGPlacement   placement,
	       NexarisBGColorType   color_type,
	       const GdkRGBA    *primary,
	       const GdkRGBA    *secondary,
	       gboolean          draw_background,
	       guint             picture_opacity)
{
	if (nexaris_bg_settings_equal (bg, filename, placement, color_type,
				    primary, secondary, draw_background,
				    picture_opacity))
		return;

	g_free (bg->filename);
	bg->filename = g_strdup (filename);
	bg->placement = placement;
	bg->color_type = color_type;
	bg->primary = *primary;
	bg->secondary = *secondary;
	bg->draw_background = draw_background;
	bg->picture_opacity = picture_opacity;

	g_signal_emit (bg, nexaris_bg_signals[CHANGED], 0);
}

static void
nexaris_bg_rgba_to_hex (const GdkRGBA *rgba,
		     char          out[8])
{
	guint r = CLAMP (rgba->red * 255 + 0.5, 0, 255);
	guint g = CLAMP (rgba->green * 255 + 0.5, 0, 255);
	guint b = CLAMP (rgba->blue * 255 + 0.5, 0, 255);

	g_snprintf (out, 8, "#%02X%02X%02X", r, g, b);
}

static NexarisBGPlacement
nexaris_bg_parse_placement (const char *nick)
{
	if (g_strcmp0 (nick, "wallpaper") == 0)
		return Nexaris_BG_PLACEMENT_TILED;
	if (g_strcmp0 (nick, "zoom") == 0)
		return Nexaris_BG_PLACEMENT_ZOOMED;
	if (g_strcmp0 (nick, "centered") == 0)
		return Nexaris_BG_PLACEMENT_CENTERED;
	if (g_strcmp0 (nick, "scaled") == 0)
		return Nexaris_BG_PLACEMENT_SCALED;
	if (g_strcmp0 (nick, "stretched") == 0)
		return Nexaris_BG_PLACEMENT_FILL_SCREEN;
	if (g_strcmp0 (nick, "spanned") == 0)
		return Nexaris_BG_PLACEMENT_SPANNED;
	return Nexaris_BG_PLACEMENT_ZOOMED;
}

static NexarisBGColorType
nexaris_bg_parse_color_type (const char *nick)
{
	if (g_strcmp0 (nick, "horizontal-gradient") == 0)
		return Nexaris_BG_COLOR_H_GRADIENT;
	if (g_strcmp0 (nick, "vertical-gradient") == 0)
		return Nexaris_BG_COLOR_V_GRADIENT;
	return Nexaris_BG_COLOR_SOLID;
}

static void
nexaris_bg_load_color (GSettings       *settings,
		    const char      *key,
		    GdkRGBA         *color)
{
	gchar *str;

	str = g_settings_get_string (settings, key);
	if (str == NULL || !gdk_rgba_parse (color, str)) {
		gdk_rgba_parse (color, "#000000");
	}
	g_free (str);
}

NexarisBG *
nexaris_bg_new (void)
{
	return g_object_new (Nexaris_TYPE_BG, NULL);
}

void
nexaris_bg_load_from_gsettings (NexarisBG    *bg,
			     GSettings *settings)
{
	GdkRGBA         primary = { 0, 0, 0, 1 };
	GdkRGBA         secondary = { 0, 0, 0, 1 };
	NexarisBGPlacement placement;
	NexarisBGColorType color_type;
	const char     *filename;
	gchar          *filename_copy = NULL;
	gboolean        draw_background;
	guint           opacity;
	gchar          *placement_nick, *color_nick;

	g_return_if_fail (Nexaris_IS_BG (bg));
	g_return_if_fail (G_IS_SETTINGS (settings));

	draw_background = g_settings_get_boolean (settings,
						  Nexaris_BG_KEY_DRAW_BACKGROUND);
	opacity = g_settings_get_int (settings, Nexaris_BG_KEY_PICTURE_OPACITY);
	if (opacity > 100)
		opacity = 100;

	nexaris_bg_load_color (settings, Nexaris_BG_KEY_PRIMARY_COLOR, &primary);
	nexaris_bg_load_color (settings, Nexaris_BG_KEY_SECONDARY_COLOR, &secondary);

	color_nick = g_settings_get_string (settings, Nexaris_BG_KEY_COLOR_TYPE);
	color_type = nexaris_bg_parse_color_type (color_nick);
	g_free (color_nick);

	placement_nick = g_settings_get_string (settings,
						Nexaris_BG_KEY_PICTURE_PLACEMENT);
	placement = nexaris_bg_parse_placement (placement_nick);
	g_free (placement_nick);

	filename = g_settings_get_string (settings, Nexaris_BG_KEY_PICTURE_FILENAME);
	filename_copy = g_strdup (filename);

	nexaris_bg_apply (bg, filename_copy, placement, color_type,
		       &primary, &secondary, draw_background, opacity);
	g_free (filename_copy);
}

void
nexaris_bg_load_from_preferences (NexarisBG *bg)
{
	GSettings *settings;

	g_return_if_fail (Nexaris_IS_BG (bg));

	settings = g_settings_new (Nexaris_BG_SCHEMA);
	nexaris_bg_load_from_gsettings (bg, settings);
	g_object_unref (settings);
}

void
nexaris_bg_load_from_system_preferences (NexarisBG *bg)
{
	nexaris_bg_load_from_preferences (bg);
}

void
nexaris_bg_load_from_system_gsettings (NexarisBG    *bg,
				    GSettings *settings,
				    gboolean   reset_apply)
{
	nexaris_bg_load_from_gsettings (bg, settings);
}

void
nexaris_bg_save_to_gsettings (NexarisBG    *bg,
			   GSettings *settings)
{
	const char *placement_nick, *color_nick;
	char        primary_hex[8], secondary_hex[8];

	g_return_if_fail (Nexaris_IS_BG (bg));
	g_return_if_fail (G_IS_SETTINGS (settings));

	nexaris_bg_rgba_to_hex (&bg->primary, primary_hex);
	nexaris_bg_rgba_to_hex (&bg->secondary, secondary_hex);

	switch (bg->color_type) {
	case Nexaris_BG_COLOR_H_GRADIENT:
		color_nick = "horizontal-gradient";
		break;
	case Nexaris_BG_COLOR_V_GRADIENT:
		color_nick = "vertical-gradient";
		break;
	default:
		color_nick = "solid";
		break;
	}

	switch (bg->placement) {
	case Nexaris_BG_PLACEMENT_TILED:
		placement_nick = "wallpaper";
		break;
	case Nexaris_BG_PLACEMENT_CENTERED:
		placement_nick = "centered";
		break;
	case Nexaris_BG_PLACEMENT_SCALED:
		placement_nick = "scaled";
		break;
	case Nexaris_BG_PLACEMENT_FILL_SCREEN:
		placement_nick = "stretched";
		break;
	case Nexaris_BG_PLACEMENT_SPANNED:
		placement_nick = "spanned";
		break;
	default:
		placement_nick = "zoom";
		break;
	}

	g_settings_set_boolean (settings, Nexaris_BG_KEY_DRAW_BACKGROUND,
				bg->draw_background);
	g_settings_set_string (settings, Nexaris_BG_KEY_PICTURE_FILENAME,
			       bg->filename ? bg->filename : "");
	g_settings_set_string (settings, Nexaris_BG_KEY_PICTURE_PLACEMENT,
			       placement_nick);
	g_settings_set_int (settings, Nexaris_BG_KEY_PICTURE_OPACITY,
			    bg->picture_opacity);
	g_settings_set_string (settings, Nexaris_BG_KEY_PRIMARY_COLOR,
			       primary_hex);
	g_settings_set_string (settings, Nexaris_BG_KEY_SECONDARY_COLOR,
			       secondary_hex);
	g_settings_set_string (settings, Nexaris_BG_KEY_COLOR_TYPE,
			       color_nick);
}

void
nexaris_bg_save_to_preferences (NexarisBG *bg)
{
	GSettings *settings;

	g_return_if_fail (Nexaris_IS_BG (bg));

	settings = g_settings_new (Nexaris_BG_SCHEMA);
	nexaris_bg_save_to_gsettings (bg, settings);
	g_object_unref (settings);
}

void
nexaris_bg_set_filename (NexarisBG     *bg,
		      const char *filename)
{
	g_return_if_fail (Nexaris_IS_BG (bg));

	g_free (bg->filename);
	bg->filename = g_strdup (filename);
}

void
nexaris_bg_set_placement (NexarisBG         *bg,
		       NexarisBGPlacement placement)
{
	g_return_if_fail (Nexaris_IS_BG (bg));

	bg->placement = placement;
}

void
nexaris_bg_set_color (NexarisBG        *bg,
		   NexarisBGColorType type,
		   GdkRGBA        *primary,
		   GdkRGBA        *secondary)
{
	g_return_if_fail (Nexaris_IS_BG (bg));

	bg->color_type = type;
	if (primary)
		bg->primary = *primary;
	if (secondary)
		bg->secondary = *secondary;
}

void
nexaris_bg_set_draw_background (NexarisBG   *bg,
			     gboolean draw_background)
{
	g_return_if_fail (Nexaris_IS_BG (bg));

	bg->draw_background = draw_background;
}

gboolean
nexaris_bg_get_draw_background (NexarisBG *bg)
{
	g_return_val_if_fail (Nexaris_IS_BG (bg), FALSE);

	return bg->draw_background;
}

NexarisBGPlacement
nexaris_bg_get_placement (NexarisBG *bg)
{
	g_return_val_if_fail (Nexaris_IS_BG (bg), Nexaris_BG_PLACEMENT_ZOOMED);

	return bg->placement;
}

void
nexaris_bg_get_color (NexarisBG        *bg,
		   NexarisBGColorType *type,
		   GdkRGBA         *primary,
		   GdkRGBA         *secondary)
{
	g_return_if_fail (Nexaris_IS_BG (bg));

	if (type)
		*type = bg->color_type;
	if (primary)
		*primary = bg->primary;
	if (secondary)
		*secondary = bg->secondary;
}

const gchar *
nexaris_bg_get_filename (NexarisBG *bg)
{
	g_return_val_if_fail (Nexaris_IS_BG (bg), NULL);

	return bg->filename;
}

/* Convert a GdkPixbuf to an ARGB32 cairo surface (premultiplied,
 * native-endian BGRA on little-endian hosts - same layout cairo uses). */
static cairo_surface_t *
nexaris_pixbuf_to_cairo_surface (const GdkPixbuf *pixbuf)
{
	cairo_surface_t *surface;
	const guchar    *src;
	guchar          *dst;
	int              sw, sh, src_stride, dst_stride, row, col, channels;
	gboolean         has_alpha;

	if (pixbuf == NULL)
		return NULL;
	sw = gdk_pixbuf_get_width (pixbuf);
	sh = gdk_pixbuf_get_height (pixbuf);
	if (sw <= 0 || sh <= 0)
		return NULL;

	surface = cairo_image_surface_create (CAIRO_FORMAT_ARGB32, sw, sh);
	dst = cairo_image_surface_get_data (surface);
	dst_stride = cairo_image_surface_get_stride (surface);
	src = gdk_pixbuf_get_pixels (pixbuf);
	src_stride = gdk_pixbuf_get_rowstride (pixbuf);
	channels = gdk_pixbuf_get_n_channels (pixbuf);
	has_alpha = gdk_pixbuf_get_has_alpha (pixbuf);

	for (row = 0; row < sh; row++) {
		const guchar *sp = src + row * src_stride;
		guint32      *dp = (guint32 *) (dst + row * dst_stride);

		for (col = 0; col < sw; col++) {
			const guchar *px = sp + col * channels;
			guint a = has_alpha ? px[3] : 255;

			dp[col] = (a << 24) |
				  (((guint) px[0] * a / 255) << 16) |
				  (((guint) px[1] * a / 255) << 8) |
				  ((guint) px[2] * a / 255);
		}
	}
	cairo_surface_mark_dirty (surface);

	return surface;
}

/* Convert an opaque ARGB32/RGB24 cairo surface back into a GdkPixbuf. */
static GdkPixbuf *
nexaris_cairo_surface_to_pixbuf (cairo_surface_t *surface,
				 int              width,
				 int              height)
{
	GdkPixbuf *pixbuf;
	guchar    *dst;
	int        dst_stride, row, col;
	int        src_stride;

	if (surface == NULL || width <= 0 || height <= 0)
		return NULL;

	pixbuf = gdk_pixbuf_new (GDK_COLORSPACE_RGB, TRUE, 8, width, height);
	if (pixbuf == NULL)
		return NULL;

	dst = gdk_pixbuf_get_pixels (pixbuf);
	dst_stride = gdk_pixbuf_get_rowstride (pixbuf);
	src_stride = cairo_image_surface_get_stride (surface);

	for (row = 0; row < height; row++) {
		const guint32 *sp =
			(const guint32 *) (cairo_image_surface_get_data (surface) +
					   row * src_stride);
		guchar *dp = dst + row * dst_stride;

		for (col = 0; col < width; col++) {
			guint32 px = sp[col];
			guint a = px >> 24;
			guint r, g, b;

			if (a == 0) {
				r = g = b = 0;
			} else {
				/* unpremultiply */
				r = (((px >> 16) & 0xff) * 255 + a / 2) / a;
				g = (((px >> 8) & 0xff) * 255 + a / 2) / a;
				b = ((px & 0xff) * 255 + a / 2) / a;
			}
			r = CLAMP (r, 0, 255);
			g = CLAMP (g, 0, 255);
			b = CLAMP (b, 0, 255);
			dp[col * 4 + 0] = r;
			dp[col * 4 + 1] = g;
			dp[col * 4 + 2] = b;
			dp[col * 4 + 3] = a;
		}
	}

	return pixbuf;
}

/* Render the background into a new RGB24 cairo surface of @width x @height. */
static cairo_surface_t *
nexaris_bg_render_surface (NexarisBG *bg,
			int     width,
			int     height)
{
	cairo_surface_t *surface;
	cairo_t         *cr;
	cairo_pattern_t *gradient;
	double           x0, y0, x1, y1;

	if (width <= 0 || height <= 0)
		return NULL;

	/* RGB24: the result is always opaque (the background color is
	 * painted first), and callers hand us opaque GdkPixbufs - an
	 * ARGB32 surface would make gdk_pixbuf_get_from_surface return
	 * an alpha pixbuf that cannot be copy_area'd into them.
	 */
	surface = cairo_image_surface_create (CAIRO_FORMAT_RGB24, width, height);
	cr = cairo_create (surface);

	/* Background color / gradient */
	if (bg->color_type == Nexaris_BG_COLOR_SOLID ||
	    gdk_rgba_equal (&bg->primary, &bg->secondary)) {
		gdk_cairo_set_source_rgba (cr, &bg->primary);
		cairo_paint (cr);
	} else {
		if (bg->color_type == Nexaris_BG_COLOR_H_GRADIENT) {
			x0 = 0; y0 = 0; x1 = width; y1 = 0;
		} else {
			x0 = 0; y0 = 0; x1 = 0; y1 = height;
		}
		gradient = cairo_pattern_create_linear (x0, y0, x1, y1);
		cairo_pattern_add_color_stop_rgba (gradient, 0.0,
						   bg->primary.red,
						   bg->primary.green,
						   bg->primary.blue,
						   bg->primary.alpha);
		cairo_pattern_add_color_stop_rgba (gradient, 1.0,
						   bg->secondary.red,
						   bg->secondary.green,
						   bg->secondary.blue,
						   bg->secondary.alpha);
		cairo_set_source (cr, gradient);
		cairo_paint (cr);
		cairo_pattern_destroy (gradient);
	}

	/* Wallpaper image */
	if (bg->draw_background && bg->filename != NULL &&
	    bg->filename[0] != '\0') {
		GdkPixbuf *img;
		cairo_surface_t *img_surface;
		int        iw, ih;
		double     scale, alpha;

		img = gdk_pixbuf_new_from_file (bg->filename, NULL);
		img_surface = img ? nexaris_pixbuf_to_cairo_surface (img) : NULL;
		if (img_surface != NULL) {
			iw = cairo_image_surface_get_width (img_surface);
			ih = cairo_image_surface_get_height (img_surface);
			alpha = CLAMP (bg->picture_opacity / 100.0, 0.0, 1.0);

			cairo_set_source_surface (cr, img_surface, 0, 0);
			cairo_surface_destroy (img_surface);

			switch (bg->placement) {
			case Nexaris_BG_PLACEMENT_TILED: {
				int tx, ty;

				cairo_save (cr);
				for (ty = 0; ty < height; ty += ih) {
					for (tx = 0; tx < width; tx += iw) {
						cairo_save (cr);
						cairo_translate (cr, tx, ty);
						cairo_paint_with_alpha (cr, alpha);
						cairo_restore (cr);
					}
				}
				cairo_restore (cr);
				break;
			}

			case Nexaris_BG_PLACEMENT_CENTERED:
				cairo_save (cr);
				cairo_translate (cr, (width - iw) / 2.0,
						(height - ih) / 2.0);
				cairo_paint_with_alpha (cr, alpha);
				cairo_restore (cr);
				break;

			case Nexaris_BG_PLACEMENT_SCALED:
				scale = MIN ((double) width / iw,
					    (double) height / ih);
				cairo_save (cr);
				cairo_translate (cr,
						(width - iw * scale) / 2.0,
						(height - ih * scale) / 2.0);
				cairo_scale (cr, scale, scale);
				cairo_paint_with_alpha (cr, alpha);
				cairo_restore (cr);
				break;

			case Nexaris_BG_PLACEMENT_FILL_SCREEN:
				cairo_save (cr);
				cairo_scale (cr, (double) width / iw,
					     (double) height / ih);
				cairo_paint_with_alpha (cr, alpha);
				cairo_restore (cr);
				break;

			case Nexaris_BG_PLACEMENT_SPANNED:
			case Nexaris_BG_PLACEMENT_ZOOMED:
			default:
				scale = MAX ((double) width / iw,
					    (double) height / ih);
				cairo_save (cr);
				cairo_translate (cr,
						(width - iw * scale) / 2.0,
						(height - ih * scale) / 2.0);
				cairo_scale (cr, scale, scale);
				cairo_paint_with_alpha (cr, alpha);
				cairo_restore (cr);
				break;
			}
		}

		if (img != NULL)
			g_object_unref (img);
	}

	cairo_destroy (cr);
	return surface;
}

void
nexaris_bg_draw (NexarisBG       *bg,
	      GdkPixbuf     *dest,
	      GdkScreen     *screen,
	      gboolean       is_root)
{
	cairo_surface_t *surface;
	GdkPixbuf       *rendered;
	int              width, height;

	g_return_if_fail (Nexaris_IS_BG (bg));
	g_return_if_fail (GDK_IS_PIXBUF (dest));

	width = gdk_pixbuf_get_width (dest);
	height = gdk_pixbuf_get_height (dest);

	surface = nexaris_bg_render_surface (bg, width, height);
	if (surface == NULL)
		return;

	rendered = gdk_pixbuf_get_from_surface (surface, 0, 0, width, height);
	cairo_surface_destroy (surface);

	if (rendered != NULL) {
		gdk_pixbuf_copy_area (rendered, 0, 0, width, height,
				      dest, 0, 0);
		g_object_unref (rendered);
	}
}

cairo_surface_t *
nexaris_bg_create_surface (NexarisBG        *bg,
			GdkWindow      *window,
			int             width,
			int             height,
			gboolean        root)
{
	return nexaris_bg_render_surface (bg, width, height);
}

cairo_surface_t *
nexaris_bg_create_surface_scale (NexarisBG        *bg,
			      GdkWindow      *window,
			      int             width,
			      int             height,
			      int             scale,
			      gboolean        root)
{
	if (scale < 1)
		scale = 1;
	return nexaris_bg_render_surface (bg, width * scale, height * scale);
}

gboolean
nexaris_bg_get_image_size (NexarisBG                     *bg,
			NexarisDesktopThumbnailFactory *factory,
			int                          best_width,
			int                          best_height,
			int                         *width,
			int                         *height)
{
	GdkPixbuf *img;
	int        iw, ih;

	(void) factory;
	(void) best_width;
	(void) best_height;

	g_return_val_if_fail (Nexaris_IS_BG (bg), FALSE);

	if (bg->filename == NULL || bg->filename[0] == '\0')
		return FALSE;

	img = gdk_pixbuf_new_from_file (bg->filename, NULL);
	if (img == NULL)
		return FALSE;

	iw = gdk_pixbuf_get_width (img);
	ih = gdk_pixbuf_get_height (img);
	g_object_unref (img);

	if (width)
		*width = iw;
	if (height)
		*height = ih;
	return TRUE;
}

GdkPixbuf *
nexaris_bg_create_thumbnail (NexarisBG                     *bg,
			  NexarisDesktopThumbnailFactory *factory,
			  GdkScreen                   *screen,
			  int                          dest_width,
			  int                          dest_height)
{
	cairo_surface_t *surface;
	GdkPixbuf       *pixbuf;

	(void) factory;
	(void) screen;

	g_return_val_if_fail (Nexaris_IS_BG (bg), NULL);

	surface = nexaris_bg_render_surface (bg, dest_width, dest_height);
	if (surface == NULL)
		return NULL;

	pixbuf = nexaris_cairo_surface_to_pixbuf (surface, dest_width,
						  dest_height);
	cairo_surface_destroy (surface);

	return pixbuf;
}

gboolean
nexaris_bg_is_dark (NexarisBG *bg,
		 int    dest_width,
		 int    dest_height)
{
	cairo_surface_t *surface;
	const guint8    *data;
	int              stride, w, h, x, y;
	guint64          total = 0;
	guint            count = 0;

	g_return_val_if_fail (Nexaris_IS_BG (bg), FALSE);

	/* Sample a small render; the background is opaque RGB24 so we can
	 * average the luma directly. */
	w = CLAMP (dest_width, 1, 64);
	h = CLAMP (dest_height, 1, 64);
	surface = nexaris_bg_render_surface (bg, w, h);
	if (surface == NULL)
		return FALSE;

	data = cairo_image_surface_get_data (surface);
	stride = cairo_image_surface_get_stride (surface);
	for (y = 0; y < h; y++) {
		const guint8 *row = data + y * stride;

		for (x = 0; x < w; x++) {
			/* RGB24/BGRX byte order on little-endian: B,G,R,X */
			guint luma = (row[x * 4 + 2] * 77 +
				      row[x * 4 + 1] * 150 +
				      row[x * 4 + 0] * 29) >> 8;

			total += luma;
			count++;
		}
	}
	cairo_surface_destroy (surface);

	return count > 0 && (total / count) < 128;
}

gboolean
nexaris_bg_has_multiple_sizes (NexarisBG *bg)
{
	/* GTK4's gdk-pixbuf no longer exposes frame counts for animated
	 * images; report FALSE (static rendering only). */
	return FALSE;
}

gboolean
nexaris_bg_changes_with_time (NexarisBG *bg)
{
	return FALSE;
}

GdkPixbuf *
nexaris_bg_create_frame_thumbnail (NexarisBG                     *bg,
				NexarisDesktopThumbnailFactory *factory,
				GdkScreen                   *screen,
				int                          dest_width,
				int                          dest_height,
				int                          frame_num)
{
	/* Animated wallpapers are rendered as a static frame; the frame
	 * index is ignored because the GTK4 stub has no animation clock. */
	(void) frame_num;
	return nexaris_bg_create_thumbnail (bg, factory, screen,
					    dest_width, dest_height);
}

void
nexaris_bg_set_surface_as_root (GdkScreen       *screen,
			     cairo_surface_t *surface)
{
}

NexarisBGCrossfade *
nexaris_bg_set_surface_as_root_with_crossfade (GdkScreen       *screen,
					    cairo_surface_t *surface)
{
	return NULL;
}

cairo_surface_t *
nexaris_bg_get_surface_from_root (GdkScreen *screen)
{
	return NULL;
}

/* ------------------------------------------------------------------ */
/* NexarisBGCrossfade                                                     */
/* ------------------------------------------------------------------ */

struct _NexarisBGCrossfadePrivate
{
	int width;
	int height;
	gboolean started;
};

G_DEFINE_TYPE (NexarisBGCrossfade, nexaris_bg_crossfade, G_TYPE_OBJECT)

static void
nexaris_bg_crossfade_init (NexarisBGCrossfade *fade)
{
	fade->priv = g_new0 (NexarisBGCrossfadePrivate, 1);
}

static void
nexaris_bg_crossfade_finalize (GObject *object)
{
	NexarisBGCrossfade *fade = Nexaris_BG_CROSSFADE (object);

	g_free (fade->priv);
	G_OBJECT_CLASS (nexaris_bg_crossfade_parent_class)->finalize (object);
}

static void
nexaris_bg_crossfade_class_init (NexarisBGCrossfadeClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS (klass);

	object_class->finalize = nexaris_bg_crossfade_finalize;

	/* Callers (e.g. eel-background) connect to "finished"; the GTK4
	 * stub never runs a real animation so it is never emitted, but
	 * the signal must exist for g_signal_connect to succeed. */
	g_signal_new ("finished", G_TYPE_FROM_CLASS (klass),
		      G_SIGNAL_RUN_LAST,
		      0, NULL, NULL,
		      g_cclosure_marshal_VOID__POINTER,
		      G_TYPE_NONE, 1, G_TYPE_POINTER);
}

NexarisBGCrossfade *
nexaris_bg_crossfade_new (int width, int height)
{
	NexarisBGCrossfade *fade;

	fade = g_object_new (Nexaris_TYPE_BG_CROSSFADE, NULL);
	fade->priv->width = width;
	fade->priv->height = height;

	return fade;
}

gboolean
nexaris_bg_crossfade_set_start_surface (NexarisBGCrossfade *fade,
				     cairo_surface_t *surface)
{
	return TRUE;
}

gboolean
nexaris_bg_crossfade_set_end_surface (NexarisBGCrossfade *fade,
				   cairo_surface_t *surface)
{
	return TRUE;
}

void
nexaris_bg_crossfade_start (NexarisBGCrossfade *fade,
			 GdkWindow        *window)
{
	fade->priv->started = TRUE;
}

void
nexaris_bg_crossfade_start_widget (NexarisBGCrossfade *fade,
				GtkWidget       *widget)
{
	fade->priv->started = TRUE;
}

gboolean
nexaris_bg_crossfade_is_started (NexarisBGCrossfade *fade)
{
	/* The crossfade animation is not implemented for GTK4/Wayland.
	 * Report "not started" so callers draw the final surface
	 * immediately instead of waiting forever for a "finished"
	 * signal that would never arrive (which used to leave the
	 * desktop background permanently undrawn when
	 * org.nexaris.background background-fade is enabled).
	 */
	return FALSE;
}

void
nexaris_bg_crossfade_stop (NexarisBGCrossfade *fade)
{
	fade->priv->started = FALSE;
}

/* ------------------------------------------------------------------ */
/* NexarisHSV                                                             */
/* ------------------------------------------------------------------ */

struct _NexarisHSVPrivate
{
	gdouble h;
	gdouble s;
	gdouble v;
	gint    size;
	gint    ring_width;
	gboolean adjusting;
};

G_DEFINE_TYPE (NexarisHSV, nexaris_hsv, GTK_TYPE_WIDGET)

static void
nexaris_hsv_init (NexarisHSV *hsv)
{
	hsv->priv = g_new0 (NexarisHSVPrivate, 1);
	hsv->priv->size = 100;
	hsv->priv->ring_width = 10;
}

static void
nexaris_hsv_finalize (GObject *object)
{
	NexarisHSV *hsv = Nexaris_HSV (object);

	g_free (hsv->priv);
	G_OBJECT_CLASS (nexaris_hsv_parent_class)->finalize (object);
}

static void
nexaris_hsv_class_init (NexarisHSVClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS (klass);

	object_class->finalize = nexaris_hsv_finalize;
}

GtkWidget *
nexaris_hsv_new (void)
{
	return GTK_WIDGET (g_object_new (Nexaris_TYPE_HSV, NULL));
}

void
nexaris_hsv_set_color (NexarisHSV *hsv,
		    double   h,
		    double   s,
		    double   v)
{
	hsv->priv->h = h;
	hsv->priv->s = s;
	hsv->priv->v = v;
}

void
nexaris_hsv_get_color (NexarisHSV *hsv,
		    gdouble *h,
		    gdouble *s,
		    gdouble *v)
{
	if (h)
		*h = hsv->priv->h;
	if (s)
		*s = hsv->priv->s;
	if (v)
		*v = hsv->priv->v;
}

void
nexaris_hsv_set_metrics (NexarisHSV *hsv,
		      gint     size,
		      gint     ring_width)
{
	hsv->priv->size = size;
	hsv->priv->ring_width = ring_width;
}

void
nexaris_hsv_get_metrics (NexarisHSV *hsv,
		      gint    *size,
		      gint    *ring_width)
{
	if (size)
		*size = hsv->priv->size;
	if (ring_width)
		*ring_width = hsv->priv->ring_width;
}

gboolean
nexaris_hsv_is_adjusting (NexarisHSV *hsv)
{
	return hsv->priv->adjusting;
}

/* ------------------------------------------------------------------ */
/* NexarisColorSelection                                                  */
/* ------------------------------------------------------------------ */

struct _NexarisColorSelectionPrivate
{
	gboolean has_opacity;
	gboolean has_palette;
};

G_DEFINE_TYPE (NexarisColorSelection, nexaris_color_selection, GTK_TYPE_BOX)

static void
nexaris_color_selection_init (NexarisColorSelection *colorsel)
{
	colorsel->private_data = g_new0 (NexarisColorSelectionPrivate, 1);
}

static void
nexaris_color_selection_finalize (GObject *object)
{
	NexarisColorSelection *colorsel = Nexaris_COLOR_SELECTION (object);

	g_free (colorsel->private_data);
	G_OBJECT_CLASS (nexaris_color_selection_parent_class)->finalize (object);
}

static void
nexaris_color_selection_class_init (NexarisColorSelectionClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS (klass);

	object_class->finalize = nexaris_color_selection_finalize;
}

GtkWidget *
nexaris_color_selection_new (void)
{
	return GTK_WIDGET (g_object_new (Nexaris_TYPE_COLOR_SELECTION, NULL));
}

gboolean
nexaris_color_selection_get_has_opacity_control (NexarisColorSelection *colorsel)
{
	return colorsel->private_data->has_opacity;
}

void
nexaris_color_selection_set_has_opacity_control (NexarisColorSelection *colorsel,
					      gboolean           has_opacity)
{
	colorsel->private_data->has_opacity = has_opacity;
}

gboolean
nexaris_color_selection_get_has_palette (NexarisColorSelection *colorsel)
{
	return colorsel->private_data->has_palette;
}

void
nexaris_color_selection_set_has_palette (NexarisColorSelection *colorsel,
				      gboolean           has_palette)
{
	colorsel->private_data->has_palette = has_palette;
}

void
nexaris_color_selection_set_current_rgba (NexarisColorSelection *colorsel,
				       const GdkRGBA    *color)
{
}

void
nexaris_color_selection_set_current_alpha (NexarisColorSelection *colorsel,
					guint16            alpha)
{
}

void
nexaris_color_selection_get_current_rgba (NexarisColorSelection *colorsel,
				       GdkRGBA          *color)
{
	if (color)
		*color = (GdkRGBA) { 0, 0, 0, 1 };
}

guint16
nexaris_color_selection_get_current_alpha (NexarisColorSelection *colorsel)
{
	return 0xffff;
}

void
nexaris_color_selection_set_previous_color (NexarisColorSelection *colorsel,
					 const GdkRGBA    *color)
{
}

void
nexaris_color_selection_set_previous_alpha (NexarisColorSelection *colorsel,
					 guint16            alpha)
{
}

void
nexaris_color_selection_get_previous_color (NexarisColorSelection *colorsel,
					 GdkRGBA          *color)
{
	if (color)
		*color = (GdkRGBA) { 0, 0, 0, 1 };
}

guint16
nexaris_color_selection_get_previous_alpha (NexarisColorSelection *colorsel)
{
	return 0xffff;
}

gboolean
nexaris_color_selection_is_adjusting (NexarisColorSelection *colorsel)
{
	return FALSE;
}

gboolean
nexaris_color_selection_palette_from_string (const gchar  *str,
					  GdkRGBA    **colors,
					  gint         *n_colors)
{
	if (colors)
		*colors = NULL;
	if (n_colors)
		*n_colors = 0;
	return TRUE;
}

gchar *
nexaris_color_selection_palette_to_string (const GdkRGBA *colors,
					gint            n_colors)
{
	return g_strdup ("");
}

static NexarisColorSelectionChangePaletteFunc change_palette_hook = NULL;

#ifndef GDK_MULTIHEAD_SAFE
NexarisColorSelectionChangePaletteFunc
nexaris_color_selection_set_change_palette_hook (NexarisColorSelectionChangePaletteFunc func)
{
	NexarisColorSelectionChangePaletteFunc old = change_palette_hook;
	change_palette_hook = func;
	return old;
}
#endif

static NexarisColorSelectionChangePaletteWithScreenFunc change_palette_with_screen_hook = NULL;

NexarisColorSelectionChangePaletteWithScreenFunc
nexaris_color_selection_set_change_palette_with_screen_hook (NexarisColorSelectionChangePaletteWithScreenFunc func)
{
	NexarisColorSelectionChangePaletteWithScreenFunc old = change_palette_with_screen_hook;
	change_palette_with_screen_hook = func;
	return old;
}

void
nexaris_color_selection_set_color (NexarisColorSelection *colorsel,
				gdouble           *color)
{
}

void
nexaris_color_selection_get_color (NexarisColorSelection *colorsel,
				gdouble           *color)
{
	if (color) {
		color[0] = 0;
		color[1] = 0;
		color[2] = 0;
	}
}

/* ------------------------------------------------------------------ */
/* NexarisColorSelectionDialog                                            */
/* ------------------------------------------------------------------ */

G_DEFINE_TYPE (NexarisColorSelectionDialog, nexaris_color_selection_dialog, GTK_TYPE_WINDOW)

static void
nexaris_color_selection_dialog_init (NexarisColorSelectionDialog *colorsel)
{
}

static void
nexaris_color_selection_dialog_class_init (NexarisColorSelectionDialogClass *klass)
{
}

GtkWidget *
nexaris_color_selection_dialog_new (const gchar *title)
{
	NexarisColorSelectionDialog *dialog;
	GtkWidget *vbox;

	dialog = g_object_new (Nexaris_TYPE_COLOR_SELECTION_DIALOG, NULL);

	gtk_window_set_title (GTK_WINDOW (dialog), title ? title : "");
	gtk_window_set_modal (GTK_WINDOW (dialog), TRUE);
	gtk_window_set_default_size (GTK_WINDOW (dialog), 400, 300);

	vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 6);
	gtk_window_set_child (GTK_WINDOW (dialog), vbox);

	dialog->colorsel = nexaris_color_selection_new ();
	gtk_box_append (GTK_BOX (vbox), dialog->colorsel);

	{
		GtkWidget *action_area, *spacer, *help_button;

		action_area = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
		help_button = gtk_button_new_with_label ("Help");
		dialog->help_button = help_button;
		spacer = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 0);
		dialog->ok_button = gtk_button_new_with_label ("OK");
		dialog->cancel_button = gtk_button_new_with_label ("Cancel");

		gtk_widget_set_hexpand (spacer, TRUE);
		gtk_box_append (GTK_BOX (action_area), help_button);
		gtk_box_append (GTK_BOX (action_area), spacer);
		gtk_box_append (GTK_BOX (action_area), dialog->cancel_button);
		gtk_box_append (GTK_BOX (action_area), dialog->ok_button);
		gtk_box_append (GTK_BOX (vbox), action_area);

		g_signal_connect_swapped (dialog->ok_button, "clicked",
					  G_CALLBACK (gtk_window_close),
					  dialog);
		g_signal_connect_swapped (dialog->cancel_button, "clicked",
					  G_CALLBACK (gtk_window_close),
					  dialog);
		gtk_widget_set_visible (help_button, FALSE);
	}

	return GTK_WIDGET (dialog);
}

GtkWidget *
nexaris_color_selection_dialog_get_color_selection (NexarisColorSelectionDialog *colorsel)
{
	return colorsel->colorsel;
}

/* ------------------------------------------------------------------ */
/* NexarisImageMenuItem                                                   */
/* ------------------------------------------------------------------ */

struct _NexarisImageMenuItemPrivate
{
	GtkWidget *box;
	GtkWidget *image;
};

G_DEFINE_TYPE (NexarisImageMenuItem, nexaris_image_menu_item, GTK_TYPE_BUTTON)

static void
nexaris_image_menu_item_init (NexarisImageMenuItem *item)
{
	item->priv = g_new0 (NexarisImageMenuItemPrivate, 1);
	item->priv->box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
	gtk_button_set_child (GTK_BUTTON (item), item->priv->box);
}

static void
nexaris_image_menu_item_finalize (GObject *object)
{
	NexarisImageMenuItem *item = Nexaris_IMAGE_MENU_ITEM (object);

	g_free (item->priv);
	G_OBJECT_CLASS (nexaris_image_menu_item_parent_class)->finalize (object);
}

static void
nexaris_image_menu_item_class_init (NexarisImageMenuItemClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS (klass);

	object_class->finalize = nexaris_image_menu_item_finalize;
}

static GtkWidget *
nexaris_image_menu_item_new_internal (const gchar *label)
{
	NexarisImageMenuItem *item;

	item = g_object_new (Nexaris_TYPE_IMAGE_MENU_ITEM, NULL);

	if (label) {
		GtkWidget *lbl;

		lbl = gtk_label_new_with_mnemonic (label);
		gtk_label_set_xalign (GTK_LABEL (lbl), 0.0);
		gtk_label_set_mnemonic_widget (GTK_LABEL (lbl),
					       GTK_WIDGET (item));
		gtk_box_append (GTK_BOX (item->priv->box), lbl);
	}

	return GTK_WIDGET (item);
}

GtkWidget *
nexaris_image_menu_item_new (void)
{
	return nexaris_image_menu_item_new_internal (NULL);
}

GtkWidget *
nexaris_image_menu_item_new_with_label (const gchar *label)
{
	return nexaris_image_menu_item_new_internal (label);
}

GtkWidget *
nexaris_image_menu_item_new_with_mnemonic (const gchar *label)
{
	return nexaris_image_menu_item_new_internal (label);
}

void
nexaris_image_menu_item_set_image (NexarisImageMenuItem *image_menu_item,
				GtkWidget         *image)
{
	g_return_if_fail (Nexaris_IS_IMAGE_MENU_ITEM (image_menu_item));

	if (image_menu_item->priv->image == image)
		return;
	if (image_menu_item->priv->image != NULL)
		gtk_widget_unparent (image_menu_item->priv->image);

	image_menu_item->priv->image = image;
	if (image != NULL) {
		/* Keep the image before the label inside the button's box. */
		gtk_box_prepend (GTK_BOX (image_menu_item->priv->box), image);
		gtk_widget_set_visible (image, TRUE);
	}
}

GtkWidget *
nexaris_image_menu_item_get_image (NexarisImageMenuItem *image_menu_item)
{
	g_return_val_if_fail (Nexaris_IS_IMAGE_MENU_ITEM (image_menu_item), NULL);

	return image_menu_item->priv->image;
}
