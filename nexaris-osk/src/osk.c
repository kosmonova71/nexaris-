/* nexaris-osk - Nexaris on-screen keyboard for Wayfire
 *
 * GTK4 application that injects key events into the Wayfire compositor
 * through the zwp_virtual_keyboard_manager_v1 Wayland protocol, rather
 * than relying on GNOME/MATE keyboard services or uinput/AT-SPI.
 *
 * The window does not accept focus, so injected keys are delivered to the
 * currently focused application. Modifier keys (Shift/Ctrl/Alt/Super/AltGr)
 * latch so combinations such as Ctrl+C work; Shift additionally supports a
 * one-shot mode: a single tap applies Shift to the next key only, a second
 * tap latches it like the other modifiers.
 *
 * The keyboard layout is generated from the compiled XKB keymap, so every
 * layout supported by xkbcommon works without per-layout key tables.
 * Keys are dispatched as raw XKB keycodes; shifted characters are produced
 * by the compositor's own modifier state.
 *
 * Uses gtk4-layer-shell for proper positioning as an overlay keyboard
 * anchored to the bottom of the screen.
 *
 * Keyboard layout follows Wayfire/GSettings (org.nexaris.peripherals-keyboard-xkb.kbd).
 */

#define _GNU_SOURCE
#include <gtk/gtk.h>
#include <glib/gi18n.h>
#include <gdk/wayland/gdkwayland.h>
#include <wayland-client.h>
#include <xkbcommon/xkbcommon.h>
#include <gtk4-layer-shell.h>
#include <gio/gio.h>
#include <sys/mman.h>
#include <unistd.h>
#include <fcntl.h>

#include "zwp-virtual-keyboard-manager-v1-client.h"
#include "zwf-shell-manager-v2-client.h"

#define OSK_APPLICATION_ID "org.nexaris.OSK"
#define NEXARIS_KBD_XKB_SCHEMA "org.nexaris.peripherals-keyboard-xkb.kbd"

#ifndef OSK_DATADIR
#define OSK_DATADIR "/usr/share"
#endif

typedef enum {
	KEY_ACTION_CHAR = 0,
	KEY_ACTION_SHIFT,
	KEY_ACTION_CTRL,
	KEY_ACTION_ALT,
	KEY_ACTION_SUPER,
	KEY_ACTION_ALTGR,
	KEY_ACTION_CAPS,
	KEY_ACTION_HIDE,
	KEY_ACTION_NUMPAD,
	KEY_ACTION_LAST
} KeyAction;

/* Pseudo keycodes marking on-screen-only keys (no XKB key behind them). */
#define OSK_KEYCODE_UI   0xFFFF   /* Hide */
#define OSK_KEYCODE_NUM  0xFFFE   /* NumPad page toggle */

typedef struct {
	GtkApplication *app;
	GtkWindow      *window;
	GtkGrid        *grid;
	GSettings      *xkb_settings;

	/* Wayland */
	struct wl_display                      *display;
	struct wl_registry                     *registry;
	struct wl_seat                         *seat;
	struct zwp_virtual_keyboard_manager_v1 *manager;
	struct zwp_virtual_keyboard_v1         *vkeyboard;
	struct zwf_shell_manager_v2            *wf_shell_manager;
	struct zwf_surface_v2                  *wf_surface;
	gboolean                                vkbd_ready;

	/* XKB keymap used for key labels and uploaded to the compositor. */
	struct xkb_context *xkb_ctx;
	struct xkb_keymap  *keymap;

	/* Latched modifier state.  mod_down_kc records which physical
	 * (virtual) keycode was pressed so the matching release is sent
	 * even if a different Shift/Alt key on the OSK is tapped. */
	gboolean shift_locked;
	gboolean ctrl_locked;
	gboolean alt_locked;
	gboolean super_locked;
	gboolean altgr_locked;
	gboolean caps_locked;
	gboolean shift_pending;      /* one-shot shift awaiting next key */
	gboolean numpad_active;      /* showing the numeric keypad page */
	guint    mod_down_kc[KEY_ACTION_LAST];

	/* Whether the keyboard surface is actually presented (a window can
	 * exist but stay hidden, e.g. --start-hidden --preferences). */
	gboolean shown;

	/* D-Bus status interface (org.nexaris.OSK.Status). */
	gboolean           status_registered;
	GDBusConnection   *status_conn;

	/* OSK-specific layout override (NULL = follow system GSettings). */
	gchar *layout_override;

	/* Set once activate has run; remote command lines are applied
	 * immediately only after the window lifecycle has started. */
	gboolean did_activate;
	gboolean want_prefs;

	/* UI preferences persisted in ~/.config/nexaris-osk/config. */
	gdouble  key_scale;
	gboolean show_shifted;
} OskState;

static OskState osk = { .key_scale = 1.0 };

static void activate_impl (OskState *o);
static void emit_status_changed (OskState *o);
static void rebuild_keyboard (OskState *o);

/* Visibility commands requested on the command line (declared here
 * because the D-Bus SetVisible handler uses them too). */
static gboolean cli_show;
static gboolean cli_hide;
static gboolean cli_toggle;
static gboolean cli_start_hidden;
static gboolean cli_query;

/* -------------------------------------------------------------------------- */
/* Wayland helpers                                                            */
/* -------------------------------------------------------------------------- */

static void
vkbd_send_key (OskState *o, xkb_keycode_t keycode, gboolean pressed)
{
	uint32_t time = (uint32_t) (g_get_monotonic_time () / 1000);
	uint32_t state = pressed ? WL_KEYBOARD_KEY_STATE_PRESSED
				 : WL_KEYBOARD_KEY_STATE_RELEASED;

	if (!o->vkbd_ready || !o->vkeyboard || !o->display)
		return;

	zwp_virtual_keyboard_v1_key (o->vkeyboard, time, keycode, state);
	wl_display_flush (o->display);
}

/* The compositor requires a keymap before it accepts key/modifier
 * events (it rejects them with a NO_KEYMAP protocol error otherwise).
 * Upload the same XKB keymap the OSK uses for labels. */
static void
vkbd_send_keymap (OskState *o)
{
	const gchar *keymap_str;
	gsize       size;
	int         fd;

	if (!o->vkbd_ready || !o->vkeyboard || !o->keymap)
		return;

	keymap_str = xkb_keymap_get_as_string (o->keymap,
					       XKB_KEYMAP_FORMAT_TEXT_V1);
	if (!keymap_str)
		return;
	size = strlen (keymap_str) + 1;

	fd = memfd_create ("nexaris-osk-keymap", MFD_CLOEXEC);
	if (fd < 0) {
		free ((gpointer) keymap_str);
		return;
	}

	gsize off = 0;
	while (off < size) {
		ssize_t written = write (fd, keymap_str + off, size - off);
		if (written <= 0) {
			close (fd);
			free ((gpointer) keymap_str);
			return;
		}
		off += written;
	}
	lseek (fd, 0, SEEK_SET);

	zwp_virtual_keyboard_v1_keymap (o->vkeyboard,
					WL_KEYBOARD_KEYMAP_FORMAT_XKB_V1,
					fd, (uint32_t) size);
	close (fd);
	free ((gpointer) keymap_str);
	wl_display_flush (o->display);
}

/* GSettings stores layouts as "layout[\tvariant]" merged strings and
 * options as "group\toption" (see libnexaris-kbd merge_items).  The
 * schema has no separate "variant" key — reading one aborts inside
 * g_settings_schema_key_init. */
static void
layout_entry_split (const gchar *entry, gchar **layout, gchar **variant)
{
	const gchar *tab = entry ? strchr (entry, '\t') : NULL;

	if (tab) {
		*layout = g_strndup (entry, tab - entry);
		*variant = g_strdup (tab + 1);
	} else {
		*layout = g_strdup (entry ? entry : "");
		*variant = NULL;
	}
}

/* Compile and upload an XKB keymap.  Returns silently with a warning if
 * the keymap cannot be built; callers continue with the previous keymap
 * (or no keymap) rather than aborting the OSK. */
static void
compile_keymap (OskState *o, const gchar *layout, const gchar *variant,
                const gchar *model, const gchar *options)
{
	struct xkb_rule_names names = {
		.rules   = NULL,
		.model   = model,
		.layout  = layout,
		.variant = variant,
		.options = options,
	};

	if (o->keymap)
		xkb_keymap_unref (o->keymap);
	o->keymap = xkb_keymap_new_from_names (o->xkb_ctx, &names,
						XKB_KEYMAP_COMPILE_NO_FLAGS);
	if (!o->keymap) {
		g_warning ("Failed to compile XKB keymap for layout '%s' "
			   "variant '%s'", layout, variant ? variant : "(none)");
		return;
	}

	g_info ("Loaded XKB keymap: layout=%s variant=%s options=%s model=%s",
		layout, variant ? variant : "(none)",
		options ? options : "(none)", model);
	vkbd_send_keymap (o);
}

