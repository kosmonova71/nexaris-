/* nexaris-osk - Nexaris on-screen keyboard for Wayfire
 *
 * GTK4 application that injects key events into the Wayfire compositor
 * through the zwp_virtual_keyboard_manager_v1 Wayland protocol, rather
 * than relying on GNOME/MATE keyboard services or uinput/AT-SPI.
 *
 * The window does not accept focus, so injected keys are delivered to the
 * currently focused application. Modifier keys (Shift/Ctrl/Alt/Super) latch
 * so combinations such as Ctrl+C and Shift+letters work.
 *
 * Uses gtk4-layer-shell for proper positioning as an overlay keyboard
 * anchored to the bottom of the screen.
 *
 * Keyboard layout follows Wayfire/GSettings (org.nexaris.peripherals-keyboard-xkb.kbd).
 */

#define _GNU_SOURCE
#include <gtk/gtk.h>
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

	/* XKB keymap used to translate GTK keyvals -> XKB keycodes. */
	struct xkb_context *xkb_ctx;
	struct xkb_keymap  *keymap;

	/* Latched modifier state. */
	gboolean shift_locked;
	gboolean ctrl_locked;
	gboolean alt_locked;
	gboolean super_locked;
	gboolean caps_locked;
} OskState;

static OskState osk = { 0 };

/* -------------------------------------------------------------------------- */
/* Wayland helpers                                                            */
/* -------------------------------------------------------------------------- */

static void
vkbd_send_key (OskState *o, xkb_keycode_t keycode, gboolean pressed)
{
	uint32_t time = (uint32_t) (g_get_monotonic_time () / 1000);
	uint32_t state = pressed ? WL_KEYBOARD_KEY_STATE_PRESSED
				 : WL_KEYBOARD_KEY_STATE_RELEASED;

	if (!o->vkbd_ready || !o->vkeyboard)
		return;

	zwp_virtual_keyboard_v1_key (o->vkeyboard, time, keycode, state);
	wl_display_flush (o->display);
}

/* The compositor requires a keymap before it accepts key/modifier
 * events (it rejects them with a NO_KEYMAP protocol error otherwise).
 * Upload the same XKB keymap used for keysym->keycode translation. */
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

struct sym_scan {
	guint  keysym;
	xkb_keycode_t keycode;
	gboolean found;
};

static void
sym_scan_cb (struct xkb_keymap *keymap, xkb_keycode_t key, gpointer data)
{
	struct sym_scan *scan = data;
	xkb_layout_index_t layout;
	int nlayouts, level, nlevels, i, count;
	const xkb_keysym_t *syms;

	if (scan->found)
		return;

	nlayouts = xkb_keymap_num_layouts (keymap);
	for (layout = 0; layout < nlayouts && !scan->found; layout++) {
		nlevels = xkb_keymap_num_levels_for_key (keymap, key, layout);
		for (level = 0; level < nlevels && !scan->found; level++) {
			count = xkb_keymap_key_get_syms_by_level (
				keymap, key, layout, level, &syms);
			for (i = 0; i < count; i++) {
				if ((guint) syms[i] == scan->keysym) {
					scan->keycode = key;
					scan->found = TRUE;
					break;
				}
			}
		}
	}
}

