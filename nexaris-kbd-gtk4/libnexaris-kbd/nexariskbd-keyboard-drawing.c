/*
 * nexariskbd-keyboard-drawing.c - Keyboard drawing for libnexaris-kbd
 * Copyright (C) 2020-2021 nexaris-desktop team
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 500 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.
 *
 * Originally written by Christian Neumair <neumair@gnome.org>
 */
/*
 * Copyright (C) 2006 Sergey V. Udaltsov <svu@gnome.org>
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
 * Free Software Foundation, Inc., 51 Franklin St, Fifth Floor,
 * Boston, MA 02110-1301, USA.
 */

#include <config.h>
#include <gtk/gtk.h>
#include <gdk/x11/gdkx.h>
#include <X11/Xlib.h>
#include <X11/XKBlib.h>
#include <X11/extensions/XKBgeom.h>
#include <stdlib.h>
#include <memory.h>
#include <math.h>
#include <glib/gi18n-lib.h>
#include <libxklavier/xklavier.h>

/* Wayland-only build: the XKL layout engine needs an X11 display.
 * The X11 code paths below are all guarded by GDK_WINDOWING_X11 and
 * have no-op fallbacks, so compile them out. */
#undef GDK_WINDOWING_X11

#include <nexariskbd-keyboard-drawing.h>
#include <nexariskbd-keyboard-drawing-marshal.h>
#include <nexariskbd-util.h>

#define INVALID_KEYCODE ((guint)(-1))

#define GTK_RESPONSE_PRINT 2

#define KEY_FONT_SIZE 12

enum {
	BAD_KEYCODE = 0,
	NUM_SIGNALS
};

static guint nexariskbd_keyboard_drawing_signals[NUM_SIGNALS] = { 0 };

static gboolean nexariskbd_kbd_key_pressed (GtkEventControllerKey *controller,
					 guint keyval, guint keycode,
					 GdkModifierType state,
					 NexariskbdKeyboardDrawing *drawing);
static gboolean nexariskbd_kbd_key_released (GtkEventControllerKey *controller,
					  guint keyval, guint keycode,
					  GdkModifierType state,
					  NexariskbdKeyboardDrawing *drawing);
static void nexariskbd_kbd_button_pressed (GtkGestureClick *gesture,
					int n_press, double x, double y,
					NexariskbdKeyboardDrawing *drawing);
static void nexariskbd_kbd_focus_enter (GtkEventControllerFocus *controller,
				     NexariskbdKeyboardDrawing *drawing);
static void nexariskbd_kbd_focus_leave (GtkEventControllerFocus *controller,
				     NexariskbdKeyboardDrawing *drawing);
static void xkb_evt_unregister_drawing (NexariskbdKeyboardDrawing *drawing);

static void nexariskbd_keyboard_drawing_set_mods (NexariskbdKeyboardDrawing * drawing,
					    guint mods);

extern gboolean xkl_xkb_config_native_prepare (XklEngine * engine,
					      const XklConfigRec * data,
					      gpointer component_names);

extern void xkl_xkb_config_native_cleanup (XklEngine * engine,
					  gpointer component_names);

static gint
xkb_to_pixmap_coord (NexariskbdKeyboardDrawingRenderContext * context, gint n)
{
	return n * context->scale_numerator / context->scale_denominator;
}

static gdouble
xkb_to_pixmap_double (NexariskbdKeyboardDrawingRenderContext * context,
		      gdouble d)
{
	return d * context->scale_numerator / context->scale_denominator;
}

/* angle is in tenths of a degree; coordinates can be anything as (xkb,
 * pixels, pango) as long as they are all the same */
static void
rotate_coordinate (gint origin_x,
		   gint origin_y,
		   gint x,
		   gint y, gint angle, gint * rotated_x, gint * rotated_y)
{
	*rotated_x =
	    origin_x + (x - origin_x) * cos (M_PI * angle / 1800.0) - (y -
								       origin_y)
	    * sin (M_PI * angle / 1800.0);
	*rotated_y =
	    origin_y + (x - origin_x) * sin (M_PI * angle / 1800.0) + (y -
								       origin_y)
	    * cos (M_PI * angle / 1800.0);
}

static gdouble
length (gdouble x, gdouble y)
{
	return sqrt (x * x + y * y);
}

static gdouble
point_line_distance (gdouble ax, gdouble ay, gdouble nx, gdouble ny)
{
	return ax * nx + ay * ny;
}

static void
normal_form (gdouble ax, gdouble ay,
	     gdouble bx, gdouble by,
	     gdouble * nx, gdouble * ny, gdouble * d)
{
	gdouble l;

	*nx = by - ay;
	*ny = ax - bx;

	l = length (*nx, *ny);

	*nx /= l;
	*ny /= l;

	*d = point_line_distance (ax, ay, *nx, *ny);
}

static void
inverse (gdouble a, gdouble b, gdouble c, gdouble d,
	 gdouble * e, gdouble * f, gdouble * g, gdouble * h)
{
	gdouble det;

	det = a * d - b * c;

	*e = d / det;
	*f = -b / det;
	*g = -c / det;
	*h = a / det;
}

static void
multiply (gdouble a, gdouble b, gdouble c, gdouble d,
	  gdouble e, gdouble f, gdouble * x, gdouble * y)
{
	*x = a * e + b * f;
	*y = c * e + d * f;
}

static void
intersect (gdouble n1x, gdouble n1y, gdouble d1,
	   gdouble n2x, gdouble n2y, gdouble d2, gdouble * x, gdouble * y)
{
	gdouble e, f, g, h;

	inverse (n1x, n1y, n2x, n2y, &e, &f, &g, &h);
	multiply (e, f, g, h, d1, d2, x, y);
}

/* draw an angle from the current point to b and then to c,
 * with a rounded corner of the given radius.
 */
static void
rounded_corner (cairo_t * cr,
		gdouble bx, gdouble by,
		gdouble cx, gdouble cy, gdouble radius)
{
	gdouble ax, ay;
	gdouble n1x, n1y, d1;
	gdouble n2x, n2y, d2;
	gdouble pd1, pd2;
	gdouble ix, iy;
	gdouble dist1, dist2;
	gdouble nx, ny, d;
	gdouble a1x, a1y, c1x, c1y;
	gdouble phi1, phi2;

	cairo_get_current_point (cr, &ax, &ay);
#ifdef KBDRAW_DEBUG
	printf ("        current point: (%f, %f), radius %f:\n", ax, ay,
		radius);
#endif

	/* make sure radius is not too large */
	dist1 = length (bx - ax, by - ay);
	dist2 = length (cx - bx, cy - by);

	radius = MIN (radius, MIN (dist1, dist2));

	/* construct normal forms of the lines */
	normal_form (ax, ay, bx, by, &n1x, &n1y, &d1);
	normal_form (bx, by, cx, cy, &n2x, &n2y, &d2);

	/* find which side of the line a,b the point c is on */
	if (point_line_distance (cx, cy, n1x, n1y) < d1)
		pd1 = d1 - radius;
	else
		pd1 = d1 + radius;

	/* find which side of the line b,c the point a is on */
	if (point_line_distance (ax, ay, n2x, n2y) < d2)
		pd2 = d2 - radius;
	else
		pd2 = d2 + radius;

	/* intersect the parallels to find the center of the arc */
	intersect (n1x, n1y, pd1, n2x, n2y, pd2, &ix, &iy);

	nx = (bx - ax) / dist1;
	ny = (by - ay) / dist1;
	d = point_line_distance (ix, iy, nx, ny);

	/* a1 is the point on the line a-b where the arc starts */
	intersect (n1x, n1y, d1, nx, ny, d, &a1x, &a1y);

	nx = (cx - bx) / dist2;
	ny = (cy - by) / dist2;
	d = point_line_distance (ix, iy, nx, ny);

	/* c1 is the point on the line b-c where the arc ends */
	intersect (n2x, n2y, d2, nx, ny, d, &c1x, &c1y);

	/* determine the first angle */
	if (a1x - ix == 0)
		phi1 = (a1y - iy > 0) ? M_PI_2 : 3 * M_PI_2;
	else if (a1x - ix > 0)
		phi1 = atan ((a1y - iy) / (a1x - ix));
	else
		phi1 = M_PI + atan ((a1y - iy) / (a1x - ix));

	/* determine the second angle */
	if (c1x - ix == 0)
		phi2 = (c1y - iy > 0) ? M_PI_2 : 3 * M_PI_2;
	else if (c1x - ix > 0)
		phi2 = atan ((c1y - iy) / (c1x - ix));
	else
		phi2 = M_PI + atan ((c1y - iy) / (c1x - ix));

	/* compute the difference between phi2 and phi1 mod 2pi */
	d = phi2 - phi1;
	while (d < 0)
		d += 2 * M_PI;
	while (d > 2 * M_PI)
		d -= 2 * M_PI;

#ifdef KBDRAW_DEBUG
	printf ("        line 1 to: (%f, %f):\n", a1x, a1y);
#endif
	if (!(isnan (a1x) || isnan (a1y)))
		cairo_line_to (cr, a1x, a1y);

	/* pick the short arc from phi1 to phi2 */
	if (d < M_PI)
		cairo_arc (cr, ix, iy, radius, phi1, phi2);
	else
		cairo_arc_negative (cr, ix, iy, radius, phi1, phi2);

#ifdef KBDRAW_DEBUG
	printf ("        line 2 to: (%f, %f):\n", cx, cy);
#endif
	cairo_line_to (cr, cx, cy);
}

static void
rounded_polygon (cairo_t * cr,
		 gboolean filled,
		 gdouble radius, graphene_point_t * points, gint num_points)
{
	gint i, j;

	cairo_move_to (cr,
		       (gdouble) (points[num_points - 1].x +
				  points[0].x) / 2,
		       (gdouble) (points[num_points - 1].y +
				  points[0].y) / 2);

#ifdef KBDRAW_DEBUG
	printf ("    rounded polygon of radius %f:\n", radius);
#endif
	for (i = 0; i < num_points; i++) {
		j = (i + 1) % num_points;
		rounded_corner (cr, (gdouble) points[i].x,
				(gdouble) points[i].y,
				(gdouble) (points[i].x + points[j].x) / 2,
				(gdouble) (points[i].y + points[j].y) / 2,
				radius);
#ifdef KBDRAW_DEBUG
		printf ("      corner (%d, %d) -> (%d, %d):\n",
			points[i].x, points[i].y, points[j].x,
			points[j].y);
#endif
	};
	cairo_close_path (cr);

	if (filled)
		cairo_fill (cr);
	else
		cairo_stroke (cr);
}

static void
draw_polygon (NexariskbdKeyboardDrawingRenderContext * context,
	      GdkRGBA * fill_color,
	      gint xkb_x,
	      gint xkb_y, XkbPointRec * xkb_points, guint num_points,
	      gdouble radius)
{
	graphene_point_t *points;
	gboolean filled;
	gint i;

	if (fill_color) {
		filled = TRUE;
	} else {
		fill_color = &context->dark_color;
		filled = FALSE;
	}

	gdk_cairo_set_source_rgba (context->cr, fill_color);

	points = g_new (graphene_point_t, num_points);

#ifdef KBDRAW_DEBUG
	printf ("    Polygon points:\n");
#endif
	for (i = 0; i < num_points; i++) {
		points[i].x =
		    xkb_to_pixmap_coord (context, xkb_x + xkb_points[i].x);
		points[i].y =
		    xkb_to_pixmap_coord (context, xkb_y + xkb_points[i].y);
#ifdef KBDRAW_DEBUG
		printf ("      %d, %d\n", points[i].x, points[i].y);
#endif
	}

	rounded_polygon (context->cr, filled,
			 xkb_to_pixmap_double (context, radius),
			 points, num_points);

	g_free (points);
}

static void
curve_rectangle (cairo_t * cr,
		 gdouble x0,
		 gdouble y0, gdouble width, gdouble height, gdouble radius)
{
	gdouble x1, y1;

	if (!width || !height)
		return;

	x1 = x0 + width;
	y1 = y0 + height;

	radius = MIN (radius, MIN (width / 2, height / 2));

	cairo_move_to (cr, x0, y0 + radius);
	cairo_arc (cr, x0 + radius, y0 + radius, radius, M_PI,
		   3 * M_PI / 2);
	cairo_line_to (cr, x1 - radius, y0);
	cairo_arc (cr, x1 - radius, y0 + radius, radius, 3 * M_PI / 2,
		   2 * M_PI);
	cairo_line_to (cr, x1, y1 - radius);
	cairo_arc (cr, x1 - radius, y1 - radius, radius, 0, M_PI / 2);
	cairo_line_to (cr, x0 + radius, y1);
	cairo_arc (cr, x0 + radius, y1 - radius, radius, M_PI / 2, M_PI);

	cairo_close_path (cr);
}

