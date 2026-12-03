/* mate-gtk4-stubs.c - GTK4 stub implementations for libmate-desktop
 *
 * The GTK4 build (-Dgtk4=true) is experimental. Several libmate-desktop
 * modules are still written against GTK3-only APIs (GdkScreen, GtkMenuItem,
 * GtkDialog, X11 RandR bindings, custom GtkWidget vfuncs that changed in
 * GTK4). Until they are properly ported, this file provides compile-only
 * stub implementations of their public API so that dependent components
 * can be built and linked against libmate-desktop.
 *
 * None of the functionality here is real: widgets are empty, RandR queries
 * fail, and background/crossfade operations are no-ops.
 *
 * Copyright (C) 2026 MATE Developers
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

#define MATE_DESKTOP_USE_UNSTABLE_API
#include "mate-bg.h"
#include "mate-hsv.h"
#include "mate-colorsel.h"
#include "mate-colorseldialog.h"
#include "mate-image-menu-item.h"
#include "mate-rr.h"
#include "mate-rr-config.h"
#include "mate-rr-labeler.h"

/* ------------------------------------------------------------------ */
/* MateBG                                                              */
/* ------------------------------------------------------------------ */

struct _MateBG
{
	GObject parent_instance;

	char            *filename;
	MateBGPlacement  placement;
	MateBGColorType  color_type;
	GdkRGBA          primary;
	GdkRGBA          secondary;
	gboolean         draw_background;
	guint            picture_opacity;
};

struct _MateBGClass
{
	GObjectClass parent_class;
};

enum {
	CHANGED,
	TRANSITIONED,
	LAST_SIGNAL
};

static guint mate_bg_signals[LAST_SIGNAL];

G_DEFINE_TYPE (MateBG, mate_bg, G_TYPE_OBJECT)

static void
mate_bg_init (MateBG *bg)
{
	bg->placement = MATE_BG_PLACEMENT_ZOOMED;
	bg->color_type = MATE_BG_COLOR_SOLID;
	bg->draw_background = TRUE;
	bg->picture_opacity = 100;
}

static void
mate_bg_finalize (GObject *object)
{
	MateBG *bg = MATE_BG (object);

	g_free (bg->filename);
	G_OBJECT_CLASS (mate_bg_parent_class)->finalize (object);
}

static void
mate_bg_class_init (MateBGClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS (klass);

	object_class->finalize = mate_bg_finalize;

	mate_bg_signals[CHANGED] =
		g_signal_new ("changed",
			      G_TYPE_FROM_CLASS (klass),
			      G_SIGNAL_RUN_LAST,
			      0, NULL, NULL,
			      g_cclosure_marshal_VOID__VOID,
			      G_TYPE_NONE, 0);
	mate_bg_signals[TRANSITIONED] =
		g_signal_new ("transitioned",
			      G_TYPE_FROM_CLASS (klass),
			      G_SIGNAL_RUN_LAST,
			      0, NULL, NULL,
			      g_cclosure_marshal_VOID__VOID,
			      G_TYPE_NONE, 0);
}