static xkb_keycode_t
keysym_to_keycode (guint keysym)
{
	if (!osk.keymap)
		return 0;

	struct sym_scan scan = { keysym, 0, FALSE };
	xkb_keymap_key_for_each (osk.keymap, sym_scan_cb, &scan);
	return scan.found ? scan.keycode : 0;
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

/* Reload XKB keymap from GSettings (org.nexaris.peripherals-keyboard-xkb.kbd) */
static void
reload_keymap (OskState *o)
{
	GSettings *xkb = o->xkb_settings;
	if (!xkb)
		return;

	gchar **layouts  = g_settings_get_strv (xkb, "layouts");
	gchar **options  = g_settings_get_strv (xkb, "options");
	gchar  *model    = g_settings_get_string (xkb, "model");

	gchar  *layout   = NULL;
	gchar  *variant  = NULL;
	gchar  *opt      = NULL;
	const gchar *mdl;
	guint   i;

	if (layouts && layouts[0])
		layout_entry_split (layouts[0], &layout, &variant);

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

	struct xkb_rule_names names = {
		.rules   = NULL,
		.model   = mdl,
		.layout  = lay,
		.variant = var,
		.options = opt,
	};

	if (o->keymap)
		xkb_keymap_unref (o->keymap);
	o->keymap = xkb_keymap_new_from_names (o->xkb_ctx, &names,
						XKB_KEYMAP_COMPILE_NO_FLAGS);
	if (!o->keymap)
		g_warning ("Failed to compile XKB keymap for layout '%s'", lay);
	else
		g_info ("Loaded XKB keymap: layout=%s variant=%s options=%s model=%s",
			lay, var ? var : "(none)", opt ? opt : "(none)", mdl);

	g_free (layout);
	g_free (variant);
	g_free (opt);
	g_strfreev (layouts);
	g_strfreev (options);
	g_free (model);

	/* Keep the compositor-side keymap in sync; it must be set before
	 * any key event is accepted. */
	vkbd_send_keymap (o);
}

static void
on_xkb_settings_changed (GSettings *settings, gchar *key, OskState *o)
{
	g_debug ("XKB settings changed: %s", key);
	reload_keymap (o);
}

/* -------------------------------------------------------------------------- */
/* Key dispatch                                                               */
/* -------------------------------------------------------------------------- */

/* Modifier keys that latch. Each maps to an XKB keysym and a state flag. */
typedef struct {
	const gchar *label;
	guint        keysym;
	gboolean    *locked;
} ModifierKey;

static const ModifierKey modifier_keys[] = {
	{ "Shift", GDK_KEY_Shift_L,  &osk.shift_locked },
	{ "Ctrl",  GDK_KEY_Control_L, &osk.ctrl_locked },
	{ "Alt",   GDK_KEY_Alt_L,     &osk.alt_locked },
	{ "Win",   GDK_KEY_Super_L,   &osk.super_locked },
};

static void
modifier_toggled (OskState *o, guint keysym, gboolean now_locked)
{
	xkb_keycode_t keycode = keysym_to_keycode (keysym);
	if (keycode == 0)
		return;
	vkbd_send_key (o, keycode, now_locked);
}

static const ModifierKey *
find_modifier (guint keysym)
{
	guint i;
	for (i = 0; i < G_N_ELEMENTS (modifier_keys); i++)
		if (modifier_keys[i].keysym == keysym)
			return &modifier_keys[i];
	return NULL;
}

/* Handle a regular (non-modifier) key tap: press then release. */
static void
tap_key (OskState *o, xkb_keycode_t keycode)
{
	if (keycode == 0)
		return;
	vkbd_send_key (o, keycode, TRUE);
	vkbd_send_key (o, keycode, FALSE);
}

/* -------------------------------------------------------------------------- */
/* GTK UI                                                                     */
/* -------------------------------------------------------------------------- */

static const gchar *keyboard_layout[][15] = {
	{ "Esc",  "F1",  "F2",  "F3",  "F4",  "F5",  "F6",  "F7",  "F8",  "F9",  "F10", "F11", "F12", "Del", "PrtSc" },
	{ "`",    "1",   "2",   "3",   "4",   "5",   "6",   "7",   "8",   "9",   "0",   "-",   "=",   "Back", "Home" },
	{ "Tab",  "q",   "w",   "e",   "r",   "t",   "y",   "u",   "i",   "o",   "p",   "[",   "]",   "\\",  "End" },
	{ "Caps", "a",   "s",   "d",   "f",   "g",   "h",   "j",   "k",   "l",   ";",   "'",   "Enter", "Ins" },
	{ "Shift","z",   "x",   "c",   "v",   "b",   "n",   "m",   ",",   ".",   "/",   "Shift", "Up", "PgUp" },
	{ "Ctrl", "Win", "Alt", "Space","Alt","Win", "Ctrl", "Left","Right","Down","PgDn" }
};

static const gchar *keyboard_layout_us_intl[][15] = {
	{ "Esc",  "F1",  "F2",  "F3",  "F4",  "F5",  "F6",  "F7",  "F8",  "F9",  "F10", "F11", "F12", "Del", "PrtSc" },
	{ "`",    "1",   "2",   "3",   "4",   "5",   "6",   "7",   "8",   "9",   "0",   "-",   "=",   "Back", "Home" },
	{ "Tab",  "q",   "w",   "e",   "r",   "t",   "y",   "u",   "i",   "o",   "p",   "[",   "]",   "\\",  "End" },
	{ "Caps", "a",   "s",   "d",   "f",   "g",   "h",   "j",   "k",   "l",   ";",   "\"",  "Enter", "Ins" },
	{ "Shift","z",   "x",   "c",   "v",   "b",   "n",   "m",   ",",   ".",   "/",   "Shift", "Up", "PgUp" },
	{ "Ctrl", "Win", "Alt", "Space","Alt","Win", "Ctrl", "Left","Right","Down","PgDn" }
};

static const gchar *keyboard_layout_french[][15] = {
	{ "Échap", "F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8", "F9", "F10", "F11", "F12", "Suppr", "Impr" },
	{ "¨", "1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "°", "£", "Retour", "Accueil" },
	{ "Tab", "a", "z", "e", "r", "t", "y", "u", "i", "o", "p", "ü", "°", "Fin" },
	{ "Caps", "q", "s", "d", "f", "g", "h", "j", "k", "l", "°", "°", "Entrée", "Ins" },
	{ "Shift", "w", "x", "c", "v", "b", "n", "m", "£", "°", "μ", "Shift", "Bas", "Page Haut" },
	{ "Ctrl", "Alt", "Maj", "Espace","Alt","Maj", "Ctrl", "Gauche","Droite","Bas","Page Bas" },
};

static const gchar *keyboard_layout_german[][15] = {
	{ "Esc", "F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8", "F9", "F10", "F11", "F12", "Entf", "Druck" },
	{ "`", "1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "ü", "ä", "Rückwärt", "Start" },
	{ "Tab", "q", "w", "e", "r", "t", "z", "u", "i", "o", "p", "Ö", "Ü", "Entf", "Ende" },
	{ "Caps", "a", "s", "d", "f", "g", "h", "j", "k", "l", "ä", "ö", "Enter", "Ins" },
	{ "Shift", "y", "x", "c", "v", "b", "n", "m", ">", "<", "Shift", "Hoch", "PG Ober" },
	{ "Ctrl", "Alt", "Entf", "Leertaste","Alt","Entf", "Ctrl", "Links","Rechts","Runter","PG Unten" },
};

static const gchar *keyboard_layout_spain[][15] = {
   { "Esc", "F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8", "F9", "F10", "F11", "F12", "Supr", "Impr" },
   { "¿", "1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "¡", "=", "Bs", "Acc" },
   { "Tab", "á", "e", "n", "s", "r", "t", "d", "o", "í", "", "¿", "Ent", "Ins" },
   { "Caps", "c", "o", "m", "f", "g", "h", "j", "k", "l", "ñ", "Ñ", "Ent", "Ins" },
   { "Shift", "z", "x", "c", "v", "b", "n", "m", ".", "", "¡", "Shift", "Sup", "Fin" },
   { "Ctrl", "Alt", "Mayús", "Espacio","Alt","Mayús", "Ctrl", "Izq","Der","Ab","Arr" },
};

static const gchar *keyboard_layout_russian[][15] = {
   { "Esc", "F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8", "F9", "F10", "F11", "F12", "Del", "PrSc" },
   { "`", "1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "-", "=", "Back", "Home" },
   { "Tab", "й", "ц", "у", "к", "е", "н", "г", "ш", "щ", "з", "х", "ъ", "End" },
   { "Caps", "ф", "ы", "в", "а", "п", "р", "о", "л", "д", "ж", "э", "Ent", "Ins" },
   { "Shift", "я", "ч", "с", "м", "и", "т", "ь", "б", "ю", "Я", "Shift", "Up", "PgUp" },
   { "Ctrl", "Alt", "Del", "Пробел","Alt","Del", "Ctrl", "Left","Right","Down","PgDn" },
};


static const gint key_colspans[][15] = {
	{ 1,1,1,1,1,1,1,1,1,1,1, 1,  1,  1,  1 },
	{ 1,1,1,1,1,1,1,1,1,1,1, 1,  1,  2,  1 },
	{ 1,1,1,1,1,1,1,1,1,1,1, 1,  1,  1,  1 },
	{ 2,1,1,1,1,1,1,1,1,1,1, 1,  2,  1 },
	{ 2,1,1,1,1,1,1,1,1,1,1, 2,  1,  1 },
	{ 1,1,1, 6, 1,1, 1, 1, 1, 1, 1 }
};

static const gint key_widths[][15] = {
	{ 44,44,44,44,44,44,44,44,44,44,44, 44, 44, 44, 44 },
	{ 44,44,44,44,44,44,44,44,44,44,44, 44, 44, 88, 44 },
	{ 44,44,44,44,44,44,44,44,44,44,44, 44, 44, 44, 44 },
	{ 88,44,44,44,44,44,44,44,44,44,44, 44, 88, 44 },
	{ 88,44,44,44,44,44,44,44,44,44,44, 88, 44, 44 },
	{ 44,44,44, 240,44,44, 44, 44, 44, 44, 44 }
};

static const struct {
	const gchar *label;
	guint        keysym;
} special_keys[] = {
	{ "Esc",    GDK_KEY_Escape },
	{ "F1",     GDK_KEY_F1 },
	{ "F2",     GDK_KEY_F2 },
	{ "F3",     GDK_KEY_F3 },
	{ "F4",     GDK_KEY_F4 },
	{ "F5",     GDK_KEY_F5 },
	{ "F6",     GDK_KEY_F6 },
	{ "F7",     GDK_KEY_F7 },
	{ "F8",     GDK_KEY_F8 },
	{ "F9",     GDK_KEY_F9 },
	{ "F10",    GDK_KEY_F10 },
	{ "F11",    GDK_KEY_F11 },
	{ "F12",    GDK_KEY_F12 },
	{ "Del",    GDK_KEY_Delete },
	{ "PrtSc",  GDK_KEY_Print },
	{ "Back",   GDK_KEY_BackSpace },
	{ "Home",   GDK_KEY_Home },
	{ "Tab",    GDK_KEY_Tab },
	{ "End",    GDK_KEY_End },
	{ "Caps",   GDK_KEY_Caps_Lock },
	{ "Enter",  GDK_KEY_Return },
	{ "Ins",    GDK_KEY_Insert },
	{ "Shift",  GDK_KEY_Shift_L },
	{ "Up",     GDK_KEY_Up },
	{ "PgUp",   GDK_KEY_Page_Up },
	{ "Ctrl",   GDK_KEY_Control_L },
	{ "Win",    GDK_KEY_Super_L },
	{ "Alt",    GDK_KEY_Alt_L },
	{ "Space",  GDK_KEY_space },
	{ "Left",   GDK_KEY_Left },
	{ "Right",  GDK_KEY_Right },
	{ "Down",   GDK_KEY_Down },
	{ "PgDn",   GDK_KEY_Page_Down },
	{ "`",      GDK_KEY_grave },
	{ "-",      GDK_KEY_minus },
	{ "=",      GDK_KEY_equal },
	{ "[",      GDK_KEY_bracketleft },
	{ "]",      GDK_KEY_bracketright },
	{ "\\",     GDK_KEY_backslash },
	{ ";",      GDK_KEY_semicolon },
	{ "'",      GDK_KEY_apostrophe },
	{ ",",      GDK_KEY_comma },
	{ ".",      GDK_KEY_period },
	{ "/",      GDK_KEY_slash },
	/* Localized labels used by the fr/de/es/ru layout tables. */
	{ "Échap",  GDK_KEY_Escape },
	{ "Suppr",  GDK_KEY_Delete },
	{ "Supr",   GDK_KEY_Delete },
	{ "Entf",   GDK_KEY_Delete },
	{ "Impr",   GDK_KEY_Print },
	{ "Druck",  GDK_KEY_Print },
	{ "Retour", GDK_KEY_BackSpace },
	{ "Rückwärt", GDK_KEY_BackSpace },
	{ "Bs",     GDK_KEY_BackSpace },
	{ "Accueil", GDK_KEY_Home },
	{ "Ende",   GDK_KEY_End },
	{ "Fin",    GDK_KEY_End },
	{ "Entrée", GDK_KEY_Return },
	{ "Ent",    GDK_KEY_Return },
	{ "Start",  GDK_KEY_Super_L },
	{ "Bas",    GDK_KEY_Down },
	{ "Runter", GDK_KEY_Down },
	{ "Ab",     GDK_KEY_Down },
	{ "Haut",   GDK_KEY_Up },
	{ "Hoch",   GDK_KEY_Up },
	{ "Sup",    GDK_KEY_Up },
	{ "Page Haut", GDK_KEY_Page_Up },
	{ "PG Ober", GDK_KEY_Page_Up },
	{ "Page Bas", GDK_KEY_Page_Down },
	{ "PG Unten", GDK_KEY_Page_Down },
	{ "Arr",    GDK_KEY_Page_Down },
	{ "Espace", GDK_KEY_space },
	{ "Leertaste", GDK_KEY_space },
	{ "Espacio", GDK_KEY_space },
	{ "Пробел", GDK_KEY_space },
	{ "Gauche", GDK_KEY_Left },
	{ "Links",  GDK_KEY_Left },
	{ "Izq",    GDK_KEY_Left },
	{ "Droite", GDK_KEY_Right },
	{ "Rechts", GDK_KEY_Right },
	{ "Der",    GDK_KEY_Right },
	{ "Maj",    GDK_KEY_Shift_L },
	{ "Mayús",  GDK_KEY_Shift_L },
};

static guint
label_to_keysym (const gchar *label)
{
	guint i;
	for (i = 0; i < G_N_ELEMENTS (special_keys); i++)
		if (g_strcmp0 (label, special_keys[i].label) == 0)
			return special_keys[i].keysym;
	/* Single character keys use their own code point. */
	if (g_utf8_strlen (label, -1) == 1)
		return (guint) g_utf8_get_char (label);
	return GDK_KEY_VoidSymbol;
}

static GtkWidget *
create_key_button (const gchar *label)
{
	GtkWidget *button = gtk_button_new_with_label (label);
	gtk_widget_add_css_class (button, "osk-key");
	gtk_widget_set_size_request (button, 44, 44);
	return button;
}

static void
on_key_pressed (GtkButton *button, gpointer user_data)
{
	const gchar *label = gtk_button_get_label (button);
	guint keysym = label_to_keysym (label);
	const ModifierKey *mod = find_modifier (keysym);

	if (mod) {
		gboolean *locked = mod->locked;
		gboolean now = !*locked;
		*locked = now;
		gtk_widget_add_css_class (GTK_WIDGET (button), "osk-mod-active");
		if (!now)
			gtk_widget_remove_css_class (GTK_WIDGET (button), "osk-mod-active");
		modifier_toggled (&osk, keysym, now);
		return;
	}

	if (keysym == GDK_KEY_Caps_Lock) {
		osk.caps_locked = !osk.caps_locked;
		if (osk.caps_locked)
			gtk_widget_add_css_class (GTK_WIDGET (button), "osk-mod-active");
		else
			gtk_widget_remove_css_class (GTK_WIDGET (button), "osk-mod-active");
		/* Toggle the real Caps Lock so it stays in sync. */
		vkbd_send_key (&osk, keysym_to_keycode (GDK_KEY_Caps_Lock), TRUE);
		vkbd_send_key (&osk, keysym_to_keycode (GDK_KEY_Caps_Lock), FALSE);
		return;
	}

	if (keysym != GDK_KEY_VoidSymbol) {
		xkb_keycode_t code = keysym_to_keycode (keysym);
		tap_key (&osk, code);
	}
}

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
		"window { background-color: #1a1a1a; }"
		".osk-key {"
		"  background-color: #2d2d2d;"
		"  border: 1px solid #555555;"
		"  border-radius: 4px;"
		"  font-size: 14px;"
		"  color: #eeeeee;"
		"  min-width: 44px; min-height: 44px;"
		"  margin: 2px;"
		"}"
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

static const gchar *
osk_layout_id (OskState *o)
{
	gchar **layouts = g_settings_get_strv (o->xkb_settings, "layouts");
	gchar *layout = NULL, *variant = NULL;
	const gchar *id;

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

static const gchar *(*
osk_layout_table (const gchar *id))[15]
{
	if (g_strcmp0 (id, "us-intl") == 0)
		return keyboard_layout_us_intl;
	if (g_strcmp0 (id, "fr") == 0)
		return keyboard_layout_french;
	if (g_strcmp0 (id, "de") == 0)
		return keyboard_layout_german;
	if (g_strcmp0 (id, "es") == 0)
		return keyboard_layout_spain;
	if (g_strcmp0 (id, "ru") == 0)
		return keyboard_layout_russian;
	return keyboard_layout;
}

static void
build_keyboard (OskState *o, const gchar *layout_id)
{
	guint row, col, span_idx;
	const gchar *(*table)[15];

	o->grid = GTK_GRID (gtk_grid_new ());
	gtk_widget_set_halign (GTK_WIDGET (o->grid), GTK_ALIGN_CENTER);
	gtk_widget_set_valign (GTK_WIDGET (o->grid), GTK_ALIGN_CENTER);
	gtk_grid_set_column_spacing (o->grid, 2);
	gtk_grid_set_row_spacing (o->grid, 2);
	gtk_window_set_child (o->window, GTK_WIDGET (o->grid));

	table = osk_layout_table (layout_id);

	for (row = 0; row < G_N_ELEMENTS (keyboard_layout); row++) {
		col = 0;
		span_idx = 0;
		while (col < 15 && table[row][col] != NULL) {
			const gchar *label = table[row][col];
			gint col_span = key_colspans[row][span_idx];
			gint width = key_widths[row][span_idx];
			GtkWidget *button = create_key_button (label);
			gtk_widget_set_size_request (button, width, 44);
			g_signal_connect (button, "clicked",
				G_CALLBACK (on_key_pressed), NULL);
			gtk_grid_attach (o->grid, button, col, row, col_span, 1);
			col += col_span;
			span_idx++;
		}
	}
	gtk_widget_set_size_request (GTK_WIDGET (o->grid), -1, -1);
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
	o->xkb_settings = g_settings_new (NEXARIS_KBD_XKB_SCHEMA);
	if (o->xkb_settings) {
		reload_keymap (o);
		g_signal_connect (o->xkb_settings, "changed",
			G_CALLBACK (on_xkb_settings_changed), o);
	}

	wl_display_flush (o->display);
	g_info ("Virtual keyboard %s", o->vkbd_ready ? "ready" : "unavailable");
	if (o->wf_shell_manager)
		g_info ("Wayfire shell manager available");
	return TRUE;
}

/* -------------------------------------------------------------------------- */
/* Preferences dialog                                                           */
/* -------------------------------------------------------------------------- */

static GtkWidget *preferences_dialog = NULL;
static GtkWidget *preferences_combo = NULL;

typedef struct {
	const gchar *label;
	const gchar *id;
} LayoutChoice;

static const LayoutChoice layout_choices[] = {
	{ "Default (US)", "us" },
	{ "US International", "us-intl" },
	{ "French", "fr" },
	{ "German", "de" },
	{ "Spanish", "es" },
	{ "Russian", "ru" },
};

static gboolean
on_preferences_close_request (GtkWindow *window, gpointer data)
{
	preferences_dialog = NULL;
	return FALSE;
}

static const gchar *
layout_id_from_label (const gchar *label)
{
	for (guint i = 0; i < G_N_ELEMENTS (layout_choices); i++)
		if (g_strcmp0 (layout_choices[i].label, label) == 0)
			return layout_choices[i].id;
	return "us";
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
	const gchar *xkb_layout = g_strcmp0 (id, "us-intl") == 0 ? "us" : id;
	const gchar *xkb_variant = g_strcmp0 (id, "us-intl") == 0 ? "intl" : NULL;
	gchar **layouts = g_new0 (gchar *, 2);
	gchar *layout_entry;

	layout_entry = xkb_variant
		? g_strconcat (xkb_layout, "\t", xkb_variant, NULL)
		: g_strdup (xkb_layout);
	layouts[0] = layout_entry;
	g_settings_set_strv (o->xkb_settings, "layouts",
			(const gchar *const *) layouts);
	g_free (layouts[0]);
	g_free (layouts);

	build_keyboard (o, id);
	reload_keymap (o);

	gtk_window_destroy (GTK_WINDOW (preferences_dialog));
	preferences_dialog = NULL;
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
	preferences_dialog = NULL;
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
	gtk_window_set_modal (GTK_WINDOW (dialog), TRUE);
	gtk_window_set_destroy_with_parent (GTK_WINDOW (dialog), TRUE);
	gtk_window_set_default_size (GTK_WINDOW (dialog), 340, 140);
	g_signal_connect (dialog, "close-request",
		G_CALLBACK (on_preferences_close_request), NULL);

	GtkWidget *box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 8);
	gtk_window_set_child (GTK_WINDOW (dialog), box);
	gtk_widget_set_margin_top (box, 12);
	gtk_widget_set_margin_bottom (box, 12);
	gtk_widget_set_margin_start (box, 12);
	gtk_widget_set_margin_end (box, 12);

	GtkWidget *layout_label = gtk_label_new ("Keyboard Layout:");
	gtk_label_set_xalign (GTK_LABEL (layout_label), 0.0);
	gtk_box_append (GTK_BOX (box), layout_label);

	GtkStringList *strings = gtk_string_list_new (NULL);
	for (guint i = 0; i < G_N_ELEMENTS (layout_choices); i++)
		gtk_string_list_append (strings, layout_choices[i].label);

	preferences_combo = gtk_drop_down_new ((GListModel *) strings, NULL);
	gtk_box_append (GTK_BOX (box), preferences_combo);
	g_object_unref (strings);

	const gchar *current_id = osk_layout_id (o);
	for (guint i = 0; i < G_N_ELEMENTS (layout_choices); i++) {
		if (g_strcmp0 (layout_choices[i].id, current_id) == 0) {
			gtk_drop_down_set_selected (GTK_DROP_DOWN (preferences_combo), i);
			break;
		}
	}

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
/* Application lifecycle                                                      */
/* -------------------------------------------------------------------------- */


static gboolean show_preferences = FALSE;

static GOptionEntry preference_option_entries[] = {
	{ "preferences", 0, 0, G_OPTION_ARG_NONE, &show_preferences,
	  "Show keyboard layout preferences", NULL },
	{ NULL, 0, 0, 0, NULL, NULL, NULL }
};

static void
on_activate (GtkApplication *app, gpointer user_data)
{
	OskState *o = user_data;

	o->window = GTK_WINDOW (gtk_application_window_new (app));
	gtk_window_set_title (o->window, "Nexaris On-Screen Keyboard");
	gtk_widget_add_css_class (GTK_WIDGET (o->window), "o-sk-keyboard");
	g_signal_connect (o->window, "destroy",
		G_CALLBACK (on_osk_window_destroy), NULL);
	gtk_window_set_default_size (o->window, 560, 320);
	gtk_window_set_resizable (o->window, FALSE);

	/* Set up layer-shell for proper keyboard positioning */
	gtk_layer_init_for_window (o->window);
	gtk_layer_set_layer (o->window, GTK_LAYER_SHELL_LAYER_OVERLAY);
	gtk_layer_set_namespace (o->window, "keyboard");
	gtk_layer_set_keyboard_mode (o->window, GTK_LAYER_SHELL_KEYBOARD_MODE_ON_DEMAND);
	
	/* Anchor to bottom, left, and right for full-width keyboard */
	gtk_layer_set_anchor (o->window, GTK_LAYER_SHELL_EDGE_BOTTOM, TRUE);
	gtk_layer_set_anchor (o->window, GTK_LAYER_SHELL_EDGE_LEFT, TRUE);
	gtk_layer_set_anchor (o->window, GTK_LAYER_SHELL_EDGE_RIGHT, TRUE);
	gtk_layer_auto_exclusive_zone_enable (o->window);

	/* Never steal focus from the application receiving injected keys.
	 * The virtual keyboard delivers keys to the seat's focused surface;
	 * no enter/leave bookkeeping is needed on our side. */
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
	gtk_window_present (o->window);

	apply_css ();
	build_keyboard (o, osk_layout_id (o));

	if (show_preferences)
		show_preferences_dialog (o);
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

osk.app = gtk_application_new (OSK_APPLICATION_ID, G_APPLICATION_DEFAULT_FLAGS);
	g_signal_connect (osk.app, "activate", G_CALLBACK (on_activate), &osk);
	g_application_add_main_option_entries (G_APPLICATION (osk.app),
		preference_option_entries);

	status = g_application_run (G_APPLICATION (osk.app), argc, argv);

	/* Release any held modifiers on exit. */
	if (osk.vkbd_ready && osk.vkeyboard) {
	   guint mods[] = { GDK_KEY_Shift_L, GDK_KEY_Control_L,
	      GDK_KEY_Alt_L, GDK_KEY_Super_L };
	   gboolean *states[] = { &osk.shift_locked, &osk.ctrl_locked,
	      &osk.alt_locked, &osk.super_locked };
	   guint i;
	   for (i = 0; i < G_N_ELEMENTS (mods); i++) {
	      if (*states[i])
	         vkbd_send_key (&osk, keysym_to_keycode (mods[i]), FALSE);
	   }
	   wl_display_flush (osk.display);
	}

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

	g_object_unref (osk.app);
	return status;
}

int
main (int argc, char **argv)
{
	osk.xkb_ctx = xkb_context_new (XKB_CONTEXT_NO_FLAGS);
	/* Keymap will be loaded from GSettings in wayland_connect() */
	return osk_main (argc, argv);
}