static void
draw_curve_rectangle (cairo_t * cr,
		      gboolean filled,
		      GdkRGBA * fill_color,
		      gint x, gint y, gint width, gint height, gint radius)
{
	curve_rectangle (cr, x, y, width, height, radius);

	gdk_cairo_set_source_rgba (cr, fill_color);

	if (filled)
		cairo_fill (cr);
	else
		cairo_stroke (cr);
}

/* x, y, width, height are in the xkb coordinate system */
static void
draw_rectangle (NexariskbdKeyboardDrawingRenderContext * context,
		GdkRGBA * fill_color,
		gint angle,
		gint xkb_x, gint xkb_y, gint xkb_width, gint xkb_height,
		gint radius)
{
	if (angle == 0) {
		gint x, y, width, height;
		gboolean filled;

		if (fill_color) {
			filled = TRUE;
		} else {
			fill_color = &context->dark_color;
			filled = FALSE;
		}

		x = xkb_to_pixmap_coord (context, xkb_x);
		y = xkb_to_pixmap_coord (context, xkb_y);
		width =
		    xkb_to_pixmap_coord (context, xkb_x + xkb_width) - x;
		height =
		    xkb_to_pixmap_coord (context, xkb_y + xkb_height) - y;

		draw_curve_rectangle (context->cr, filled, fill_color,
				      x, y, width, height,
				      xkb_to_pixmap_double (context,
							    radius));
	} else {
		XkbPointRec points[4];
		gint x, y;

		points[0].x = xkb_x;
		points[0].y = xkb_y;
		rotate_coordinate (xkb_x, xkb_y, xkb_x + xkb_width, xkb_y,
				   angle, &x, &y);
		points[1].x = x;
		points[1].y = y;
		rotate_coordinate (xkb_x, xkb_y, xkb_x + xkb_width,
				   xkb_y + xkb_height, angle, &x, &y);
		points[2].x = x;
		points[2].y = y;
		rotate_coordinate (xkb_x, xkb_y, xkb_x, xkb_y + xkb_height,
				   angle, &x, &y);
		points[3].x = x;
		points[3].y = y;

		/* the points we've calculated are relative to 0,0 */
		draw_polygon (context, fill_color, 0, 0, points, 4,
			      radius);
	}
}

static void
draw_outline (NexariskbdKeyboardDrawingRenderContext * context,
	      XkbOutlineRec * outline,
	      GdkRGBA * color,
	      gint angle, gint origin_x, gint origin_y)
{
#ifdef KBDRAW_DEBUG
	printf (" num_points in %p: %d\n", outline, outline->num_points);
#endif

	if (outline->num_points == 1) {
		if (color)
			draw_rectangle (context, color, angle, origin_x,
					origin_y, outline->points[0].x,
					outline->points[0].y,
					outline->corner_radius);

#ifdef KBDRAW_DEBUG
		printf ("pointsxy:%d %d %d\n", outline->points[0].x,
			outline->points[0].y, outline->corner_radius);
#endif

		draw_rectangle (context, NULL, angle, origin_x, origin_y,
				outline->points[0].x,
				outline->points[0].y,
				outline->corner_radius);
	} else if (outline->num_points == 2) {
		gint rotated_x0, rotated_y0;

		rotate_coordinate (origin_x, origin_y,
				   origin_x + outline->points[0].x,
				   origin_y + outline->points[0].y,
				   angle, &rotated_x0, &rotated_y0);
		if (color)
			draw_rectangle (context, color, angle, rotated_x0,
					rotated_y0, outline->points[1].x,
					outline->points[1].y,
					outline->corner_radius);

		draw_rectangle (context, NULL, angle, rotated_x0,
				rotated_y0, outline->points[1].x,
				outline->points[1].y,
				outline->corner_radius);
	} else {
		if (color)
			draw_polygon (context, color, origin_x, origin_y,
				      outline->points,
				      outline->num_points,
				      outline->corner_radius);

		draw_polygon (context, NULL, origin_x, origin_y,
			      outline->points, outline->num_points,
			      outline->corner_radius);
	}
}

/* see PSColorDef in xkbprint */
static gboolean
parse_xkb_color_spec (gchar * colorspec, GdkRGBA * color)
{
	glong level;

	color->alpha = 1.0;

	if (g_ascii_strcasecmp (colorspec, "black") == 0) {
		color->red = 0;
		color->green = 0;
		color->blue = 0;
	} else if (g_ascii_strcasecmp (colorspec, "white") == 0) {
		color->red = 1.0;
		color->green = 1.0;
		color->blue = 1.0;
	} else if (g_ascii_strncasecmp (colorspec, "grey", 4) == 0 ||
		   g_ascii_strncasecmp (colorspec, "gray", 4) == 0) {
		level = strtol (colorspec + 4, NULL, 10);

		color->red = 1.0 - 1.0 * level / 100.0;
		color->green = 1.0 - 1.0 * level / 100.0;
		color->blue = 1.0 - 1.0 * level / 100.0;
	} else if (g_ascii_strcasecmp (colorspec, "red") == 0) {
		color->red = 1.0;
		color->green = 0;
		color->blue = 0;
	} else if (g_ascii_strcasecmp (colorspec, "green") == 0) {
		color->red = 0;
		color->green = 1.0;
		color->blue = 0;
	} else if (g_ascii_strcasecmp (colorspec, "blue") == 0) {
		color->red = 0;
		color->green = 0;
		color->blue = 1.0;
	} else if (g_ascii_strncasecmp (colorspec, "red", 3) == 0) {
		level = strtol (colorspec + 3, NULL, 10);

		color->red = 1.0 * level / 100.0;
		color->green = 0;
		color->blue = 0;
	} else if (g_ascii_strncasecmp (colorspec, "green", 5) == 0) {
		level = strtol (colorspec + 5, NULL, 10);

		color->red = 0;
		color->green = 1.0 * level / 100.0;
		color->blue = 0;
	} else if (g_ascii_strncasecmp (colorspec, "blue", 4) == 0) {
		level = strtol (colorspec + 4, NULL, 10);

		color->red = 0;
		color->green = 0;
		color->blue = 1.0 * level / 100.0;
	} else
		return FALSE;

	return TRUE;
}

static guint
find_keycode (NexariskbdKeyboardDrawing * drawing, gchar * key_name)
{
#define KEYSYM_NAME_MAX_LENGTH 4
	guint keycode;
	gint i, j;
	XkbKeyNamePtr pkey;
	XkbKeyAliasPtr palias;
	guint is_name_matched;
	gchar *src, *dst;

	if (!drawing->xkb)
		return INVALID_KEYCODE;

#ifdef KBDRAW_DEBUG
	printf ("    looking for keycode for (%c%c%c%c)\n",
		key_name[0], key_name[1], key_name[2], key_name[3]);
#endif

	pkey = drawing->xkb->names->keys + drawing->xkb->min_key_code;
	for (keycode = drawing->xkb->min_key_code;
	     keycode <= drawing->xkb->max_key_code; keycode++) {
		is_name_matched = 1;
		src = key_name;
		dst = pkey->name;
		for (i = KEYSYM_NAME_MAX_LENGTH; --i >= 0;) {
			if ('\0' == *src)
				break;
			if (*src++ != *dst++) {
				is_name_matched = 0;
				break;
			}
		}
		if (is_name_matched) {
#ifdef KBDRAW_DEBUG
			printf ("      found keycode %u\n", keycode);
#endif
			return keycode;
		}
		pkey++;
	}

	palias = drawing->xkb->names->key_aliases;
	for (j = drawing->xkb->names->num_key_aliases; --j >= 0;) {
		is_name_matched = 1;
		src = key_name;
		dst = palias->alias;
		for (i = KEYSYM_NAME_MAX_LENGTH; --i >= 0;) {
			if ('\0' == *src)
				break;
			if (*src++ != *dst++) {
				is_name_matched = 0;
				break;
			}
		}

		if (is_name_matched) {
			keycode = find_keycode (drawing, palias->real);
#ifdef KBDRAW_DEBUG
			printf ("found alias keycode %u\n", keycode);
#endif
			return keycode;
		}
		palias++;
	}

	return INVALID_KEYCODE;
}

static void
set_markup (NexariskbdKeyboardDrawingRenderContext * context, gchar *txt)
{
	PangoLayout *layout = context->layout;
	txt = strcmp ("<", txt) ? txt : "&lt;";
	txt = strcmp ("&", txt) ? txt : "&amp;";
	if (g_utf8_strlen (txt, -1) > 1) {
		gchar* buf =
		    g_strdup_printf ("<span size=\"xx-small\">%s</span>", txt);
		pango_layout_set_markup (layout, buf, -1);
		g_free (buf);
	} else {
		pango_layout_set_markup (layout, txt, -1);
	}
}