/* Reload XKB keymap.  The layout/variant come from the OSK-specific
 * override (set in preferences) when present, otherwise from the first
 * entry of the system keyboard GSettings.  Model and options always come
 * from GSettings so hardware options (e.g. ctrl:nocaps) still apply. */
static void
reload_keymap (OskState *o)
{
	GSettings *xkb = o->xkb_settings;
	gchar **layouts  = NULL;
	gchar **options  = NULL;
	gchar  *model    = NULL;
	gchar  *layout   = NULL;
	gchar  *variant  = NULL;
	gchar  *opt      = NULL;
	const gchar *mdl;
	guint   i;

	if (!xkb)
		g_debug ("Keyboard settings schema not available; "
			 "using OSK layout override or 'us'");
	else {
		layouts = g_settings_get_strv (xkb, "layouts");
		options = g_settings_get_strv (xkb, "options");
		model   = g_settings_get_string (xkb, "model");
	}

	if (o->layout_override && o->layout_override[0]) {
		if (g_strcmp0 (o->layout_override, "us-intl") == 0) {
			layout  = g_strdup ("us");
			variant = g_strdup ("intl");
		} else {
			layout = g_strdup (o->layout_override);
		}
	} else if (layouts && layouts[0]) {
		layout_entry_split (layouts[0], &layout, &variant);
	}

	/* xkb_rule_names.options wants comma-separated "group:option"
	 * names; GSettings stores them as "group\toption". */
	if (options) {
		GString *optbuf = g_string_new (NULL);

		for (i = 0; options[i]; i++) {
			gchar *l = NULL, *v = NULL;
			layout_entry_split (options[i], &l, &v);
			if (optbuf->len)
				g_string_append_c (optbuf, ',');
			g_string_append (optbuf, l);
			if (v && v[0]) {
				g_string_append_c (optbuf, ':');
				g_string_append (optbuf, v);
			}
			g_free (l);
			g_free (v);
		}
		if (optbuf->len)
			opt = g_string_free (optbuf, FALSE);
		else
			g_string_free (optbuf, TRUE);
	}

	const gchar *lay = (layout && layout[0]) ? layout : "us";
	const gchar *var = (variant && variant[0]) ? variant : NULL;
	mdl = (model && model[0]) ? model : "pc105";

	compile_keymap (o, lay, var, mdl, opt);

	g_free (layout);
	g_free (variant);
	g_free (opt);
	g_strfreev (layouts);
	g_strfreev (options);
	g_free (model);
}

/* -------------------------------------------------------------------------- */
/* Key dispatch                                                               */
/* -------------------------------------------------------------------------- */

static gboolean *
locked_flag_for (KeyAction act)
{
	switch (act) {
	case KEY_ACTION_SHIFT:  return &osk.shift_locked;
	case KEY_ACTION_CTRL:   return &osk.ctrl_locked;
	case KEY_ACTION_ALT:    return &osk.alt_locked;
	case KEY_ACTION_SUPER:  return &osk.super_locked;
	case KEY_ACTION_ALTGR:  return &osk.altgr_locked;
	default:                return NULL;
	}
}

static gboolean
modifier_is_active (KeyAction act)
{
	gboolean *flag = locked_flag_for (act);
	if (!flag)
		return FALSE;
	if (*flag)
		return TRUE;
	return act == KEY_ACTION_SHIFT && osk.shift_pending;
}

/* Reflect latched/pending modifier state on every on-screen key of that
 * action so both Shift keys (and both Ctrl keys, ...) light up together. */
static void
refresh_modifier_styles (OskState *o)
{
	GtkWidget *child;

	if (!o->grid)
		return;

	for (child = gtk_widget_get_first_child (GTK_WIDGET (o->grid));
	     child != NULL;
	     child = gtk_widget_get_next_sibling (child)) {
		KeyAction act = GPOINTER_TO_INT (
			g_object_get_data (G_OBJECT (child), "act"));
		gboolean on = modifier_is_active (act);

		if (act == KEY_ACTION_CAPS)
			on = o->caps_locked;

		if (on)
			gtk_widget_add_css_class (child, "osk-mod-active");
		else
			gtk_widget_remove_css_class (child, "osk-mod-active");
	}
}

/* Release every held modifier keycode.  Called before rebuilding the
 * keyboard (keycodes may change with the layout) and on shutdown. */
static void
release_all_modifiers (OskState *o)
{
	KeyAction acts[] = { KEY_ACTION_SHIFT, KEY_ACTION_CTRL,
			     KEY_ACTION_ALT, KEY_ACTION_SUPER,
			     KEY_ACTION_ALTGR };
	guint i;

	for (i = 0; i < G_N_ELEMENTS (acts); i++) {
		gboolean *flag = locked_flag_for (acts[i]);
		guint kc = o->mod_down_kc[acts[i]];

		if (*flag || (acts[i] == KEY_ACTION_SHIFT && o->shift_pending)) {
			if (kc)
				vkbd_send_key (o, kc, FALSE);
			o->mod_down_kc[acts[i]] = 0;
		}
		*flag = FALSE;
	}
	osk.shift_pending = FALSE;
	refresh_modifier_styles (o);
}

/* After a character key press, drop a pending one-shot Shift so it only
 * applied to that one key. */
static void
release_pending_shift (OskState *o)
{
	if (!o->shift_pending)
		return;
	if (o->mod_down_kc[KEY_ACTION_SHIFT])
		vkbd_send_key (o, o->mod_down_kc[KEY_ACTION_SHIFT], FALSE);
	o->mod_down_kc[KEY_ACTION_SHIFT] = 0;
	o->shift_pending = FALSE;
	refresh_modifier_styles (o);
}

static void
on_shift_pressed (OskState *o, xkb_keycode_t kc)
{
	if (osk.shift_locked) {
		/* Latched: pressing Shift again releases it. */
		if (o->mod_down_kc[KEY_ACTION_SHIFT])
			vkbd_send_key (o, o->mod_down_kc[KEY_ACTION_SHIFT], FALSE);
		o->mod_down_kc[KEY_ACTION_SHIFT] = 0;
		osk.shift_locked = FALSE;
	} else if (osk.shift_pending) {
		/* Second tap while one-shot is pending: latch instead. */
		osk.shift_pending = FALSE;
		osk.shift_locked = TRUE;
	} else {
		/* First tap: hold Shift for exactly the next key. */
		osk.shift_pending = TRUE;
		o->mod_down_kc[KEY_ACTION_SHIFT] = kc;
		vkbd_send_key (o, kc, TRUE);
	}
	refresh_modifier_styles (o);
}

static void
on_modifier_pressed (OskState *o, KeyAction act, xkb_keycode_t kc)
{
	gboolean *flag = locked_flag_for (act);
	gboolean now = !*flag;

	*flag = now;
	if (now) {
		o->mod_down_kc[act] = kc;
		vkbd_send_key (o, kc, TRUE);
	} else {
		if (o->mod_down_kc[act])
			vkbd_send_key (o, o->mod_down_kc[act], FALSE);
		o->mod_down_kc[act] = 0;
	}
	refresh_modifier_styles (o);
}

/* -------------------------------------------------------------------------- */
/* Key repeat                                                                 */
/* -------------------------------------------------------------------------- */

static gboolean
key_repeat_tick (gpointer data)
{
	GtkWidget *button = data;
	guint kc = GPOINTER_TO_UINT (
		g_object_get_data (G_OBJECT (button), "kc"));

	vkbd_send_key (&osk, kc, TRUE);

	/* Reschedule; the timeout id stored on the button is updated so
	 * release can cancel whichever tick is pending. */
	guint id = g_timeout_add (60, key_repeat_tick, button);
	g_object_set_data (G_OBJECT (button), "rep-id", GUINT_TO_POINTER (id));
	return G_SOURCE_REMOVE;
}

static void
cancel_key_repeat (GtkWidget *button, gpointer user_data)
{
	guint id;

	(void) user_data;

	id = GPOINTER_TO_UINT (
		g_object_get_data (G_OBJECT (button), "rep-id"));

	if (id != 0) {
		g_source_remove (id);
		g_object_set_data (G_OBJECT (button), "rep-id",
				   GUINT_TO_POINTER (0));
	}
}

/* -------------------------------------------------------------------------- */
/* Keyboard geometry                                                          */
/* -------------------------------------------------------------------------- */

/* Physical key positions on a PC105 keyboard, expressed as XKB keycodes
 * (evdev code + 8).  Because keycodes are positional, the same table works
 * for every XKB layout: the character shown for each position is resolved
 * from the compiled keymap, so AZERTY/QWERTZ/etc. appear correctly without
 * per-layout label tables.  { 0, 0 } terminates each row. */
typedef struct {
	xkb_keycode_t keycode;
	guint        col_span;
} KeyPos;