static gboolean
mate_bg_settings_equal (MateBG    *bg,
			const char *filename,
			MateBGPlacement placement,
			MateBGColorType color_type,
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
mate_bg_apply (MateBG          *bg,
	       const char       *filename,
	       MateBGPlacement   placement,
	       MateBGColorType   color_type,
	       const GdkRGBA    *primary,
	       const GdkRGBA    *secondary,
	       gboolean          draw_background,
	       guint             picture_opacity)
{
	if (mate_bg_settings_equal (bg, filename, placement, color_type,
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

	g_signal_emit (bg, mate_bg_signals[CHANGED], 0);
}

static void
mate_bg_rgba_to_hex (const GdkRGBA *rgba,
		     char          out[8])
{
	guint r = CLAMP (rgba->red * 255 + 0.5, 0, 255);
	guint g = CLAMP (rgba->green * 255 + 0.5, 0, 255);
	guint b = CLAMP (rgba->blue * 255 + 0.5, 0, 255);

	g_snprintf (out, 8, "#%02X%02X%02X", r, g, b);
}

static MateBGPlacement
mate_bg_parse_placement (const char *nick)
{
	if (g_strcmp0 (nick, "wallpaper") == 0)
		return MATE_BG_PLACEMENT_TILED;
	if (g_strcmp0 (nick, "zoom") == 0)
		return MATE_BG_PLACEMENT_ZOOMED;
	if (g_strcmp0 (nick, "centered") == 0)
		return MATE_BG_PLACEMENT_CENTERED;
	if (g_strcmp0 (nick, "scaled") == 0)
		return MATE_BG_PLACEMENT_SCALED;
	if (g_strcmp0 (nick, "stretched") == 0)
		return MATE_BG_PLACEMENT_FILL_SCREEN;
	if (g_strcmp0 (nick, "spanned") == 0)
		return MATE_BG_PLACEMENT_SPANNED;
	return MATE_BG_PLACEMENT_ZOOMED;
}

static MateBGColorType
mate_bg_parse_color_type (const char *nick)
{
	if (g_strcmp0 (nick, "horizontal-gradient") == 0)
		return MATE_BG_COLOR_H_GRADIENT;
	if (g_strcmp0 (nick, "vertical-gradient") == 0)
		return MATE_BG_COLOR_V_GRADIENT;
	return MATE_BG_COLOR_SOLID;
}

static void
mate_bg_load_color (GSettings       *settings,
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

MateBG *
mate_bg_new (void)
{
	return g_object_new (MATE_TYPE_BG, NULL);
}

void
mate_bg_load_from_gsettings (MateBG    *bg,
			     GSettings *settings)
{
	GdkRGBA         primary = { 0, 0, 0, 1 };
	GdkRGBA         secondary = { 0, 0, 0, 1 };
	MateBGPlacement placement;
	MateBGColorType color_type;
	const char     *filename;
	gchar          *filename_copy = NULL;
	gboolean        draw_background;
	guint           opacity;
	gchar          *placement_nick, *color_nick;

	g_return_if_fail (MATE_IS_BG (bg));
	g_return_if_fail (G_IS_SETTINGS (settings));

	draw_background = g_settings_get_boolean (settings,
						  MATE_BG_KEY_DRAW_BACKGROUND);
	opacity = g_settings_get_int (settings, MATE_BG_KEY_PICTURE_OPACITY);
	if (opacity > 100)
		opacity = 100;

	mate_bg_load_color (settings, MATE_BG_KEY_PRIMARY_COLOR, &primary);
	mate_bg_load_color (settings, MATE_BG_KEY_SECONDARY_COLOR, &secondary);

	color_nick = g_settings_get_string (settings, MATE_BG_KEY_COLOR_TYPE);
	color_type = mate_bg_parse_color_type (color_nick);
	g_free (color_nick);

	placement_nick = g_settings_get_string (settings,
						MATE_BG_KEY_PICTURE_PLACEMENT);
	placement = mate_bg_parse_placement (placement_nick);
	g_free (placement_nick);

	filename = g_settings_get_string (settings, MATE_BG_KEY_PICTURE_FILENAME);
	filename_copy = g_strdup (filename);

	mate_bg_apply (bg, filename_copy, placement, color_type,
		       &primary, &secondary, draw_background, opacity);
	g_free (filename_copy);
}

void
mate_bg_load_from_preferences (MateBG *bg)
{
	GSettings *settings;

	g_return_if_fail (MATE_IS_BG (bg));

	settings = g_settings_new (MATE_BG_SCHEMA);
	mate_bg_load_from_gsettings (bg, settings);
	g_object_unref (settings);
}

void
mate_bg_load_from_system_preferences (MateBG *bg)
{
	mate_bg_load_from_preferences (bg);
}

void
mate_bg_load_from_system_gsettings (MateBG    *bg,
				    GSettings *settings,
				    gboolean   reset_apply)
{
	mate_bg_load_from_gsettings (bg, settings);
}

void
mate_bg_save_to_gsettings (MateBG    *bg,
			   GSettings *settings)
{
	const char *placement_nick, *color_nick;
	char        primary_hex[8], secondary_hex[8];

	g_return_if_fail (MATE_IS_BG (bg));
	g_return_if_fail (G_IS_SETTINGS (settings));

	mate_bg_rgba_to_hex (&bg->primary, primary_hex);
	mate_bg_rgba_to_hex (&bg->secondary, secondary_hex);

	switch (bg->color_type) {
	case MATE_BG_COLOR_H_GRADIENT:
		color_nick = "horizontal-gradient";
		break;
	case MATE_BG_COLOR_V_GRADIENT:
		color_nick = "vertical-gradient";
		break;
	default:
		color_nick = "solid";
		break;
	}

	switch (bg->placement) {
	case MATE_BG_PLACEMENT_TILED:
		placement_nick = "wallpaper";
		break;
	case MATE_BG_PLACEMENT_CENTERED:
		placement_nick = "centered";
		break;
	case MATE_BG_PLACEMENT_SCALED:
		placement_nick = "scaled";
		break;
	case MATE_BG_PLACEMENT_FILL_SCREEN:
		placement_nick = "stretched";
		break;
	case MATE_BG_PLACEMENT_SPANNED:
		placement_nick = "spanned";
		break;
	default:
		placement_nick = "zoom";
		break;
	}

	g_settings_set_boolean (settings, MATE_BG_KEY_DRAW_BACKGROUND,
				bg->draw_background);
	g_settings_set_string (settings, MATE_BG_KEY_PICTURE_FILENAME,
			       bg->filename ? bg->filename : "");
	g_settings_set_string (settings, MATE_BG_KEY_PICTURE_PLACEMENT,
			       placement_nick);
	g_settings_set_int (settings, MATE_BG_KEY_PICTURE_OPACITY,
			    bg->picture_opacity);
	g_settings_set_string (settings, MATE_BG_KEY_PRIMARY_COLOR,
			       primary_hex);
	g_settings_set_string (settings, MATE_BG_KEY_SECONDARY_COLOR,
			       secondary_hex);
	g_settings_set_string (settings, MATE_BG_KEY_COLOR_TYPE,
			       color_nick);
}

void
mate_bg_save_to_preferences (MateBG *bg)
{
	GSettings *settings;

	g_return_if_fail (MATE_IS_BG (bg));

	settings = g_settings_new (MATE_BG_SCHEMA);
	mate_bg_save_to_gsettings (bg, settings);
	g_object_unref (settings);
}

void
mate_bg_set_filename (MateBG     *bg,
		      const char *filename)
{
	g_return_if_fail (MATE_IS_BG (bg));

	g_free (bg->filename);
	bg->filename = g_strdup (filename);
}

void
mate_bg_set_placement (MateBG         *bg,
		       MateBGPlacement placement)
{
	g_return_if_fail (MATE_IS_BG (bg));

	bg->placement = placement;
}

void
mate_bg_set_color (MateBG        *bg,
		   MateBGColorType type,
		   GdkRGBA        *primary,
		   GdkRGBA        *secondary)
{
	g_return_if_fail (MATE_IS_BG (bg));

	bg->color_type = type;
	if (primary)
		bg->primary = *primary;
	if (secondary)
		bg->secondary = *secondary;
}

void
mate_bg_set_draw_background (MateBG   *bg,
			     gboolean draw_background)
{
	g_return_if_fail (MATE_IS_BG (bg));

	bg->draw_background = draw_background;
}

gboolean
mate_bg_get_draw_background (MateBG *bg)
{
	g_return_val_if_fail (MATE_IS_BG (bg), FALSE);

	return bg->draw_background;
}

MateBGPlacement
mate_bg_get_placement (MateBG *bg)
{
	g_return_val_if_fail (MATE_IS_BG (bg), MATE_BG_PLACEMENT_ZOOMED);

	return bg->placement;
}

void
mate_bg_get_color (MateBG        *bg,
		   MateBGColorType *type,
		   GdkRGBA         *primary,
		   GdkRGBA         *secondary)
{
	g_return_if_fail (MATE_IS_BG (bg));

	if (type)
		*type = bg->color_type;
	if (primary)
		*primary = bg->primary;
	if (secondary)
		*secondary = bg->secondary;
}

const gchar *
mate_bg_get_filename (MateBG *bg)
{
	g_return_val_if_fail (MATE_IS_BG (bg), NULL);

	return bg->filename;
}

/* Render the background into a new ARGB32 cairo surface of @width x @height. */
static cairo_surface_t *
mate_bg_render_surface (MateBG *bg,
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
	if (bg->color_type == MATE_BG_COLOR_SOLID ||
	    gdk_rgba_equal (&bg->primary, &bg->secondary)) {
		gdk_cairo_set_source_rgba (cr, &bg->primary);
		cairo_paint (cr);
	} else {
		if (bg->color_type == MATE_BG_COLOR_H_GRADIENT) {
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
		int        iw, ih;
		double     scale, dx, dy, alpha;

		img = gdk_pixbuf_new_from_file (bg->filename, NULL);
		if (img != NULL) {
			iw = gdk_pixbuf_get_width (img);
			ih = gdk_pixbuf_get_height (img);
			alpha = CLAMP (bg->picture_opacity / 100.0, 0.0, 1.0);

			switch (bg->placement) {
			case MATE_BG_PLACEMENT_TILED:
				for (dy = 0; dy < height; dy += ih) {
					for (dx = 0; dx < width; dx += iw) {
						cairo_save (cr);
						cairo_translate (cr, dx, dy);
						gdk_cairo_set_source_pixbuf (cr, img, 0, 0);
						cairo_paint_with_alpha (cr, alpha);
						cairo_restore (cr);
					}
				}
				break;

			case MATE_BG_PLACEMENT_CENTERED:
				dx = (width - iw) / 2.0;
				dy = (height - ih) / 2.0;
				cairo_save (cr);
				cairo_translate (cr, dx, dy);
				gdk_cairo_set_source_pixbuf (cr, img, 0, 0);
				cairo_paint_with_alpha (cr, alpha);
				cairo_restore (cr);
				break;

			case MATE_BG_PLACEMENT_SCALED:
				scale = MIN ((double) width / iw,
					    (double) height / ih);
				dx = (width - iw * scale) / 2.0;
				dy = (height - ih * scale) / 2.0;
				cairo_save (cr);
				cairo_translate (cr, dx, dy);
				cairo_scale (cr, scale, scale);
				gdk_cairo_set_source_pixbuf (cr, img, 0, 0);
				cairo_paint_with_alpha (cr, alpha);
				cairo_restore (cr);
				break;

			case MATE_BG_PLACEMENT_FILL_SCREEN:
				cairo_save (cr);
				cairo_scale (cr, (double) width / iw,
					     (double) height / ih);
				gdk_cairo_set_source_pixbuf (cr, img, 0, 0);
				cairo_paint_with_alpha (cr, alpha);
				cairo_restore (cr);
				break;

			case MATE_BG_PLACEMENT_SPANNED:
			case MATE_BG_PLACEMENT_ZOOMED:
			default:
				scale = MAX ((double) width / iw,
					    (double) height / ih);
				dx = (width - iw * scale) / 2.0;
				dy = (height - ih * scale) / 2.0;
				cairo_save (cr);
				cairo_translate (cr, dx, dy);
				cairo_scale (cr, scale, scale);
				gdk_cairo_set_source_pixbuf (cr, img, 0, 0);
				cairo_paint_with_alpha (cr, alpha);
				cairo_restore (cr);
				break;
			}

			g_object_unref (img);
		}
	}

	cairo_destroy (cr);
	return surface;
}

void
mate_bg_draw (MateBG       *bg,
	      GdkPixbuf     *dest,
	      GdkScreen     *screen,
	      gboolean       is_root)
{
	cairo_surface_t *surface;
	GdkPixbuf       *rendered;
	int              width, height;

	g_return_if_fail (MATE_IS_BG (bg));
	g_return_if_fail (GDK_IS_PIXBUF (dest));

	width = gdk_pixbuf_get_width (dest);
	height = gdk_pixbuf_get_height (dest);

	surface = mate_bg_render_surface (bg, width, height);
	if (surface == NULL)
		return;

	rendered = gdk_pixbuf_get_from_surface (surface, 0, 0,
						width, height);
	cairo_surface_destroy (surface);

	if (rendered != NULL) {
		gdk_pixbuf_copy_area (rendered, 0, 0, width, height,
				      dest, 0, 0);
		g_object_unref (rendered);
	}
}

cairo_surface_t *
mate_bg_create_surface (MateBG        *bg,
			GdkWindow      *window,
			int             width,
			int             height,
			gboolean        root)
{
	return mate_bg_render_surface (bg, width, height);
}

cairo_surface_t *
mate_bg_create_surface_scale (MateBG        *bg,
			      GdkWindow      *window,
			      int             width,
			      int             height,
			      int             scale,
			      gboolean        root)
{
	if (scale < 1)
		scale = 1;
	return mate_bg_render_surface (bg, width * scale, height * scale);
}

gboolean
mate_bg_get_image_size (MateBG                     *bg,
			MateDesktopThumbnailFactory *factory,
			int                          best_width,
			int                          best_height,
			int                         *width,
			int                         *height)
{
	return FALSE;
}

GdkPixbuf *
mate_bg_create_thumbnail (MateBG                     *bg,
			  MateDesktopThumbnailFactory *factory,
			  GdkScreen                   *screen,
			  int                          dest_width,
			  int                          dest_height)
{
	return NULL;
}

gboolean
mate_bg_is_dark (MateBG *bg,
		 int    dest_width,
		 int    dest_height)
{
	return FALSE;
}

gboolean
mate_bg_has_multiple_sizes (MateBG *bg)
{
	return FALSE;
}

gboolean
mate_bg_changes_with_time (MateBG *bg)
{
	return FALSE;
}

GdkPixbuf *
mate_bg_create_frame_thumbnail (MateBG                     *bg,
				MateDesktopThumbnailFactory *factory,
				GdkScreen                   *screen,
				int                          dest_width,
				int                          dest_height,
				int                          frame_num)
{
	return NULL;
}

void
mate_bg_set_surface_as_root (GdkScreen       *screen,
			     cairo_surface_t *surface)
{
}

MateBGCrossfade *
mate_bg_set_surface_as_root_with_crossfade (GdkScreen       *screen,
					    cairo_surface_t *surface)
{
	return NULL;
}

cairo_surface_t *
mate_bg_get_surface_from_root (GdkScreen *screen)
{
	return NULL;
}

/* ------------------------------------------------------------------ */
/* MateBGCrossfade                                                     */
/* ------------------------------------------------------------------ */

struct _MateBGCrossfadePrivate
{
	int width;
	int height;
	gboolean started;
};

G_DEFINE_TYPE (MateBGCrossfade, mate_bg_crossfade, G_TYPE_OBJECT)

static void
mate_bg_crossfade_init (MateBGCrossfade *fade)
{
	fade->priv = g_new0 (MateBGCrossfadePrivate, 1);
}

static void
mate_bg_crossfade_finalize (GObject *object)
{
	MateBGCrossfade *fade = MATE_BG_CROSSFADE (object);

	g_free (fade->priv);
	G_OBJECT_CLASS (mate_bg_crossfade_parent_class)->finalize (object);
}

static void
mate_bg_crossfade_class_init (MateBGCrossfadeClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS (klass);

	object_class->finalize = mate_bg_crossfade_finalize;

	/* Callers (e.g. eel-background) connect to "finished"; the GTK4
	 * stub never runs a real animation so it is never emitted, but
	 * the signal must exist for g_signal_connect to succeed. */
	g_signal_new ("finished", G_TYPE_FROM_CLASS (klass),
		      G_SIGNAL_RUN_LAST,
		      0, NULL, NULL,
		      g_cclosure_marshal_VOID__POINTER,
		      G_TYPE_NONE, 1, G_TYPE_POINTER);
}

MateBGCrossfade *
mate_bg_crossfade_new (int width, int height)
{
	MateBGCrossfade *fade;

	fade = g_object_new (MATE_TYPE_BG_CROSSFADE, NULL);
	fade->priv->width = width;
	fade->priv->height = height;

	return fade;
}

gboolean
mate_bg_crossfade_set_start_surface (MateBGCrossfade *fade,
				     cairo_surface_t *surface)
{
	return TRUE;
}

gboolean
mate_bg_crossfade_set_end_surface (MateBGCrossfade *fade,
				   cairo_surface_t *surface)
{
	return TRUE;
}

void
mate_bg_crossfade_start (MateBGCrossfade *fade,
			 GdkWindow        *window)
{
	fade->priv->started = TRUE;
}

void
mate_bg_crossfade_start_widget (MateBGCrossfade *fade,
				GtkWidget       *widget)
{
	fade->priv->started = TRUE;
}

gboolean
mate_bg_crossfade_is_started (MateBGCrossfade *fade)
{
	/* The crossfade animation is not implemented for GTK4/Wayland.
	 * Report "not started" so callers draw the final surface
	 * immediately instead of waiting forever for a "finished"
	 * signal that would never arrive (which used to leave the
	 * desktop background permanently undrawn when
	 * org.mate.background background-fade is enabled).
	 */
	return FALSE;
}

void
mate_bg_crossfade_stop (MateBGCrossfade *fade)
{
	fade->priv->started = FALSE;
}

/* ------------------------------------------------------------------ */
/* MateHSV                                                             */
/* ------------------------------------------------------------------ */

struct _MateHSVPrivate
{
	gdouble h;
	gdouble s;
	gdouble v;
	gint    size;
	gint    ring_width;
	gboolean adjusting;
};

G_DEFINE_TYPE (MateHSV, mate_hsv, GTK_TYPE_WIDGET)

static void
mate_hsv_init (MateHSV *hsv)
{
	hsv->priv = g_new0 (MateHSVPrivate, 1);
	hsv->priv->size = 100;
	hsv->priv->ring_width = 10;
}

static void
mate_hsv_finalize (GObject *object)
{
	MateHSV *hsv = MATE_HSV (object);

	g_free (hsv->priv);
	G_OBJECT_CLASS (mate_hsv_parent_class)->finalize (object);
}

static void
mate_hsv_class_init (MateHSVClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS (klass);

	object_class->finalize = mate_hsv_finalize;
}

GtkWidget *
mate_hsv_new (void)
{
	return GTK_WIDGET (g_object_new (MATE_TYPE_HSV, NULL));
}

void
mate_hsv_set_color (MateHSV *hsv,
		    double   h,
		    double   s,
		    double   v)
{
	hsv->priv->h = h;
	hsv->priv->s = s;
	hsv->priv->v = v;
}

void
mate_hsv_get_color (MateHSV *hsv,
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
mate_hsv_set_metrics (MateHSV *hsv,
		      gint     size,
		      gint     ring_width)
{
	hsv->priv->size = size;
	hsv->priv->ring_width = ring_width;
}

void
mate_hsv_get_metrics (MateHSV *hsv,
		      gint    *size,
		      gint    *ring_width)
{
	if (size)
		*size = hsv->priv->size;
	if (ring_width)
		*ring_width = hsv->priv->ring_width;
}

gboolean
mate_hsv_is_adjusting (MateHSV *hsv)
{
	return hsv->priv->adjusting;
}

/* ------------------------------------------------------------------ */
/* MateColorSelection                                                  */
/* ------------------------------------------------------------------ */

struct _MateColorSelectionPrivate
{
	gboolean has_opacity;
	gboolean has_palette;
};

G_DEFINE_TYPE (MateColorSelection, mate_color_selection, GTK_TYPE_BOX)

static void
mate_color_selection_init (MateColorSelection *colorsel)
{
	colorsel->private_data = g_new0 (MateColorSelectionPrivate, 1);
}

static void
mate_color_selection_finalize (GObject *object)
{
	MateColorSelection *colorsel = MATE_COLOR_SELECTION (object);

	g_free (colorsel->private_data);
	G_OBJECT_CLASS (mate_color_selection_parent_class)->finalize (object);
}

static void
mate_color_selection_class_init (MateColorSelectionClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS (klass);

	object_class->finalize = mate_color_selection_finalize;
}

GtkWidget *
mate_color_selection_new (void)
{
	return GTK_WIDGET (g_object_new (MATE_TYPE_COLOR_SELECTION, NULL));
}

gboolean
mate_color_selection_get_has_opacity_control (MateColorSelection *colorsel)
{
	return colorsel->private_data->has_opacity;
}

void
mate_color_selection_set_has_opacity_control (MateColorSelection *colorsel,
					      gboolean           has_opacity)
{
	colorsel->private_data->has_opacity = has_opacity;
}

gboolean
mate_color_selection_get_has_palette (MateColorSelection *colorsel)
{
	return colorsel->private_data->has_palette;
}

void
mate_color_selection_set_has_palette (MateColorSelection *colorsel,
				      gboolean           has_palette)
{
	colorsel->private_data->has_palette = has_palette;
}

void
mate_color_selection_set_current_rgba (MateColorSelection *colorsel,
				       const GdkRGBA    *color)
{
}

void
mate_color_selection_set_current_alpha (MateColorSelection *colorsel,
					guint16            alpha)
{
}

void
mate_color_selection_get_current_rgba (MateColorSelection *colorsel,
				       GdkRGBA          *color)
{
	if (color)
		*color = (GdkRGBA) { 0, 0, 0, 1 };
}

guint16
mate_color_selection_get_current_alpha (MateColorSelection *colorsel)
{
	return 0xffff;
}

void
mate_color_selection_set_previous_color (MateColorSelection *colorsel,
					 const GdkRGBA    *color)
{
}

void
mate_color_selection_set_previous_alpha (MateColorSelection *colorsel,
					 guint16            alpha)
{
}

void
mate_color_selection_get_previous_color (MateColorSelection *colorsel,
					 GdkRGBA          *color)
{
	if (color)
		*color = (GdkRGBA) { 0, 0, 0, 1 };
}

guint16
mate_color_selection_get_previous_alpha (MateColorSelection *colorsel)
{
	return 0xffff;
}

gboolean
mate_color_selection_is_adjusting (MateColorSelection *colorsel)
{
	return FALSE;
}

gboolean
mate_color_selection_palette_from_string (const gchar  *str,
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
mate_color_selection_palette_to_string (const GdkRGBA *colors,
					gint            n_colors)
{
	return g_strdup ("");
}

static MateColorSelectionChangePaletteFunc change_palette_hook = NULL;

#ifndef GDK_MULTIHEAD_SAFE
MateColorSelectionChangePaletteFunc
mate_color_selection_set_change_palette_hook (MateColorSelectionChangePaletteFunc func)
{
	MateColorSelectionChangePaletteFunc old = change_palette_hook;
	change_palette_hook = func;
	return old;
}
#endif

static MateColorSelectionChangePaletteWithScreenFunc change_palette_with_screen_hook = NULL;

MateColorSelectionChangePaletteWithScreenFunc
mate_color_selection_set_change_palette_with_screen_hook (MateColorSelectionChangePaletteWithScreenFunc func)
{
	MateColorSelectionChangePaletteWithScreenFunc old = change_palette_with_screen_hook;
	change_palette_with_screen_hook = func;
	return old;
}

void
mate_color_selection_set_color (MateColorSelection *colorsel,
				gdouble           *color)
{
}

void
mate_color_selection_get_color (MateColorSelection *colorsel,
				gdouble           *color)
{
	if (color) {
		color[0] = 0;
		color[1] = 0;
		color[2] = 0;
	}
}

/* ------------------------------------------------------------------ */
/* MateColorSelectionDialog                                            */
/* ------------------------------------------------------------------ */

G_DEFINE_TYPE (MateColorSelectionDialog, mate_color_selection_dialog, GTK_TYPE_WINDOW)

static void
mate_color_selection_dialog_init (MateColorSelectionDialog *colorsel)
{
}

static void
mate_color_selection_dialog_class_init (MateColorSelectionDialogClass *klass)
{
}

GtkWidget *
mate_color_selection_dialog_new (const gchar *title)
{
	MateColorSelectionDialog *dialog;
	GtkWidget *vbox;

	dialog = g_object_new (MATE_TYPE_COLOR_SELECTION_DIALOG, NULL);

	gtk_window_set_title (GTK_WINDOW (dialog), title ? title : "");
	gtk_window_set_modal (GTK_WINDOW (dialog), TRUE);
	gtk_window_set_default_size (GTK_WINDOW (dialog), 400, 300);

	vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 6);
	gtk_window_set_child (GTK_WINDOW (dialog), vbox);

	dialog->colorsel = mate_color_selection_new ();
	gtk_box_append (GTK_BOX (vbox), dialog->colorsel);

	dialog->ok_button = gtk_button_new_with_label ("OK");
	dialog->cancel_button = gtk_button_new_with_label ("Cancel");
	dialog->help_button = gtk_button_new_with_label ("Help");

	return GTK_WIDGET (dialog);
}

GtkWidget *
mate_color_selection_dialog_get_color_selection (MateColorSelectionDialog *colorsel)
{
	return colorsel->colorsel;
}

/* ------------------------------------------------------------------ */
/* MateImageMenuItem                                                   */
/* ------------------------------------------------------------------ */

struct _MateImageMenuItemPrivate
{
	GtkWidget *image;
};

G_DEFINE_TYPE (MateImageMenuItem, mate_image_menu_item, GTK_TYPE_WIDGET)

static void
mate_image_menu_item_init (MateImageMenuItem *item)
{
	item->priv = g_new0 (MateImageMenuItemPrivate, 1);
}

static void
mate_image_menu_item_finalize (GObject *object)
{
	MateImageMenuItem *item = MATE_IMAGE_MENU_ITEM (object);

	g_free (item->priv);
	G_OBJECT_CLASS (mate_image_menu_item_parent_class)->finalize (object);
}

static void
mate_image_menu_item_class_init (MateImageMenuItemClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS (klass);

	object_class->finalize = mate_image_menu_item_finalize;
}

static GtkWidget *
mate_image_menu_item_new_internal (const gchar *label)
{
	MateImageMenuItem *item;

	item = g_object_new (MATE_TYPE_IMAGE_MENU_ITEM, NULL);

	if (label) {
		GtkWidget *lbl = gtk_label_new (label);
		gtk_widget_set_parent (lbl, GTK_WIDGET (item));
	}

	return GTK_WIDGET (item);
}

GtkWidget *
mate_image_menu_item_new (void)
{
	return mate_image_menu_item_new_internal (NULL);
}

GtkWidget *
mate_image_menu_item_new_with_label (const gchar *label)
{
	return mate_image_menu_item_new_internal (label);
}

GtkWidget *
mate_image_menu_item_new_with_mnemonic (const gchar *label)
{
	return mate_image_menu_item_new_internal (label);
}

void
mate_image_menu_item_set_image (MateImageMenuItem *image_menu_item,
				GtkWidget         *image)
{
	image_menu_item->priv->image = image;
}

GtkWidget *
mate_image_menu_item_get_image (MateImageMenuItem *image_menu_item)
{
	return image_menu_item->priv->image;
}

/* ------------------------------------------------------------------ */
/* MateRRScreen / MateRROutput / MateRRCrtc / MateRRMode               */
/* ------------------------------------------------------------------ */

GQuark
mate_rr_error_quark (void)
{
	return g_quark_from_static_string ("mate-rr-error-quark");
}

G_DEFINE_TYPE (MateRRScreen, mate_rr_screen, G_TYPE_OBJECT)

static void
mate_rr_screen_init (MateRRScreen *screen)
{
}

static void
mate_rr_screen_class_init (MateRRScreenClass *klass)
{
}

/* MateRROutput/MateRRCrtc/MateRRMode are opaque typedefs in mate-rr.h;
 * define minimal GObject structs here for the stubs. */
struct MateRROutput
{
	GObject parent_instance;
};
struct MateRROutputClass
{
	GObjectClass parent_class;
};
typedef struct MateRROutput MateRROutput;
typedef struct MateRROutputClass MateRROutputClass;

struct MateRRCrtc
{
	GObject parent_instance;
};
struct MateRRCrtcClass
{
	GObjectClass parent_class;
};
typedef struct MateRRCrtc MateRRCrtc;
typedef struct MateRRCrtcClass MateRRCrtcClass;

struct MateRRMode
{
	GObject parent_instance;
};
struct MateRRModeClass
{
	GObjectClass parent_class;
};
typedef struct MateRRMode MateRRMode;
typedef struct MateRRModeClass MateRRModeClass;

G_DEFINE_TYPE (MateRROutput, mate_rr_output, G_TYPE_OBJECT)
static void mate_rr_output_init (MateRROutput *o) {}
static void mate_rr_output_class_init (MateRROutputClass *k) {}

G_DEFINE_TYPE (MateRRCrtc, mate_rr_crtc, G_TYPE_OBJECT)
static void mate_rr_crtc_init (MateRRCrtc *c) {}
static void mate_rr_crtc_class_init (MateRRCrtcClass *k) {}

G_DEFINE_TYPE (MateRRMode, mate_rr_mode, G_TYPE_OBJECT)
static void mate_rr_mode_init (MateRRMode *m) {}
static void mate_rr_mode_class_init (MateRRModeClass *k) {}

MateRRScreen *
mate_rr_screen_new (GdkScreen *screen,
		    GError   **error)
{
	g_set_error (error, MATE_RR_ERROR, MATE_RR_ERROR_UNKNOWN,
		     "RandR is not supported in the GTK4 stub build");
	return NULL;
}

MateRROutput **
mate_rr_screen_list_outputs (MateRRScreen *screen)
{
	return NULL;
}

MateRRCrtc **
mate_rr_screen_list_crtcs (MateRRScreen *screen)
{
	return NULL;
}

MateRRMode **
mate_rr_screen_list_modes (MateRRScreen *screen)
{
	return NULL;
}

MateRRMode **
mate_rr_screen_list_clone_modes (MateRRScreen *screen)
{
	return NULL;
}

void
mate_rr_screen_set_size (MateRRScreen *screen,
			 int            width,
			 int            height,
			 int            mm_width,
			 int            mm_height)
{
}

MateRRCrtc *
mate_rr_screen_get_crtc_by_id (MateRRScreen *screen,
			       guint32        id)
{
	return NULL;
}

gboolean
mate_rr_screen_refresh (MateRRScreen *screen,
			GError       **error)
{
	return FALSE;
}

MateRROutput *
mate_rr_screen_get_output_by_id (MateRRScreen *screen,
				 guint32        id)
{
	return NULL;
}

MateRROutput *
mate_rr_screen_get_output_by_name (MateRRScreen *screen,
				   const char    *name)
{
	return NULL;
}

void
mate_rr_screen_get_ranges (MateRRScreen *screen,
			   int           *min_width,
			   int           *max_width,
			   int           *min_height,
			   int           *max_height)
{
	if (min_width)
		*min_width = 0;
	if (max_width)
		*max_width = 0;
	if (min_height)
		*min_height = 0;
	if (max_height)
		*max_height = 0;
}

void
mate_rr_screen_get_timestamps (MateRRScreen *screen,
			       guint32      *change_timestamp_ret,
			       guint32      *config_timestamp_ret)
{
	if (change_timestamp_ret)
		*change_timestamp_ret = 0;
	if (config_timestamp_ret)
		*config_timestamp_ret = 0;
}

void
mate_rr_screen_set_primary_output (MateRRScreen *screen,
				   MateRROutput *output)
{
}

/* MateRROutput */

guint32
mate_rr_output_get_id (MateRROutput *output)
{
	return 0;
}

const char *
mate_rr_output_get_name (MateRROutput *output)
{
	return "";
}

gboolean
mate_rr_output_is_connected (MateRROutput *output)
{
	return FALSE;
}

int
mate_rr_output_get_size_inches (MateRROutput *output)
{
	return 0;
}

int
mate_rr_output_get_width_mm (MateRROutput *output)
{
	return 0;
}

int
mate_rr_output_get_height_mm (MateRROutput *output)
{
	return 0;
}

const guint8 *
mate_rr_output_get_edid_data (MateRROutput *output)
{
	return NULL;
}

MateRRCrtc **
mate_rr_output_get_possible_crtcs (MateRROutput *output)
{
	return NULL;
}

MateRRMode *
mate_rr_output_get_current_mode (MateRROutput *output)
{
	return NULL;
}

MateRRCrtc *
mate_rr_output_get_crtc (MateRROutput *output)
{
	return NULL;
}

const char *
mate_rr_output_get_connector_type (MateRROutput *output)
{
	return "";
}

gboolean
mate_rr_output_is_laptop (MateRROutput *output)
{
	return FALSE;
}

gboolean
mate_rr_output_get_hotplug_mode_update (MateRROutput *output)
{
	return FALSE;
}

void
mate_rr_output_get_position (MateRROutput *output,
			     int           *x,
			     int           *y)
{
	if (x)
		*x = 0;
	if (y)
		*y = 0;
}

gboolean
mate_rr_output_can_clone (MateRROutput *output,
			  MateRROutput *clone)
{
	return FALSE;
}

MateRRMode **
mate_rr_output_list_modes (MateRROutput *output)
{
	return NULL;
}

MateRRMode *
mate_rr_output_get_preferred_mode (MateRROutput *output)
{
	return NULL;
}

gboolean
mate_rr_output_supports_mode (MateRROutput *output,
			      MateRRMode   *mode)
{
	return FALSE;
}

gboolean
mate_rr_output_get_is_primary (MateRROutput *output)
{
	return FALSE;
}

/* MateRRMode */

guint32
mate_rr_mode_get_id (MateRRMode *mode)
{
	return 0;
}

guint
mate_rr_mode_get_width (MateRRMode *mode)
{
	return 0;
}

guint
mate_rr_mode_get_height (MateRRMode *mode)
{
	return 0;
}

int
mate_rr_mode_get_freq (MateRRMode *mode)
{
	return 0;
}

/* MateRRCrtc */

guint32
mate_rr_crtc_get_id (MateRRCrtc *crtc)
{
	return 0;
}

gboolean
mate_rr_crtc_set_config (MateRRCrtc    *crtc,
			 int             x,
			 int             y,
			 MateRRMode     *mode,
			 MateRRRotation  rotation,
			 MateRROutput  **outputs,
			 int             n_outputs,
			 GError        **error)
{
	g_set_error (error, MATE_RR_ERROR, MATE_RR_ERROR_UNKNOWN,
		     "RandR is not supported in the GTK4 stub build");
	return FALSE;
}

gboolean
mate_rr_crtc_set_config_with_time (MateRRCrtc    *crtc,
				   guint32        timestamp,
				   int            x,
				   int            y,
				   MateRRMode    *mode,
				   MateRRRotation rotation,
				   MateRROutput **outputs,
				   int            n_outputs,
				   GError       **error)
{
	g_set_error (error, MATE_RR_ERROR, MATE_RR_ERROR_UNKNOWN,
		     "RandR is not supported in the GTK4 stub build");
	return FALSE;
}

gboolean
mate_rr_crtc_can_drive_output (MateRRCrtc   *crtc,
			       MateRROutput *output)
{
	return FALSE;
}

MateRRMode *
mate_rr_crtc_get_current_mode (MateRRCrtc *crtc)
{
	return NULL;
}

void
mate_rr_crtc_get_position (MateRRCrtc *crtc,
			   int         *x,
			   int         *y)
{
	if (x)
		*x = 0;
	if (y)
		*y = 0;
}

MateRRRotation
mate_rr_crtc_get_current_rotation (MateRRCrtc *crtc)
{
	return MATE_RR_ROTATION_0;
}

MateRRRotation
mate_rr_crtc_get_rotations (MateRRCrtc *crtc)
{
	return MATE_RR_ROTATION_0;
}

gboolean
mate_rr_crtc_supports_rotation (MateRRCrtc    *crtc,
				MateRRRotation rotation)
{
	return FALSE;
}

gboolean
mate_rr_crtc_get_gamma (MateRRCrtc     *crtc,
			int           *size,
			unsigned short **red,
			unsigned short **green,
			unsigned short **blue)
{
	return FALSE;
}

void
mate_rr_crtc_set_gamma (MateRRCrtc     *crtc,
			int             size,
			unsigned short *red,
			unsigned short *green,
			unsigned short *blue)
{
}

/* ------------------------------------------------------------------ */
/* MateRROutputInfo                                                    */
/* ------------------------------------------------------------------ */

struct MateRROutputInfoPrivate
{
	char          *name;
	gboolean       active;
	int            x, y, width, height;
	int            rate;
	MateRRRotation rotation;
	gboolean       connected;
	gchar          vendor[4];
	guint          product;
	guint          serial;
	double         aspect;
	char          *display_name;
	gboolean       primary;
	int            pref_width;
	int            pref_height;
};

G_DEFINE_TYPE (MateRROutputInfo, mate_rr_output_info, G_TYPE_OBJECT)

static void
mate_rr_output_info_init (MateRROutputInfo *self)
{
	self->priv = g_new0 (MateRROutputInfoPrivate, 1);
}

static void
mate_rr_output_info_finalize (GObject *object)
{
	MateRROutputInfo *self = MATE_RR_OUTPUT_INFO (object);

	g_free (self->priv->name);
	g_free (self->priv->display_name);
	g_free (self->priv);
	G_OBJECT_CLASS (mate_rr_output_info_parent_class)->finalize (object);
}

static void
mate_rr_output_info_class_init (MateRROutputInfoClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS (klass);

	object_class->finalize = mate_rr_output_info_finalize;
}

char *
mate_rr_output_info_get_name (MateRROutputInfo *self)
{
	return g_strdup (self->priv->name ? self->priv->name : "");
}

gboolean
mate_rr_output_info_is_active (MateRROutputInfo *self)
{
	return self->priv->active;
}

void
mate_rr_output_info_set_active (MateRROutputInfo *self, gboolean active)
{
	self->priv->active = active;
}

void
mate_rr_output_info_get_geometry (MateRROutputInfo *self,
				  int *x, int *y, int *width, int *height)
{
	if (x) *x = self->priv->x;
	if (y) *y = self->priv->y;
	if (width) *width = self->priv->width;
	if (height) *height = self->priv->height;
}

void
mate_rr_output_info_set_geometry (MateRROutputInfo *self,
				  int x, int y, int width, int height)
{
	self->priv->x = x;
	self->priv->y = y;
	self->priv->width = width;
	self->priv->height = height;
}

int
mate_rr_output_info_get_refresh_rate (MateRROutputInfo *self)
{
	return self->priv->rate;
}

void
mate_rr_output_info_set_refresh_rate (MateRROutputInfo *self, int rate)
{
	self->priv->rate = rate;
}

MateRRRotation
mate_rr_output_info_get_rotation (MateRROutputInfo *self)
{
	return self->priv->rotation;
}

void
mate_rr_output_info_set_rotation (MateRROutputInfo *self, MateRRRotation rotation)
{
	self->priv->rotation = rotation;
}

gboolean
mate_rr_output_info_is_connected (MateRROutputInfo *self)
{
	return self->priv->connected;
}

void
mate_rr_output_info_get_vendor (MateRROutputInfo *self, gchar *vendor)
{
	memcpy (vendor, self->priv->vendor, 4);
}

guint
mate_rr_output_info_get_product (MateRROutputInfo *self)
{
	return self->priv->product;
}

guint
mate_rr_output_info_get_serial (MateRROutputInfo *self)
{
	return self->priv->serial;
}

double
mate_rr_output_info_get_aspect_ratio (MateRROutputInfo *self)
{
	return self->priv->aspect;
}

char *
mate_rr_output_info_get_display_name (MateRROutputInfo *self)
{
	return g_strdup (self->priv->display_name ? self->priv->display_name : "");
}

gboolean
mate_rr_output_info_get_primary (MateRROutputInfo *self)
{
	return self->priv->primary;
}

void
mate_rr_output_info_set_primary (MateRROutputInfo *self, gboolean primary)
{
	self->priv->primary = primary;
}

int
mate_rr_output_info_get_preferred_width (MateRROutputInfo *self)
{
	return self->priv->pref_width;
}

int
mate_rr_output_info_get_preferred_height (MateRROutputInfo *self)
{
	return self->priv->pref_height;
}

/* ------------------------------------------------------------------ */
/* MateRRConfig                                                       */
/* ------------------------------------------------------------------ */

struct MateRRConfigPrivate
{
	gboolean          clone;
	MateRROutputInfo **outputs;
};

G_DEFINE_TYPE (MateRRConfig, mate_rr_config, G_TYPE_OBJECT)

static void
mate_rr_config_init (MateRRConfig *self)
{
	self->priv = g_new0 (MateRRConfigPrivate, 1);
}

static void
mate_rr_config_finalize (GObject *object)
{
	MateRRConfig *self = MATE_RR_CONFIG (object);

	g_free (self->priv);
	G_OBJECT_CLASS (mate_rr_config_parent_class)->finalize (object);
}

static void
mate_rr_config_class_init (MateRRConfigClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS (klass);

	object_class->finalize = mate_rr_config_finalize;
}

MateRRConfig *
mate_rr_config_new_current (MateRRScreen *screen,
			    GError       **error)
{
	return g_object_new (MATE_TYPE_RR_CONFIG, NULL);
}

MateRRConfig *
mate_rr_config_new_stored (MateRRScreen *screen,
			   GError       **error)
{
	return g_object_new (MATE_TYPE_RR_CONFIG, NULL);
}

gboolean
mate_rr_config_load_current (MateRRConfig *self,
			     GError       **error)
{
	return FALSE;
}

gboolean
mate_rr_config_load_filename (MateRRConfig *self,
			      const gchar   *filename,
			      GError       **error)
{
	return FALSE;
}

gboolean
mate_rr_config_match (MateRRConfig *config1,
		      MateRRConfig *config2)
{
	return FALSE;
}

gboolean
mate_rr_config_equal (MateRRConfig *config1,
		      MateRRConfig *config2)
{
	return FALSE;
}

gboolean
mate_rr_config_save (MateRRConfig *configuration,
		     GError       **error)
{
	return FALSE;
}

void
mate_rr_config_sanitize (MateRRConfig *configuration)
{
}

gboolean
mate_rr_config_ensure_primary (MateRRConfig *configuration)
{
	return FALSE;
}

gboolean
mate_rr_config_apply_with_time (MateRRConfig *configuration,
				MateRRScreen *screen,
				guint32        timestamp,
				GError       **error)
{
	g_set_error (error, MATE_RR_ERROR, MATE_RR_ERROR_UNKNOWN,
		     "RandR is not supported in the GTK4 stub build");
	return FALSE;
}

gboolean
mate_rr_config_apply_from_filename_with_time (MateRRScreen *screen,
					      const char   *filename,
					      guint32       timestamp,
					      GError      **error)
{
	g_set_error (error, MATE_RR_ERROR, MATE_RR_ERROR_UNKNOWN,
		     "RandR is not supported in the GTK4 stub build");
	return FALSE;
}

gboolean
mate_rr_config_applicable (MateRRConfig *configuration,
			   MateRRScreen *screen,
			   GError       **error)
{
	return FALSE;
}

gboolean
mate_rr_config_get_clone (MateRRConfig *configuration)
{
	return configuration->priv->clone;
}

void
mate_rr_config_set_clone (MateRRConfig *configuration, gboolean clone)
{
	configuration->priv->clone = clone;
}

MateRROutputInfo **
mate_rr_config_get_outputs (MateRRConfig *configuration)
{
	return configuration->priv->outputs;
}

char *
mate_rr_config_get_backup_filename (void)
{
	return NULL;
}

char *
mate_rr_config_get_intended_filename (void)
{
	return NULL;
}

/* ------------------------------------------------------------------ */
/* MateRRLabeler                                                      */
/* ------------------------------------------------------------------ */

struct _MateRRLabelerPrivate
{
};

G_DEFINE_TYPE (MateRRLabeler, mate_rr_labeler, G_TYPE_OBJECT)

static void
mate_rr_labeler_init (MateRRLabeler *labeler)
{
	labeler->priv = g_new0 (MateRRLabelerPrivate, 1);
}

static void
mate_rr_labeler_finalize (GObject *object)
{
	MateRRLabeler *labeler = MATE_RR_LABELER (object);

	g_free (labeler->priv);
	G_OBJECT_CLASS (mate_rr_labeler_parent_class)->finalize (object);
}

static void
mate_rr_labeler_class_init (MateRRLabelerClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS (klass);

	object_class->finalize = mate_rr_labeler_finalize;
}

MateRRLabeler *
mate_rr_labeler_new (MateRRConfig *config)
{
	return g_object_new (MATE_TYPE_RR_LABELER, NULL);
}

void
mate_rr_labeler_hide (MateRRLabeler *labeler)
{
}

void
mate_rr_labeler_get_rgba_for_output (MateRRLabeler   *labeler,
				     MateRROutputInfo *output,
				     GdkRGBA          *color_out)
{
	if (color_out)
		*color_out = (GdkRGBA) { 1, 1, 1, 1 };
}