static void
set_key_label_in_layout (NexariskbdKeyboardDrawingRenderContext * context,
			 guint keyval)
{
	gchar buf[5];
	gunichar uc;

	switch (keyval) {
	case GDK_KEY_Scroll_Lock:
		set_markup (context, _("Scroll\nLock"));
		break;

	case GDK_KEY_space:
		set_markup (context, "");
		break;

	case GDK_KEY_Sys_Req:
		set_markup (context, _("Sys Rq"));
		break;

	case GDK_KEY_Page_Up:
		set_markup (context, _("Page\nUp"));
		break;

	case GDK_KEY_Page_Down:
		set_markup (context, _("Page\nDown"));
		break;

	case GDK_KEY_Num_Lock:
		set_markup (context, _("Num\nLock"));
		break;

	case GDK_KEY_KP_Page_Up:
		set_markup (context, _("Pg Up"));
		break;

	case GDK_KEY_KP_Page_Down:
		set_markup (context, _("Pg Dn"));
		break;

	case GDK_KEY_KP_Home:
		set_markup (context, _("Home"));
		break;

	case GDK_KEY_KP_Left:
		set_markup (context, _("Left"));
		break;

	case GDK_KEY_KP_End:
		set_markup (context, _("End"));
		break;

	case GDK_KEY_KP_Up:
		set_markup (context, _("Up"));
		break;

	case GDK_KEY_KP_Begin:
		set_markup (context, _("Begin"));
		break;

	case GDK_KEY_KP_Right:
		set_markup (context, _("Right"));
		break;

	case GDK_KEY_KP_Enter:
		set_markup (context, _("Enter"));
		break;

	case GDK_KEY_KP_Down:
		set_markup (context, _("Down"));
		break;

	case GDK_KEY_KP_Insert:
		set_markup (context, _("Ins"));
		break;

	case GDK_KEY_KP_Delete:
		set_markup (context, _("Del"));
		break;

	/* 0xfe03 */
	case GDK_KEY_ISO_Level3_Shift:
		set_markup (context, _("ISO_Level3_Shift"));
		break;

	/* 0xfe20 */
	case GDK_KEY_ISO_Left_Tab:
		set_markup (context, _("Tab"));
		break;

	/* 0xff08 */
	case GDK_KEY_BackSpace:
		set_markup (context, _("BackSpace"));
		break;

	/* 0xff09 */
	case GDK_KEY_Tab:
		set_markup (context, _("Tab"));
		break;

	/* 0xff0d */
	case GDK_KEY_Return:
		set_markup (context, _("Return"));
		break;

	/* 0xff13 */
	case GDK_KEY_Pause:
		set_markup (context, _("Pause"));
		break;

	/* 0xff1b */
	case GDK_KEY_Escape:
		set_markup (context, _("Esc"));
		break;

	/* 0xff50 */
	case GDK_KEY_Home:
		set_markup (context, _("Home"));
		break;

	/* 0xff51 */
	case GDK_KEY_Left:
		set_markup (context, _("Left"));
		break;

	/* 0xff52 */
	case GDK_KEY_Up:
		set_markup (context, _("Up"));
		break;

	/* 0xff53 */
	case GDK_KEY_Right:
		set_markup (context, _("Right"));
		break;

	/* 0xff54 */
	case GDK_KEY_Down:
		set_markup (context, _("Down"));
		break;

	/* 0xff57 */
	case GDK_KEY_End:
		set_markup (context, _("End"));
		break;

	/* 0xff61 */
	case GDK_KEY_Print:
		set_markup (context, _("Print"));
		break;

	/* 0xff63 */
	case GDK_KEY_Insert:
		set_markup (context, _("Insert"));
		break;

	/* 0xff67 */
	case GDK_KEY_Menu:
		set_markup (context, _("Menu"));
		break;

	/* 0xffbe */
	case GDK_KEY_F1:
		set_markup (context, _("F1"));
		break;

	/* 0xffbf */
	case GDK_KEY_F2:
		set_markup (context, _("F2"));
		break;

	/* 0xffc0 */
	case GDK_KEY_F3:
		set_markup (context, _("F3"));
		break;

	/* 0xffc1 */
	case GDK_KEY_F4:
		set_markup (context, _("F4"));
		break;

	/* 0xffc2 */
	case GDK_KEY_F5:
		set_markup (context, _("F5"));
		break;

	/* 0xffc3 */
	case GDK_KEY_F6:
		set_markup (context, _("F6"));
		break;

	/* 0xffc4 */
	case GDK_KEY_F7:
		set_markup (context, _("F7"));
		break;

	/* 0xffc5 */
	case GDK_KEY_F8:
		set_markup (context, _("F8"));
		break;

	/* 0xffc6 */
	case GDK_KEY_F9:
		set_markup (context, _("F9"));
		break;

	/* 0xffc7 */
	case GDK_KEY_F10:
		set_markup (context, _("F10"));
		break;

	/* 0xffc8 */
	case GDK_KEY_F11:
		set_markup (context, _("F11"));
		break;

	/* 0xffc9 */
	case GDK_KEY_F12:
		set_markup (context, _("F12"));
		break;

	/* 0xffe1 */
	case GDK_KEY_Shift_L:
		set_markup (context, _("Shift"));
		break;

	/* 0xffe2 */
	case GDK_KEY_Shift_R:
		set_markup (context, _("Shift"));
		break;

	/* 0xffe3 */
	case GDK_KEY_Control_L:
		set_markup (context, _("Control"));
		break;

	/* 0xffe4 */
	case GDK_KEY_Control_R:
		set_markup (context, _("Control"));
		break;

	/* 0xffe5 */
	case GDK_KEY_Caps_Lock:
		set_markup (context, _("Caps\nLock"));
		break;

	/* 0xffe7 */
	case GDK_KEY_Meta_L:
		set_markup (context, _("Meta"));
		break;

	/* 0xffe9 */
	case GDK_KEY_Alt_L:
		set_markup (context, _("Alt"));
		break;

	/* 0xffeb */
	case GDK_KEY_Super_L:
		set_markup (context, _("Super"));
		break;

	/* 0xffec */
	case GDK_KEY_Super_R:
		set_markup (context, _("Super"));
		break;

	/* 0xffff */
	case GDK_KEY_VoidSymbol:
		set_markup (context, _("Delete"));
		break;

	case GDK_KEY_dead_grave:
		set_markup (context, "ˋ");
		break;

	case GDK_KEY_dead_acute:
		set_markup (context, "ˊ");
		break;

	case GDK_KEY_dead_circumflex:
		set_markup (context, "ˆ");
		break;

	case GDK_KEY_dead_tilde:
		set_markup (context, "~");
		break;

	case GDK_KEY_dead_macron:
		set_markup (context, "ˉ");
		break;

	case GDK_KEY_dead_breve:
		set_markup (context, "˘");
		break;

	case GDK_KEY_dead_abovedot:
		set_markup (context, "˙");
		break;

	case GDK_KEY_dead_diaeresis:
		set_markup (context, "¨");
		break;

	case GDK_KEY_dead_abovering:
		set_markup (context, "˚");
		break;

	case GDK_KEY_dead_doubleacute:
		set_markup (context, "˝");
		break;

	case GDK_KEY_dead_caron:
		set_markup (context, "ˇ");
		break;

	case GDK_KEY_dead_cedilla:
		set_markup (context, "¸");
		break;

	case GDK_KEY_dead_ogonek:
		set_markup (context, "˛");
		break;

		/* case GDK_KEY_dead_iota:
		 * case GDK_KEY_dead_voiced_sound:
		 * case GDK_KEY_dead_semivoiced_sound: */

	case GDK_KEY_dead_belowdot:
		set_markup (context, " ̣");
		break;

	case GDK_KEY_horizconnector:
		set_markup (context, _("horiz\nconn"));
		break;

	case GDK_KEY_Mode_switch:
		set_markup (context, _("AltGr"));
		break;

	case GDK_KEY_Multi_key:
		set_markup (context, _("Compose"));
		break;

	default:
		uc = gdk_keyval_to_unicode (keyval);
		if (uc != 0 && g_unichar_isgraph (uc)) {
			buf[g_unichar_to_utf8 (uc, buf)] = '\0';
			set_markup (context, buf);
		} else {
			gchar *name = gdk_keyval_name (keyval);
			if (name) {
				set_markup (context, name);
			} else
				set_markup (context, "");
		}
	}
}

static void
draw_pango_layout (NexariskbdKeyboardDrawingRenderContext * context,
		   NexariskbdKeyboardDrawing * drawing,
		   gint angle, gint x, gint y)
{
	PangoLayout *layout = context->layout;
	GdkRGBA *color;
	PangoLayoutLine *line;
	gint x_off, y_off;
	gint i;

	color =
	    drawing->colors + (drawing->xkb->geom->label_color -
			       drawing->xkb->geom->colors);

	if (angle != context->angle) {
		PangoMatrix matrix = PANGO_MATRIX_INIT;
		pango_matrix_rotate (&matrix, -angle / 10.0);
		pango_context_set_matrix (pango_layout_get_context
					  (layout), &matrix);
		pango_layout_context_changed (layout);
		context->angle = angle;
	}

	i = 0;
	y_off = 0;
	for (line = pango_layout_get_line (layout, i);
	     line != NULL; line = pango_layout_get_line (layout, ++i)) {
		GSList *runp;
		PangoRectangle line_extents;

		x_off = 0;

		for (runp = line->runs; runp != NULL; runp = runp->next) {
			PangoGlyphItem *run = runp->data;
			gint j;

			for (j = 0; j < run->glyphs->num_glyphs; j++) {
				PangoGlyphGeometry *geometry;

				geometry =
				    &run->glyphs->glyphs[j].geometry;

				x_off += geometry->width;
			}
		}

		pango_layout_line_get_extents (line, NULL, &line_extents);
		y_off +=
		    line_extents.height +
		    pango_layout_get_spacing (layout);
	}

	cairo_move_to (context->cr, x, y);
	gdk_cairo_set_source_rgba (context->cr, color);
	pango_cairo_show_layout (context->cr, layout);
}

static void
draw_key_label_helper (NexariskbdKeyboardDrawingRenderContext * context,
		       NexariskbdKeyboardDrawing * drawing,
		       KeySym keysym,
		       gint angle,
		       NexariskbdKeyboardDrawingGroupLevelPosition glp,
		       gint x,
		       gint y, gint width, gint height, gint padding)
{
	gint label_x, label_y, label_max_width, ycell;

	if (keysym == 0)
		return;
#ifdef KBDRAW_DEBUG
	printf ("keysym: %04X(%c) at glp: %d\n",
		(unsigned) keysym, (char) keysym, (int) glp);
#endif

	switch (glp) {
	case NexarisKBD_KEYBOARD_DRAWING_POS_TOPLEFT:
	case NexarisKBD_KEYBOARD_DRAWING_POS_BOTTOMLEFT:
		{
			ycell =
			    glp == NexarisKBD_KEYBOARD_DRAWING_POS_BOTTOMLEFT;

			rotate_coordinate (x, y, x + padding,
					   y + padding + (height -
							  2 * padding) *
					   ycell * 4 / 7, angle, &label_x,
					   &label_y);
			label_max_width =
			    PANGO_SCALE * (width - 2 * padding);
			break;
		}
	case NexarisKBD_KEYBOARD_DRAWING_POS_TOPRIGHT:
	case NexarisKBD_KEYBOARD_DRAWING_POS_BOTTOMRIGHT:
		{
			ycell =
			    glp == NexarisKBD_KEYBOARD_DRAWING_POS_BOTTOMRIGHT;

			rotate_coordinate (x, y,
					   x + padding + (width -
							  2 * padding) *
					   4 / 7,
					   y + padding + (height -
							  2 * padding) *
					   ycell * 4 / 7, angle, &label_x,
					   &label_y);
			label_max_width =
			    PANGO_SCALE * ((width - 2 * padding) -
					   (width - 2 * padding) * 4 / 7);
			break;
		}
	default:
		return;
	}
	set_key_label_in_layout (context, keysym);
	pango_layout_set_width (context->layout, label_max_width);
	label_y -= (pango_layout_get_line_count (context->layout) - 1) *
	    (pango_font_description_get_size (context->font_desc) /
	     PANGO_SCALE);
	cairo_save (context->cr);
	cairo_rectangle (context->cr, x + padding / 2, y + padding / 2,
			 width - padding, height - padding);
	cairo_clip (context->cr);
	draw_pango_layout (context, drawing, angle, label_x, label_y);
	cairo_restore (context->cr);
}

static void
draw_key_label (NexariskbdKeyboardDrawingRenderContext * context,
		NexariskbdKeyboardDrawing * drawing,
		guint keycode,
		gint angle,
		gint xkb_origin_x,
		gint xkb_origin_y, gint xkb_width, gint xkb_height)
{
	gint x, y, width, height;
	gint padding;
	gint g, l, glp;

	if (!drawing->xkb)
		return;

	padding = 23 * context->scale_numerator / context->scale_denominator;	/* 2.3mm */

	x = xkb_to_pixmap_coord (context, xkb_origin_x);
	y = xkb_to_pixmap_coord (context, xkb_origin_y);
	width =
	    xkb_to_pixmap_coord (context, xkb_origin_x + xkb_width) - x;
	height =
	    xkb_to_pixmap_coord (context, xkb_origin_y + xkb_height) - y;

	for (glp = NexarisKBD_KEYBOARD_DRAWING_POS_TOPLEFT;
	     glp < NexarisKBD_KEYBOARD_DRAWING_POS_TOTAL; glp++) {
		if (drawing->groupLevels[glp] == NULL)
			continue;
		g = drawing->groupLevels[glp]->group;
		l = drawing->groupLevels[glp]->level;

		if (g < 0 || g >= XkbKeyNumGroups (drawing->xkb, keycode))
			continue;
		if (l < 0
		    || l >= XkbKeyGroupWidth (drawing->xkb, keycode, g))
			continue;

		/* Skip "exotic" levels like the "Ctrl" level in PC_SYSREQ */
		if (l > 0) {
			guint mods = XkbKeyKeyType (drawing->xkb, keycode,
						    g)->mods.mask;
			if ((mods & (ShiftMask | drawing->l3mod)) == 0)
				continue;
		}

		if (drawing->track_modifiers) {
			guint mods_rtrn;
			KeySym keysym;

			if (XkbTranslateKeyCode (drawing->xkb, keycode,
						 XkbBuildCoreState
						 (drawing->mods, g),
						 &mods_rtrn, &keysym)) {
				draw_key_label_helper (context, drawing,
						       keysym, angle, glp,
						       x, y, width, height,
						       padding);
				/* reverse y order */
			}
		} else {
			KeySym keysym;

			keysym =
			    XkbKeySymEntry (drawing->xkb, keycode, l, g);

			draw_key_label_helper (context, drawing, keysym,
					       angle, glp, x, y, width,
					       height, padding);
			/* reverse y order */
		}
	}
}

/*
 * The x offset is calculated for complex shapes. It is the rightmost of the vertical lines in the outline
 */
static gint
calc_origin_offset_x (XkbOutlineRec * outline)
{
	gint rv = 0;
	gint i;
	XkbPointPtr point = outline->points;
	if (outline->num_points < 3)
		return 0;
	for (i = outline->num_points; --i > 0;) {
		gint x1 = point->x;
		gint y1 = point++->y;
		gint x2 = point->x;
		gint y2 = point->y;

		/*vertical, bottom to top (clock-wise), on the left */
		if ((x1 == x2) && (y1 > y2) && (x1 > rv)) {
			rv = x1;
		}
	}
	return rv;
}