/* Row 0: Esc, F1-F10, F11, F12, PrtSc, ScrLk, Pause */
static const KeyPos keyboard_row0[] = {
	{ 9, 1 },    /* Escape      */
	{ 67, 1 }, { 68, 1 }, { 69, 1 }, { 70, 1 }, { 71, 1 },
	{ 72, 1 }, { 73, 1 }, { 74, 1 }, { 75, 1 }, { 76, 1 }, /* F1-F10 */
	{ 95, 1 }, { 96, 1 },    /* F11, F12 */
	{ 107, 1 },   /* Print      */
	{ 78, 1 },    /* ScrollLock */
	{ 127, 1 },   /* Pause      */
	{ OSK_KEYCODE_UI, 1 },   /* Hide (UI-only key) */
	{ OSK_KEYCODE_NUM, 1 },  /* NumPad page toggle */
	{ 0, 0 }
};

/* Row 1: ` 1-0 - = Backspace */
static const KeyPos keyboard_row1[] = {
	{ 49, 1 },    /* grave       */
	{ 10, 1 }, { 11, 1 }, { 12, 1 }, { 13, 1 }, { 14, 1 },
	{ 15, 1 }, { 16, 1 }, { 17, 1 }, { 18, 1 }, { 19, 1 }, /* 1-0 */
	{ 20, 1 }, { 21, 1 },    /* - =       */
	{ 22, 2 },    /* Backspace  */
	{ 0, 0 }
};

/* Row 2: Tab q-p [ ] \ End */
static const KeyPos keyboard_row2[] = {
	{ 23, 2 },    /* Tab         */
	{ 24, 1 }, { 25, 1 }, { 26, 1 }, { 27, 1 }, { 28, 1 },
	{ 29, 1 }, { 30, 1 }, { 31, 1 }, { 32, 1 }, { 33, 1 }, /* q-p */
	{ 34, 1 }, { 35, 1 },    /* [ ]       */
	{ 51, 1 },    /* backslash (ANSI; empty on ISO) */
	{ 115, 1 },   /* End         */
	{ 0, 0 }
};

/* Row 3: Caps a-l ; ' Enter Ins Del */
static const KeyPos keyboard_row3[] = {
	{ 66, 2 },    /* Caps        */
	{ 38, 1 }, { 39, 1 }, { 40, 1 }, { 41, 1 }, { 42, 1 },
	{ 43, 1 }, { 44, 1 }, { 45, 1 }, { 46, 1 },    /* a-l */
	{ 47, 1 }, { 48, 1 },    /* ; '       */
	{ 36, 2 },    /* Enter       */
	{ 118, 1 },   /* Insert      */
	{ 119, 1 },   /* Delete      */
	{ 0, 0 }
};

/* Row 4: Shift <> z-/ Shift Up PgUp */
static const KeyPos keyboard_row4[] = {
	{ 50, 2 },    /* LShift      */
	{ 94, 1 },    /* <> (ISO only; empty on ANSI) */
	{ 52, 1 }, { 53, 1 }, { 54, 1 }, { 55, 1 }, { 56, 1 },
	{ 57, 1 }, { 58, 1 },    /* z-x-c-v-b-n-m */
	{ 59, 1 }, { 60, 1 }, { 61, 1 },    /* , . / */
	{ 62, 2 },    /* RShift     */
	{ 111, 1 },   /* Up          */
	{ 112, 1 },   /* Page Up     */
	{ 0, 0 }
};

/* Row 5: Ctrl Win Alt Space Alt Win Ctrl arrows nav Home */
static const KeyPos keyboard_row5[] = {
	{ 37, 1 },    /* LCtrl       */
	{ 133, 1 },   /* LMeta/Win   */
	{ 64, 1 },    /* LAlt        */
	{ 65, 5 },    /* Space       */
	{ 108, 1 },   /* RAlt/AltGr  */
	{ 134, 1 },   /* RMeta/Win   */
	{ 105, 1 },   /* RCtrl       */
	{ 113, 1 },   /* Left        */
	{ 116, 1 },   /* Down        */
	{ 114, 1 },   /* Right       */
	{ 117, 1 },   /* Page Down   */
	{ 110, 1 },   /* Home        */
	{ 0, 0 }
};

/* NumPad page: Num_Lock, page toggle, operators, digits, Enter, decimal.
 * KP keycodes follow the same evdev+8 mapping; with Num_Lock off the
 * compositor turns them into navigation keys, matching a real keypad. */
static const KeyPos keyboard_numpad_row0[] = {
	{ 77, 1 },              /* Num_Lock    */
	{ OSK_KEYCODE_NUM, 1 }, /* back to main ("ABC") */
	{ 106, 1 },             /* KP /        */
	{ 63, 1 },              /* KP *        */
	{ 82, 1 },              /* KP -        */
	{ 0, 0 }
};

static const KeyPos keyboard_numpad_row1[] = {
	{ 79, 1 }, { 80, 1 }, { 81, 1 },   /* KP 7 8 9 */
	{ 86, 2 },                          /* KP +     */
	{ 0, 0 }
};

static const KeyPos keyboard_numpad_row2[] = {
	{ 83, 1 }, { 84, 1 }, { 85, 1 },   /* KP 4 5 6 */
	{ 0, 0 }
};

static const KeyPos keyboard_numpad_row3[] = {
	{ 87, 1 }, { 88, 1 }, { 89, 1 },   /* KP 1 2 3 */
	{ 104, 2 },                         /* KP Enter */
	{ 0, 0 }
};

static const KeyPos keyboard_numpad_row4[] = {
	{ 90, 2 },   /* KP 0       */
	{ 91, 1 },   /* KP .       */
	{ 0, 0 }
};

static const KeyPos *keyboard_rows[] = {
	keyboard_row0, keyboard_row1, keyboard_row2,
	keyboard_row3, keyboard_row4, keyboard_row5
};

static const KeyPos *keyboard_numpad_rows[] = {
	keyboard_numpad_row0, keyboard_numpad_row1, keyboard_numpad_row2,
	keyboard_numpad_row3, keyboard_numpad_row4
};

/* Keys that auto-repeat while held, matching physical keyboard behavior. */
static gboolean
key_is_repeatable (guint keysym)
{
	switch (keysym) {
	case XKB_KEY_BackSpace:
	case XKB_KEY_Delete:
	case XKB_KEY_Return:
	case XKB_KEY_KP_Enter:
	case XKB_KEY_Tab:
	case XKB_KEY_space:
	case XKB_KEY_Up:
	case XKB_KEY_Down:
	case XKB_KEY_Left:
	case XKB_KEY_Right:
	case XKB_KEY_Page_Up:
	case XKB_KEY_Page_Down:
	case XKB_KEY_Home:
	case XKB_KEY_End:
		return TRUE;
	default:
		return FALSE;
	}
}

static KeyAction
keysym_to_action (guint keysym)
{
	switch (keysym) {
	case XKB_KEY_Shift_L:
	case XKB_KEY_Shift_R:
		return KEY_ACTION_SHIFT;
	case XKB_KEY_Control_L:
	case XKB_KEY_Control_R:
		return KEY_ACTION_CTRL;
	case XKB_KEY_Alt_L:
	case XKB_KEY_Alt_R:
		return KEY_ACTION_ALT;
	case XKB_KEY_Super_L:
	case XKB_KEY_Super_R:
		return KEY_ACTION_SUPER;
	case XKB_KEY_ISO_Level3_Shift:
		return KEY_ACTION_ALTGR;
	case XKB_KEY_Caps_Lock:
		return KEY_ACTION_CAPS;
	default:
		return KEY_ACTION_CHAR;
	}
}

/* First usable keysym for a keycode in layout 0: prefer the unshifted
 * level so labels show the character produced without modifiers. */
static guint
keycode_primary_keysym (OskState *o, xkb_keycode_t kc)
{
	int nlevels, lvl;

	if (!o->keymap)
		return XKB_KEY_NoSymbol;

	nlevels = xkb_keymap_num_levels_for_key (o->keymap, kc, 0);
	for (lvl = 0; lvl < nlevels; lvl++) {
		const xkb_keysym_t *syms;
		int n = xkb_keymap_key_get_syms_by_level (
			o->keymap, kc, 0, lvl, &syms);
		if (n > 0 && syms[0] != XKB_KEY_NoSymbol &&
		    syms[0] != XKB_KEY_VoidSymbol)
			return (guint) syms[0];
	}
	return XKB_KEY_NoSymbol;
}

static guint
keycode_keysym_at_level (OskState *o, xkb_keycode_t kc, int level)
{
	const xkb_keysym_t *syms;
	int n;

	if (!o->keymap)
		return XKB_KEY_NoSymbol;

	n = xkb_keymap_key_get_syms_by_level (o->keymap, kc, 0, level, &syms);
	if (n <= 0 || syms[0] == XKB_KEY_NoSymbol ||
	    syms[0] == XKB_KEY_VoidSymbol)
		return XKB_KEY_NoSymbol;
	return (guint) syms[0];
}

