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

#ifndef NexarisKBD_KEYBOARD_DRAWING_H
#define NexarisKBD_KEYBOARD_DRAWING_H 1

#include <gtk/gtk.h>
#include <X11/XKBlib.h>
#include <X11/extensions/XKBgeom.h>

#ifdef __cplusplus
extern "C" {
#endif
#define NexarisKBD_KEYBOARD_DRAWING(obj) (G_TYPE_CHECK_INSTANCE_CAST ((obj), nexariskbd_keyboard_drawing_get_type (), \
                               NexariskbdKeyboardDrawing))
#define NexarisKBD_KEYBOARD_DRAWING_CLASS(clazz) (G_TYPE_CHECK_CLASS_CAST ((clazz), nexariskbd_keyboard_drawing_get_type () \
                                       NexariskbdKeyboardDrawingClass))
#define NexarisKBD_IS_KEYBOARD_DRAWING(obj) G_TYPE_CHECK_INSTANCE_TYPE ((obj), nexariskbd_keyboard_drawing_get_type ())
typedef struct _NexariskbdKeyboardDrawing NexariskbdKeyboardDrawing;
typedef struct _NexariskbdKeyboardDrawingClass NexariskbdKeyboardDrawingClass;

typedef struct _NexariskbdKeyboardDrawingItem NexariskbdKeyboardDrawingItem;
typedef struct _NexariskbdKeyboardDrawingKey NexariskbdKeyboardDrawingKey;
typedef struct _NexariskbdKeyboardDrawingDoodad NexariskbdKeyboardDrawingDoodad;
typedef struct _NexariskbdKeyboardDrawingGroupLevel
 NexariskbdKeyboardDrawingGroupLevel;
typedef struct _NexariskbdKeyboardDrawingRenderContext
 NexariskbdKeyboardDrawingRenderContext;

typedef enum {
	NexarisKBD_KEYBOARD_DRAWING_ITEM_TYPE_INVALID = 0,
	NexarisKBD_KEYBOARD_DRAWING_ITEM_TYPE_KEY,
	NexarisKBD_KEYBOARD_DRAWING_ITEM_TYPE_KEY_EXTRA,
	NexarisKBD_KEYBOARD_DRAWING_ITEM_TYPE_DOODAD
} NexariskbdKeyboardDrawingItemType;

typedef enum {
	NexarisKBD_KEYBOARD_DRAWING_POS_TOPLEFT,
	NexarisKBD_KEYBOARD_DRAWING_POS_TOPRIGHT,
	NexarisKBD_KEYBOARD_DRAWING_POS_BOTTOMLEFT,
	NexarisKBD_KEYBOARD_DRAWING_POS_BOTTOMRIGHT,
	NexarisKBD_KEYBOARD_DRAWING_POS_TOTAL,
	NexarisKBD_KEYBOARD_DRAWING_POS_FIRST =
	    NexarisKBD_KEYBOARD_DRAWING_POS_TOPLEFT,
	NexarisKBD_KEYBOARD_DRAWING_POS_LAST =
	    NexarisKBD_KEYBOARD_DRAWING_POS_BOTTOMRIGHT
} NexariskbdKeyboardDrawingGroupLevelPosition;

/* units are in xkb form */
struct _NexariskbdKeyboardDrawingItem {
	/*< private > */

	NexariskbdKeyboardDrawingItemType type;
	gint origin_x;
	gint origin_y;
	gint angle;
	guint priority;
};

/* units are in xkb form */
struct _NexariskbdKeyboardDrawingKey {
	/*< private > */

	NexariskbdKeyboardDrawingItemType type;
	gint origin_x;
	gint origin_y;
	gint angle;
	guint priority;

	XkbKeyRec *xkbkey;
	gboolean pressed;
	guint keycode;
};

/* units are in xkb form */
struct _NexariskbdKeyboardDrawingDoodad {
	/*< private > */

	NexariskbdKeyboardDrawingItemType type;
	gint origin_x;
	gint origin_y;
	gint angle;
	guint priority;