/* groups are from 0-3 */
static void
draw_key (NexariskbdKeyboardDrawingRenderContext * context,
	  NexariskbdKeyboardDrawing * drawing, NexariskbdKeyboardDrawingKey * key)
{
	XkbShapeRec *shape;
	GtkStyleContext *style_context;
	GdkRGBA color;
	XkbOutlineRec *outline;
	int origin_offset_x;
	/* gint i; */

	if (!drawing->xkb)
		return;

#ifdef KBDRAW_DEBUG
	printf ("shape: %p (base %p, index %d)\n",
		drawing->xkb->geom->shapes + key->xkbkey->shape_ndx,
		drawing->xkb->geom->shapes, key->xkbkey->shape_ndx);
#endif

	shape = drawing->xkb->geom->shapes + key->xkbkey->shape_ndx;
	(void) style_context;

	if (key->pressed) {
		/* GTK4 has no style-context background color; use a fixed
		 * highlight for pressed keys. */
		color.red = 0.55;
		color.green = 0.65;
		color.blue = 0.95;
		color.alpha = 1.0;
	 } else
		color = *(drawing->colors + key->xkbkey->color_ndx);

#ifdef KBDRAW_DEBUG
	printf
	    (" outlines base in the shape: %p (total: %d), origin: (%d, %d), angle %d\n",
	     shape->outlines, shape->num_outlines, key->origin_x,
	     key->origin_y, key->angle);
#endif

	/* draw the primary outline */
	outline = shape->primary ? shape->primary : shape->outlines;
	draw_outline (context, outline, &color, key->angle, key->origin_x,
		      key->origin_y);
#if 0
	/* don't draw other outlines for now, since
	 * the text placement does not take them into account
	 */
	for (i = 0; i < shape->num_outlines; i++) {
		if (shape->outlines + i == shape->approx ||
		    shape->outlines + i == shape->primary)
			continue;
		draw_outline (context, shape->outlines + i, NULL,
			      key->angle, key->origin_x, key->origin_y);
	}
#endif

	origin_offset_x = calc_origin_offset_x (outline);
	draw_key_label (context, drawing, key->keycode, key->angle,
			key->origin_x + origin_offset_x, key->origin_y,
			shape->bounds.x2, shape->bounds.y2);
}

static void
invalidate_region (NexariskbdKeyboardDrawing * drawing,
		   gdouble angle,
		   gint origin_x, gint origin_y, XkbShapeRec * shape)
{
	graphene_point_t points[4];
	gint x_min, x_max, y_min, y_max;
	gint x, y, width, height;
	gint xx, yy;

	rotate_coordinate (0, 0, 0, 0, angle, &xx, &yy);
	points[0].x = xx;
	points[0].y = yy;
	rotate_coordinate (0, 0, shape->bounds.x2, 0, angle, &xx, &yy);
	points[1].x = xx;
	points[1].y = yy;
	rotate_coordinate (0, 0, shape->bounds.x2, shape->bounds.y2, angle,
			   &xx, &yy);
	points[2].x = xx;
	points[2].y = yy;
	rotate_coordinate (0, 0, 0, shape->bounds.y2, angle, &xx, &yy);
	points[3].x = xx;
	points[3].y = yy;

	x_min =
	    MIN (MIN (points[0].x, points[1].x),
		 MIN (points[2].x, points[3].x));
	x_max =
	    MAX (MAX (points[0].x, points[1].x),
		 MAX (points[2].x, points[3].x));
	y_min =
	    MIN (MIN (points[0].y, points[1].y),
		 MIN (points[2].y, points[3].y));
	y_max =
	    MAX (MAX (points[0].y, points[1].y),
		 MAX (points[2].y, points[3].y));

	x = xkb_to_pixmap_coord (drawing->renderContext,
				 origin_x + x_min) - 6;
	y = xkb_to_pixmap_coord (drawing->renderContext,
				 origin_y + y_min) - 6;
	width =
	    xkb_to_pixmap_coord (drawing->renderContext,
				 x_max - x_min) + 12;
	height =
	    xkb_to_pixmap_coord (drawing->renderContext,
				 y_max - y_min) + 12;

	gtk_widget_queue_draw (GTK_WIDGET (drawing));
}

static void
invalidate_indicator_doodad_region (NexariskbdKeyboardDrawing * drawing,
				    NexariskbdKeyboardDrawingDoodad * doodad)
{
	if (!drawing->xkb)
		return;

	invalidate_region (drawing,
			   doodad->angle,
			   doodad->origin_x +
			   doodad->doodad->indicator.left,
			   doodad->origin_y +
			   doodad->doodad->indicator.top,
			   &drawing->xkb->geom->shapes[doodad->
						       doodad->indicator.shape_ndx]);
}

static void
invalidate_key_region (NexariskbdKeyboardDrawing * drawing,
		       NexariskbdKeyboardDrawingKey * key)
{
	if (!drawing->xkb)
		return;

	invalidate_region (drawing,
			   key->angle,
			   key->origin_x,
			   key->origin_y,
			   &drawing->xkb->geom->shapes[key->
						       xkbkey->shape_ndx]);
}

static void
draw_text_doodad (NexariskbdKeyboardDrawingRenderContext * context,
		  NexariskbdKeyboardDrawing * drawing,
		  NexariskbdKeyboardDrawingDoodad * doodad,
		  XkbTextDoodadRec * text_doodad)
{
	gint x, y;
	if (!drawing->xkb)
		return;

	x = xkb_to_pixmap_coord (context,
				 doodad->origin_x + text_doodad->left);
	y = xkb_to_pixmap_coord (context,
				 doodad->origin_y + text_doodad->top);

	set_markup (context, text_doodad->text);
	draw_pango_layout (context, drawing, doodad->angle, x, y);
}

static void
draw_indicator_doodad (NexariskbdKeyboardDrawingRenderContext * context,
		       NexariskbdKeyboardDrawing * drawing,
		       NexariskbdKeyboardDrawingDoodad * doodad,
		       XkbIndicatorDoodadRec * indicator_doodad)
{
	GdkRGBA *color;
	XkbShapeRec *shape;
	gint i;

	if (!drawing->xkb)
		return;

	shape = drawing->xkb->geom->shapes + indicator_doodad->shape_ndx;

	color = drawing->colors + (doodad->on ?
				   indicator_doodad->on_color_ndx :
				   indicator_doodad->off_color_ndx);

	for (i = 0; i < 1; i++)
		draw_outline (context, shape->outlines + i, color,
			      doodad->angle,
			      doodad->origin_x + indicator_doodad->left,
			      doodad->origin_y + indicator_doodad->top);
}

static void
draw_shape_doodad (NexariskbdKeyboardDrawingRenderContext * context,
		   NexariskbdKeyboardDrawing * drawing,
		   NexariskbdKeyboardDrawingDoodad * doodad,
		   XkbShapeDoodadRec * shape_doodad)
{
	XkbShapeRec *shape;
	GdkRGBA *color;
	gint i;

	if (!drawing->xkb)
		return;

	shape = drawing->xkb->geom->shapes + shape_doodad->shape_ndx;
	color = drawing->colors + shape_doodad->color_ndx;

	/* draw the primary outline filled */
	draw_outline (context,
		      shape->primary ? shape->primary : shape->outlines,
		      color, doodad->angle,
		      doodad->origin_x + shape_doodad->left,
		      doodad->origin_y + shape_doodad->top);

	/* stroke the other outlines */
	for (i = 0; i < shape->num_outlines; i++) {
		if (shape->outlines + i == shape->approx ||
		    shape->outlines + i == shape->primary)
			continue;
		draw_outline (context, shape->outlines + i, NULL,
			      doodad->angle,
			      doodad->origin_x + shape_doodad->left,
			      doodad->origin_y + shape_doodad->top);
	}
}

static void
draw_doodad (NexariskbdKeyboardDrawingRenderContext * context,
	     NexariskbdKeyboardDrawing * drawing,
	     NexariskbdKeyboardDrawingDoodad * doodad)
{
	switch (doodad->doodad->any.type) {
	case XkbOutlineDoodad:
	case XkbSolidDoodad:
		draw_shape_doodad (context, drawing, doodad,
				   &doodad->doodad->shape);
		break;

	case XkbTextDoodad:
		draw_text_doodad (context, drawing, doodad,
				  &doodad->doodad->text);
		break;

	case XkbIndicatorDoodad:
		draw_indicator_doodad (context, drawing, doodad,
				       &doodad->doodad->indicator);
		break;

	case XkbLogoDoodad:
		/* g_print ("draw_doodad: logo: %s\n", doodad->doodad->logo.logo_name); */
		/* XkbLogoDoodadRec is essentially a subclass of XkbShapeDoodadRec */
		draw_shape_doodad (context, drawing, doodad,
				   &doodad->doodad->shape);
		break;
	}
}

typedef struct {
	NexariskbdKeyboardDrawing *drawing;
	NexariskbdKeyboardDrawingRenderContext *context;
} DrawKeyboardItemData;

static void
redraw_overlapping_doodads (NexariskbdKeyboardDrawingRenderContext * context,
			    NexariskbdKeyboardDrawing * drawing,
			    NexariskbdKeyboardDrawingKey * key)
{
	GList *list;
	gboolean do_draw = FALSE;

	for (list = drawing->keyboard_items; list; list = list->next) {
		NexariskbdKeyboardDrawingItem *item = list->data;

		if (do_draw
		    && item->type ==
		    NexarisKBD_KEYBOARD_DRAWING_ITEM_TYPE_DOODAD)
			draw_doodad (context, drawing,
				     (NexariskbdKeyboardDrawingDoodad *) item);

		if (list->data == key)
			do_draw = TRUE;
	}
}

static void
draw_keyboard_item (NexariskbdKeyboardDrawingItem * item,
		    DrawKeyboardItemData * data)
{
	NexariskbdKeyboardDrawing *drawing = data->drawing;
	NexariskbdKeyboardDrawingRenderContext *context = data->context;

	if (!drawing->xkb)
		return;

	switch (item->type) {
	case NexarisKBD_KEYBOARD_DRAWING_ITEM_TYPE_INVALID:
		break;

	case NexarisKBD_KEYBOARD_DRAWING_ITEM_TYPE_KEY:
	case NexarisKBD_KEYBOARD_DRAWING_ITEM_TYPE_KEY_EXTRA:
		draw_key (context, drawing,
			  (NexariskbdKeyboardDrawingKey *) item);
		break;

	case NexarisKBD_KEYBOARD_DRAWING_ITEM_TYPE_DOODAD:
		draw_doodad (context, drawing,
			     (NexariskbdKeyboardDrawingDoodad *) item);
		break;
	}
}

static void
draw_keyboard_to_context (NexariskbdKeyboardDrawingRenderContext * context,
			  NexariskbdKeyboardDrawing * drawing)
{
	DrawKeyboardItemData data = { drawing, context };
#ifdef KBDRAW_DEBUG
	printf ("mods: %d\n", drawing->mods);
#endif
	g_list_foreach (drawing->keyboard_items,
			(GFunc) draw_keyboard_item, &data);
}

static gboolean
create_cairo (NexariskbdKeyboardDrawing * drawing)
{
	if (drawing == NULL)
		return FALSE;
	if (drawing->surface == NULL)
		return FALSE;

	drawing->renderContext->cr =
	    cairo_create (drawing->surface);

	/* GTK4 has no style-context background color; use a fixed dark
	 * shade for key shadows. */
	drawing->renderContext->dark_color.red = 0.55;
	drawing->renderContext->dark_color.green = 0.55;
	drawing->renderContext->dark_color.blue = 0.55;
	drawing->renderContext->dark_color.alpha = 1.0;

	return TRUE;
}

static void
destroy_cairo (NexariskbdKeyboardDrawing * drawing)
{
	cairo_destroy (drawing->renderContext->cr);
	drawing->renderContext->cr = NULL;
}

static void
draw_keyboard (NexariskbdKeyboardDrawing * drawing)
{
	int width = gtk_widget_get_width (GTK_WIDGET (drawing));
	int height = gtk_widget_get_height (GTK_WIDGET (drawing));

	if (!drawing->xkb || width <= 0 || height <= 0)
		return;

	drawing->surface =
	    cairo_image_surface_create (CAIRO_FORMAT_ARGB32, width, height);

	if (create_cairo (drawing)) {
		/* blank background */
		cairo_set_source_rgb (drawing->renderContext->cr, 1, 1, 1);
		cairo_paint (drawing->renderContext->cr);

		draw_keyboard_to_context (drawing->renderContext, drawing);
		destroy_cairo (drawing);
	}
}

