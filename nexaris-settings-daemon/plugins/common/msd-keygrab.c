/* -*- Mode: C; tab-width: 8; indent-tabs-mode: nil; c-basic-offset: 8 -*-
 *
 * Copyright (C) 2001-2003 Bastien Nocera <hadess@hadess.net>
 * Copyright (C) 2006-2007 William Jon McCann <mccann@jhu.edu>
 * Copyright (C) 2008 Jens Granseuer <jensgr@gmx.net>
 * Copyright (C) 2026 Nexaris Developer Andrew Power
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301, USA.
 *
 */

#include "config.h"

#include <gdk/gdk.h>
#ifdef GDK_WINDOWING_X11
#include <gdk/x11/gdkx.h>
#endif /* GDK_WINDOWING_X11 */
#if defined(GDK_WINDOWING_X11) && defined(HAVE_X11_EXTENSIONS_XKB_H)
#include <X11/XKBlib.h>
#include <X11/extensions/XKB.h>
#include <gdk/gdkkeysyms.h>
#endif

/* Wayland-only build (configure --enable-x11 is off by default):
 * compile out the X11 code paths.  They are all guarded by
 * GDK_WINDOWING_X11 and already unreachable on Wayland displays. */
#ifndef ENABLE_X11
#undef GDK_WINDOWING_X11
#endif

#include "eggaccelerators.h"

#include "msd-keygrab.h"

/* these are the mods whose combinations are ignored by the keygrabbing code */
static GdkModifierType msd_ignored_mods = 0;

/* these are the ones we actually use for global keys, we always only check
 * for these set */
static GdkModifierType msd_used_mods = 0;

static void
setup_modifiers (void)
{
        if (msd_used_mods == 0 || msd_ignored_mods == 0) {
                GdkModifierType dynmods;

                /* default modifiers */
                msd_ignored_mods = \
                        0x2000 /*Xkb modifier*/ | GDK_LOCK_MASK | GDK_HYPER_MASK;
		msd_used_mods = \
                        GDK_SHIFT_MASK | GDK_CONTROL_MASK |\
                        GDK_ALT_MASK | GDK_META_MASK | GDK_SUPER_MASK | GDK_HYPER_MASK;

                /* NumLock can be assigned to varying keys so we need to
                 * resolve and ignore it specially */
                dynmods = 0;
                egg_keymap_resolve_virtual_modifiers (gdk_display_get_default (),
                                                      EGG_VIRTUAL_NUM_LOCK_MASK,
                                                      &dynmods);

                msd_ignored_mods |= dynmods;
                msd_used_mods &= ~dynmods;
	}
}

#ifdef GDK_WINDOWING_X11

static void
grab_key_real_on_display (Display  *dpy,
                          guint     keycode,
                          gboolean  grab,
                          int       mask)
{
#ifdef GDK_WINDOWING_X11
        if (grab) {
                XGrabKey (dpy,
                          keycode,
                          mask,
                          XDefaultRootWindow (dpy),
                          True,
                          GrabModeAsync,
                          GrabModeAsync);
        } else {
                XUngrabKey (dpy,
                            keycode,
                            mask,
                            XDefaultRootWindow (dpy));
        }
#else
        g_warning ("Key grabbing is not supported without X11");
#endif /* GDK_WINDOWING_X11 */
}

/* Grab the key. In order to ignore MSD_IGNORED_MODS we need to grab
 * all combinations of the ignored modifiers and those actually used
 * for the binding (if any).
 *
 * inspired by all_combinations from nexaris-panel/nexaris-panel/global-keys.c
 *
 * This may generate X errors.  The correct way to use this is like:
 *
 *        gdk_error_trap_push ();
 *
 *        grab_key_unsafe (key, grab, screens);
 *
 *        gdk_flush ();
 *        if (gdk_error_trap_pop ())
 *                g_warning ("Grab failed, another application may already have access to key '%u'",
 *                           key->keycode);
 *
 * This is not done in the function itself, to allow doing multiple grab_key
 * operations with one flush only.
 */
