/* -*- Mode: C; tab-width: 8; indent-tabs-mode: nil; c-basic-offset: 8 -*-
 *
 * Copyright (C) 2012-2021 MATE Developers
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License as
 * published by the Free Software Foundation; either version 2 of the
 * License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA
 * 02110-1301, USA.
 *
 * mate-screensaver-lock: Wayland session lock client.
 *
 * Uses ext-session-lock-v1 to take over the screen while locked and
 * renders a simple unlock UI (clock + password prompt) into shm
 * buffers with cairo/pango.  Authentication is done through the
 * existing gs-auth-pam code.
 */

#include "config.h"

#define _GNU_SOURCE

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <time.h>
#include <sys/mman.h>
#include <fcntl.h>

#include <glib.h>
#include <glib/gi18n.h>

#include <wayland-client.h>
#include <xkbcommon/xkbcommon.h>

#include <cairo.h>
#include <pango/pangocairo.h>

#include "ext-session-lock-v1-client-protocol.h"

#include "gs-auth.h"
#include "gs-debug.h"
#include "subprocs.h"

#define MAX_PASSWORD_LEN 512

typedef struct LockSurface LockSurface;
typedef struct LockSeat    LockSeat;

typedef struct
{
	struct wl_buffer   *buffer;
	struct wl_shm_pool *pool;
	int                 fd;
	unsigned int        size;
	cairo_surface_t    *image;
	uint32_t           *data;

	int                 width;   /* buffer pixels */
	int                 height;
	uint32_t            serial;
	int                 configured;
	int                 scale;
} Buffer;

struct LockSurface
{
	struct ext_session_lock_surface_v1 *lock_surface;
	struct wl_surface                  *surface;
	struct wl_output                   *output;
	uint32_t                            output_name;

	Buffer buffer;

	int     width;          /* configured logical size */
	int     height;
	int     scale_dirty;
};

struct LockSeat
{
	struct wl_seat *seat;
	struct wl_keyboard *keyboard;
	struct wl_pointer  *pointer;
	struct xkb_keymap  *keymap;
	struct xkb_state   *xkb_state;
	uint32_t            serial;
};

static struct wl_display               *display;
static struct wl_registry              *registry;
static struct wl_compositor            *compositor;
static struct wl_shm                    *shm;
static struct ext_session_lock_manager_v1 *lock_manager;
static struct ext_session_lock_v1      *lock;

static GList    *surfaces   = NULL;
static GList    *seats      = NULL;
static GList    *outputs    = NULL; /* wl_output* */

static int       locked     = FALSE;
static int       finished   = FALSE;

static char      password[MAX_PASSWORD_LEN + 1];
static char      auth_error[512];
static char      info_message[512];
static int       auth_in_progress = FALSE;
static char      pending_password[MAX_PASSWORD_LEN + 1];
static char      pending_username[256];

static struct xkb_context *xkb_ctx;

static void surface_commit (LockSurface *ls);
static void redraw_all (void);

/* ------------------------------------------------------------------ */
/* small helpers                                                       */
/* ------------------------------------------------------------------ */

static void
die (const char *msg)
{
	fprintf (stderr, "mate-screensaver-lock: %s\n", msg);
	exit (1);
}

/* ------------------------------------------------------------------ */
/* buffer management                                                   */
/* ------------------------------------------------------------------ */

static void
buffer_destroy (Buffer *b)
{
	if (b->buffer != NULL)
	{
		wl_buffer_destroy (b->buffer);
		b->buffer = NULL;
	}
	if (b->pool != NULL)
	{
		wl_shm_pool_destroy (b->pool);
		b->pool = NULL;
	}
	if (b->image != NULL)
	{
		cairo_surface_destroy (b->image);
		b->image = NULL;
	}
	if (b->fd >= 0)
	{
		close (b->fd);
		b->fd = -1;
	}
	b->data = NULL;
	b->size = 0;
}