static void
alloc_render_context (NexariskbdKeyboardDrawing * drawing)
{
	NexariskbdKeyboardDrawingRenderContext *context =
	    drawing->renderContext =
	    g_new0 (NexariskbdKeyboardDrawingRenderContext, 1);

	PangoContext *pangoContext =
	    gtk_widget_create_pango_context (GTK_WIDGET (drawing));

	{
		GSettings *interface_settings;
		const gchar *font_name;

		interface_settings = g_settings_new ("org.nexaris.interface");
		font_name = g_settings_get_string (interface_settings,
						   "font-name");
		context->font_desc =
		    pango_font_description_from_string
		    (font_name && font_name[0] ? font_name : "Sans");
		g_object_unref (interface_settings);
	}

	context->layout = pango_layout_new (pangoContext);
	pango_layout_set_ellipsize (context->layout, PANGO_ELLIPSIZE_END);

	context->angle = 0;
	context->scale_numerator = 1;
	context->scale_denominator = 1;
}

static void
free_render_context (NexariskbdKeyboardDrawing * drawing)
{
	NexariskbdKeyboardDrawingRenderContext *context = drawing->renderContext;
	g_object_unref (G_OBJECT (context->layout));
	pango_font_description_free (context->font_desc);

	g_free (drawing->renderContext);
	drawing->renderContext = NULL;
}

static void
nexariskbd_kbd_snapshot (GtkWidget   *widget,
		      GtkSnapshot *snapshot)
{
	NexariskbdKeyboardDrawing *drawing = NexarisKBD_KEYBOARD_DRAWING (widget);

	if (!drawing->xkb || drawing->surface == NULL)
		return;

	{
		graphene_rect_t bounds;
		cairo_t *cr;

		graphene_rect_init (&bounds, 0, 0,
				    gtk_widget_get_width (widget),
				    gtk_widget_get_height (widget));
		cr = gtk_snapshot_append_cairo (snapshot, &bounds);
		cairo_set_source_surface (cr, drawing->surface, 0, 0);
		cairo_paint (cr);
		cairo_destroy (cr);
	}
}

static gboolean
idle_redraw (gpointer user_data)
{
	NexariskbdKeyboardDrawing *drawing = user_data;

	drawing->idle_redraw = 0;
	draw_keyboard (drawing);
	gtk_widget_queue_draw (GTK_WIDGET (drawing));
	return FALSE;
}

static gboolean
context_setup_scaling (NexariskbdKeyboardDrawingRenderContext * context,
		       NexariskbdKeyboardDrawing * drawing,
		       gdouble width, gdouble height,
		       gdouble dpi_x, gdouble dpi_y)
{
	if (!drawing->xkb)
		return FALSE;

	if (drawing->xkb->geom->width_mm <= 0
	    || drawing->xkb->geom->height_mm <= 0) {
		g_critical
		    ("keyboard geometry reports width or height as zero!");
		return FALSE;
	}

	if (width * drawing->xkb->geom->height_mm <
	    height * drawing->xkb->geom->width_mm) {
		context->scale_numerator = width;
		context->scale_denominator = drawing->xkb->geom->width_mm;
	} else {
		context->scale_numerator = height;
		context->scale_denominator = drawing->xkb->geom->height_mm;
	}

	pango_font_description_set_size (context->font_desc,
					 72 * KEY_FONT_SIZE * dpi_x *
					 context->scale_numerator /
					 context->scale_denominator);
	pango_layout_set_spacing (context->layout,
				  -160 * dpi_y * context->scale_numerator /
				  context->scale_denominator);
	pango_layout_set_font_description (context->layout,
					   context->font_desc);

	return TRUE;
}

static void
nexariskbd_kbd_size_allocate (NexariskbdKeyboardDrawing *drawing,
			   int width, int height)
{
	NexariskbdKeyboardDrawingRenderContext *context = drawing->renderContext;

	if (drawing->surface) {
		cairo_surface_destroy (drawing->surface);
		drawing->surface = NULL;
	}

	if (!context_setup_scaling (context, drawing,
				    width, height, 50, 50))
		return;

	if (!drawing->idle_redraw)
		drawing->idle_redraw = g_idle_add (idle_redraw, drawing);
}

static void
nexariskbd_kbd_widget_size_allocate (GtkWidget *widget,
				  int        width,
				  int        height,
				  int        baseline)
{
	nexariskbd_kbd_size_allocate (NexarisKBD_KEYBOARD_DRAWING (widget),
				   width, height);
}

static void
nexariskbd_kbd_widget_measure (GtkWidget      *widget,
			    GtkOrientation  orientation,
			    int              for_size,
			    int             *minimum,
			    int             *natural,
			    int             *minimum_baseline,
			    int             *natural_baseline)
{
	/* The keyboard preview scales to whatever space it is given */
	*minimum = *natural = 320;
	if (minimum_baseline)
		*minimum_baseline = *natural_baseline = -1;
}

static gboolean
nexariskbd_kbd_key_event (NexariskbdKeyboardDrawing *drawing,
		       guint                  keycode,
		       gboolean               press)
{
	NexariskbdKeyboardDrawingKey *key;

	if (!drawing->xkb)
		return FALSE;

	key = drawing->keys + keycode;

	if (keycode > drawing->xkb->max_key_code ||
	    keycode < drawing->xkb->min_key_code ||
	    key->xkbkey == NULL) {
		g_signal_emit (drawing,
			       nexariskbd_keyboard_drawing_signals[BAD_KEYCODE],
			       0, keycode);
		return TRUE;
	}

	if ((press && key->pressed) || (!press && !key->pressed))
		return TRUE;
	/* otherwise this event changes the state we believed we had before */

	key->pressed = press;

	if (create_cairo (drawing)) {
		draw_key (drawing->renderContext, drawing, key);
		redraw_overlapping_doodads (drawing->renderContext,
					    drawing, key);
		destroy_cairo (drawing);
	}

	invalidate_key_region (drawing, key);
	return TRUE;
}

static gboolean
nexariskbd_kbd_key_pressed (GtkEventControllerKey *controller G_GNUC_UNUSED,
			 guint                 keyval G_GNUC_UNUSED,
			 guint                 keycode,
			 GdkModifierType       state G_GNUC_UNUSED,
			 NexariskbdKeyboardDrawing *drawing)
{
	return nexariskbd_kbd_key_event (drawing, keycode, TRUE);
}

static gboolean
nexariskbd_kbd_key_released (GtkEventControllerKey *controller G_GNUC_UNUSED,
			  guint                 keyval G_GNUC_UNUSED,
			  guint                 keycode,
			  GdkModifierType       state G_GNUC_UNUSED,
			  NexariskbdKeyboardDrawing *drawing)
{
	return nexariskbd_kbd_key_event (drawing, keycode, FALSE);
}

static void
nexariskbd_kbd_button_pressed (GtkGestureClick *gesture G_GNUC_UNUSED,
			    int             n_press G_GNUC_UNUSED,
			    double          x G_GNUC_UNUSED,
			    double          y G_GNUC_UNUSED,
			    NexariskbdKeyboardDrawing *drawing)
{
	if (!drawing->xkb)
		return;

	gtk_widget_grab_focus (GTK_WIDGET (drawing));
}

static gboolean
unpress_keys (NexariskbdKeyboardDrawing * drawing)
{
	gint i;

	drawing->timeout = 0;

	if (!drawing->xkb)
		return FALSE;

	if (create_cairo (drawing)) {
		for (i = drawing->xkb->min_key_code;
		     i <= drawing->xkb->max_key_code; i++)
			if (drawing->keys[i].pressed) {
				drawing->keys[i].pressed = FALSE;
				draw_key (drawing->renderContext, drawing,
					  drawing->keys + i);
				invalidate_key_region (drawing,
						       drawing->keys + i);
			}
		destroy_cairo (drawing);
	}

	return FALSE;
}

static void
nexariskbd_kbd_focus_enter (GtkEventControllerFocus *controller G_GNUC_UNUSED,
			 NexariskbdKeyboardDrawing *drawing)
{
	if (drawing->timeout > 0) {
		g_source_remove (drawing->timeout);
		drawing->timeout = 0;
	}
}

static void
nexariskbd_kbd_focus_leave (GtkEventControllerFocus *controller G_GNUC_UNUSED,
			 NexariskbdKeyboardDrawing *drawing)
{
	if (drawing->timeout == 0)
		drawing->timeout =
		    g_timeout_add (120, (GSourceFunc) unpress_keys,
				   drawing);
}

static gint
compare_keyboard_item_priorities (NexariskbdKeyboardDrawingItem * a,
				  NexariskbdKeyboardDrawingItem * b)
{
	if (a->priority > b->priority)
		return 1;
	else if (a->priority < b->priority)
		return -1;
	else
		return 0;
}

static void
init_indicator_doodad (NexariskbdKeyboardDrawing * drawing,
		       XkbDoodadRec * xkbdoodad,
		       NexariskbdKeyboardDrawingDoodad * doodad)
{
	if (!drawing->xkb)
		return;

	if (xkbdoodad->any.type == XkbIndicatorDoodad) {
		gint index;
		Atom iname = 0;
		Atom sname = xkbdoodad->indicator.name;
		unsigned long phys_indicators =
		    drawing->xkb->indicators->phys_indicators;
		Atom *pind = drawing->xkb->names->indicators;

#ifdef KBDRAW_DEBUG
		printf ("Looking for %d[%s]\n",
			(int) sname, XGetAtomName (drawing->display,
						   sname));
#endif

		for (index = 0; index < XkbNumIndicators; index++) {
			iname = *pind++;
			/* name matches and it is real */
			if (iname == sname
			    && (phys_indicators & (1 << index)))
				break;
			if (iname == 0)
				break;
		}
		if (iname == 0)
			g_warning ("Could not find indicator %d [%s]\n",
				   (int) sname,
				   XGetAtomName (drawing->display, sname));
		else {
#ifdef KBDRAW_DEBUG
			printf ("Found in xkbdesc as %d\n", index);
#endif
			drawing->physical_indicators[index] = doodad;
			/* Trying to obtain the real state, but if fail - just assume OFF */
			if (!XkbGetNamedIndicator
			    (drawing->display, sname, NULL, &doodad->on,
			     NULL, NULL))
				doodad->on = 0;
		}
	}
}

static void
init_keys_and_doodads (NexariskbdKeyboardDrawing * drawing)
{
	gint i, j, k;
	gint x, y;

	if (!drawing->xkb)
		return;

	for (i = 0; i < drawing->xkb->geom->num_doodads; i++) {
		XkbDoodadRec *xkbdoodad = drawing->xkb->geom->doodads + i;
		NexariskbdKeyboardDrawingDoodad *doodad =
		    g_new (NexariskbdKeyboardDrawingDoodad, 1);

		doodad->type = NexarisKBD_KEYBOARD_DRAWING_ITEM_TYPE_DOODAD;
		doodad->origin_x = 0;
		doodad->origin_y = 0;
		doodad->angle = 0;
		doodad->priority = xkbdoodad->any.priority * 256 * 256;
		doodad->doodad = xkbdoodad;

		init_indicator_doodad (drawing, xkbdoodad, doodad);

		drawing->keyboard_items =
		    g_list_append (drawing->keyboard_items, doodad);
	}

	for (i = 0; i < drawing->xkb->geom->num_sections; i++) {
		XkbSectionRec *section = drawing->xkb->geom->sections + i;
		guint priority;

#ifdef KBDRAW_DEBUG
		printf ("initing section %d containing %d rows\n", i,
			section->num_rows);
#endif
		x = section->left;
		y = section->top;
		priority = section->priority * 256 * 256;

		for (j = 0; j < section->num_rows; j++) {
			XkbRowRec *row = section->rows + j;

#ifdef KBDRAW_DEBUG
			printf ("  initing row %d\n", j);
#endif
			x = section->left + row->left;
			y = section->top + row->top;

			for (k = 0; k < row->num_keys; k++) {
				XkbKeyRec *xkbkey = row->keys + k;
				NexariskbdKeyboardDrawingKey *key;
				XkbShapeRec *shape =
				    drawing->xkb->geom->shapes +
				    xkbkey->shape_ndx;
				guint keycode = find_keycode (drawing,
							      xkbkey->
							      name.name);

				if (keycode == INVALID_KEYCODE)
					continue;
#ifdef KBDRAW_DEBUG
				printf
				    ("    initing key %d, shape: %p(%p + %d), code: %u\n",
				     k, shape, drawing->xkb->geom->shapes,
				     xkbkey->shape_ndx, keycode);
#endif
				if (row->vertical)
					y += xkbkey->gap;
				else
					x += xkbkey->gap;

				if (keycode >= drawing->xkb->min_key_code
				    && keycode <=
				    drawing->xkb->max_key_code) {
					key = drawing->keys + keycode;
					if (key->type ==
					    NexarisKBD_KEYBOARD_DRAWING_ITEM_TYPE_INVALID)
					{
						key->type =
						    NexarisKBD_KEYBOARD_DRAWING_ITEM_TYPE_KEY;
					} else {
						/* duplicate key for the same keycode,
						   already defined as NexarisKBD_KEYBOARD_DRAWING_ITEM_TYPE_KEY */
						key =
						    g_new0
						    (NexariskbdKeyboardDrawingKey,
						     1);
						key->type =
						    NexarisKBD_KEYBOARD_DRAWING_ITEM_TYPE_KEY_EXTRA;
					}
				} else {
					g_warning
					    ("key %4.4s: keycode = %u; not in range %d..%d\n",
					     xkbkey->name.name, keycode,
					     drawing->xkb->min_key_code,
					     drawing->xkb->max_key_code);

					key =
					    g_new0 (NexariskbdKeyboardDrawingKey,
						    1);
					key->type =
					    NexarisKBD_KEYBOARD_DRAWING_ITEM_TYPE_KEY_EXTRA;
				}

				key->xkbkey = xkbkey;
				key->angle = section->angle;
				rotate_coordinate (section->left,
						   section->top, x, y,
						   section->angle,
						   &key->origin_x,
						   &key->origin_y);
				key->priority = priority;
				key->keycode = keycode;

				drawing->keyboard_items =
				    g_list_append (drawing->keyboard_items,
						   key);

				if (row->vertical)
					y += shape->bounds.y2;
				else
					x += shape->bounds.x2;

				priority++;
			}
		}

		for (j = 0; j < section->num_doodads; j++) {
			XkbDoodadRec *xkbdoodad = section->doodads + j;
			NexariskbdKeyboardDrawingDoodad *doodad =
			    g_new (NexariskbdKeyboardDrawingDoodad, 1);

			doodad->type =
			    NexarisKBD_KEYBOARD_DRAWING_ITEM_TYPE_DOODAD;
			doodad->origin_x = x;
			doodad->origin_y = y;
			doodad->angle = section->angle;
			doodad->priority =
			    priority + xkbdoodad->any.priority;
			doodad->doodad = xkbdoodad;

			init_indicator_doodad (drawing, xkbdoodad, doodad);

			drawing->keyboard_items =
			    g_list_append (drawing->keyboard_items,
					   doodad);
		}
	}

	drawing->keyboard_items = g_list_sort (drawing->keyboard_items,
					       (GCompareFunc)
					       compare_keyboard_item_priorities);
}