/* Human-readable label for a keysym.  Returns an allocated string. */
static gchar *
keysym_label (guint keysym)
{
	char buf[64];

	switch (keysym) {
	case XKB_KEY_Escape:      return g_strdup ("Esc");
	case XKB_KEY_Return:
	case XKB_KEY_KP_Enter:    return g_strdup ("Enter");
	case XKB_KEY_BackSpace:   return g_strdup ("Bksp");
	case XKB_KEY_Tab:         return g_strdup ("Tab");
	case XKB_KEY_Caps_Lock:   return g_strdup ("Caps");
	case XKB_KEY_Shift_L:
	case XKB_KEY_Shift_R:     return g_strdup ("Shift");
	case XKB_KEY_Control_L:
	case XKB_KEY_Control_R:   return g_strdup ("Ctrl");
	case XKB_KEY_Alt_L:
	case XKB_KEY_Alt_R:       return g_strdup ("Alt");
	case XKB_KEY_Super_L:
	case XKB_KEY_Super_R:     return g_strdup ("Win");
	case XKB_KEY_ISO_Level3_Shift: return g_strdup ("AltGr");
	case XKB_KEY_Delete:      return g_strdup ("Del");
	case XKB_KEY_Insert:      return g_strdup ("Ins");
	case XKB_KEY_Home:        return g_strdup ("Home");
	case XKB_KEY_End:         return g_strdup ("End");
	case XKB_KEY_Page_Up:     return g_strdup ("PgUp");
	case XKB_KEY_Page_Down:   return g_strdup ("PgDn");
	case XKB_KEY_Up:          return g_strdup ("Up");
	case XKB_KEY_Down:        return g_strdup ("Down");
	case XKB_KEY_Left:        return g_strdup ("Left");
	case XKB_KEY_Right:       return g_strdup ("Right");
	case XKB_KEY_Print:       return g_strdup ("PrtSc");
	case XKB_KEY_Scroll_Lock: return g_strdup ("ScrLk");
	case XKB_KEY_Pause:       return g_strdup ("Pause");
	case XKB_KEY_Menu:        return g_strdup ("Menu");
	case XKB_KEY_Num_Lock:    return g_strdup ("Num");
	case XKB_KEY_space:       return g_strdup ("Space");
	default:
		break;
	}

	if (keysym >= XKB_KEY_F1 && keysym <= XKB_KEY_F12)
		return g_strdup_printf ("F%d", (int) (keysym - XKB_KEY_F1 + 1));

	/* Character keys: convert the keysym to UTF-8 (handles dead keys and
	 * non-Latin scripts via xkbcommon's keysym tables). */
	if (xkb_keysym_to_utf8 (keysym, buf, sizeof (buf)) > 0) {
		gunichar c = g_utf8_get_char (buf);
		if (g_unichar_isprint (c))
			return g_strdup (buf);
	}

	return g_strdup ("?");
}

/* -------------------------------------------------------------------------- */
/* GTK UI                                                                     */
/* -------------------------------------------------------------------------- */

static void
on_key_gesture_pressed (GtkGestureClick *gesture, int n_press,
			double x, double y, gpointer user_data)
{
	GtkWidget *button = GTK_WIDGET (user_data);
	OskState *o = &osk;
	xkb_keycode_t kc = GPOINTER_TO_UINT (
		g_object_get_data (G_OBJECT (button), "kc"));
	KeyAction act = GPOINTER_TO_INT (
		g_object_get_data (G_OBJECT (button), "act"));
	gboolean rep = GPOINTER_TO_INT (
		g_object_get_data (G_OBJECT (button), "rep"));

	if (act == KEY_ACTION_HIDE) {
		gtk_window_destroy (o->window);
		return;
	}

	if (kc == 0)
		return;

	switch (act) {
	case KEY_ACTION_SHIFT:
		on_shift_pressed (o, kc);
		return;
	case KEY_ACTION_CTRL:
	case KEY_ACTION_ALT:
	case KEY_ACTION_SUPER:
	case KEY_ACTION_ALTGR:
		on_modifier_pressed (o, act, kc);
		return;
	case KEY_ACTION_CAPS:
		osk.caps_locked = !osk.caps_locked;
		refresh_modifier_styles (o);
		/* Tap the real Caps Lock so the compositor state stays in
		 * sync with the physical LED/state. */
		vkbd_send_key (o, kc, TRUE);
		vkbd_send_key (o, kc, FALSE);
		return;
	case KEY_ACTION_NUMPAD:
		o->numpad_active = !o->numpad_active;
		rebuild_keyboard (o);
		return;
	default:
		break;
	}

	if (rep) {
		vkbd_send_key (o, kc, TRUE);
		/* First repeat fires after a delay, then every 60 ms. */
		guint id = g_timeout_add (400, key_repeat_tick, button);
		g_object_set_data (G_OBJECT (button), "rep-id",
				   GUINT_TO_POINTER (id));
	} else {
		vkbd_send_key (o, kc, TRUE);
		vkbd_send_key (o, kc, FALSE);
	}

	release_pending_shift (o);
}

static void
on_key_gesture_released (GtkGestureClick *gesture, int n_press,
			 double x, double y, gpointer user_data)
{
	GtkWidget *button = GTK_WIDGET (user_data);
	gboolean rep = GPOINTER_TO_INT (
		g_object_get_data (G_OBJECT (button), "rep"));

	if (!rep)
		return;

	cancel_key_repeat (button, NULL);

	guint kc = GPOINTER_TO_UINT (
		g_object_get_data (G_OBJECT (button), "kc"));
	if (kc != 0)
		vkbd_send_key (&osk, kc, FALSE);
}

/* Shared button setup: CSS size/class for the current key scale, the
 * keycode/action/repeat data the gesture handlers read, and the click
 * gesture itself. */
static void
setup_key_button (GtkWidget *button, xkb_keycode_t kc, KeyAction act,
		  gboolean rep)
{
	GtkGesture *gesture;

	gtk_widget_add_css_class (button, "osk-key");
	if (osk.key_scale < 0.95)
		gtk_widget_add_css_class (button, "osk-key-small");
	else if (osk.key_scale > 1.1)
		gtk_widget_add_css_class (button, "osk-key-large");

	g_object_set_data (G_OBJECT (button), "kc",
			   GUINT_TO_POINTER (kc));
	g_object_set_data (G_OBJECT (button), "act",
			   GINT_TO_POINTER (act));
	g_object_set_data (G_OBJECT (button), "rep",
			   GINT_TO_POINTER (rep));

	gesture = gtk_gesture_click_new ();
	gtk_widget_add_controller (button, GTK_EVENT_CONTROLLER (gesture));
	g_signal_connect (gesture, "pressed",
		G_CALLBACK (on_key_gesture_pressed), button);
	g_signal_connect (gesture, "released",
		G_CALLBACK (on_key_gesture_released), button);
	g_signal_connect (button, "destroy",
		G_CALLBACK (cancel_key_repeat), button);
}

static GtkWidget *
create_key_button (OskState *o, xkb_keycode_t kc, guint keysym,
		   guint col_span)
{
	KeyAction act = keysym_to_action (keysym);
	GtkWidget *button = gtk_button_new ();
	gchar *label = keysym_label (keysym);
	gboolean plain = TRUE;

	gtk_widget_set_size_request (button,
		(gint) (44 * col_span * o->key_scale) + 4,
		(gint) (44 * o->key_scale));

	/* Optional shifted-character hint: when the "show shifted" pref is
	 * on and this key produces a different printable character on the
	 * shifted level, show it small after the base label ("a A", "1 !"). */
	if (o->show_shifted && g_utf8_strlen (label, -1) == 1) {
		guint ks0 = keycode_keysym_at_level (o, kc, 0);
		guint ks1 = keycode_keysym_at_level (o, kc, 1);

		if (ks0 == keysym && ks1 != XKB_KEY_NoSymbol &&
		    ks1 != keysym) {
			gchar *l1 = keysym_label (ks1);
			if (g_utf8_strlen (l1, -1) == 1 &&
			    g_unichar_isprint (g_utf8_get_char (l1))) {
				gchar *esc0 = g_markup_escape_text (label, -1);
				gchar *esc1 = g_markup_escape_text (l1, -1);
				gchar *markup = g_strdup_printf (
					"%s<span size='x-small'> %s</span>",
					esc0, esc1);
				GtkWidget *lbl = gtk_label_new (NULL);

				gtk_label_set_markup (GTK_LABEL (lbl), markup);
				gtk_button_set_child (GTK_BUTTON (button), lbl);
				plain = FALSE;
				g_free (markup);
				g_free (esc0);
				g_free (esc1);
			}
			g_free (l1);
		}
	}

	if (plain)
		gtk_button_set_label (GTK_BUTTON (button), label);
	g_free (label);

	setup_key_button (button, kc, act, key_is_repeatable (keysym));
	return button;
}

/* A button with no backing XKB key (currently only the Hide key). */
static GtkWidget *
create_action_button (const gchar *label, KeyAction act, guint col_span)
{
	GtkWidget *button = gtk_button_new_with_label (label);

	gtk_widget_set_size_request (button,
		(gint) (44 * col_span * osk.key_scale) + 4,
		(gint) (44 * osk.key_scale));
	setup_key_button (button, 0, act, FALSE);
	return button;
}