	XkbDoodadRec *doodad;
	gboolean on;		/* for indicator doodads */
};

struct _NexariskbdKeyboardDrawingGroupLevel {
	gint group;
	gint level;
};

struct _NexariskbdKeyboardDrawingRenderContext {
	cairo_t *cr;

	gint angle;		/* current angle pango is set to draw at, in tenths of a degree */
	PangoLayout *layout;
	PangoFontDescription *font_desc;

	gint scale_numerator;
	gint scale_denominator;

	GdkRGBA dark_color;
};

struct _NexariskbdKeyboardDrawing {
	/*< private > */

	GtkDrawingArea parent;

	cairo_surface_t *surface;
	XkbDescRec *xkb;
	gboolean xkbOnDisplay;
	guint l3mod;

	NexariskbdKeyboardDrawingRenderContext *renderContext;

	/* Indexed by keycode */
	NexariskbdKeyboardDrawingKey *keys;

	/* list of stuff to draw in priority order */
	GList *keyboard_items;

	GdkRGBA *colors;

	guint timeout;
	guint idle_redraw;

	NexariskbdKeyboardDrawingGroupLevel **groupLevels;

	guint mods;

	Display *display;
	gint screen_num;

	gint xkb_event_type;

	NexariskbdKeyboardDrawingDoodad **physical_indicators;
	gint physical_indicators_size;

	guint track_config:1;
	guint track_modifiers:1;
};

struct _NexariskbdKeyboardDrawingClass {
	GtkDrawingAreaClass parent_class;

	/* we send this signal when the user presses a key that "doesn't exist"
	 * according to the keyboard geometry; it probably means their xkb
	 * configuration is incorrect */
	void (*bad_keycode) (NexariskbdKeyboardDrawing * drawing, guint keycode);
};

GType nexariskbd_keyboard_drawing_get_type (void);
GtkWidget *nexariskbd_keyboard_drawing_new (void);

gboolean nexariskbd_keyboard_drawing_render (NexariskbdKeyboardDrawing * kbdrawing,
				       cairo_t * cr,
				       PangoLayout * layout,
				       double x, double y,
				       double width, double height,
				       gdouble dpi_x, gdouble dpi_y);
gboolean nexariskbd_keyboard_drawing_set_keyboard (NexariskbdKeyboardDrawing *
					     kbdrawing,
					     XkbComponentNamesRec * names);

const gchar* nexariskbd_keyboard_drawing_get_keycodes(NexariskbdKeyboardDrawing* kbdrawing);
const gchar* nexariskbd_keyboard_drawing_get_geometry(NexariskbdKeyboardDrawing* kbdrawing);
const gchar* nexariskbd_keyboard_drawing_get_symbols(NexariskbdKeyboardDrawing* kbdrawing);
const gchar* nexariskbd_keyboard_drawing_get_types(NexariskbdKeyboardDrawing* kbdrawing);
const gchar* nexariskbd_keyboard_drawing_get_compat(NexariskbdKeyboardDrawing* kbdrawing);

void nexariskbd_keyboard_drawing_set_track_modifiers (NexariskbdKeyboardDrawing *
						kbdrawing,
						gboolean enable);
void nexariskbd_keyboard_drawing_set_track_config (NexariskbdKeyboardDrawing *
					     kbdrawing, gboolean enable);

void nexariskbd_keyboard_drawing_set_groups_levels (NexariskbdKeyboardDrawing *
					      kbdrawing,
					      NexariskbdKeyboardDrawingGroupLevel
					      * groupLevels[]);

void nexariskbd_keyboard_drawing_print (NexariskbdKeyboardDrawing * drawing,
				  GtkWindow * parent_window,
				  const gchar * description);

GtkWidget* nexariskbd_keyboard_drawing_new_dialog (gint group, gchar* group_name);

#ifdef __cplusplus
}
#endif
#endif				/* #ifndef NexarisKBD_KEYBOARD_DRAWING_H */