static int
buffer_allocate (Buffer *b, int width, int height, int scale)
{
	int stride = width * 4;
	int size = stride * height;
	int fd;

	buffer_destroy (b);

	fd = memfd_create ("mate-screensaver-lock", 0);
	if (fd < 0)
	{
		return -1;
	}

	if (ftruncate (fd, size) < 0)
	{
		close (fd);
		return -1;
	}

	b->data = mmap (NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
	if (b->data == MAP_FAILED)
	{
		close (fd);
		return -1;
	}

	b->pool = wl_shm_create_pool (shm, fd, size);
	b->buffer = wl_shm_pool_create_buffer (b->pool, 0, width, height,
										 stride,
										 WL_SHM_FORMAT_ARGB8888);
	b->image = cairo_image_surface_create_for_data ((unsigned char *) b->data,
											 CAIRO_FORMAT_ARGB32,
											 width, height,
											 stride);

	b->fd = fd;
	b->size = size;
	b->width = width;
	b->height = height;
	b->scale = scale;

	return 0;
}

/* ------------------------------------------------------------------ */
/* rendering                                                           */
/* ------------------------------------------------------------------ */

static void
draw_text (cairo_t *cr, const char *text,
           double x, double y, double size,
           double r, double g, double b, double alpha,
           PangoAlignment align, int max_width)
{
	PangoLayout *layout;
	PangoFontDescription *font;
	int w, h;

	font = pango_font_description_new ();
	pango_font_description_set_family (font, "Sans");
	pango_font_description_set_size (font, (int) (size * PANGO_SCALE));
	pango_font_description_set_weight (font, PANGO_WEIGHT_NORMAL);

	layout = pango_cairo_create_layout (cr);
	pango_layout_set_font_description (layout, font);
	pango_layout_set_text (layout, text, -1);
	pango_layout_set_alignment (layout, align);
	if (max_width > 0)
	{
		pango_layout_set_width (layout, max_width * PANGO_SCALE);
		pango_layout_set_ellipsize (layout, PANGO_ELLIPSIZE_END);
	}

	pango_layout_get_pixel_size (layout, &w, &h);

	cairo_set_source_rgba (cr, r, g, b, alpha);
	cairo_move_to (cr, x - (align == PANGO_ALIGN_CENTER ? w / 2.0 : 0),
	               y - h / 2.0);
	pango_cairo_show_layout (cr, layout);

	g_object_unref (layout);
	pango_font_description_free (font);
}

static void
draw_surface (LockSurface *ls)
{
	Buffer *b = &ls->buffer;
	cairo_t *cr;
	time_t now;
	struct tm *tm;
	char time_str[64];
	char date_str[64];
	char prompt[600];
	char dots[MAX_PASSWORD_LEN + 1];
	size_t pwlen;
	double cx, cy;
	double scale = b->scale;

	if (b->image == NULL)
	{
		return;
	}

	cr = cairo_create (b->image);

	/* background */
	cairo_set_source_rgb (cr, 0.07, 0.07, 0.09);
	cairo_paint (cr);

	now = time (NULL);
	tm = localtime (&now);
	strncpy (time_str, "%H:%M", sizeof time_str);
	strftime (time_str, sizeof time_str, "%H:%M", tm);
	strftime (date_str, sizeof date_str, "%A, %B %d", tm);

	/* All coordinates below are in buffer pixels. */
	cx = b->width / 2.0;
	cy = b->height / 2.0;

	/* clock */
	{
		PangoFontDescription *font = pango_font_description_new ();
		PangoLayout *layout;
		int w, h;

		pango_font_description_set_family (font, "Sans");
		pango_font_description_set_size (font, (int) (72 * scale * PANGO_SCALE));
		pango_font_description_set_weight (font, PANGO_WEIGHT_LIGHT);

		layout = pango_cairo_create_layout (cr);
		pango_layout_set_font_description (layout, font);
		pango_layout_set_text (layout, time_str, -1);
		pango_layout_get_pixel_size (layout, &w, &h);

		cairo_set_source_rgba (cr, 1, 1, 1, 0.95);
		cairo_move_to (cr, cx - w / 2.0, cy - 160 * scale - h / 2.0);
		pango_cairo_show_layout (cr, layout);

		g_object_unref (layout);
		pango_font_description_free (font);
	}

	draw_text (cr, date_str, cx, cy - 110 * scale, 18 * scale,
	           1, 1, 1, 0.6, PANGO_ALIGN_CENTER, 0);

	/* password prompt */
	pwlen = strlen (password);
	memset (dots, 0, sizeof dots);
	if (pwlen > 0)
	{
		memset (dots, 0x2022, pwlen > MAX_PASSWORD_LEN ? MAX_PASSWORD_LEN : pwlen);
	}

	if (auth_error[0] != '\0')
	{
		draw_text (cr, auth_error, cx, cy + 30 * scale, 16 * scale,
		           1, 0.4, 0.4, 0.95, PANGO_ALIGN_CENTER,
		           b->width - 100 * scale);
	}
	else if (info_message[0] != '\0')
	{
		draw_text (cr, info_message, cx, cy + 30 * scale, 16 * scale,
		           1, 1, 1, 0.7, PANGO_ALIGN_CENTER,
		           b->width - 100 * scale);
	}

	snprintf (prompt, sizeof prompt, "%s %s",
	          auth_in_progress ? _("Authenticating...") : _("Password:"),
	          auth_in_progress ? "" : dots);

	draw_text (cr, prompt, cx, cy + 80 * scale, 22 * scale,
	           1, 1, 1, 0.95, PANGO_ALIGN_CENTER,
	           b->width - 100 * scale);

	cairo_destroy (cr);
}

static void
surface_commit (LockSurface *ls)
{
	if (ls->buffer.image == NULL || !ls->buffer.configured)
	{
		return;
	}

	if (ls->scale_dirty && ls->width > 0 && ls->height > 0)
	{
		ls->scale_dirty = FALSE;
		if (buffer_allocate (&ls->buffer,
		                     ls->width * ls->buffer.scale,
		                     ls->height * ls->buffer.scale,
		                     ls->buffer.scale) == 0)
		{
			wl_surface_set_buffer_scale (ls->surface, ls->buffer.scale);
		}
		else
		{
			return;
		}
	}

	draw_surface (ls);

	wl_surface_attach (ls->surface, ls->buffer.buffer, 0, 0);
	wl_surface_damage_buffer (ls->surface, 0, 0,
	                          ls->buffer.width, ls->buffer.height);
	wl_surface_commit (ls->surface);
}

static void
redraw_all (void)
{
	GList *l;

	for (l = surfaces; l != NULL; l = l->next)
	{
		surface_commit (l->data);
	}
}

static gboolean
redraw_tick (gpointer data)
{
	redraw_all ();
	return G_SOURCE_CONTINUE;
}

/* ------------------------------------------------------------------ */
/* session lock protocol                                               */
/* ------------------------------------------------------------------ */

static void
lock_surface_configure (void *data,
                        struct ext_session_lock_surface_v1 *lock_surface,
                        uint32_t serial,
                        uint32_t width,
                        uint32_t height)
{
	LockSurface *ls = data;
	int w = (int) width * ls->buffer.scale;
	int h = (int) height * ls->buffer.scale;

	ls->width = (int) width;
	ls->height = (int) height;
	ls->buffer.serial = serial;
	ls->buffer.configured = TRUE;

	if (buffer_allocate (&ls->buffer, w, h, ls->buffer.scale) == 0)
	{
		wl_surface_set_buffer_scale (ls->surface, ls->buffer.scale);
		ext_session_lock_surface_v1_ack_configure (ls->lock_surface, serial);
		surface_commit (ls);
	}
	else
	{
		gs_debug ("failed to allocate lock surface buffer");
	}
}

static void
lock_surface_done (void *data,
                   struct ext_session_lock_surface_v1 *lock_surface)
{
}

static const struct ext_session_lock_surface_v1_listener lock_surface_listener = {
	.configure = lock_surface_configure,
	.done = lock_surface_done,
};

static void
wl_surface_preferred_buffer_scale (void *data,
                                  struct wl_surface *surface,
                                  int32_t scale)
{
	LockSurface *ls = data;

	if (scale >= 1 && scale != ls->buffer.scale)
	{
		ls->buffer.scale = scale;
		ls->scale_dirty = TRUE;
		redraw_all ();
	}
}

static void
wl_surface_enter (void *data,
                  struct wl_surface *surface,
                  struct wl_output *output)
{
}

static void
wl_surface_leave (void *data,
                  struct wl_surface *surface,
                  struct wl_output *output)
{
}

static const struct wl_surface_listener surface_listener = {
	.preferred_buffer_scale = wl_surface_preferred_buffer_scale,
	.enter = wl_surface_enter,
	.leave = wl_surface_leave,
};

static void
lock_locked (void *data,
             struct ext_session_lock_v1 *lock)
{
	gs_debug ("session locked");
	locked = TRUE;
	redraw_all ();
}

static void
lock_finished (void *data,
               struct ext_session_lock_v1 *lock)
{
	gs_debug ("session lock finished event");
	finished = TRUE;
}

static const struct ext_session_lock_v1_listener lock_listener = {
	.locked = lock_locked,
	.finished = lock_finished,
};

static LockSurface *
lock_surface_for_output (struct wl_output *output, uint32_t name)
{
	LockSurface *ls;
	GList *l;

	for (l = surfaces; l != NULL; l = l->next)
	{
		if (((LockSurface *) l->data)->output == output)
		{
			return l->data;
		}
	}

	ls = g_new0 (LockSurface, 1);
	ls->output = output;
	ls->output_name = name;
	ls->buffer.fd = -1;
	ls->buffer.scale = 1;

	ls->surface = wl_compositor_create_surface (compositor);
	wl_surface_add_listener (ls->surface, &surface_listener, ls);
	wl_surface_set_opaque_region (ls->surface, NULL);

	ls->lock_surface =
		ext_session_lock_manager_v1_get_lock_surface (lock_manager,
												 ls->surface,
												 output,
												 ls->lock_surface);

	ext_session_lock_surface_v1_add_listener (ls->lock_surface,
										 &lock_surface_listener,
										 ls);

	surfaces = g_list_append (surfaces, ls);
	return ls;
}

static void
outputs_changed (void)
{
	GList *l;

	/* Create lock surfaces for outputs we don't have yet. */
	for (l = outputs; l != NULL; l = l->next)
	{
		struct wl_output *output = l->data;
		gboolean found = FALSE;
		GList *s;

		for (s = surfaces; s != NULL; s = s->next)
		{
			if (((LockSurface *) s->data)->output == output)
			{
				found = TRUE;
				break;
			}
		}

		if (!found)
		{
			lock_surface_for_output (output, 0);
		}
	}
}

static void
try_lock (void)
{
	if (lock_manager == NULL)
	{
		fprintf (stderr, "mate-screensaver-lock: compositor does not support ext-session-lock-v1\n");
		exit (2);
	}

	lock = ext_session_lock_manager_v1_lock (lock_manager);
	ext_session_lock_v1_add_listener (lock, &lock_listener, NULL);

	outputs_changed ();

	wl_display_roundtrip (display);

	if (finished)
	{
		fprintf (stderr, "mate-screensaver-lock: session lock refused by compositor\n");
		exit (2);
	}
}

/* ------------------------------------------------------------------ */
/* input                                                               */
/* ------------------------------------------------------------------ */

static void
password_changed (void)
{
	redraw_all ();
}

static gboolean
wayland_dispatch (gint         fd,
                  GIOCondition condition,
                  gpointer     data)
{
	if (condition & (G_IO_ERR | G_IO_HUP | G_IO_NVAL))
	{
		return G_SOURCE_REMOVE;
	}

	if (wl_display_dispatch (display) < 0)
	{
		if (errno != EAGAIN)
		{
			gs_debug ("wl_display_dispatch failed: %s", strerror (errno));
			return G_SOURCE_REMOVE;
		}
	}

	return G_SOURCE_CONTINUE;
}

static gboolean
auth_message_handler (GSAuthMessageStyle style,
                      const char        *msg,
                      char             **response,
                      gpointer           data)
{
	*response = NULL;

	switch (style)
	{
	case GS_AUTH_MESSAGE_PROMPT_ECHO_ON:
		*response = g_strdup (pending_username);
		break;

	case GS_AUTH_MESSAGE_PROMPT_ECHO_OFF:
		*response = g_strdup (pending_password);
		break;

	case GS_AUTH_MESSAGE_ERROR_MSG:
		g_strlcpy (auth_error, msg != NULL ? msg : "", sizeof auth_error);
		break;

	case GS_AUTH_MESSAGE_TEXT_INFO:
		g_strlcpy (info_message, msg != NULL ? msg : "", sizeof info_message);
		break;
	}

	return TRUE;
}

static void
start_auth (void)
{
	GError *error = NULL;
	gboolean res;

	if (auth_in_progress)
	{
		return;
	}

	auth_in_progress = TRUE;
	auth_error[0] = '\0';
	info_message[0] = '\0';
	redraw_all ();

	/* hand the typed password to the PAM conversation callback */
	g_strlcpy (pending_password, password, sizeof pending_password);
	g_strlcpy (pending_username, g_get_user_name (), sizeof pending_username);

	res = gs_auth_verify_user (g_get_user_name (), "wayland",
	                           auth_message_handler, NULL, &error);

	auth_in_progress = FALSE;

	if (res)
	{
		gs_debug ("authentication succeeded");
		if (lock != NULL)
		{
			ext_session_lock_v1_unlock_and_destroy (lock);
		}
		wl_display_roundtrip (display);
		gs_debug ("unlocking");
		exit (0);
	}
	else
	{
		gs_debug ("authentication failed: %s",
		          error != NULL ? error->message : "unknown");
		g_clear_error (&error);

		if (auth_error[0] == '\0')
		{
			g_strlcpy (auth_error, _("Authentication failed"),
			           sizeof auth_error);
		}

		memset (password, 0, sizeof password);
		password[0] = '\0';
		redraw_all ();
	}
}

static void
handle_key (uint32_t key, uint32_t state)
{
	struct xkb_state *xkb = NULL;
	GList *l;
	uint32_t utf32;

	for (l = seats; l != NULL; l = l->next)
	{
		LockSeat *s = l->data;

		if (s->xkb_state != NULL)
		{
			xkb = s->xkb_state;
			break;
		}
	}

	if (xkb == NULL)
	{
		return;
	}

	if (state == WL_KEYBOARD_KEY_STATE_RELEASED)
	{
		return;
	}

	utf32 = xkb_state_key_get_utf32 (xkb, key + 8);

	if (utf32 == XKB_KEY_Return || utf32 == XKB_KEY_KP_Enter)
	{
		if (password[0] != '\0')
		{
			start_auth ();
		}
		return;
	}

	if (utf32 == XKB_KEY_BackSpace)
	{
		size_t len = strlen (password);

		if (len > 0)
		{
			password[len - 1] = '\0';
			password_changed ();
		}
		return;
	}

	if (utf32 == XKB_KEY_Escape)
	{
		/* stay locked; just clear the field */
		memset (password, 0, sizeof password);
		password[0] = '\0';
		password_changed ();
		return;
	}

	if (utf32 >= 32 && utf32 < 127 && utf32 != 0x7f)
	{
		size_t len = strlen (password);

		if (len < MAX_PASSWORD_LEN)
		{
			password[len] = (char) utf32;
			password[len + 1] = '\0';
			auth_error[0] = '\0';
			password_changed ();
		}
	}
}

static void
keyboard_keymap (void *data,
                 struct wl_keyboard *keyboard,
                 uint32_t format,
                 int fd,
                 uint32_t size)
{
	LockSeat *seat = data;
	char *map_str;
	struct xkb_keymap *keymap;

	if (format != WL_KEYBOARD_KEYMAP_FORMAT_XKB_V1)
	{
		close (fd);
		return;
	}

	map_str = mmap (NULL, size, PROT_READ, MAP_SHARED, fd, 0);
	if (map_str == MAP_FAILED)
	{
		close (fd);
		return;
	}

	keymap = xkb_keymap_new_from_string (xkb_ctx, map_str,
									 XKB_KEYMAP_FORMAT_TEXT_V1,
									 XKB_KEYMAP_COMPILE_NO_FLAGS);
	munmap (map_str, size);
	close (fd);

	if (keymap == NULL)
	{
		return;
	}

	if (seat->keymap != NULL)
	{
		xkb_keymap_unref (seat->keymap);
	}
	if (seat->xkb_state != NULL)
	{
		xkb_state_unref (seat->xkb_state);
	}

	seat->keymap = keymap;
	seat->xkb_state = xkb_state_new (keymap);
}

static void
keyboard_enter (void *data,
                struct wl_keyboard *keyboard,
                uint32_t serial,
                struct wl_surface *surface,
                struct wl_array *keys)
{
	LockSeat *seat = data;

	seat->serial = serial;
}

static void
keyboard_leave (void *data,
                struct wl_keyboard *keyboard,
                uint32_t serial,
                struct wl_surface *surface)
{
}

static void
keyboard_key (void *data,
              struct wl_keyboard *keyboard,
              uint32_t serial,
              uint32_t time,
              uint32_t key,
              uint32_t state)
{
	handle_key (key, state);
}

static void
keyboard_modifiers (void *data,
                    struct wl_keyboard *keyboard,
                    uint32_t serial,
                    uint32_t mods_depressed,
                    uint32_t mods_latched,
                    uint32_t mods_locked,
                    uint32_t group)
{
	LockSeat *seat = data;

	if (seat->xkb_state != NULL)
	{
		xkb_state_update_mask (seat->xkb_state, mods_depressed,
							   mods_latched, mods_locked, 0, 0, group);
	}
}

static void
keyboard_repeat_info (void *data,
                      struct wl_keyboard *keyboard,
                      int32_t rate,
                      int32_t delay)
{
}

static const struct wl_keyboard_listener keyboard_listener = {
	.keymap = keyboard_keymap,
	.enter = keyboard_enter,
	.leave = keyboard_leave,
	.key = keyboard_key,
	.modifiers = keyboard_modifiers,
	.repeat_info = keyboard_repeat_info,
};

static void
pointer_enter (void *data,
               struct wl_pointer *pointer,
               uint32_t serial,
               struct wl_surface *surface,
               wl_fixed_t sx,
               wl_fixed_t sy)
{
}

static void
pointer_leave (void *data,
               struct wl_pointer *pointer,
               uint32_t serial,
               struct wl_surface *surface)
{
}

static void
pointer_motion (void *data,
                struct wl_pointer *pointer,
                uint32_t time,
                wl_fixed_t sx,
                wl_fixed_t sy)
{
}

static void
pointer_button (void *data,
                struct wl_pointer *pointer,
                uint32_t serial,
                uint32_t time,
                uint32_t button,
                uint32_t state)
{
	if (state == WL_POINTER_BUTTON_STATE_PRESSED)
	{
		/* any click while locked is just activity; keep locked */
	}
}

static void
pointer_axis (void *data,
              struct wl_pointer *pointer,
              uint32_t time,
              uint32_t axis,
              wl_fixed_t value)
{
}

static void
pointer_frame (void *data,
               struct wl_pointer *pointer)
{
}

static void
pointer_axis_source (void *data,
                     struct wl_pointer *pointer,
                     uint32_t axis_source)
{
}

static void
pointer_axis_stop (void *data,
                   struct wl_pointer *pointer,
                   uint32_t time,
                   uint32_t axis)
{
}

static void
pointer_axis_discrete (void *data,
                       struct wl_pointer *pointer,
                       uint32_t axis,
                       int32_t discrete)
{
}

static const struct wl_pointer_listener pointer_listener = {
	.enter = pointer_enter,
	.leave = pointer_leave,
	.motion = pointer_motion,
	.button = pointer_button,
	.axis = pointer_axis,
	.frame = pointer_frame,
	.axis_source = pointer_axis_source,
	.axis_stop = pointer_axis_stop,
	.axis_discrete = pointer_axis_discrete,
};

static void
seat_capabilities (void *data,
                   struct wl_seat *seat,
                   uint32_t capabilities)
{
	LockSeat *ls = data;

	if ((capabilities & WL_SEAT_CAPABILITY_KEYBOARD) && ls->keyboard == NULL)
	{
		ls->keyboard = wl_seat_get_keyboard (seat);
		wl_keyboard_add_listener (ls->keyboard, &keyboard_listener, ls);
	}
	else if (!(capabilities & WL_SEAT_CAPABILITY_KEYBOARD) && ls->keyboard != NULL)
	{
		wl_keyboard_destroy (ls->keyboard);
		ls->keyboard = NULL;
		if (ls->xkb_state != NULL)
		{
			xkb_state_unref (ls->xkb_state);
			ls->xkb_state = NULL;
		}
		if (ls->keymap != NULL)
		{
			xkb_keymap_unref (ls->keymap);
			ls->keymap = NULL;
		}
	}

	if ((capabilities & WL_SEAT_CAPABILITY_POINTER) && ls->pointer == NULL)
	{
		ls->pointer = wl_seat_get_pointer (seat);
		wl_pointer_add_listener (ls->pointer, &pointer_listener, ls);
	}
	else if (!(capabilities & WL_SEAT_CAPABILITY_POINTER) && ls->pointer != NULL)
	{
		wl_pointer_destroy (ls->pointer);
		ls->pointer = NULL;
	}
}

static void
seat_name (void *data,
           struct wl_seat *seat,
           const char *name)
{
}

static const struct wl_seat_listener seat_listener = {
	.capabilities = seat_capabilities,
	.name = seat_name,
};

/* ------------------------------------------------------------------ */
/* registry                                                            */
/* ------------------------------------------------------------------ */

static void
registry_global (void *data,
                 struct wl_registry *registry,
                 uint32_t name,
                 const char *interface,
                 uint32_t version)
{
	if (strcmp (interface, "wl_compositor") == 0)
	{
		compositor = wl_registry_bind (registry, name,
									 &wl_compositor_interface,
									 MIN (version, 5));
	}
	else if (strcmp (interface, "wl_shm") == 0)
	{
		shm = wl_registry_bind (registry, name,
								&wl_shm_interface, 1);
	}
	else if (strcmp (interface, "wl_seat") == 0)
	{
		struct wl_seat *seat;
		LockSeat *ls;

		seat = wl_registry_bind (registry, name,
								 &wl_seat_interface,
								 MIN (version, 7));
		ls = g_new0 (LockSeat, 1);
		ls->seat = seat;
		wl_seat_add_listener (seat, &seat_listener, ls);
		seats = g_list_append (seats, ls);
	}
	else if (strcmp (interface, "wl_output") == 0)
	{
		struct wl_output *output;

		output = wl_registry_bind (registry, name,
								   &wl_output_interface, 4);
		outputs = g_list_append (outputs, output);
	}
	else if (strcmp (interface, "ext_session_lock_manager_v1") == 0)
	{
		lock_manager = wl_registry_bind (registry, name,
										 &ext_session_lock_manager_v1_interface,
										 1);
	}
}

static void
registry_global_remove (void *data,
                        struct wl_registry *registry,
                        uint32_t name)
{
}

static const struct wl_registry_listener registry_listener = {
	.global = registry_global,
	.global_remove = registry_global_remove,
};

/* ------------------------------------------------------------------ */
/* main                                                                */
/* ------------------------------------------------------------------ */

int
main (int argc, char **argv)
{
	GMainLoop *loop;
	int fd;
	guint source;

	g_set_prgname ("mate-screensaver-lock");
	gs_debug_init (g_getenv ("MATE_SCREENSAVER_DEBUG") != NULL, FALSE);

	xkb_ctx = xkb_context_new (XKB_CONTEXT_NO_FLAGS);

	display = wl_display_connect (NULL);
	if (display == NULL)
	{
		fprintf (stderr, "mate-screensaver-lock: failed to connect to Wayland display\n");
		return 1;
	}

	registry = wl_display_get_registry (display);
	wl_registry_add_listener (registry, &registry_listener, NULL);
	wl_display_roundtrip (display);

	if (shm == NULL || compositor == NULL)
	{
		fprintf (stderr, "mate-screensaver-lock: missing required Wayland globals\n");
		return 1;
	}

	try_lock ();

	/* Refresh the clock once a second. */
	g_timeout_add_seconds (1, redraw_tick, NULL);

	fd = wl_display_get_fd (display);
	source = g_unix_fd_add (fd, G_IO_IN | G_IO_PRI, G_IO_FUNC (wayland_dispatch), NULL);

	loop = g_main_loop_new (NULL, FALSE);
	g_main_loop_run (loop);

	return 0;
}