static void
build_keyboard (OskState *o)
{
	guint row, i, nrows;
	const KeyPos **rows;

	if (o->numpad_active) {
		rows  = (const KeyPos **) keyboard_numpad_rows;
		nrows = G_N_ELEMENTS (keyboard_numpad_rows);
	} else {
		rows  = (const KeyPos **) keyboard_rows;
		nrows = G_N_ELEMENTS (keyboard_rows);
	}

	o->grid = GTK_GRID (gtk_grid_new ());
	gtk_widget_set_halign (GTK_WIDGET (o->grid), GTK_ALIGN_CENTER);
	gtk_widget_set_valign (GTK_WIDGET (o->grid), GTK_ALIGN_CENTER);
	gtk_grid_set_column_spacing (o->grid, 2);
	gtk_grid_set_row_spacing (o->grid, 2);

	if (!o->keymap) {
		g_warning ("No XKB keymap; cannot build keyboard");
		return;
	}

	for (row = 0; row < nrows; row++) {
		const KeyPos *pos = rows[row];
		guint col = 0;

		for (i = 0; pos[i].keycode != 0; i++) {
			GtkWidget *button = NULL;

			if (pos[i].keycode == OSK_KEYCODE_UI) {
				button = create_action_button ("Hide",
					KEY_ACTION_HIDE, pos[i].col_span);
			} else if (pos[i].keycode == OSK_KEYCODE_NUM) {
				button = create_action_button (
					o->numpad_active ? "ABC" : "Num",
					KEY_ACTION_NUMPAD, pos[i].col_span);
			} else {
				guint keysym = keycode_primary_keysym (
					o, pos[i].keycode);

				/* Keycodes with no keysym in this layout (e.g.
				 * the ISO <> key on ANSI, or the ANSI
				 * backslash on ISO) leave an empty grid
				 * cell. */
				if (keysym != XKB_KEY_NoSymbol)
					button = create_key_button (o,
						pos[i].keycode, keysym,
						pos[i].col_span);
			}

			if (button)
				gtk_grid_attach (o->grid, button, col, row,
						 pos[i].col_span, 1);
			col += pos[i].col_span;
		}
	}
}

/* Rebuild the keyboard from the current keymap.  Safe to call whenever
 * the layout changes; held modifiers are released first. */
static void
rebuild_keyboard (OskState *o)
{
	release_all_modifiers (o);

	if (o->grid) {
		gtk_window_set_child (o->window, NULL);
		o->grid = NULL;
	}

	if (!o->window)
		return;

	build_keyboard (o);
	gtk_window_set_child (o->window, GTK_WIDGET (o->grid));
	refresh_modifier_styles (o);
}

/* -------------------------------------------------------------------------- */
/* Wayland globals binding                                                    */
/* -------------------------------------------------------------------------- */

static void
registry_global (void *data, struct wl_registry *registry,
	              uint32_t name, const char *interface, uint32_t version)
{
	OskState *o = data;

	if (g_strcmp0 (interface, "wl_seat") == 0) {
		o->seat = wl_registry_bind (registry, name,
			&wl_seat_interface, MIN (version, 1u));
	} else if (g_strcmp0 (interface,
		"zwp_virtual_keyboard_manager_v1") == 0) {
		o->manager = wl_registry_bind (registry, name,
			&zwp_virtual_keyboard_manager_v1_interface,
			MIN (version, 1u));
	} else if (g_strcmp0 (interface, "zwf_shell_manager_v2") == 0) {
		o->wf_shell_manager = wl_registry_bind (registry, name,
			&zwf_shell_manager_v2_interface,
			MIN (version, 1u));
	}
}

static void
registry_remove (void *data, struct wl_registry *registry, uint32_t name)
{
	/* nothing */
}

static const struct wl_registry_listener registry_listener = {
	.global = registry_global,
	.global_remove = registry_remove,
};

/* g_settings_new() aborts the process when the schema is missing, so
 * check the schema source first (e.g. running from a build tree or a
 * minimal install that lacks the keyboard schema). */
static GSettings *
open_xkb_settings (void)
{
	GSettingsSchemaSource *source = g_settings_schema_source_get_default ();
	if (!source ||
	    !g_settings_schema_source_lookup (source, NEXARIS_KBD_XKB_SCHEMA, FALSE))
		return NULL;
	return g_settings_new (NEXARIS_KBD_XKB_SCHEMA);
}

static void on_xkb_settings_changed (GSettings *settings, gchar *key,
				     OskState *o);

static gboolean
wayland_connect (OskState *o)
{
	o->display = wl_display_connect (NULL);
	if (!o->display) {
		g_warning ("Failed to connect to Wayland display");
		return FALSE;
	}

	o->registry = wl_display_get_registry (o->display);
	wl_registry_add_listener (o->registry, &registry_listener, o);

	/* Round-trip so globals are bound. */
	if (wl_display_dispatch (o->display) < 0 ||
	    wl_display_roundtrip (o->display) < 0) {
		g_warning ("Wayland round-trip failed");
		return FALSE;
	}

	if (!o->seat || !o->manager) {
		g_warning ("Wayland compositor lacks wl_seat or "
			   "zwp_virtual_keyboard_manager_v1");
		return FALSE;
	}

	o->vkeyboard = zwp_virtual_keyboard_manager_v1_create_virtual_keyboard (
		o->manager, o->seat);
	o->vkbd_ready = o->vkeyboard != NULL;

	/* Load XKB settings from GSettings */
	o->xkb_settings = open_xkb_settings ();
	if (o->xkb_settings) {
		reload_keymap (o);
		g_signal_connect (o->xkb_settings, "changed",
			G_CALLBACK (on_xkb_settings_changed), o);
	} else {
		/* reload_keymap() compiles and uploads the default keymap. */
		reload_keymap (o);
	}

	wl_display_flush (o->display);
	g_info ("Virtual keyboard %s", o->vkbd_ready ? "ready" : "unavailable");
	if (o->wf_shell_manager)
		g_info ("Wayfire shell manager available");
	return TRUE;
}

/* A keyboard settings change recompiles the keymap AND rebuilds the
 * on-screen keys: labels are derived from the keymap, so they must be
 * regenerated for the new layout. */
static void
on_xkb_settings_changed (GSettings *settings, gchar *key, OskState *o)
{
	g_debug ("XKB settings changed: %s", key);
	if (g_strcmp0 (key, "layouts") != 0 &&
	    g_strcmp0 (key, "variants") != 0 &&
	    g_strcmp0 (key, "options") != 0 &&
	    g_strcmp0 (key, "model") != 0)
		return;
	reload_keymap (o);
	rebuild_keyboard (o);
}

/* -------------------------------------------------------------------------- */
/* CSS                                                                        */
/* -------------------------------------------------------------------------- */

static void
load_css_directory (GtkCssProvider *provider, const gchar *directory)
{
	GDir *dir = g_dir_open (directory, 0, NULL);
	if (dir == NULL)
		return;

	const gchar *name;
	while ((name = g_dir_read_name (dir)) != NULL) {
		if (!g_str_has_suffix (name, ".css"))
			continue;

		gchar *path = g_build_filename (directory, name, NULL);
		gchar *contents = NULL;
		gsize length = 0;

		if (g_file_get_contents (path, &contents, &length, NULL)) {
			gtk_css_provider_load_from_string (provider, contents);
			g_free (contents);
		} else {
			g_warning ("Failed to load OSK CSS %s", path);
		}
		g_free (path);
	}
	g_dir_close (dir);
}

static void
apply_css (void)
{
	GtkCssProvider *provider = gtk_css_provider_new ();
	gtk_css_provider_load_from_string (provider,
		"window {"
		"  background-color: #1a1a1a;"
		"  border: 1px solid #3a3a3a;"
		"  padding: 6px;"
		"}"
		".osk-key {"
		"  background-color: #2d2d2d;"
		"  border: 1px solid #555555;"
		"  border-radius: 4px;"
		"  font-size: 14px;"
		"  color: #eeeeee;"
		"  margin: 2px;"
		"}"
		".osk-key-small { font-size: 12px; }"
		".osk-key-large { font-size: 17px; }"
		".osk-key:active { background-color: #0078d7; color: white; }"
		".osk-mod-active { background-color: #ff9800; color: white; }"
		".osk-key:hover { border-color: #ffffff; }");

	const gchar *theme = g_getenv ("GTK_THEME");
	if (theme != NULL && *theme != '\0') {
		gchar *theme_dir = g_build_filename (OSK_DATADIR, "themes", theme,
			"libadapta-1.5", "nexaris-osk", NULL);
		load_css_directory (provider, theme_dir);
		g_free (theme_dir);
	}

	{
		gchar *osk_css_dir = g_build_filename (OSK_DATADIR,
			"libadapta-1.5", "nexaris-osk", NULL);
		load_css_directory (provider, osk_css_dir);
		g_free (osk_css_dir);
	}

	gtk_style_context_add_provider_for_display (
		gdk_display_get_default (), GTK_STYLE_PROVIDER (provider),
		GTK_STYLE_PROVIDER_PRIORITY_USER);
	g_object_unref (provider);
}