static void
init_colors (NexariskbdKeyboardDrawing * drawing)
{
	gboolean result;
	gint i;

	if (!drawing->xkb)
		return;

	drawing->colors = g_new (GdkRGBA, drawing->xkb->geom->num_colors);

	for (i = 0; i < drawing->xkb->geom->num_colors; i++) {
		result =
		    parse_xkb_color_spec (drawing->xkb->geom->
					  colors[i].spec,
					  drawing->colors + i);

		if (!result)
			g_warning
			    ("init_colors: unable to parse color %s\n",
			     drawing->xkb->geom->colors[i].spec);
	}
}

static void
free_cdik (			/*colors doodads indicators keys */
		  NexariskbdKeyboardDrawing * drawing)
{
	GList *itemp;

	if (!drawing->xkb)
		return;

	for (itemp = drawing->keyboard_items; itemp; itemp = itemp->next) {
		NexariskbdKeyboardDrawingItem *item = itemp->data;

		switch (item->type) {
		case NexarisKBD_KEYBOARD_DRAWING_ITEM_TYPE_INVALID:
		case NexarisKBD_KEYBOARD_DRAWING_ITEM_TYPE_KEY:
			break;

		case NexarisKBD_KEYBOARD_DRAWING_ITEM_TYPE_KEY_EXTRA:
		case NexarisKBD_KEYBOARD_DRAWING_ITEM_TYPE_DOODAD:
			g_free (item);
			break;
		}
	}

	g_list_free (drawing->keyboard_items);
	drawing->keyboard_items = NULL;

	g_free (drawing->physical_indicators);
	g_free (drawing->keys);
	g_free (drawing->colors);
}

static void
alloc_cdik (NexariskbdKeyboardDrawing * drawing)
{
	if (!drawing->xkb)
		return;

	drawing->physical_indicators_size =
	    drawing->xkb->indicators->phys_indicators + 1;
	drawing->physical_indicators =
	    g_new0 (NexariskbdKeyboardDrawingDoodad *,
		    drawing->physical_indicators_size);
	drawing->keys =
	    g_new0 (NexariskbdKeyboardDrawingKey,
		    drawing->xkb->max_key_code + 1);
}

static void
process_indicators_state_notify (XkbIndicatorNotifyEvent * iev,
				 NexariskbdKeyboardDrawing * drawing)
{
	/* Good question: should we track indicators when the keyboard is
	   NOT really taken from the screen */
	gint i;

	for (i = 0; i <= drawing->xkb->indicators->phys_indicators; i++)
		if (drawing->physical_indicators[i] != NULL
		    && (iev->changed & 1 << i)) {
			gint state = (iev->state & 1 << i) != FALSE;

			if ((state && !drawing->physical_indicators[i]->on)
			    || (!state
				&& drawing->physical_indicators[i]->on)) {
				drawing->physical_indicators[i]->on =
				    state;
				if (create_cairo (drawing)) {
					draw_doodad
					    (drawing->renderContext,
					     drawing,
					     drawing->physical_indicators
					     [i]);
					destroy_cairo (drawing);
				}
				invalidate_indicator_doodad_region
				    (drawing,
				     drawing->physical_indicators[i]);
			}
		}
}

static void
xkb_state_notify_event (NexariskbdKeyboardDrawing * drawing, XEvent * xevent)
{
#define modifier_change_mask (XkbModifierStateMask | XkbModifierBaseMask | XkbModifierLatchMask | XkbModifierLockMask)

	if (!drawing->xkb || xevent->type != drawing->xkb_event_type)
		return;

	{
		XkbEvent *kev = (XkbEvent *) xevent;
		GtkAllocation allocation;
		switch (kev->any.xkb_type) {
		case XkbStateNotify:
			if (((kev->state.changed & modifier_change_mask) &&
			     drawing->track_modifiers)) {
				free_cdik (drawing);
				if (drawing->track_modifiers)
					nexariskbd_keyboard_drawing_set_mods
					    (drawing,
					     kev->state.compat_state);
				drawing->keys =
				    g_new0 (NexariskbdKeyboardDrawingKey,
					    drawing->xkb->max_key_code +
					    1);

				nexariskbd_kbd_size_allocate
				    (drawing, gtk_widget_get_width
				     (GTK_WIDGET (drawing)),
				     gtk_widget_get_height
				     (GTK_WIDGET (drawing)));

				init_keys_and_doodads (drawing);
				init_colors (drawing);
			}
			break;

		case XkbIndicatorStateNotify:
			{
				process_indicators_state_notify (&
								 ((XkbEvent
								   *)
								  xevent)->indicators,
drawing);
			}
			break;

		case XkbIndicatorMapNotify:
		case XkbControlsNotify:
		case XkbNamesNotify:
		case XkbNewKeyboardNotify:
			{
				XkbStateRec state;
				memset (&state, 0, sizeof (state));
				XkbGetState (drawing->display,
					     XkbUseCoreKbd, &state);
				if (drawing->track_modifiers)
					nexariskbd_keyboard_drawing_set_mods
					    (drawing, state.compat_state);
				if (drawing->track_config)
					nexariskbd_keyboard_drawing_set_keyboard
					    (drawing, NULL);
			}
			break;
		}
	}
}

static void
destroy (NexariskbdKeyboardDrawing * drawing)
{
	free_render_context (drawing);

#ifdef GDK_WINDOWING_X11
	xkb_evt_unregister_drawing (drawing);
#endif
	if (drawing->timeout > 0) {
		g_source_remove (drawing->timeout);
		drawing->timeout = 0;
	}
	if (drawing->idle_redraw > 0) {
		g_source_remove (drawing->idle_redraw);
		drawing->idle_redraw = 0;
	}

	if (drawing->surface != NULL) {
		cairo_surface_destroy (drawing->surface);
	}

	free_cdik (drawing);
}

static void
style_changed (NexariskbdKeyboardDrawing * drawing)
{
	pango_layout_context_changed (drawing->renderContext->layout);
}

#ifdef GDK_WINDOWING_X11
/* Private X connection shared by all NexariskbdKeyboardDrawing instances:
 * GTK4 has no Gdk event filters, and the XKB event selection must live
 * on the same connection that reads the events. */
static Display      *xkb_evt_display = NULL;
static GThread      *xkb_evt_thread = NULL;
static volatile gint xkb_evt_running = 0;
static GMutex        xkb_evt_mutex;
static GSList       *xkb_evt_drawings = NULL;
static guint         xkb_evt_base = 0;

static void xkb_state_notify_event (NexariskbdKeyboardDrawing *drawing, XEvent *xevent);

typedef struct {
	NexariskbdKeyboardDrawing *drawing;
	XEvent event;
} PendingXkbDrawingEvent;

static gboolean
xkb_evt_deliver (gpointer data)
{
	PendingXkbDrawingEvent *pending = data;

	if (pending->drawing->xkb != NULL)
		xkb_state_notify_event (pending->drawing, &pending->event);

	g_free (pending);
	return G_SOURCE_REMOVE;
}

static gpointer
xkb_evt_thread_func (gpointer user_data G_GNUC_UNUSED)
{
	int fd;
	struct timeval tv;
	fd_set fds;

	if (xkb_evt_display == NULL)
		return NULL;
	fd = ConnectionNumber (xkb_evt_display);

	while (g_atomic_int_get (&xkb_evt_running)) {
		GSList *drawings;

		g_mutex_lock (&xkb_evt_mutex);
		drawings = g_slist_copy (xkb_evt_drawings);
		g_mutex_unlock (&xkb_evt_mutex);

		FD_ZERO (&fds);
		FD_SET (fd, &fds);
		tv.tv_sec = 0;
		tv.tv_usec = 100 * 1000;
		if (select (fd + 1, &fds, NULL, NULL, &tv) <= 0) {
			g_slist_free (drawings);
			continue;
		}
		while (XPending (xkb_evt_display) > 0) {
			XEvent xev;
			GSList *l;

			XNextEvent (xkb_evt_display, &xev);
			if ((guint) xev.type != xkb_evt_base)
				continue;
			for (l = drawings; l != NULL; l = l->next) {
				PendingXkbDrawingEvent *pending =
				    g_new (PendingXkbDrawingEvent, 1);

				pending->drawing = l->data;
				pending->event = xev;
				g_main_context_invoke (NULL, xkb_evt_deliver,
						       pending);
			}
		}
		g_slist_free (drawings);
	}

	return NULL;
}
#endif /* GDK_WINDOWING_X11 */

#ifdef GDK_WINDOWING_X11
static void
xkb_evt_unregister_drawing (NexariskbdKeyboardDrawing *drawing)
{
	if (xkb_evt_display == NULL)
		return;

	g_mutex_lock (&xkb_evt_mutex);
	xkb_evt_drawings = g_slist_remove (xkb_evt_drawings, drawing);
	if (xkb_evt_drawings == NULL && xkb_evt_thread != NULL) {
		g_atomic_int_set (&xkb_evt_running, FALSE);
		g_thread_join (xkb_evt_thread);
		xkb_evt_thread = NULL;
	}
	g_mutex_unlock (&xkb_evt_mutex);
}
#endif /* GDK_WINDOWING_X11 */