#define N_BITS 32
static void
grab_key_unsafe_internal (Key        *key,
                          gboolean    grab,
                          GSList     *screens,
                          Display    *dpy)
{
        int   indexes[N_BITS]; /* indexes of bits we need to flip */
        guint *code;
        int   i;
        int   bit;
        int   bits_set_cnt;
        int   uppervalue;
        guint mask;

        setup_modifiers ();

        mask = msd_ignored_mods & ~key->state & GDK_MODIFIER_MASK;

        bit = 0;
        /* store the indexes of all set bits in mask in the array */
        for (i = 0; mask; ++i, mask >>= 1) {
                if (mask & 0x1) {
                        indexes[bit++] = i;
                }
        }

        bits_set_cnt = bit;

        uppervalue = 1 << bits_set_cnt;
        /* grab all possible modifier combinations for our mask */
        for (i = 0; i < uppervalue; ++i) {
                int     j;
                int     result = 0;

                /* map bits in the counter to those in the mask */
                for (j = 0; j < bits_set_cnt; ++j) {
                        if (i & (1 << j)) {
                                result |= (1 << indexes[j]);
                        }
                }

                /* GTK4 has a single X11 root window per display; the
                 * screens list is kept for API compatibility only. */
                for (code = key->keycodes; *code; ++code) {
                        grab_key_real_on_display (dpy, *code,
                                                  grab,
                                                  result | key->state);
                }
        }
        (void) screens;
}

#endif /* GDK_WINDOWING_X11 */

void
grab_key_unsafe (Key        *key,
                 gboolean    grab,
                 GSList     *screens)
{
#ifdef GDK_WINDOWING_X11
        GdkDisplay *display = gdk_display_get_default ();

        if (!GDK_IS_X11_DISPLAY (display))
                return;

        grab_key_unsafe_internal (key, grab, screens,
                                  GDK_DISPLAY_XDISPLAY (display));
#else
        g_warning ("Key grabbing is not supported without X11");
#endif /* GDK_WINDOWING_X11 */
}

/* Grab on an explicit X connection; used by plugins that read grabbed-key
 * events on a private Display (GTK4 has no Gdk event filters). */
#ifdef GDK_WINDOWING_X11
void
grab_key_unsafe_on_display (Display  *dpy,
                            Key      *key,
                            gboolean  grab)
{
        grab_key_unsafe_internal (key, grab, NULL, dpy);
}
#endif /* GDK_WINDOWING_X11 */

#ifdef GDK_WINDOWING_X11
static gboolean
have_xkb (Display *dpy)
{
	static int have_xkb = -1;

	if (have_xkb == -1) {
#ifdef HAVE_X11_EXTENSIONS_XKB_H
		int opcode, error_base, major, minor, xkb_event_base;

		have_xkb = XkbQueryExtension (dpy,
					      &opcode,
					      &xkb_event_base,
					      &error_base,
					      &major,
					      &minor)
			&& XkbUseExtension (dpy, &major, &minor);
#else
		have_xkb = 0;
#endif
	}

	return have_xkb;
}
#endif /* GDK_WINDOWING_X11 */

gboolean
key_uses_keycode (const Key *key, guint keycode)
{
	if (key->keycodes != NULL) {
		guint *c;

		for (c = key->keycodes; *c; ++c) {
			if (*c == keycode)
				return TRUE;
		}
	}
	return FALSE;
}

#ifdef GDK_WINDOWING_X11
gboolean
match_key (Key *key, XEvent *event)
{
	guint keyval;
	GdkModifierType consumed;
	gint group;

	if (key == NULL)
		return FALSE;

	setup_modifiers ();

	if (have_xkb (event->xkey.display))
		group = XkbGroupForCoreState (event->xkey.state);
	else
		group = (event->xkey.state & GDK_KEY_Mode_switch) ? 1 : 0;

	/* Check if we find a keysym that matches our current state */
	if (gdk_display_translate_key (gdk_display_get_default (), event->xkey.keycode,
					     event->xkey.state, group,
					     &keyval, NULL, NULL, &consumed)) {
		guint lower, upper;

		gdk_keyval_convert_case (keyval, &lower, &upper);

		/* If we are checking against the lower version of the
		 * keysym, we might need the Shift state for matching,
		 * so remove it from the consumed modifiers */
		if (lower == key->keysym)
			consumed &= ~GDK_SHIFT_MASK;

		return ((lower == key->keysym || upper == key->keysym)
			&& (event->xkey.state & ~consumed & msd_used_mods) == key->state);
	}

	/* The key we passed doesn't have a keysym, so try with just the keycode */
        return (key->state == (event->xkey.state & msd_used_mods)
                && key_uses_keycode (key, event->xkey.keycode));
}
#endif /* GDK_WINDOWING_X11 */