/* -------------------------------------------------------------------------- */
/* Layout preferences                                                         */
/* -------------------------------------------------------------------------- */

static const gchar *
osk_layout_id (OskState *o)
{
	gchar **layouts;
	gchar *layout = NULL, *variant = NULL;
	const gchar *id;

	if (o->layout_override && o->layout_override[0])
		return o->layout_override;

	if (!o->xkb_settings)
		return "us";

	layouts = g_settings_get_strv (o->xkb_settings, "layouts");
	if (layouts && layouts[0])
		layout_entry_split (layouts[0], &layout, &variant);
	else
		layout = g_strdup ("us");

	if (g_str_has_prefix (layout, "fr"))
		id = "fr";
	else if (g_str_has_prefix (layout, "de"))
		id = "de";
	else if (g_str_has_prefix (layout, "es"))
		id = "es";
	else if (g_str_has_prefix (layout, "ru"))
		id = "ru";
	else if (g_strcmp0 (layout, "us") == 0 && g_strcmp0 (variant, "intl") == 0)
		id = "us-intl";
	else
		id = "us";

	g_free (layout);
	g_free (variant);
	g_strfreev (layouts);
	return id;
}

/* -------------------------------------------------------------------------- */
/* Preferences dialog                                                           */
/* -------------------------------------------------------------------------- */

/* UI preferences live in a plain keyfile; there is no GSettings schema for
 * the OSK itself and creating one just for two keys is overkill. */
static gchar *
osk_config_path (void)
{
	return g_build_filename (g_get_user_config_dir (),
				"nexaris-osk", "config", NULL);
}

static void
osk_load_config (void)
{
	g_autofree gchar *path = osk_config_path ();
	GKeyFile *kf = g_key_file_new ();

	if (g_key_file_load_from_file (kf, path, G_KEY_FILE_NONE, NULL)) {
		gdouble scale = g_key_file_get_double (kf, "ui", "key-scale",
						       NULL);
		if (scale >= 0.6 && scale <= 1.6)
			osk.key_scale = scale;
		osk.show_shifted = g_key_file_get_boolean (kf, "ui",
							   "show-shifted", NULL);

		g_free (osk.layout_override);
		osk.layout_override = g_key_file_get_string (kf, "ui", "layout",
							     NULL);
		/* Empty string means "follow the system layout". */
		if (osk.layout_override && !osk.layout_override[0]) {
			g_free (osk.layout_override);
			osk.layout_override = NULL;
		}
	}
	g_key_file_free (kf);
}

static void
osk_save_config (void)
{
	g_autofree gchar *path = osk_config_path ();
	g_autofree gchar *dir = g_path_get_dirname (path);
	GKeyFile *kf = g_key_file_new ();
	GError *error = NULL;

	g_key_file_set_double (kf, "ui", "key-scale", osk.key_scale);
	g_key_file_set_boolean (kf, "ui", "show-shifted", osk.show_shifted);
	if (osk.layout_override)
		g_key_file_set_string (kf, "ui", "layout",
				       osk.layout_override);
	else
		g_key_file_remove_key (kf, "ui", "layout", NULL);

	g_mkdir_with_parents (dir, 0700);
	if (!g_key_file_save_to_file (kf, path, &error)) {
		g_warning ("Failed to save OSK config: %s", error->message);
		g_clear_error (&error);
	}
	g_key_file_free (kf);
}

static GtkWidget *preferences_dialog = NULL;
static GtkWidget *preferences_combo = NULL;
static GtkWidget *preferences_size_combo = NULL;
static GtkWidget *preferences_shifted_check = NULL;

typedef struct {
	const gchar *label;
	const gchar *id;
} LayoutChoice;

static const LayoutChoice layout_choices[] = {
	{ "System default", "system" },
	{ "Default (US)", "us" },
	{ "US International", "us-intl" },
	{ "French", "fr" },
	{ "German", "de" },
	{ "Spanish", "es" },
	{ "Russian", "ru" },
};

typedef struct {
	const gchar *label;
	gdouble      scale;
} SizeChoice;

static const SizeChoice size_choices[] = {
	{ "Compact", 0.8 },
	{ "Normal",  1.0 },
	{ "Large",   1.3 },
};

static gboolean
on_preferences_close_request (GtkWindow *window, gpointer data)
{
	preferences_dialog = NULL;
	return TRUE;
}

static const gchar *
layout_id_from_label (const gchar *label)
{
	for (guint i = 0; i < G_N_ELEMENTS (layout_choices); i++)
		if (g_strcmp0 (layout_choices[i].label, label) == 0)
			return layout_choices[i].id;
	return "us";
}

static gdouble
selected_key_scale (void)
{
	GtkStringObject *sel = gtk_drop_down_get_selected_item (
		GTK_DROP_DOWN (preferences_size_combo));
	const gchar *label = sel ? gtk_string_object_get_string (sel) : NULL;

	for (guint i = 0; i < G_N_ELEMENTS (size_choices); i++)
		if (g_strcmp0 (size_choices[i].label, label ? label : "Normal") == 0)
			return size_choices[i].scale;
	return 1.0;
}

static void
apply_layout_from_dialog (OskState *o)
{
	GtkStringObject *selected = gtk_drop_down_get_selected_item (
		GTK_DROP_DOWN (preferences_combo));
	const gchar *label = selected
		? gtk_string_object_get_string (selected)
		: "Default (US)";
	const gchar *id = layout_id_from_label (label);

	/* The OSK layout is an OSK-local override persisted in the config
	 * keyfile; it must NOT write the system keyboard GSettings, which
	 * would change the layout for the whole desktop.  "system" clears
	 * the override so the OSK follows the system layout again. */
	g_free (o->layout_override);
	o->layout_override = g_strcmp0 (id, "system") == 0
		? NULL : g_strdup (id);

	/* UI prefs are independent of the XKB schema; read and persist them
	 * before tearing down the dialog. */
	o->key_scale = selected_key_scale ();
	o->show_shifted = gtk_check_button_get_active (
		GTK_CHECK_BUTTON (preferences_shifted_check));
	osk_save_config ();

	gtk_window_destroy (GTK_WINDOW (preferences_dialog));
	preferences_dialog = NULL;

	/* reload_keymap() resolves the override (or falls back to the
	 * system layout) and rebuild_keyboard() regenerates the labels. */
	reload_keymap (o);
	rebuild_keyboard (o);
}

static void
on_apply_clicked (gpointer data)
{
	apply_layout_from_dialog (data);
}

static void
on_close_clicked (gpointer data)
{
	gtk_window_destroy (GTK_WINDOW (data));
	preferences_dialog = NULL;
}

static void
on_osk_window_destroy (GtkWidget *widget, gpointer data)
{
	OskState *o = data;

	release_all_modifiers (o);
	preferences_dialog = NULL;
	o->window = NULL;
	o->grid = NULL;
	o->shown = FALSE;
	emit_status_changed (o);
}