static void
nexariskbd_keyboard_drawing_init (NexariskbdKeyboardDrawing * drawing)
{
	gint opcode = 0, error = 0, major = 1, minor = 0;
	gint mask;

#ifdef GDK_WINDOWING_X11
	if (GDK_IS_X11_DISPLAY (gdk_display_get_default ())) {
		GdkDisplay *gdk_display = gdk_display_get_default ();

		/* Private X connection for XKB event reading: GTK4 has no
		 * Gdk event filters. */
		if (xkb_evt_display == NULL) {
			g_mutex_init (&xkb_evt_mutex);
			xkb_evt_display =
			    XOpenDisplay (DisplayString (GDK_DISPLAY_XDISPLAY (gdk_display)));
		}
		if (xkb_evt_display != NULL) {
			drawing->display = xkb_evt_display;
			g_mutex_lock (&xkb_evt_mutex);
			xkb_evt_drawings = g_slist_append (xkb_evt_drawings, drawing);
			g_mutex_unlock (&xkb_evt_mutex);
		}
	}
#endif
#ifdef GDK_WINDOWING_X11
	if (GDK_IS_X11_DISPLAY (gdk_display_get_default ())) {
		if (drawing->display == NULL)
			drawing->display = gdk_x11_display_get_xdisplay (gdk_display_get_default ());

		if (drawing->display != NULL &&
		    !XkbQueryExtension
		    (drawing->display, &opcode, &drawing->xkb_event_type, &error,
		     &major, &minor))
			g_critical
			    ("XkbQueryExtension failed! Stuff probably won't work.");
	}
#endif

#ifdef GDK_WINDOWING_X11
	if (xkb_evt_display != NULL && drawing->display == xkb_evt_display && xkb_evt_base == 0) {
		xkb_evt_base = drawing->xkb_event_type;
		g_atomic_int_set (&xkb_evt_running, TRUE);
		if (xkb_evt_thread == NULL)
			xkb_evt_thread =
			    g_thread_new ("nexariskbd-kbd-xkb-events",
					  xkb_evt_thread_func, NULL);
	}
#endif

	/* GTK4 only supports a single X screen */
	drawing->screen_num = 0;

	drawing->surface = NULL;
	alloc_render_context (drawing);

	drawing->keyboard_items = NULL;
	drawing->colors = NULL;

	drawing->track_modifiers = 0;
	drawing->track_config = 0;

	/* XXX: XkbClientMapMask | XkbIndicatorMapMask | XkbNamesMask | XkbGeometryMask */
	drawing->xkb = XkbGetKeyboard (drawing->display,
				       XkbGBN_GeometryMask |
				       XkbGBN_KeyNamesMask |
				       XkbGBN_OtherNamesMask |
				       XkbGBN_SymbolsMask |
				       XkbGBN_IndicatorMapMask,
				       XkbUseCoreKbd);
	if (drawing->xkb) {
		XkbGetNames (drawing->display, XkbAllNamesMask, drawing->xkb);
		XkbSelectEventDetails (drawing->display, XkbUseCoreKbd,
				       XkbIndicatorStateNotify,
				       drawing->xkb->indicators->phys_indicators,
				       drawing->xkb->indicators->phys_indicators);
	}

	drawing->l3mod = XkbKeysymToModifiers (drawing->display,
					       GDK_KEY_ISO_Level3_Shift);

	drawing->xkbOnDisplay = TRUE;

	alloc_cdik (drawing);

	mask =
	    (XkbStateNotifyMask | XkbNamesNotifyMask |
	     XkbControlsNotifyMask | XkbIndicatorMapNotifyMask |
	     XkbNewKeyboardNotifyMask);
	XkbSelectEvents (drawing->display, XkbUseCoreKbd, mask, mask);

	mask = XkbGroupStateMask | XkbModifierStateMask;
	XkbSelectEventDetails (drawing->display, XkbUseCoreKbd,
			       XkbStateNotify, mask, mask);

	mask = (XkbGroupNamesMask | XkbIndicatorNamesMask);
	XkbSelectEventDetails (drawing->display, XkbUseCoreKbd,
			       XkbNamesNotify, mask, mask);
	init_keys_and_doodads (drawing);
	init_colors (drawing);

	/* required to get key events */
	gtk_widget_set_can_focus (GTK_WIDGET (drawing), TRUE);

	{
		GtkEventController *key_ctrl = gtk_event_controller_key_new ();
		GtkGesture *click = gtk_gesture_click_new ();
		GtkEventController *focus_ctrl = gtk_event_controller_focus_new ();

		g_signal_connect (key_ctrl, "key-pressed",
				  G_CALLBACK (nexariskbd_kbd_key_pressed), drawing);
		g_signal_connect (key_ctrl, "key-released",
				  G_CALLBACK (nexariskbd_kbd_key_released), drawing);
		g_signal_connect (click, "pressed",
				  G_CALLBACK (nexariskbd_kbd_button_pressed), drawing);
		g_signal_connect (focus_ctrl, "enter",
				  G_CALLBACK (nexariskbd_kbd_focus_enter), drawing);
		g_signal_connect (focus_ctrl, "leave",
				  G_CALLBACK (nexariskbd_kbd_focus_leave), drawing);

		gtk_widget_add_controller (GTK_WIDGET (drawing), key_ctrl);
		gtk_widget_add_controller (GTK_WIDGET (drawing),
					    GTK_EVENT_CONTROLLER (click));
		gtk_widget_add_controller (GTK_WIDGET (drawing), focus_ctrl);
	}
}

GtkWidget *
nexariskbd_keyboard_drawing_new (void)
{
	return
	    GTK_WIDGET (g_object_new
			(nexariskbd_keyboard_drawing_get_type (), NULL));
}

static void
nexariskbd_keyboard_drawing_dispose (GObject *object)
{
	NexariskbdKeyboardDrawing *drawing = NexarisKBD_KEYBOARD_DRAWING (object);

	destroy (drawing);
	G_OBJECT_CLASS (g_type_class_peek_parent
			(G_OBJECT_GET_CLASS (object)))->dispose (object);
}

static void
nexariskbd_keyboard_drawing_class_init (NexariskbdKeyboardDrawingClass * klass)
{
	GtkWidgetClass *widget_class = GTK_WIDGET_CLASS (klass);
	GObjectClass *object_class = G_OBJECT_CLASS (klass);
	gtk_widget_class_set_css_name (widget_class, "nexariskbd-keyboard-drawing");

	object_class->dispose = nexariskbd_keyboard_drawing_dispose;
	widget_class->measure = nexariskbd_kbd_widget_measure;
	widget_class->size_allocate = nexariskbd_kbd_widget_size_allocate;
	widget_class->snapshot = nexariskbd_kbd_snapshot;

	klass->bad_keycode = NULL;

	nexariskbd_keyboard_drawing_signals[BAD_KEYCODE] =
	    g_signal_new ("bad-keycode", nexariskbd_keyboard_drawing_get_type (),
			  G_SIGNAL_RUN_FIRST,
			  G_STRUCT_OFFSET (NexariskbdKeyboardDrawingClass,
					   bad_keycode), NULL, NULL,
			  nexariskbd_keyboard_drawing_VOID__UINT, G_TYPE_NONE, 1,
			  G_TYPE_UINT);
}

GType
nexariskbd_keyboard_drawing_get_type (void)
{
	static GType nexariskbd_keyboard_drawing_type = 0;

	if (!nexariskbd_keyboard_drawing_type) {
		static const GTypeInfo nexariskbd_keyboard_drawing_info = {
			sizeof (NexariskbdKeyboardDrawingClass),
			NULL,	/* base_init */
			NULL,	/* base_finalize */
			(GClassInitFunc) nexariskbd_keyboard_drawing_class_init,
			NULL,	/* class_finalize */
			NULL,	/* class_data */
			sizeof (NexariskbdKeyboardDrawing),
			0,	/* n_preallocs */
			(GInstanceInitFunc) nexariskbd_keyboard_drawing_init,
			NULL	/* *value_table */
		};

		nexariskbd_keyboard_drawing_type =
		    g_type_register_static (GTK_TYPE_DRAWING_AREA,
					    "NexariskbdKeyboardDrawing",
					    &nexariskbd_keyboard_drawing_info,
					    0);
	}

	return nexariskbd_keyboard_drawing_type;
}

void
nexariskbd_keyboard_drawing_set_mods (NexariskbdKeyboardDrawing * drawing, guint mods)
{
#ifdef KBDRAW_DEBUG
	printf ("set_mods: %d\n", mods);
#endif
	if (mods != drawing->mods) {
		drawing->mods = mods;
		gtk_widget_queue_draw (GTK_WIDGET (drawing));
	}
}

/**
 * nexariskbd_keyboard_drawing_render:
 * @kbdrawing: keyboard layout to render
 * @cr:        Cairo context to render to
 * @layout:    Pango layout to use to render text
 * @x:         left coordinate (pixels) of region to render in
 * @y:         top coordinate (pixels) of region to render in
 * @width:     width (pixels) of region to render in
 * @height:    height (pixels) of region to render in
 *
 * Renders a keyboard layout to a cairo_t context.  @cr and @layout can be got
 * from e.g. a GtkWidget or a GtkPrintContext.  @cr and @layout may be modified
 * by the function but will not be unreffed.
 *
 * Returns: %TRUE on success, %FALSE on failure
 */
gboolean
nexariskbd_keyboard_drawing_render (NexariskbdKeyboardDrawing * kbdrawing,
			      cairo_t * cr,
			      PangoLayout * layout,
			      double x, double y,
			      double width, double height,
			      double dpi_x, double dpi_y)
{
	GdkRGBA dark_color = { 0.55, 0.55, 0.55, 1.0 };
	PangoFontDescription *fd;

	/* GTK4 has no style-context font/background queries; reuse the
	 * render context's font description. */
	fd = pango_font_description_copy
	    (kbdrawing->renderContext->font_desc);

	NexariskbdKeyboardDrawingRenderContext context = {
		cr,
		kbdrawing->renderContext->angle,
		layout,
		fd,
		1, 1,
		dark_color
	};

	if (!context_setup_scaling (&context, kbdrawing, width, height,
	                            dpi_x, dpi_y))
	{
		pango_font_description_free (fd);
		return FALSE;
	}

	cairo_translate (cr, x, y);

	draw_keyboard_to_context (&context, kbdrawing);

	pango_font_description_free (fd);

	return TRUE;
}

/**
 * nexariskbd_keyboard_drawing_set_keyboard: (skip)
 */
gboolean
nexariskbd_keyboard_drawing_set_keyboard (NexariskbdKeyboardDrawing * drawing,
				    XkbComponentNamesRec * names)
{
	free_cdik (drawing);
	if (drawing->xkb)
		XkbFreeKeyboard (drawing->xkb, 0, TRUE);	/* free_all = TRUE */
	drawing->xkb = NULL;

	if (names) {
		drawing->xkb =
		    XkbGetKeyboardByName (drawing->display, XkbUseCoreKbd,
					  names, 0,
					  XkbGBN_GeometryMask |
					  XkbGBN_KeyNamesMask |
					  XkbGBN_OtherNamesMask |
					  XkbGBN_ClientSymbolsMask |
					  XkbGBN_IndicatorMapMask, FALSE);
		drawing->xkbOnDisplay = FALSE;
	} else {
		drawing->xkb = XkbGetKeyboard (drawing->display,
					       XkbGBN_GeometryMask |
					       XkbGBN_KeyNamesMask |
					       XkbGBN_OtherNamesMask |
					       XkbGBN_SymbolsMask |
					       XkbGBN_IndicatorMapMask,
					       XkbUseCoreKbd);
		XkbGetNames (drawing->display, XkbAllNamesMask,
			     drawing->xkb);
		drawing->xkbOnDisplay = TRUE;
	}

	if (drawing->xkb) {
		XkbSelectEventDetails (drawing->display, XkbUseCoreKbd,
				       XkbIndicatorStateNotify,
				       drawing->xkb->indicators->phys_indicators,
				       drawing->xkb->indicators->phys_indicators);
	}

	alloc_cdik (drawing);

	init_keys_and_doodads (drawing);
	init_colors (drawing);

	nexariskbd_kbd_size_allocate (drawing, gtk_widget_get_width
						   (GTK_WIDGET (drawing)),
						   gtk_widget_get_height
						   (GTK_WIDGET (drawing)));
	gtk_widget_queue_draw (GTK_WIDGET (drawing));

	return TRUE;
}

const gchar* nexariskbd_keyboard_drawing_get_keycodes(NexariskbdKeyboardDrawing* drawing)
{
	if (!drawing->xkb || drawing->xkb->names->keycodes <= 0)
	{
		return NULL;
	}
	else
	{
		return XGetAtomName(drawing->display, drawing->xkb->names->keycodes);
	}
}

const gchar* nexariskbd_keyboard_drawing_get_geometry(NexariskbdKeyboardDrawing* drawing)
{
	if (!drawing->xkb || drawing->xkb->names->geometry <= 0)
	{
		return NULL;
	}
	else
	{
		return XGetAtomName(drawing->display, drawing->xkb->names->geometry);
	}
}

const gchar* nexariskbd_keyboard_drawing_get_symbols(NexariskbdKeyboardDrawing* drawing)
{
	if (!drawing->xkb || drawing->xkb->names->symbols <= 0)
	{
		return NULL;
	}
	else
	{
		return XGetAtomName(drawing->display, drawing->xkb->names->symbols);
	}
}