static void
show_preferences_dialog (OskState *o)
{
	if (preferences_dialog != NULL) {
		gtk_window_destroy (GTK_WINDOW (preferences_dialog));
		preferences_dialog = NULL;
	}

	GtkWidget *dialog = gtk_window_new ();
	preferences_dialog = dialog;
	gtk_window_set_title (GTK_WINDOW (dialog),
		"Nexaris On-Screen Keyboard Preferences");
	gtk_window_set_default_size (GTK_WINDOW (dialog), 340, 260);

	/* The OSK window is an undecorated layer-shell surface that cannot
	 * take keyboard focus, so parenting a modal/transient dialog to it
	 * does not work under Wayfire.  Present the preferences as a
	 * regular top-level window instead. */
	if (o->window != NULL)
		gtk_window_set_destroy_with_parent (GTK_WINDOW (dialog), TRUE);

	g_signal_connect (dialog, "close-request",
		G_CALLBACK (on_preferences_close_request), NULL);

	GtkWidget *box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 8);
	gtk_window_set_child (GTK_WINDOW (dialog), box);
	gtk_widget_set_margin_top (box, 12);
	gtk_widget_set_margin_bottom (box, 12);
	gtk_widget_set_margin_start (box, 12);
	gtk_widget_set_margin_end (box, 12);

	GtkWidget *layout_label = gtk_label_new_with_mnemonic (_("Keyboard _Layout:"));
	gtk_label_set_xalign (GTK_LABEL (layout_label), 0.0);
	gtk_box_append (GTK_BOX (box), layout_label);

	GtkStringList *strings = gtk_string_list_new (NULL);
	for (guint i = 0; i < G_N_ELEMENTS (layout_choices); i++)
		gtk_string_list_append (strings, layout_choices[i].label);

	preferences_combo = gtk_drop_down_new ((GListModel *) strings, NULL);
	gtk_label_set_mnemonic_widget (GTK_LABEL (layout_label), preferences_combo);
	gtk_box_append (GTK_BOX (box), preferences_combo);
	g_object_unref (strings);

	const gchar *current_id = osk_layout_id (o);
	for (guint i = 0; i < G_N_ELEMENTS (layout_choices); i++) {
		if (g_strcmp0 (layout_choices[i].id, current_id) == 0) {
			gtk_drop_down_set_selected (GTK_DROP_DOWN (preferences_combo), i);
			break;
		}
	}

	GtkWidget *size_label = gtk_label_new_with_mnemonic (_("Key _Size:"));
	gtk_label_set_xalign (GTK_LABEL (size_label), 0.0);
	gtk_box_append (GTK_BOX (box), size_label);

	GtkStringList *size_strings = gtk_string_list_new (NULL);
	for (guint i = 0; i < G_N_ELEMENTS (size_choices); i++)
		gtk_string_list_append (size_strings, size_choices[i].label);

	preferences_size_combo = gtk_drop_down_new (
		(GListModel *) size_strings, NULL);
	gtk_label_set_mnemonic_widget (GTK_LABEL (size_label),
				       preferences_size_combo);
	gtk_box_append (GTK_BOX (box), preferences_size_combo);
	g_object_unref (size_strings);

	for (guint i = 0; i < G_N_ELEMENTS (size_choices); i++) {
		if (g_strcmp0 (size_choices[i].label,
			       osk.key_scale < 0.9 ? "Compact" :
			       osk.key_scale > 1.1 ? "Large" : "Normal") == 0) {
			gtk_drop_down_set_selected (
				GTK_DROP_DOWN (preferences_size_combo), i);
			break;
		}
	}

	preferences_shifted_check = gtk_check_button_new_with_mnemonic (
		_("Show shifted _characters on keys"));
	gtk_toggle_button_set_active (
		GTK_TOGGLE_BUTTON (preferences_shifted_check),
		osk.show_shifted);
	gtk_box_append (GTK_BOX (box), preferences_shifted_check);

	GtkWidget *button_box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
	gtk_widget_set_halign (button_box, GTK_ALIGN_END);
	gtk_box_append (GTK_BOX (box), button_box);

	GtkWidget *close_button = gtk_button_new_with_label ("_Close");
	g_signal_connect (close_button, "clicked",
		G_CALLBACK (on_close_clicked), dialog);
	gtk_box_append (GTK_BOX (button_box), close_button);

	GtkWidget *apply_button = gtk_button_new_with_label ("_Apply");
	g_signal_connect (apply_button, "clicked",
		G_CALLBACK (on_apply_clicked), o);
	gtk_box_append (GTK_BOX (button_box), apply_button);

	gtk_widget_set_visible (dialog, TRUE);
}

/* -------------------------------------------------------------------------- */
/* D-Bus status interface (org.nexaris.OSK.Status)                            */
/* -------------------------------------------------------------------------- */

/* Registered on the GtkApplication's own bus connection at a sub-path of
 * the application object path, so the panel applet can query and control
 * visibility without spawning a process. */
#define OSK_STATUS_PATH  "/org/nexaris/OSK/Status"
#define OSK_STATUS_IFACE "org.nexaris.OSK.Status"

static const gchar osk_status_introspection[] =
	"<node>"
	"  <interface name='" OSK_STATUS_IFACE "'>"
	"    <method name='IsVisible'>"
	"      <arg name='visible' direction='out' type='b'/>"
	"    </method>"
	"    <method name='SetVisible'>"
	"      <arg name='visible' direction='in' type='b'/>"
	"    </method>"
	"    <property name='Visible' type='b' access='read'/>"
	"  </interface>"
	"</node>";

static gboolean
osk_is_visible (OskState *o)
{
	return o->shown;
}

static void
osk_status_method_call (GDBusConnection *conn, const gchar *sender,
			const gchar *path, const gchar *iface,
			const gchar *method, GVariant *params,
			GDBusMethodInvocation *invocation, gpointer user_data)
{
	OskState *o = user_data;

	if (g_strcmp0 (method, "IsVisible") == 0) {
		g_dbus_method_invocation_return_value (invocation,
			g_variant_new ("(b)", osk_is_visible (o)));
	} else if (g_strcmp0 (method, "SetVisible") == 0) {
		gboolean vis = FALSE;

		g_variant_get (params, "(b)", &vis);
		if (vis && !osk_is_visible (o)) {
			cli_show = TRUE;
			activate_impl (o);
		} else if (!vis && osk_is_visible (o)) {
			cli_hide = TRUE;
			activate_impl (o);
		}
		g_dbus_method_invocation_return_value (invocation, NULL);
	} else {
		g_dbus_method_invocation_return_error (invocation,
			G_DBUS_ERROR, G_DBUS_ERROR_UNKNOWN_METHOD,
			"Unknown method %s", method);
	}
}

static GVariant *
osk_status_get_property (GDBusConnection *conn, const gchar *sender,
			 const gchar *path, const gchar *iface,
			 const gchar *property, GError **error, gpointer user_data)
{
	OskState *o = user_data;

	if (g_strcmp0 (property, "Visible") == 0)
		return g_variant_new_boolean (osk_is_visible (o));

	g_set_error (error, G_DBUS_ERROR, G_DBUS_ERROR_INVALID_ARGS,
		     "Unknown property %s", property);
	return NULL;
}

static gboolean
osk_status_set_property (GDBusConnection *conn, const gchar *sender,
			 const gchar *path, const gchar *iface,
			 const gchar *property, GVariant *value,
			 GError **error, gpointer user_data)
{
	/* Visible is read-only; control goes through SetVisible. */
	g_set_error (error, G_DBUS_ERROR, G_DBUS_ERROR_PROPERTY_READ_ONLY,
		     "Property %s is read-only", property);
	return FALSE;
}

static void
ensure_status_dbus (OskState *o)
{
	GDBusConnection *conn;
	GDBusNodeInfo *info;
	GDBusInterfaceVTable vtable;
	GError *error = NULL;
	gint id;

	if (o->status_registered)
		return;

	conn = g_application_get_dbus_connection (G_APPLICATION (o->app));
	if (conn == NULL) {
		g_debug ("No session bus; OSK status interface unavailable");
		return;
	}

	info = g_dbus_node_info_new_for_xml (osk_status_introspection, &error);
	if (info == NULL) {
		g_warning ("Invalid OSK status introspection: %s",
			   error->message);
		g_clear_error (&error);
		return;
	}

	memset (&vtable, 0, sizeof (vtable));
	vtable.method_call = osk_status_method_call;
	vtable.get_property = osk_status_get_property;
	vtable.set_property = osk_status_set_property;

	id = g_dbus_connection_register_object (conn, OSK_STATUS_PATH, info->interfaces[0],
						 &vtable, o, NULL, &error);
	g_dbus_node_info_unref (info);

	if (id <= 0) {
		g_warning ("Failed to register OSK status object: %s",
			   error->message);
		g_clear_error (&error);
		return;
	}

	o->status_conn = g_object_ref (conn);
	o->status_registered = TRUE;
	g_info ("OSK status interface registered at %s", OSK_STATUS_PATH);
}

/* Emit org.freedesktop.DBus.Properties.PropertiesChanged for the
 * Visible property so subscribers (the panel applet) update instantly. */
static void
emit_status_changed (OskState *o)
{
	GVariantBuilder dict, params;
	GVariant *changed;

	if (!o->status_conn)
		return;

	g_variant_builder_init (&dict, G_VARIANT_TYPE ("a{sv}"));
	g_variant_builder_add (&dict, "{sv}", "Visible",
			       g_variant_new_boolean (osk_is_visible (o)));
	changed = g_variant_builder_end (&dict);

	g_variant_builder_init (&params, G_VARIANT_TYPE ("(sa{sv}as)"));
	g_variant_builder_add (&params, "s", OSK_STATUS_IFACE);
	g_variant_builder_add (&params, "a{sv}", changed);
	g_variant_builder_add (&params, "as", NULL);

	g_dbus_connection_emit_signal (o->status_conn, NULL, OSK_STATUS_PATH,
		"org.freedesktop.DBus.Properties", "PropertiesChanged",
		g_variant_builder_end (&params), NULL);
	g_variant_unref (changed);
}

/* -------------------------------------------------------------------------- */
/* Application lifecycle                                                      */
/* -------------------------------------------------------------------------- */

/* Visibility commands requested on the command line.  Because the OSK is a
 * unique GtkApplication, a second invocation (e.g. the panel applet's
 * "nexaris-osk --toggle") is forwarded to the primary instance through the
 * command-line signal; the flags below are shared between the option
 * parser, that signal, and activate.  (Declared near the top of the
 * file; see above.) */
typedef enum {
	VIS_NONE,
	VIS_SHOW,
	VIS_HIDE,
	VIS_START_HIDDEN,
} VisCmd;

static void activate_impl (OskState *o);

/* Consume pending command-line flags and resolve them against the current
 * window state.  TOGGLE is resolved here because it depends on whether a
 * window exists right now. */