const gchar* nexariskbd_keyboard_drawing_get_types(NexariskbdKeyboardDrawing* drawing)
{
	if (!drawing->xkb || drawing->xkb->names->types <= 0)
	{
		return NULL;
	}
	else
	{
		return XGetAtomName(drawing->display, drawing->xkb->names->types);
	}
}

const gchar* nexariskbd_keyboard_drawing_get_compat(NexariskbdKeyboardDrawing* drawing)
{
	if (!drawing->xkb || drawing->xkb->names->compat <= 0)
	{
		return NULL;
	}
	else
	{
		return XGetAtomName(drawing->display, drawing->xkb->names->compat);
	}
}

void
nexariskbd_keyboard_drawing_set_track_modifiers (NexariskbdKeyboardDrawing * drawing,
					   gboolean enable)
{
	if (enable) {
		XkbStateRec state;
		drawing->track_modifiers = 1;
		memset (&state, 0, sizeof (state));
		XkbGetState (drawing->display, XkbUseCoreKbd, &state);
		nexariskbd_keyboard_drawing_set_mods (drawing,
						state.compat_state);
	} else
		drawing->track_modifiers = 0;
}

void
nexariskbd_keyboard_drawing_set_track_config (NexariskbdKeyboardDrawing * drawing,
					gboolean enable)
{
	if (enable)
		drawing->track_config = 1;
	else
		drawing->track_config = 0;
}

void
nexariskbd_keyboard_drawing_set_groups_levels (NexariskbdKeyboardDrawing * drawing,
					 NexariskbdKeyboardDrawingGroupLevel *
					 groupLevels[])
{
#ifdef KBDRAW_DEBUG
	printf ("set_group_levels [topLeft]: %d %d \n",
		groupLevels[NexarisKBD_KEYBOARD_DRAWING_POS_TOPLEFT]->group,
		groupLevels[NexarisKBD_KEYBOARD_DRAWING_POS_TOPLEFT]->level);
	printf ("set_group_levels [topRight]: %d %d \n",
		groupLevels[NexarisKBD_KEYBOARD_DRAWING_POS_TOPRIGHT]->group,
		groupLevels[NexarisKBD_KEYBOARD_DRAWING_POS_TOPRIGHT]->level);
	printf ("set_group_levels [bottomLeft]: %d %d \n",
		groupLevels[NexarisKBD_KEYBOARD_DRAWING_POS_BOTTOMLEFT]->group,
		groupLevels[NexarisKBD_KEYBOARD_DRAWING_POS_BOTTOMLEFT]->level);
	printf ("set_group_levels [bottomRight]: %d %d \n",
		groupLevels[NexarisKBD_KEYBOARD_DRAWING_POS_BOTTOMRIGHT]->group,
		groupLevels[NexarisKBD_KEYBOARD_DRAWING_POS_BOTTOMRIGHT]->level);
#endif
	drawing->groupLevels = groupLevels;

	gtk_widget_queue_draw (GTK_WIDGET (drawing));
}

typedef struct {
	NexariskbdKeyboardDrawing *drawing;
	const gchar *description;
} XkbLayoutPreviewPrintData;

static void
nexariskbd_keyboard_drawing_begin_print (GtkPrintOperation * operation,
				   GtkPrintContext * context,
				   XkbLayoutPreviewPrintData * data)
{
	/* We always print single-page documents */
	GtkPrintSettings *settings =
	    gtk_print_operation_get_print_settings (operation);
	gtk_print_operation_set_n_pages (operation, 1);
	if (!gtk_print_settings_has_key
	    (settings, GTK_PRINT_SETTINGS_ORIENTATION))
		gtk_print_settings_set_orientation (settings,
						    GTK_PAGE_ORIENTATION_LANDSCAPE);
}

static void
nexariskbd_keyboard_drawing_draw_page (GtkPrintOperation * operation,
				 GtkPrintContext * context,
				 gint page_nr,
				 XkbLayoutPreviewPrintData * data)
{
	cairo_t *cr = gtk_print_context_get_cairo_context (context);
	PangoLayout *layout =
	    gtk_print_context_create_pango_layout (context);
	PangoFontDescription *desc =
	    pango_font_description_from_string ("sans 8");
	gdouble width = gtk_print_context_get_width (context);
	gdouble height = gtk_print_context_get_height (context);
	gdouble dpi_x = gtk_print_context_get_dpi_x (context);
	gdouble dpi_y = gtk_print_context_get_dpi_y (context);
	gchar *header;

	gtk_print_operation_set_unit (operation, GTK_UNIT_PIXEL);

	header = g_strdup_printf
	    (_("Keyboard layout \"%s\"\n"
	       "Copyright &#169; X.Org Foundation and "
	       "XKeyboardConfig contributors\n"
	       "For licensing see package metadata"), data->description);
	pango_layout_set_markup (layout, header, -1);
	pango_layout_set_font_description (layout, desc);
	pango_font_description_free (desc);
	pango_layout_set_width (layout, pango_units_from_double (width));
	pango_layout_set_alignment (layout, PANGO_ALIGN_CENTER);
	cairo_set_source_rgb (cr, 0, 0, 0);
	cairo_move_to (cr, 0, 0);
	pango_cairo_show_layout (cr, layout);

	nexariskbd_keyboard_drawing_render (NexarisKBD_KEYBOARD_DRAWING
				      (data->drawing), cr, layout, 0.0,
				      0.0, width, height, dpi_x, dpi_y);

	g_object_unref (layout);
}

void
nexariskbd_keyboard_drawing_print (NexariskbdKeyboardDrawing * drawing,
			     GtkWindow * parent_window,
			     const gchar * description)
{
	GtkPrintOperation *print;
	GtkPrintOperationResult res;
	static GtkPrintSettings *settings = NULL;
	XkbLayoutPreviewPrintData data = { drawing, description };

	print = gtk_print_operation_new ();

	if (settings != NULL)
		gtk_print_operation_set_print_settings (print, settings);

	g_signal_connect (print, "begin_print",
			  G_CALLBACK (nexariskbd_keyboard_drawing_begin_print),
			  &data);
	g_signal_connect (print, "draw_page",
			  G_CALLBACK (nexariskbd_keyboard_drawing_draw_page),
			  &data);

	res = gtk_print_operation_run (print,
				       GTK_PRINT_OPERATION_ACTION_PRINT_DIALOG,
				       parent_window, NULL);

	if (res == GTK_PRINT_OPERATION_RESULT_APPLY) {
		if (settings != NULL)
			g_object_unref (settings);
		settings = gtk_print_operation_get_print_settings (print);
		g_object_ref (settings);
	}

	g_object_unref (print);
}

static void
show_layout_close (GtkWidget *dialog, gpointer user_data G_GNUC_UNUSED)
{
	GdkRectangle rect = { 0, 0, 0, 0 };
	GtkNative *native = gtk_widget_get_native (dialog);
	GdkSurface *surface;

	if (native != NULL &&
	    (surface = gtk_native_get_surface (native)) != NULL) {
		rect.width = gdk_surface_get_width (surface);
		rect.height = gdk_surface_get_height (surface);
	}
	nexariskbd_preview_save_position (&rect);
	gtk_window_destroy (GTK_WINDOW (dialog));
}

static void
show_layout_print (GtkWidget *dialog, gpointer user_data G_GNUC_UNUSED)
{
	GtkWidget *kbdraw;
	const gchar *groupName;

	kbdraw = GTK_WIDGET (g_object_get_data (G_OBJECT (dialog), "kbdraw"));
	groupName =
	    (const gchar *) g_object_get_data (G_OBJECT (dialog), "groupName");
	nexariskbd_keyboard_drawing_print (NexarisKBD_KEYBOARD_DRAWING (kbdraw),
					GTK_WINDOW (dialog),
					groupName ? groupName : _("Unknown"));
}

GtkWidget *
nexariskbd_keyboard_drawing_new_dialog (gint group, gchar * group_name)
{
	static NexariskbdKeyboardDrawingGroupLevel groupsLevels[] = { {
								 0, 1}, {
									 0,
									 3},
	{
	 0, 0}, {
		 0, 2}
	};
	static NexariskbdKeyboardDrawingGroupLevel *pGroupsLevels[] = {
		groupsLevels, groupsLevels + 1, groupsLevels + 2,
		groupsLevels + 3
	};

	GtkWidget *dialog, *kbdraw, *vbox, *button_box;
	XkbComponentNamesRec component_names;
	XklConfigRec *xkl_data;
	GdkRectangle *rect;
	char title[128] = "";
	XklEngine* engine = NULL;

#ifdef GDK_WINDOWING_X11
	if (GDK_IS_X11_DISPLAY (gdk_display_get_default ()))
		engine = xkl_engine_get_instance (gdk_x11_display_get_xdisplay (gdk_display_get_default ()));
#endif

	/* GtkDialog was removed in GTK4; build the dialog in code. */
	dialog = gtk_window_new ();
	gtk_window_set_resizable (GTK_WINDOW (dialog), TRUE);
	gtk_window_set_default_size (GTK_WINDOW (dialog), 700, 400);

	vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 2);
	gtk_widget_set_margin_top (vbox, 5);
	gtk_widget_set_margin_bottom (vbox, 5);
	gtk_widget_set_margin_start (vbox, 5);
	gtk_widget_set_margin_end (vbox, 5);
	gtk_window_set_child (GTK_WINDOW (dialog), vbox);

	kbdraw = nexariskbd_keyboard_drawing_new ();
	gtk_widget_set_vexpand (kbdraw, TRUE);
	gtk_box_append (GTK_BOX (vbox), kbdraw);

	snprintf (title, sizeof (title), _("Keyboard Layout \"%s\""),
		  group_name);
	gtk_window_set_title (GTK_WINDOW (dialog), title);
	g_object_set_data_full (G_OBJECT (dialog), "group_name",
				g_strdup (group_name), g_free);

	nexariskbd_keyboard_drawing_set_groups_levels (NexarisKBD_KEYBOARD_DRAWING
						 (kbdraw), pGroupsLevels);

	xkl_data = xkl_config_rec_new ();
	if (engine != NULL && xkl_config_rec_get_from_server (xkl_data, engine)) {
		int num_layouts = g_strv_length (xkl_data->layouts);
		int num_variants = g_strv_length (xkl_data->variants);
		if (group >= 0 && group < num_layouts
		    && group < num_variants) {
			char *l = g_strdup (xkl_data->layouts[group]);
			char *v = g_strdup (xkl_data->variants[group]);
			char **p;
			int i;

			if ((p = xkl_data->layouts) != NULL)
				for (i = num_layouts; --i >= 0;)
					g_free (*p++);

			if ((p = xkl_data->variants) != NULL)
				for (i = num_variants; --i >= 0;)
					g_free (*p++);

			xkl_data->layouts =
			    g_realloc (xkl_data->layouts,
				       sizeof (char *) * 2);
			xkl_data->variants =
			    g_realloc (xkl_data->variants,
				       sizeof (char *) * 2);
			xkl_data->layouts[0] = l;
			xkl_data->variants[0] = v;
			xkl_data->layouts[1] = xkl_data->variants[1] =
			    NULL;
		}

		if (xkl_xkb_config_native_prepare(engine, xkl_data, &component_names))
		{
			nexariskbd_keyboard_drawing_set_keyboard
			    (NexarisKBD_KEYBOARD_DRAWING (kbdraw),
			     &component_names);
			xkl_xkb_config_native_cleanup (engine,
						       &component_names);
		}
	}

	g_object_unref (G_OBJECT (xkl_data));

	rect = nexariskbd_preview_load_position ();

	if (rect != NULL)
	{
		gtk_window_set_default_size (GTK_WINDOW (dialog),
					      rect->width, rect->height);
		g_free (rect);
	}

	button_box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
	gtk_widget_set_halign (button_box, GTK_ALIGN_END);
	gtk_box_append (GTK_BOX (vbox), button_box);
	{
		GtkWidget *print_button = gtk_button_new_with_label (_("Print"));
		GtkWidget *close_button = gtk_button_new_with_label (_("Close"));

		g_signal_connect (print_button, "clicked",
				  G_CALLBACK (show_layout_print), NULL);
		g_signal_connect (close_button, "clicked",
				  G_CALLBACK (show_layout_close), NULL);
		gtk_box_append (GTK_BOX (button_box), print_button);
		gtk_box_append (GTK_BOX (button_box), close_button);
	}

	g_object_set_data (G_OBJECT (dialog), "kbdraw", kbdraw);

	gtk_window_present (GTK_WINDOW (dialog));

	return dialog;
}