static VisCmd
take_visibility_command (OskState *o)
{
	VisCmd cmd = VIS_NONE;

	if (cli_start_hidden)
		cmd = VIS_START_HIDDEN;
	else if (cli_hide)
		cmd = VIS_HIDE;
	else if (cli_toggle)
		cmd = o->window ? VIS_HIDE : VIS_SHOW;
	else if (cli_show)
		cmd = VIS_SHOW;

	cli_start_hidden = cli_hide = cli_toggle = cli_show = FALSE;

	/* Hiding before the window exists is the same as starting hidden:
	 * the app stays running but creates no surface. */
	if (cmd == VIS_HIDE && o->window == NULL)
		cmd = VIS_START_HIDDEN;

	return cmd;
}

static gboolean show_preferences = FALSE;

static GOptionEntry preference_option_entries[] = {
	{ "preferences", 0, 0, G_OPTION_ARG_NONE, &show_preferences,
	  "Show keyboard layout preferences", NULL },
	{ "toggle", 0, 0, G_OPTION_ARG_NONE, &cli_toggle,
	  "Show the keyboard if hidden, hide it if shown", NULL },
	{ "show", 0, 0, G_OPTION_ARG_NONE, &cli_show,
	  "Show the on-screen keyboard", NULL },
	{ "hide", 0, 0, G_OPTION_ARG_NONE, &cli_hide,
	  "Hide the on-screen keyboard", NULL },
	{ "start-hidden", 0, 0, G_OPTION_ARG_NONE, &cli_start_hidden,
	  "Start without showing the keyboard window", NULL },
	{ "query-visible", 0, 0, G_OPTION_ARG_NONE, &cli_query,
	  "Print 1 if the keyboard is shown, 0 otherwise, and exit", NULL },
	{ NULL, 0, 0, 0, NULL, NULL, NULL }
};

static gint
on_command_line (GtkApplication *app, GApplicationCommandLine *cmdline,
		 gpointer user_data)
{
	OskState *o = user_data;
	gint argc = 0;
	gchar **argv = g_application_command_line_get_arguments (cmdline, &argc);
	gint i;

	for (i = 1; i < argc; i++) {
		if (g_strcmp0 (argv[i], "--toggle") == 0)
			cli_toggle = TRUE;
		else if (g_strcmp0 (argv[i], "--hide") == 0)
			cli_hide = TRUE;
		else if (g_strcmp0 (argv[i], "--show") == 0)
			cli_show = TRUE;
		else if (g_strcmp0 (argv[i], "--start-hidden") == 0)
			cli_start_hidden = TRUE;
		else if (g_strcmp0 (argv[i], "--query-visible") == 0)
			cli_query = TRUE;
		else if (g_strcmp0 (argv[i], "--preferences") == 0)
			o->want_prefs = TRUE;
	}
	g_strfreev (argv);

	/* --query-visible answers on the caller's stdout (forwarded over
	 * D-Bus for remote invocations) and must not disturb visibility. */
	if (cli_query) {
		cli_query = FALSE;
		g_application_command_line_print (cmdline,
			o->shown ? "1\n" : "0\n");
		if (!o->did_activate)
			cli_start_hidden = TRUE;
		return 0;
	}

	/* Remote invocations arrive here instead of activate.  Before the
	 * first activation the flags are left for activate_impl to consume;
	 * afterwards they are applied right away. */
	if (o->did_activate)
		activate_impl (o);

	return 0;
}

static void
activate_impl (OskState *o)
{
	GtkApplication *app = GTK_APPLICATION (o->app);
	VisCmd cmd = take_visibility_command (o);
	gboolean prefs = show_preferences || o->want_prefs;

	o->did_activate = TRUE;
	show_preferences = FALSE;
	o->want_prefs = FALSE;

	ensure_status_dbus (o);

	/* Asking for preferences implies a usable window even when the
	 * keyboard itself was requested hidden. */
	if (cmd == VIS_START_HIDDEN && !prefs)
		return;

	if (o->window == NULL) {
		o->window = GTK_WINDOW (gtk_application_window_new (app));
		gtk_window_set_title (o->window, "Nexaris On-Screen Keyboard");
		gtk_widget_add_css_class (GTK_WIDGET (o->window), "o-sk-keyboard");
		gtk_window_set_resizable (o->window, FALSE);
		g_signal_connect (o->window, "destroy",
			G_CALLBACK (on_osk_window_destroy), o);

		if (gtk_layer_is_supported ()) {
			/* Set up layer-shell for proper keyboard positioning */
			gtk_window_set_decorated (o->window, FALSE);
			gtk_layer_init_for_window (o->window);
			gtk_layer_set_layer (o->window, GTK_LAYER_SHELL_LAYER_OVERLAY);
			gtk_layer_set_namespace (o->window, "keyboard");
			gtk_layer_set_keyboard_mode (o->window,
				GTK_LAYER_SHELL_KEYBOARD_MODE_ON_DEMAND);

			/* Anchor to bottom, left, and right; the window sizes to
			 * the grid so different layouts need no fixed geometry. */
			gtk_layer_set_anchor (o->window, GTK_LAYER_SHELL_EDGE_BOTTOM, TRUE);
			gtk_layer_set_anchor (o->window, GTK_LAYER_SHELL_EDGE_LEFT, TRUE);
			gtk_layer_set_anchor (o->window, GTK_LAYER_SHELL_EDGE_RIGHT, TRUE);
			gtk_layer_auto_exclusive_zone_enable (o->window);
		} else {
			/* Compositors without layer-shell (e.g. GDM's greeter)
			 * get a regular decorated window instead. */
			g_warning ("Layer-shell unsupported; running as a "
				   "regular window");
		}

		/* Never steal focus from the application receiving injected
		 * keys.  The virtual keyboard delivers keys to the seat's
		 * focused surface; no enter/leave bookkeeping is needed. */
		GtkNative *native = gtk_widget_get_native (GTK_WIDGET (o->window));
		GdkSurface *surface = gtk_native_get_surface (native);
		if (GDK_IS_WAYLAND_SURFACE (surface)) {
			struct wl_surface *wl_surf =
				gdk_wayland_surface_get_wl_surface (
					GDK_WAYLAND_SURFACE (surface));
			/* Create wf_surface for Wayfire-specific features */
			if (o->wf_shell_manager && wl_surf) {
				o->wf_surface = zwf_shell_manager_v2_get_wf_surface (
					o->wf_shell_manager, wl_surf);
			}
		}

		apply_css ();
		rebuild_keyboard (o);
	}

	if (cmd == VIS_HIDE) {
		gtk_window_destroy (o->window);
		return;
	}

	if (cmd != VIS_START_HIDDEN) {
		gtk_window_present (o->window);
		o->shown = TRUE;
		emit_status_changed (o);
	}

	if (prefs)
		show_preferences_dialog (o);
}

static void
on_activate (GtkApplication *app, gpointer user_data)
{
	activate_impl (user_data);
}

static int
osk_main (int argc, char **argv)
{
	int status;

	gtk_init ();

	if (!wayland_connect (&osk)) {
	   /* Continue anyway: UI still shows, but key injection is disabled. */
	   g_warning ("Wayland virtual keyboard unavailable; keys will not inject.");
	}

	/* HANDLES_COMMAND_LINE forwards second-instance invocations (e.g.
	 * "nexaris-osk --toggle" from the panel applet) to on_command_line
	 * on the primary instance instead of dropping their arguments. */
	osk.app = gtk_application_new (OSK_APPLICATION_ID,
		G_APPLICATION_HANDLES_COMMAND_LINE);
	g_signal_connect (osk.app, "activate", G_CALLBACK (on_activate), &osk);
	g_signal_connect (osk.app, "command-line",
		G_CALLBACK (on_command_line), &osk);
	g_application_add_main_option_entries (G_APPLICATION (osk.app),
		preference_option_entries);

	status = g_application_run (G_APPLICATION (osk.app), argc, argv);

	release_all_modifiers (&osk);

	if (osk.vkeyboard)
	   zwp_virtual_keyboard_v1_destroy (osk.vkeyboard);
	if (osk.manager)
	   zwp_virtual_keyboard_manager_v1_destroy (osk.manager);
	if (osk.wf_surface)
	   zwf_surface_v2_destroy (osk.wf_surface);
	if (osk.wf_shell_manager)
	   zwf_shell_manager_v2_destroy (osk.wf_shell_manager);
	if (osk.seat)
	   wl_seat_release (osk.seat);
	if (osk.display)
	   wl_display_disconnect (osk.display);
	if (osk.keymap)
	   xkb_keymap_unref (osk.keymap);
	if (osk.xkb_ctx)
	   xkb_context_unref (osk.xkb_ctx);
	if (osk.xkb_settings)
	   g_object_unref (osk.xkb_settings);
	if (osk.status_conn)
	   g_object_unref (osk.status_conn);
	g_free (osk.layout_override);

	g_object_unref (osk.app);
	return status;
}

int
main (int argc, char **argv)
{
	osk.xkb_ctx = xkb_context_new (XKB_CONTEXT_NO_FLAGS);
	osk_load_config ();
	/* Keymap will be loaded from GSettings in wayland_connect() */
	return osk_main (argc, argv);
}
