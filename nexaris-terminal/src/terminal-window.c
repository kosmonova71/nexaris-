/*
 * Copyright © 2001 Havoc Pennington
 * Copyright © 2002 Red Hat, Inc.
 * Copyright © 2007, 2008, 2009 Christian Persch
 * Copyright (C) 2026 Nexaris Developer Andrew Power
 *
 * Nexaris-terminal is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
 * (at your option) any later version.
 *
 * Nexaris-terminal is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include <config.h>

#include <string.h>
#include <stdlib.h>
#include <gtk/gtk.h>
#include <gdk/gdk.h>


#include "terminal-accels.h"
#include "terminal-app.h"
#include "terminal-debug.h"
#include "terminal-encoding.h"
#include "terminal-intl.h"
#include "terminal-screen-container.h"
#include "terminal-search-dialog.h"
#include "terminal-tab-label.h"
#include "terminal-tabs-menu.h"
#include "terminal-util.h"
#include "terminal-window.h"

#ifdef ENABLE_SKEY
#include "skey-popup.h"
#endif

static gboolean detach_tab = FALSE;

/* GTK4-compatible action table entries (same layout as the removed
 * GtkActionEntry/GtkToggleActionEntry) */
typedef struct
{
    const char *name;
    const char *stock_id;
    const char *label;
    const char *accel;
    const char *tooltip;
    GCallback callback;
} TerminalActionEntry;

typedef struct
{
    const char *name;
    const char *stock_id;
    const char *label;
    const char *accel;
    const char *tooltip;
    GCallback callback;
    gboolean is_active;
} TerminalToggleActionEntry;

struct _TerminalWindowPrivate
{
    GSimpleActionGroup *action_group;
    GMenu *menubar_menu;
    GMenu *file_menu;
    GMenu *edit_menu;
    GMenu *view_menu;
    GMenu *search_menu;
    GMenu *terminal_menu;
    GMenu *tabs_menu_model;
    GMenu *help_menu;
    GMenu *popup_menu_model;
    GMenu *notebook_popup_menu_model;

    /* Dynamic submenu models */
    GMenu *new_window_profiles_menu;
    GMenu *new_tab_profiles_menu;
    GMenu *profiles_menu;
    GMenu *popup_profiles_menu;
    GMenu *encodings_menu;
    GMenu *size_to_menu;

    GtkWidget *popup_popover;
    GtkWidget *notebook_popup_popover;
    GtkShortcutController *shortcut_controller;
    GPtrArray *managed_shortcuts;

    /* Static action tables (kept for shortcut (re)sync) */
    const TerminalActionEntry *menu_entries;
    guint n_menu_entries;
    const TerminalToggleActionEntry *toggle_menu_entries;
    guint n_toggle_menu_entries;

    TerminalTabsMenu *tabs_menu;

    TerminalScreenPopupInfo *popup_info;
    guint remove_popup_info_idle;

    GtkWidget *menubar;
    GtkWidget *notebook;
    GtkWidget *main_vbox;
    TerminalScreen *active_screen;

    /* Size of a character cell in pixels */
    int old_char_width;
    int old_char_height;

    /* Width and height added to the actual terminal grid by "chrome" inside
     * what was traditionally the X11 window: menu bar, title bar,
     * style-provided padding. This must be included when resizing the window
     * and also included in geometry hints. */
    int old_chrome_width;
    int old_chrome_height;

    /* Width and height of the padding around the geometry widget. */
    int old_padding_width;
    int old_padding_height;

    GtkWidget *confirm_close_dialog;
    GtkWidget *search_find_dialog;

    guint menubar_visible : 1;
    guint use_default_menubar_visibility : 1;
    guint tabs_menu_visible : 1;
    guint clipboard_has_uris : 1;

    guint disposed : 1;
    guint present_on_insert : 1;

    /* Workaround until gtk+ bug #535557 is fixed */
    guint icon_title_set : 1;

    char *icon;

    gint64 focus_time;

    /* should we copy selection to clibpoard */
    int copy_selection;
};

#define PROFILE_DATA_KEY "GT::Profile"

#define FILE_NEW_TERMINAL_TAB_UI_PATH     "/menubar/File/FileNewTabProfiles"
#define FILE_NEW_TERMINAL_WINDOW_UI_PATH  "/menubar/File/FileNewWindowProfiles"
#define SET_ENCODING_UI_PATH              "/menubar/Terminal/TerminalSetEncoding/EncodingsPH"
#define SET_ENCODING_ACTION_NAME_PREFIX   "TerminalSetEncoding"

#define PROFILES_UI_PATH        "/menubar/Terminal/TerminalProfiles/ProfilesPH"
#define PROFILES_POPUP_UI_PATH  "/Popup/PopupTerminalProfiles/ProfilesPH"

#define SIZE_TO_UI_PATH            "/menubar/Terminal/TerminalSizeToPH"
#define SIZE_TO_ACTION_NAME_PREFIX "TerminalSizeTo"

#define STOCK_NEW_TAB     "tab-new"

#define ENCODING_DATA_KEY "encoding"

#if 1
/*
 * We don't want to enable content saving until vte supports it async.
 * So we disable this code for stable versions.
 */
#include "terminal-version.h"

#if (TERMINAL_MINOR_VERSION & 1) != 0
#define ENABLE_SAVE
#else
#undef ENABLE_SAVE
#endif
#endif

static void terminal_window_dispose     (GObject             *object);
static void terminal_window_finalize    (GObject             *object);
static gboolean terminal_window_close_request (GtkWindow *window,
        gpointer data);
static void terminal_window_focus_in_cb (GtkEventControllerFocus *controller,
        TerminalWindow *window);

static void     notebook_gesture_pressed_cb   (GtkGestureClick *gesture,
        gint n_press, gdouble x, gdouble y,
        gpointer user_data);
static gboolean window_key_press_cb     (GtkWidget *widget,
        guint keyval, guint keycode, GdkModifierType state,
        GSettings *settings);
static gboolean notebook_popup_key_cb   (GtkEventControllerKey *controller,
        guint keyval, guint keycode, GdkModifierType state,
        TerminalWindow *window);
static void notebook_page_selected_callback  (GtkWidget       *notebook,
        GtkWidget       *page,
        guint            page_num,
        TerminalWindow  *window);
static void notebook_page_added_callback     (GtkWidget       *notebook,
        GtkWidget       *container,
        guint            page_num,
        TerminalWindow  *window);
static void notebook_page_removed_callback   (GtkWidget       *notebook,
        GtkWidget       *container,
        guint            page_num,
        TerminalWindow  *window);
static gboolean notebook_scroll_cb           (GtkEventControllerScroll *controller,
                                              gdouble dx, gdouble dy,
                                              TerminalWindow *window);

/* Menu action callbacks */
static void file_new_window_callback (GSimpleAction *action,
        GVariant *parameter,
        TerminalWindow *window);
static void file_new_tab_callback (GSimpleAction *action,
        GVariant *parameter,
        TerminalWindow *window);
static void file_new_profile_callback (GSimpleAction *action,
        GVariant *parameter,
        TerminalWindow *window);
static void file_close_window_callback (GSimpleAction *action,
        GVariant *parameter,
        TerminalWindow *window);
static void file_save_contents_callback (GSimpleAction *action,
        GVariant *parameter,
        TerminalWindow *window);
static void file_close_tab_callback (GSimpleAction *action,
        GVariant *parameter,
        TerminalWindow *window);
static void edit_copy_callback (GSimpleAction *action,
        GVariant *parameter,
        TerminalWindow *window);
static void edit_paste_callback (GSimpleAction *action,
        GVariant *parameter,
        TerminalWindow *window);
static void edit_select_all_callback (GSimpleAction *action,
        GVariant *parameter,
        TerminalWindow *window);
static void edit_keybindings_callback (GSimpleAction *action,
        GVariant *parameter,
        TerminalWindow *window);
static void edit_profiles_callback (GSimpleAction *action,
        GVariant *parameter,
        TerminalWindow *window);
static void edit_current_profile_callback (GSimpleAction *action,
        GVariant *parameter,
        TerminalWindow *window);
static void view_menubar_toggled_callback (GSimpleAction *action,
        GVariant *parameter,
        TerminalWindow *window);
static void view_fullscreen_toggled_callback (GSimpleAction *action,
        GVariant *parameter,
        TerminalWindow *window);
static void terminal_window_fullscreen_notify_cb (TerminalWindow *window);
static void view_zoom_in_callback (GSimpleAction *action,
        GVariant *parameter,
        TerminalWindow *window);
static void view_zoom_out_callback (GSimpleAction *action,
        GVariant *parameter,
        TerminalWindow *window);
static void view_zoom_normal_callback (GSimpleAction *action,
        GVariant *parameter,
        TerminalWindow *window);
static void search_find_callback (GSimpleAction *action,
        GVariant *parameter,
        TerminalWindow *window);
static void search_find_next_callback (GSimpleAction *action,
        GVariant *parameter,
        TerminalWindow *window);
static void search_find_prev_callback (GSimpleAction *action,
        GVariant *parameter,
        TerminalWindow *window);
static void search_clear_highlight_callback (GSimpleAction *action,
        GVariant *parameter,
        TerminalWindow *window);
static void terminal_next_or_previous_profile_cb (GSimpleAction *action,
        GVariant *parameter,
        TerminalWindow *window);
static void terminal_set_title_callback (GSimpleAction *action,
        GVariant *parameter,
        TerminalWindow *window);
static void terminal_add_encoding_callback (GSimpleAction *action,
        GVariant *parameter,
        TerminalWindow *window);
static void terminal_readonly_toggled_callback (GSimpleAction *action,
        GVariant *parameter,
        TerminalWindow *window);
static void terminal_reset_callback (GSimpleAction *action,
        GVariant *parameter,
        TerminalWindow *window);
static void terminal_reset_clear_callback (GSimpleAction *action,
        GVariant *parameter,
        TerminalWindow *window);
static void tabs_next_or_previous_tab_cb (GSimpleAction *action,
        GVariant *parameter,
        TerminalWindow *window);
static void tabs_move_left_callback (GSimpleAction *action,
        GVariant *parameter,
        TerminalWindow *window);
static void tabs_move_right_callback (GSimpleAction *action,
        GVariant *parameter,
        TerminalWindow *window);
static void tabs_detach_tab_callback (GSimpleAction *action,
        GVariant *parameter,
        TerminalWindow *window);
static void help_contents_callback (GSimpleAction *action,
        GVariant *parameter,
        TerminalWindow *window);
static void help_about_callback (GSimpleAction *action,
        GVariant *parameter,
        TerminalWindow *window);

static gboolean find_larger_zoom_factor  (double  current,
        double *found);
static gboolean find_smaller_zoom_factor (double  current,
        double *found);


static gboolean confirm_close_window_or_tab (TerminalWindow *window,
        TerminalScreen *screen);

static void
profile_set_callback (TerminalScreen *screen,
                      TerminalProfile *old_profile,
                      TerminalWindow *window);
static void
sync_screen_icon_title (TerminalScreen *screen,
                        GParamSpec *psepc,
                        TerminalWindow *window);

G_DEFINE_TYPE_WITH_PRIVATE (TerminalWindow, terminal_window, GTK_TYPE_WINDOW)

/* GTK4 forward declarations */
static char *terminal_menu_text (const char *text);
static char *terminal_profile_menu_label (TerminalProfile *profile, int position);
static void terminal_action_set_sensitive (TerminalWindow *window, const char *name, gboolean sensitive);
static void terminal_action_set_state (TerminalWindow *window, const char *name, gboolean active);
static void terminal_window_rebuild_menubar (TerminalWindow *window);
static void terminal_window_rebuild_profile_menus (TerminalWindow *window);
static void terminal_window_rebuild_new_terminal_menus (TerminalWindow *window);
static void terminal_window_rebuild_encoding_menu (TerminalWindow *window);
static void terminal_window_update_size_to_menu (TerminalWindow *window);
static void terminal_window_goto_tab_cb (GSimpleAction *action, GVariant *parameter, TerminalWindow *window);
static void profile_visible_name_notify_cb (TerminalProfile *profile, GParamSpec *pspec, gpointer data);
static void terminal_window_screen_update (TerminalWindow *window, GdkDisplay *display);
static void terminal_set_title_callback (GSimpleAction *action, GVariant *parameter, TerminalWindow *window);
static void terminal_window_update_set_profile_menu_active_profile (TerminalWindow *window);
static void terminal_window_copy_selection (TerminalWindow *window);
static gboolean terminal_screen_scroll_cb (GtkEventControllerScroll *controller,
                                           double                    dx,
                                           double                    dy,
                                           TerminalScreen           *screen);
static void terminal_window_update_encoding_menu_active_encoding (TerminalWindow *window);
void terminal_window_update_icon (TerminalWindow *window);
void terminal_window_update_geometry (TerminalWindow *window);
void terminal_window_update_size (TerminalWindow *window, TerminalScreen *screen, gboolean even_if_mapped);
static void terminal_window_update_copy_sensitivity (TerminalScreen *screen, TerminalWindow *window);
static void terminal_window_update_zoom_sensitivity (TerminalWindow *window);
static void terminal_window_update_search_sensitivity (TerminalScreen *screen, TerminalWindow *window);
static void terminal_window_update_tabs_menu_sensitivity (TerminalWindow *window);
static void terminal_window_update_readonly_checkbox (TerminalWindow *window);
static void update_edit_menu (TerminalWindow *window);
static void terminal_window_dialog_destroyed_cb (GtkWidget *dialog, gpointer data);
static gboolean search_dialog_close_request_cb (GtkWindow *window, gpointer user_data);

/* utility functions */

/*
  Derived from XParseGeometry() in X.org

  Copyright 1985, 1986, 1987, 1998  The Open Group

  All Rights Reserved.

  The above copyright notice and this permission notice shall be included
  in all copies or substantial portions of the Software.

  THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS
  OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
  MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.
  IN NO EVENT SHALL THE OPEN GROUP BE LIABLE FOR ANY CLAIM, DAMAGES OR
  OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE,
  ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR
  OTHER DEALINGS IN THE SOFTWARE.

  Except as contained in this notice, the name of The Open Group shall
  not be used in advertising or otherwise to promote the sale, use or
  other dealings in this Software without prior written authorization
  from The Open Group.
*/

/*
 *    XParseGeometry parses strings of the form
 *   "=<width>x<height>{+-}<xoffset>{+-}<yoffset>", where
 *   width, height, xoffset, and yoffset are unsigned integers.
 *   Example: "=80x24+300-49"
 *   The equal sign is optional.
 *   It returns a bitmask that indicates which of the four values
 *   were actually found in the string. For each value found,
 *   the corresponding argument is updated; for each value
 *   not found, the corresponding argument is left unchanged.
 */

/* The following code is from Xlib, and is minimally modified, so we
 * can track any upstream changes if required. Don’t change this
 * code. Or if you do, put in a huge comment marking which thing
 * changed.
 */

static int
terminal_window_ReadInteger (char  *string,
                             char **NextString)
{
    register int Result = 0;
    int Sign = 1;

    if (*string == '+')
	string++;
    else if (*string == '-')
    {
	string++;
	Sign = -1;
    }
    for (; (*string >= '0') && (*string <= '9'); string++)
    {
	Result = (Result * 10) + (*string - '0');
    }
    *NextString = string;
    if (Sign >= 0)
	return (Result);
    else
	return (-Result);
}

/*
 * Bitmask returned by XParseGeometry(). Each bit tells if the corresponding
 * value (x, y, width, height) was found in the parsed string.
 */
#define NoValue         0x0000
#define XValue          0x0001
#define YValue          0x0002
#define WidthValue      0x0004
#define HeightValue     0x0008
#define XNegative       0x0010
#define YNegative       0x0020

static int
terminal_window_XParseGeometry (const char *string,
                                int *x, int *y,
                                unsigned int *width,
                                unsigned int *height)
{
	int mask = NoValue;
	register char *strind;
	unsigned int tempWidth = 0, tempHeight = 0;
	int tempX = 0, tempY = 0;
	char *nextCharacter;

	if ( (string == NULL) || (*string == '\0')) return(mask);
	if (*string == '=')
		string++;  /* ignore possible '=' at beg of geometry spec */

	strind = (char *)string;
	if (*strind != '+' && *strind != '-' && *strind != 'x') {
		tempWidth = terminal_window_ReadInteger(strind, &nextCharacter);
		if (strind == nextCharacter)
		    return (0);
		strind = nextCharacter;
		mask |= WidthValue;
	}

	if (*strind == 'x' || *strind == 'X') {
		strind++;
		tempHeight = terminal_window_ReadInteger(strind, &nextCharacter);
		if (strind == nextCharacter)
		    return (0);
		strind = nextCharacter;
		mask |= HeightValue;
	}

	if ((*strind == '+') || (*strind == '-')) {
		if (*strind == '-') {
			strind++;
			tempX = -terminal_window_ReadInteger(strind, &nextCharacter);
			if (strind == nextCharacter)
			    return (0);
			strind = nextCharacter;
			mask |= XNegative;

		}
		else
		{	strind++;
			tempX = terminal_window_ReadInteger(strind, &nextCharacter);
			if (strind == nextCharacter)
			    return(0);
			strind = nextCharacter;
		}
		mask |= XValue;
		if ((*strind == '+') || (*strind == '-')) {
			if (*strind == '-') {
				strind++;
				tempY = -terminal_window_ReadInteger(strind, &nextCharacter);
				if (strind == nextCharacter)
				    return(0);
				strind = nextCharacter;
				mask |= YNegative;

			}
			else
			{
				strind++;
				tempY = terminal_window_ReadInteger(strind, &nextCharacter);
				if (strind == nextCharacter)
				    return(0);
				strind = nextCharacter;
			}
			mask |= YValue;
		}
	}

	/* If strind isn't at the end of the string the it's an invalid
		geometry specification. */

	if (*strind != '\0') return (0);

	if (mask & XValue)
	    *x = tempX;
	if (mask & YValue)
	    *y = tempY;
	if (mask & WidthValue)
            *width = tempWidth;
	if (mask & HeightValue)
            *height = tempHeight;
	return (mask);
}

static int
find_tab_num_at_pos (GtkNotebook *nb,
                     int x,
                     int y)
{
    int page_num = 0;
    GtkWidget *page;
    graphene_rect_t bounds;

    while ((page = gtk_notebook_get_nth_page (nb, page_num)))
    {
        GtkWidget *tab;

        tab = gtk_notebook_get_tab_label (nb, page);
        g_return_val_if_fail (tab != NULL, -1);

        if (!gtk_widget_get_visible (tab))
        {
            page_num++;
            continue;
        }

        if (gtk_widget_compute_bounds (tab, GTK_WIDGET (nb), &bounds) &&
            x >= bounds.origin.x && x < bounds.origin.x + bounds.size.width &&
            y >= bounds.origin.y && y < bounds.origin.y + bounds.size.height)
            return page_num;

        page_num++;
    }

    return -1;
}

static void
terminal_set_profile_callback (GSimpleAction *action,
                               GVariant *parameter,
                               TerminalWindow *window)
{
    TerminalWindowPrivate *priv = window->priv;
    TerminalProfile *profile;
    GList *profiles;
    int index;

    if (priv->active_screen == NULL || parameter == NULL)
        return;

    index = g_variant_get_int32 (parameter);
    profiles = terminal_app_get_profile_list (terminal_app_get ());
    profile = (index >= 0 && (guint) index < g_list_length (profiles)) ?
              (TerminalProfile *) g_list_nth_data (profiles, index) : NULL;
    g_list_free (profiles);

    if (profile == NULL)
        return;

    if (_terminal_profile_get_forgotten (profile))
        return;

    g_signal_handlers_block_by_func (priv->active_screen, G_CALLBACK (profile_set_callback), window);
    terminal_screen_set_profile (priv->active_screen, profile);
    g_signal_handlers_unblock_by_func (priv->active_screen, G_CALLBACK (profile_set_callback), window);
}

static void
terminal_window_rebuild_new_terminal_menus (TerminalWindow *window)
{
    TerminalWindowPrivate *priv = window->priv;
    GList *profiles, *p;
    GMenu *menus[2];
    const char *actions[2];
    int mi;
    guint n;

    menus[0] = priv->new_window_profiles_menu;
    menus[1] = priv->new_tab_profiles_menu;
    actions[0] = "win.new-window-profile";
    actions[1] = "win.new-tab-profile";

    profiles = terminal_app_get_profile_list (terminal_app_get ());

    for (mi = 0; mi < 2; mi++)
    {
        GMenu *menu = menus[mi];

        g_menu_remove_all (menu);
        n = 0;
        for (p = profiles; p != NULL; p = p->next, n++)
        {
            TerminalProfile *profile = (TerminalProfile *) p->data;
            GMenuItem *item;
            char *label;
            GVariant *target;

            label = terminal_profile_menu_label (profile, n);
            item = g_menu_item_new (label, NULL);
            g_free (label);

            target = g_variant_new_int32 (n);
            g_menu_item_set_action_and_target_value (item, actions[mi], target);

            g_menu_append_item (menu, item);
        }
    }

    g_list_free (profiles);
}

static void
terminal_window_profile_for_index (TerminalWindow *window,
                                   int              index,
                                   TerminalProfile **profile_out)
{
    GList *profiles;

    *profile_out = NULL;
    if (index < 0)
        return;

    profiles = terminal_app_get_profile_list (terminal_app_get ());
    if ((guint) index < g_list_length (profiles))
        *profile_out = (TerminalProfile *) g_list_nth_data (profiles, index);
    g_list_free (profiles);
}

static char *
terminal_profile_menu_label (TerminalProfile *profile, int position)
{
    const char *name;
    char *label;

    name = terminal_profile_get_property_string (profile, TERMINAL_PROFILE_VISIBLE_NAME);
    if (name == NULL)
        name = "";

    label = g_strdup_printf ("_%d. %s", position + 1, name);
    return terminal_menu_text (label);
}

/* Rebuild the "Change Profile" menubar submenu and the right-click
 * popup "Profiles" submenu.  Items activate win.set-profile with the
 * profile's index in the app-wide profile list. */
static void
terminal_window_rebuild_profile_menus (TerminalWindow *window)
{
    TerminalWindowPrivate *priv = window->priv;
    GList *profiles, *p;
    GMenu *menus[2];
    guint n, mi;

    menus[0] = priv->profiles_menu;
    menus[1] = priv->popup_profiles_menu;

    profiles = terminal_app_get_profile_list (terminal_app_get ());

    for (mi = 0; mi < 2; mi++)
    {
        GMenu *menu = menus[mi];

        if (menu == NULL)
            continue;

        g_menu_remove_all (menu);
        n = 0;
        for (p = profiles; p != NULL; p = p->next, n++)
        {
            TerminalProfile *profile = (TerminalProfile *) p->data;
            GMenuItem *item;
            char *label;
            GVariant *target;

            label = terminal_profile_menu_label (profile, n);
            item = g_menu_item_new (label, NULL);
            g_free (label);

            target = g_variant_new_int32 (n);
            g_menu_item_set_action_and_target_value (item, "win.set-profile", target);

            g_menu_append_item (menu, item);
        }
    }

    g_list_free (profiles);
}

static void
profile_visible_name_notify_cb (TerminalProfile *profile,
                                GParamSpec *pspec,
                                gpointer data)
{
    TerminalWindow *window = TERMINAL_WINDOW (data);

    terminal_window_rebuild_profile_menus (window);
    terminal_window_rebuild_new_terminal_menus (window);
}

/* GTK4 GMenu items cannot display a checked/radio state, so there is
 * nothing to update when the active profile or encoding changes; the
 * functions are kept for symmetry with the other update hooks. */
static void
terminal_window_update_set_profile_menu_active_profile (TerminalWindow *window)
{
}

static void
terminal_window_update_encoding_menu_active_encoding (TerminalWindow *window)
{
}

static void
terminal_window_screen_update (TerminalWindow *window, GdkDisplay *display)
{
    TerminalWindowPrivate *priv = window->priv;
    TerminalScreen *screen = priv->active_screen;

    if (screen == NULL)
        return;

    terminal_window_update_copy_sensitivity (screen, window);
    terminal_window_update_zoom_sensitivity (window);
    terminal_window_update_search_sensitivity (screen, window);
    terminal_window_update_readonly_checkbox (window);
    terminal_window_update_tabs_menu_sensitivity (window);
    terminal_window_update_encoding_menu_active_encoding (window);
    terminal_window_update_set_profile_menu_active_profile (window);
    update_edit_menu (window);
}

static void
terminal_set_encoding_callback (GSimpleAction *action,
                                GVariant *parameter,
                                TerminalWindow *window)
{
    TerminalWindowPrivate *priv = window->priv;
    const char *charset;

    if (priv->active_screen == NULL || parameter == NULL)
        return;

    charset = g_variant_get_string (parameter, NULL);
    g_object_set (priv->active_screen, "encoding", charset, NULL);
}

static void
terminal_window_rebuild_encoding_menu (TerminalWindow *window)
{
    TerminalWindowPrivate *priv = window->priv;
    TerminalApp *app;
    GSList *encodings, *l;
    guint n = 0;

    if (priv->encodings_menu == NULL)
        return;

    g_menu_remove_all (priv->encodings_menu);

    app = terminal_app_get ();
    encodings = terminal_app_get_active_encodings (app);

    for (l = encodings; l != NULL; l = l->next)
    {
        TerminalEncoding *e = (TerminalEncoding *) l->data;
        GMenuItem *item;
        char *display_name;
        const char *enc_charset;
        GVariant *target;

        enc_charset = terminal_encoding_get_charset (e);
        display_name = g_strdup_printf ("%s (%s)", e->name, enc_charset);

        item = g_menu_item_new (display_name, NULL);
        g_free (display_name);

        target = g_variant_new_string (enc_charset);
        g_menu_item_set_action_and_target_value (item, "win.set-encoding", target);

        g_menu_append_item (priv->encodings_menu, item);
        n++;
    }

    if (n > 0)
    {
        GMenuItem *sep = g_menu_item_new (NULL, NULL);
        GMenuItem *add_item;
        char *label;

        g_menu_item_set_attribute (sep, "type", "s", "separator");
        g_menu_append_item (priv->encodings_menu, sep);

        label = terminal_menu_text (_("_Add or Remove…"));
        add_item = g_menu_item_new (label, "win.TerminalAddEncoding");
        g_free (label);
        g_menu_append_item (priv->encodings_menu, add_item);
    }

    g_slist_foreach (encodings, (GFunc) terminal_encoding_unref, NULL);
    g_slist_free (encodings);
}

static void
terminal_window_update_readonly_checkbox (TerminalWindow *window)
{
    TerminalWindowPrivate *priv = window->priv;
    VteTerminal *terminal;
    gboolean editable;

    if (priv->active_screen == NULL)
        return;

    terminal = VTE_TERMINAL (priv->active_screen);
    editable = vte_terminal_get_input_enabled (terminal);

    terminal_action_set_state (window, "TerminalReadOnly", !editable);
}

static void
terminal_size_to_cb (GSimpleAction *action,
                     GVariant *parameter,
                     TerminalWindow *window)
{
    TerminalWindowPrivate *priv = window->priv;
    const char *name;
    char *end = NULL;
    guint width, height;

    if (priv->active_screen == NULL || parameter == NULL)
        return;

    name = g_variant_get_string (parameter, NULL);
    width = g_ascii_strtoull (name, &end, 10);
    if (end == NULL || *end != 'x')
        return;
    height = g_ascii_strtoull (end + 1, &end, 10);
    if (end == NULL || *end != '\0')
        return;

    vte_terminal_set_size (VTE_TERMINAL (priv->active_screen), width, height);

    terminal_window_update_size (window, priv->active_screen, TRUE);
}

static void
terminal_window_update_size_to_menu (TerminalWindow *window)
{
    static const struct
    {
        guint grid_width;
        guint grid_height;
    } predefined_sizes[] =
    {
        { 80, 24 },
        { 80, 43 },
        { 132, 24 },
        { 132, 43 }
    };
    TerminalWindowPrivate *priv = window->priv;
    guint i;

    if (priv->size_to_menu == NULL)
        return;

    g_menu_remove_all (priv->size_to_menu);

    for (i = 0; i < G_N_ELEMENTS (predefined_sizes); ++i)
    {
        guint grid_width = predefined_sizes[i].grid_width;
        guint grid_height = predefined_sizes[i].grid_height;
        GMenuItem *item;
        char *display_name;
        char size_str[32];
        GVariant *target;

        g_snprintf (size_str, sizeof (size_str), "%ux%u", grid_width, grid_height);
        display_name = g_strdup_printf ("_%u. %ux%u", i + 1, grid_width, grid_height);

        item = g_menu_item_new (display_name, NULL);
        g_free (display_name);

        target = g_variant_new_string (size_str);
        g_menu_item_set_action_and_target_value (item, "win.size-to", target);

        g_menu_append_item (priv->size_to_menu, item);
    }
}

/* Actions stuff */

static void
terminal_window_update_copy_sensitivity (TerminalScreen *screen,
                                         TerminalWindow *window)
{
    TerminalWindowPrivate *priv = window->priv;
    gboolean can_copy;

    if (screen != priv->active_screen)
        return;

    can_copy = vte_terminal_get_has_selection (VTE_TERMINAL (screen));

    terminal_action_set_sensitive (window, "EditCopy", can_copy);
    terminal_action_set_sensitive (window, "PopupCopy", can_copy);

    if (can_copy && priv->copy_selection)
        terminal_window_copy_selection (window);
}

static void
terminal_window_update_zoom_sensitivity (TerminalWindow *window)
{
    TerminalWindowPrivate *priv = window->priv;
    TerminalScreen *screen;
    double current, zoom;

    screen = priv->active_screen;
    if (screen == NULL)
        return;

    current = terminal_screen_get_font_scale (screen);

    terminal_action_set_sensitive (window, "ViewZoomOut",
                                   find_smaller_zoom_factor (current, &zoom));
    terminal_action_set_sensitive (window, "ViewZoomIn",
                                   find_larger_zoom_factor (current, &zoom));
}

static void
terminal_window_update_search_sensitivity (TerminalScreen *screen,
        TerminalWindow *window)
{
    TerminalWindowPrivate *priv = window->priv;
    gboolean can_search;

    if (screen != priv->active_screen)
        return;

    can_search = vte_terminal_search_get_regex (VTE_TERMINAL (screen)) != NULL;

    terminal_action_set_sensitive (window, "SearchFindNext", can_search);
    terminal_action_set_sensitive (window, "SearchFindPrevious", can_search);
    terminal_action_set_sensitive (window, "SearchClearHighlight", can_search);
}

static void
update_edit_menu_cb_async (GdkClipboard  *clipboard,
                           GAsyncResult  *result,
                           gpointer       data)
{
    TerminalWindow *window = data;
    TerminalWindowPrivate *priv = window->priv;
    GdkContentFormats *formats;
    gboolean can_paste, can_paste_uris;

    formats = gdk_clipboard_get_formats (clipboard);

    can_paste = formats != NULL &&
                (gdk_content_formats_contain_mime_type (formats, "text/plain") ||
                 gdk_content_formats_contain_mime_type (formats, "UTF8_STRING") ||
                 gdk_content_formats_contain_mime_type (formats, "TEXT"));
    can_paste_uris = formats != NULL &&
                     gdk_content_formats_contain_mime_type (formats, "text/uri-list");

    terminal_action_set_sensitive (window, "EditPaste", can_paste);
    terminal_action_set_sensitive (window, "PopupPaste", can_paste);

    /* Paste-filenames is only shown when URIs are present */
    if (can_paste_uris != priv->clipboard_has_uris)
    {
        priv->clipboard_has_uris = can_paste_uris;
        terminal_window_rebuild_menubar (window);
    }
    terminal_action_set_sensitive (window, "EditPasteURIPaths", can_paste_uris);
    terminal_action_set_sensitive (window, "PopupPasteURIPaths", can_paste_uris);

}

static void
update_edit_menu(TerminalWindow *window)
{
    GdkClipboard *clipboard;

    clipboard = gdk_display_get_clipboard (gtk_widget_get_display (GTK_WIDGET (window)));
    update_edit_menu_cb_async (clipboard, NULL, window);
}

static void
screen_resize_window_cb (TerminalScreen *screen,
                         guint width,
                         guint height,
                         TerminalWindow* window)
{
    TerminalWindowPrivate *priv = window->priv;
    VteTerminal *terminal = VTE_TERMINAL (screen);
    GtkWidget *widget = GTK_WIDGET (screen);

    /* Don't do anything if we're maximised or fullscreened */
    {
        GtkWidget *toplevel = gtk_widget_get_ancestor (widget, GTK_TYPE_WINDOW);

        if (!gtk_widget_get_realized (widget) ||
            (toplevel != NULL &&
             (gtk_window_is_maximized (GTK_WINDOW (toplevel)) ||
              gtk_window_is_fullscreen (GTK_WINDOW (toplevel)))))
            return;
    }

    vte_terminal_set_size (terminal, width, height);

    if (screen != priv->active_screen)
        return;

    terminal_window_update_size (window, screen, TRUE);
}

static void
terminal_window_update_tabs_menu_sensitivity (TerminalWindow *window)
{
    TerminalWindowPrivate *priv = window->priv;
    GtkNotebook *notebook = GTK_NOTEBOOK (priv->notebook);
    int num_pages, page_num;
    gboolean not_first, not_last, show_tabs;

    if (priv->disposed)
        return;

    num_pages = gtk_notebook_get_n_pages (notebook);
    page_num = gtk_notebook_get_current_page (notebook);
    not_first = page_num > 0;
    not_last = page_num + 1 < num_pages;
    show_tabs = num_pages > 1;

    /* Hide the tabs menu in single-tab windows */
    if (show_tabs != priv->tabs_menu_visible)
    {
        priv->tabs_menu_visible = show_tabs;
        terminal_window_rebuild_menubar (window);
    }

    /* NOTE: We always make next/prev actions sensitive except in
     * single-tab windows, so the corresponding shortcut key escape code
     * isn't sent to the terminal. See bug #453193 and bug #138609.
     * This also makes tab cycling work, bug #92139.
     */
    terminal_action_set_sensitive (window, "TabsPrevious", show_tabs);
    terminal_action_set_sensitive (window, "TabsNext", show_tabs);
    terminal_action_set_sensitive (window, "TabsMoveLeft", not_first);
    terminal_action_set_sensitive (window, "TabsMoveRight", not_last);
    terminal_action_set_sensitive (window, "TabsDetach", show_tabs);
    terminal_action_set_sensitive (window, "FileCloseTab", show_tabs);
    terminal_action_set_sensitive (window, "PopupCloseTab", show_tabs);
    terminal_action_set_sensitive (window, "PopupCloseWindow", !show_tabs);
}

static void
update_tab_visibility (TerminalWindow *window,
                       int             change)
{
    TerminalWindowPrivate *priv = window->priv;
    gboolean show_tabs;
    guint num;

    num = gtk_notebook_get_n_pages (GTK_NOTEBOOK (priv->notebook));

    show_tabs = (num + change) > 1;
    gtk_notebook_set_show_tabs (GTK_NOTEBOOK (priv->notebook), show_tabs);
}

static GtkNotebook *
handle_tab_droped_on_desktop (GtkNotebook *source_notebook,
                              GtkWidget   *container,
                              gint         x,
                              gint         y,
                              gpointer     data)
{
    TerminalWindow *source_window;
    TerminalWindow *new_window;
    TerminalWindowPrivate *new_priv;

    source_window = TERMINAL_WINDOW (gtk_widget_get_ancestor (GTK_WIDGET (source_notebook), GTK_TYPE_WINDOW));
    g_return_val_if_fail (TERMINAL_IS_WINDOW (source_window), NULL);

    new_window = terminal_app_new_window (terminal_app_get (),
                                          gtk_widget_get_display (GTK_WIDGET (source_window)));
    new_priv = new_window->priv;
    new_priv->present_on_insert = TRUE;

    update_tab_visibility (source_window, -1);
    update_tab_visibility (new_window, +1);

    return GTK_NOTEBOOK (new_priv->notebook);
}

/* Terminal screen popup menu handling */

static void
popup_open_hyperlink_callback (GSimpleAction *action,
					   GVariant *parameter,
                               TerminalWindow *window)
{
    TerminalWindowPrivate *priv = window->priv;
    TerminalScreenPopupInfo *info = priv->popup_info;

    if (info == NULL)
        return;

    terminal_util_open_url (GTK_WIDGET (window), info->hyperlink, FLAVOR_AS_IS,
                            0 /* FIXME event time */);
}

static void
popup_copy_hyperlink_callback (GSimpleAction *action,
					   GVariant *parameter,
                               TerminalWindow *window)
{
    TerminalWindowPrivate *priv = window->priv;
    TerminalScreenPopupInfo *info = priv->popup_info;
    GdkClipboard *clipboard;

    if (info == NULL)
        return;

    if (info->hyperlink == NULL)
        return;

    clipboard = gdk_display_get_clipboard (gtk_widget_get_display (GTK_WIDGET (window)));
    gdk_clipboard_set_text (clipboard, info->hyperlink);
}

static void
popup_open_url_callback (GSimpleAction *action,
					   GVariant *parameter,
                         TerminalWindow *window)
{
    TerminalWindowPrivate *priv = window->priv;
    TerminalScreenPopupInfo *info = priv->popup_info;

    if (info == NULL)
        return;

    terminal_util_open_url (GTK_WIDGET (window), info->url, info->flavor,
                            0 /* FIXME event time */);
}

static void
popup_copy_url_callback (GSimpleAction *action,
					   GVariant *parameter,
                         TerminalWindow *window)
{
    TerminalWindowPrivate *priv = window->priv;
    TerminalScreenPopupInfo *info = priv->popup_info;
    GdkClipboard *clipboard;

    if (info == NULL)
        return;

    if (info->url == NULL)
        return;

    clipboard = gdk_display_get_clipboard (gtk_widget_get_display (GTK_WIDGET (window)));
    gdk_clipboard_set_text (clipboard, info->url);
}

static void
popup_leave_fullscreen_callback (GSimpleAction *action,
					   GVariant *parameter,
                                 TerminalWindow *window)
{
    gtk_window_unfullscreen (GTK_WINDOW (window));
}

static void
terminal_window_dialog_destroyed_cb (GtkWidget *dialog, gpointer data)
{
    GtkWidget **slot = data;

    if (*slot != dialog)
        return;

    *slot = NULL;
    g_object_unref (dialog);
}

static void
remove_popup_info (TerminalWindow *window)
{
    TerminalWindowPrivate *priv = window->priv;

    if (priv->remove_popup_info_idle != 0)
    {
        g_source_remove (priv->remove_popup_info_idle);
        priv->remove_popup_info_idle = 0;
    }

    if (priv->popup_info != NULL)
    {
        terminal_screen_popup_info_unref (priv->popup_info);
        priv->popup_info = NULL;
    }
}

static gboolean
idle_remove_popup_info (TerminalWindow *window)
{
    TerminalWindowPrivate *priv = window->priv;

    priv->remove_popup_info_idle = 0;
    remove_popup_info (window);
    return FALSE;
}

static void
unset_popup_info (TerminalWindow *window)
{
    TerminalWindowPrivate *priv = window->priv;

    /* Unref the event from idle since we still need it
     * from the action callbacks which will run before idle.
     */
    if (priv->remove_popup_info_idle == 0 &&
            priv->popup_info != NULL)
    {
        priv->remove_popup_info_idle =
            g_idle_add ((GSourceFunc) idle_remove_popup_info, window);
    }
}

static void
popup_menu_closed_cb (GtkPopover *popover,
                      TerminalWindow *window)
{
    g_signal_handlers_disconnect_by_func
        (popover, G_CALLBACK (popup_menu_closed_cb), window);

    unset_popup_info (window);
}

static void
terminal_window_popup_item (GMenu *menu,
                            const char *label,
                            const char *action,
                            gboolean sensitive)
{
    GMenuItem *item;
    char *text;

    text = terminal_menu_text (label);
    item = g_menu_item_new (text, action);
    g_free (text);

    if (!sensitive)
        g_menu_item_set_attribute (item, "action.enabled", "b", FALSE);

    g_menu_append_item (menu, item);
}

static void
terminal_window_popup_separator (GMenu *menu)
{
    GMenuItem *sep = g_menu_item_new (NULL, NULL);

    g_menu_item_set_attribute (sep, "type", "s", "separator");
    g_menu_append_item (menu, sep);
}

static void
popup_clipboard_formats_received_cb (GdkClipboard *clipboard,
                                     GAsyncResult *result,
                                     TerminalScreenPopupInfo *info)
{
    TerminalWindow *window = info->window;
    TerminalWindowPrivate *priv = window->priv;
    TerminalScreen *screen = info->screen;
    GdkContentFormats *formats;
    gboolean can_paste, can_paste_uris, show_hyperlink, show_link;
    gboolean show_email_link, show_call_link, show_input_method_menu;
    int n_pages;
    GMenu *menu;
    GdkRectangle rect;

    formats = gdk_clipboard_get_formats (clipboard);

    can_paste = formats != NULL &&
                (gdk_content_formats_contain_mime_type (formats, "text/plain") ||
                 gdk_content_formats_contain_mime_type (formats, "UTF8_STRING") ||
                 gdk_content_formats_contain_mime_type (formats, "TEXT"));
    can_paste_uris = formats != NULL &&
                     gdk_content_formats_contain_mime_type (formats, "text/uri-list");

    if (!gtk_widget_get_realized (GTK_WIDGET (screen)))
    {
        terminal_screen_popup_info_unref (info);
        return;
    }

    /* Now we know that the screen is realized, we know that the window is still alive */
    remove_popup_info (window);

    priv->popup_info = info; /* adopt the ref added when requesting the clipboard */

    n_pages = gtk_notebook_get_n_pages (GTK_NOTEBOOK (priv->notebook));

    show_hyperlink = info->hyperlink != NULL;
    show_link = !show_hyperlink && info->url != NULL && (info->flavor == FLAVOR_AS_IS || info->flavor == FLAVOR_DEFAULT_TO_HTTP || info->flavor == FLAVOR_DEFAULT_TO_FTP);
    show_email_link = !show_hyperlink && info->url != NULL && info->flavor == FLAVOR_EMAIL;
    show_call_link = !show_hyperlink && info->url != NULL && info->flavor == FLAVOR_VOIP_CALL;

    g_object_get (gtk_widget_get_settings (GTK_WIDGET (window)),
                  "gtk-show-input-method-menu", &show_input_method_menu,
                  NULL);

    /* Build the popup menu model */
    menu = g_menu_new ();

    if (show_hyperlink)
    {
        terminal_window_popup_item (menu, N_("_Open Hyperlink"), "win.PopupOpenHyperlink", TRUE);
        terminal_window_popup_item (menu, N_("_Copy Hyperlink Address"), "win.PopupCopyHyperlinkAddress", TRUE);
        terminal_window_popup_separator (menu);
    }
    if (show_email_link)
    {
        terminal_window_popup_item (menu, N_("_Send Mail To…"), "win.PopupSendEmail", TRUE);
        terminal_window_popup_item (menu, N_("_Copy E-mail Address"), "win.PopupCopyEmailAddress", TRUE);
        terminal_window_popup_separator (menu);
    }
    if (show_call_link)
    {
        terminal_window_popup_item (menu, N_("C_all To…"), "win.PopupCall", TRUE);
        terminal_window_popup_item (menu, N_("_Copy Call Address"), "win.PopupCopyCallAddress", TRUE);
        terminal_window_popup_separator (menu);
    }
    if (show_link)
    {
        terminal_window_popup_item (menu, N_("_Open Link"), "win.PopupOpenLink", TRUE);
        terminal_window_popup_item (menu, N_("_Copy Link Address"), "win.PopupCopyLinkAddress", TRUE);
        terminal_window_popup_separator (menu);
    }

    terminal_window_popup_item (menu, N_("Open _Terminal"), "win.PopupNewTerminal", TRUE);
    terminal_window_popup_item (menu, N_("Open Ta_b"), "win.PopupNewTab", TRUE);
    terminal_window_popup_separator (menu);

    if (n_pages > 1)
        terminal_window_popup_item (menu, N_("C_lose Tab"), "win.PopupCloseTab", TRUE);
    else
        terminal_window_popup_item (menu, N_("C_lose Window"), "win.PopupCloseWindow", TRUE);
    terminal_window_popup_separator (menu);

    terminal_window_popup_item (menu, N_("_Copy"), "win.PopupCopy",
                                vte_terminal_get_has_selection (VTE_TERMINAL (screen)));
    terminal_window_popup_item (menu, N_("_Paste"), "win.PopupPaste", can_paste);
    if (can_paste_uris)
        terminal_window_popup_item (menu, N_("Paste _Filenames"), "win.PopupPasteURIPaths", TRUE);
    terminal_window_popup_separator (menu);

    /* Profiles submenu */
    if (priv->popup_profiles_menu != NULL &&
        g_menu_model_get_n_items (G_MENU_MODEL (priv->popup_profiles_menu)) > 0)
    {
        GMenuItem *profiles_item;
        char *label;

        label = terminal_menu_text (N_("P_rofiles"));
        profiles_item = g_menu_item_new_submenu (label,
                                                 G_MENU_MODEL (priv->popup_profiles_menu));
        g_free (label);
        g_menu_append_item (menu, profiles_item);
    }

    terminal_window_popup_item (menu, N_("Show _Menubar"), "win.ViewMenubar", TRUE);

    if (gtk_window_is_fullscreen (GTK_WINDOW (window)))
        terminal_window_popup_item (menu, N_("L_eave Full Screen"), "win.PopupLeaveFullscreen", TRUE);

    if (show_input_method_menu)
        terminal_window_popup_item (menu, N_("_Input Methods"), NULL, TRUE);

    /* Show the popover at the pointer position */
    if (priv->popup_popover == NULL)
    {
        priv->popup_popover = gtk_popover_menu_new_from_model (NULL);
        gtk_widget_set_parent (priv->popup_popover, GTK_WIDGET (window));
        g_signal_connect (priv->popup_popover, "closed",
                          G_CALLBACK (popup_menu_closed_cb), window);
    }

    gtk_popover_menu_set_menu_model (GTK_POPOVER_MENU (priv->popup_popover),
                                     G_MENU_MODEL (menu));
    g_object_unref (menu);

    {
        double x = info->x;
        double y = info->y;
        double dest_x;
        double dest_y;

        if (gtk_widget_translate_coordinates (GTK_WIDGET (info->screen),
                                              GTK_WIDGET (window),
                                              x, y, &dest_x, &dest_y))
        {
            rect.x = (int) dest_x;
            rect.y = (int) dest_y;
        }
        else
        {
            rect.x = info->x;
            rect.y = info->y;
        }
    }
    rect.width = 1;
    rect.height = 1;
    gtk_popover_set_pointing_to (GTK_POPOVER (priv->popup_popover), &rect);
    gtk_popover_popup (GTK_POPOVER (priv->popup_popover));
}

static void
screen_show_popup_menu_callback (TerminalScreen *screen,
                                 TerminalScreenPopupInfo *info,
                                 TerminalWindow *window)
{
    GdkClipboard *clipboard;

    g_return_if_fail (info->window == window);

    clipboard = gdk_display_get_clipboard (gtk_widget_get_display (GTK_WIDGET (window)));
    popup_clipboard_formats_received_cb (clipboard, NULL,
                                         terminal_screen_popup_info_ref (info));
}

static gboolean
screen_match_clicked_cb (TerminalScreen *screen,
                         const char *url,
                         int url_flavor,
                         guint state,
                         TerminalWindow *window)
{
    TerminalWindowPrivate *priv = window->priv;

    if (screen != priv->active_screen)
        return FALSE;

    switch (url_flavor)
    {
#ifdef ENABLE_SKEY
    case FLAVOR_SKEY:
        terminal_skey_do_popup (GTK_WINDOW (window), screen, url);
        break;
#endif
    default:
        gtk_widget_grab_focus (GTK_WIDGET (screen));
        terminal_util_open_url (GTK_WIDGET (window), url, url_flavor,
                                0 /* FIXME event time */);
        break;
    }

    return TRUE;
}

static void
screen_close_cb (TerminalScreen *screen,
                 TerminalWindow *window)
{
    terminal_window_remove_screen (window, screen);
}

/*****************************************/

#ifdef Nexaris_ENABLE_DEBUG
static void
terminal_window_size_allocate_cb (GtkWidget *widget,
                                  GtkAllocation *allocation)
{
    _terminal_debug_print (TERMINAL_DEBUG_GEOMETRY,
                           "[window %p] size-alloc result %d : %d at (%d, %d)\n",
                           widget,
                           allocation->width, allocation->height,
                           allocation->x, allocation->y);
}
#endif /* Nexaris_ENABLE_DEBUG */

static void
terminal_window_realize (GtkWidget *widget)
{
    TerminalWindow *window = TERMINAL_WINDOW (widget);
    TerminalWindowPrivate *priv = window->priv;

    _terminal_debug_print (TERMINAL_DEBUG_GEOMETRY,
                           "[window %p] realize, size %d : %d\n",
                           widget,
                           gtk_widget_get_width (widget),
                           gtk_widget_get_height (widget));

    GTK_WIDGET_CLASS (terminal_window_parent_class)->realize (widget);

    /* Need to do this now since this requires the window to be realized */
    if (priv->active_screen != NULL)
        sync_screen_icon_title (priv->active_screen, NULL, window);
}

static void
terminal_window_snapshot (GtkWidget   *widget,
                          GtkSnapshot *snapshot)
{
	TerminalWindow *window = TERMINAL_WINDOW (widget);
	TerminalWindowPrivate *priv = window->priv;
	GtkWidget *child;
	graphene_rect_t child_bounds;

	if (priv->active_screen != NULL &&
	    gtk_widget_compute_bounds (child = gtk_window_get_child (GTK_WINDOW (widget)),
	                               widget, &child_bounds))
	{
		TerminalProfile *profile = terminal_screen_get_profile (priv->active_screen);
		const GdkRGBA *bg_rgba;
		GdkRGBA bg;

		bg_rgba = (const GdkRGBA *) terminal_profile_get_property_boxed (profile, TERMINAL_PROFILE_BACKGROUND_COLOR);
		if (bg_rgba != NULL)
		{
			bg = *bg_rgba;
		}
		else
		{
			gtk_widget_get_color (widget, &bg);
		}

		if (terminal_profile_get_property_enum (profile, TERMINAL_PROFILE_BACKGROUND_TYPE)
		    == TERMINAL_BACKGROUND_TRANSPARENT)
		{
			bg.alpha = terminal_profile_get_property_double (profile, TERMINAL_PROFILE_BACKGROUND_DARKNESS);
		}

		gtk_snapshot_save (snapshot);
		gtk_snapshot_translate (snapshot, &GRAPHENE_POINT_INIT (child_bounds.origin.x, child_bounds.origin.y));
		gtk_snapshot_append_color (snapshot, &bg,
		                           &GRAPHENE_RECT_INIT (0, 0,
		                                                child_bounds.size.width,
		                                                child_bounds.size.height));
		gtk_snapshot_restore (snapshot);
	}

    GTK_WIDGET_CLASS (terminal_window_parent_class)->snapshot (widget, snapshot);
}

static void
terminal_window_profile_list_changed_cb (TerminalApp *app,
        TerminalWindow *window)
{
    terminal_window_rebuild_profile_menus (window);
    terminal_window_rebuild_new_terminal_menus (window);
}

static void
terminal_window_encoding_list_changed_cb (TerminalApp *app,
        TerminalWindow *window)
{
    terminal_window_rebuild_encoding_menu (window);
}


/* GTK4 menu/action helpers */

static GAction *terminal_window_lookup_action (TerminalWindow *window,
                                               const char   *name);

static char *
terminal_menu_text (const char *text)
{
    /* GTK4 menus do not render mnemonics; strip the underscores */
    char *result = g_strdup (text);
    char *p = result;

    while (*p != '\0')
    {
        if (*p == '_')
            memmove (p, p + 1, strlen (p));
        else
            p++;
    }

    return result;
}

static void
terminal_action_set_sensitive (TerminalWindow *window,
                               const char     *name,
                               gboolean         sensitive)
{
    GAction *action = terminal_window_lookup_action (window, name);

    if (action != NULL)
        g_object_set (action, "enabled", sensitive, NULL);
}

static void
terminal_action_set_state (TerminalWindow *window,
                           const char     *name,
                           gboolean         active)
{
    GAction *action = terminal_window_lookup_action (window, name);

    if (action != NULL)
        g_simple_action_set_state (G_SIMPLE_ACTION (action),
                                   g_variant_new_boolean (active));
}

static GAction *
terminal_window_lookup_action (TerminalWindow *window,
                               const char     *name)
{
    TerminalWindowPrivate *priv = window->priv;

    return g_action_map_lookup_action (G_ACTION_MAP (priv->action_group), name);
}

/* Convert a GTK-style accelerator string ("<shift><control>N") into
 * the format accepted by gtk_shortcut_trigger_parse_string(). */
static char *
terminal_accel_to_trigger_string (const char *accel)
{
    GString *str;
    const char *p;
    const char *key = NULL;
    GdkModifierType mods = 0;
    guint keyval;
    const char *key_name;
    char key_lower[64];

    str = g_string_new (NULL);
    p = accel;

    while (*p != '\0')
    {
        const char *end;
        char *part;
        gsize len;

        if (*p == '<')
        {
            end = strchr (p, '>');
            if (end == NULL)
                break;
            len = end - p - 1;
            part = g_strndup (p + 1, len);

            if (g_ascii_strcasecmp (part, "shift") == 0)
                mods |= GDK_SHIFT_MASK;
            else if (g_ascii_strcasecmp (part, "control") == 0 ||
                     g_ascii_strcasecmp (part, "ctrl") == 0)
                mods |= GDK_CONTROL_MASK;
            else if (g_ascii_strcasecmp (part, "alt") == 0 ||
                     g_ascii_strcasecmp (part, "mod1") == 0)
                mods |= GDK_ALT_MASK;
            else if (g_ascii_strcasecmp (part, "mod2") == 0 ||
                     g_ascii_strcasecmp (part, "meta") == 0)
                mods |= GDK_META_MASK;
            else if (g_ascii_strcasecmp (part, "mod4") == 0 ||
                     g_ascii_strcasecmp (part, "super") == 0)
                mods |= GDK_SUPER_MASK;
            else if (g_ascii_strcasecmp (part, "lock") == 0)
                mods |= GDK_LOCK_MASK;

            g_free (part);
            p = end + 1;
        }
        else
        {
            key = p;
            break;
        }
    }

    if (mods & GDK_SHIFT_MASK)   g_string_append (str, "<Shift>");
    if (mods & GDK_CONTROL_MASK) g_string_append (str, "<Control>");
    if (mods & GDK_ALT_MASK)     g_string_append (str, "<Alt>");
    if (mods & GDK_META_MASK)    g_string_append (str, "<Meta>");
    if (mods & GDK_SUPER_MASK)   g_string_append (str, "<Super>");

    if (key != NULL)
    {
        keyval = gdk_keyval_from_name (key);
        if (keyval == GDK_KEY_VoidSymbol && strlen (key) == 1)
            keyval = (guint32) g_ascii_tolower ((guchar) *key);

        key_name = gdk_keyval_name (keyval);
        if (key_name == NULL)
            key_name = key;

        /* shortcut trigger strings want lower-case single letters */
        g_strlcpy (key_lower, key_name, sizeof (key_lower));
        if (strlen (key_lower) == 1)
            key_lower[0] = g_ascii_tolower (key_lower[0]);

        g_string_append (str, key_lower);
    }

    return g_string_free (str, FALSE);
}

static void
terminal_window_add_shortcut (TerminalWindow *window,
                              const char     *action_name,
                              const char     *accel)
{
    TerminalWindowPrivate *priv = window->priv;
    char *trigger_str;
    char *full_action;
    GtkShortcutTrigger *trigger;
    GtkShortcut *shortcut;

    if (accel == NULL || accel[0] == '\0')
        return;

    trigger_str = terminal_accel_to_trigger_string (accel);
    trigger = gtk_shortcut_trigger_parse_string (trigger_str);
    g_free (trigger_str);

    if (trigger == NULL)
        return;

    full_action = g_strconcat ("win.", action_name, NULL);
    {
        /* gtk_shortcut_new() takes ownership of trigger and action */
        GtkShortcutAction *shortcut_action = gtk_named_action_new (full_action);
        shortcut = gtk_shortcut_new (trigger, shortcut_action);
    }
    /* the controller owns the shortcut; managed_shortcuts tracks it
     * (borrowed) so it can be removed again on resync */
    gtk_shortcut_controller_add_shortcut (priv->shortcut_controller, shortcut);
    g_ptr_array_add (priv->managed_shortcuts, shortcut);

    g_free (full_action);
}

/* GtkShortcutFunc for goto-tab shortcuts: activates the parameterized
 * "win.goto-tab" GAction with the tab index carried as user_data. */
static gboolean
terminal_window_goto_tab_shortcut_cb (GtkWidget *widget,
                                      GVariant  *args,
                                      gpointer   user_data)
{
    TerminalWindow *window = TERMINAL_WINDOW (widget);
    TerminalWindowPrivate *priv = window->priv;
    GAction *action;
    GVariant *param;

    action = g_action_map_lookup_action (G_ACTION_MAP (priv->action_group),
                                         "goto-tab");
    if (action == NULL)
        return FALSE;

    param = g_variant_new_uint32 (GPOINTER_TO_UINT (user_data));
    g_action_activate (action, param);
    g_variant_unref (param);

    return TRUE;
}

/* Add a goto-tab shortcut with the given accelerator string and a
 * zero-based tab index argument. */
static void
terminal_window_add_goto_tab_shortcut (TerminalWindow *window,
                                       guint             tab_index,
                                       const char       *accel)
{
    TerminalWindowPrivate *priv = window->priv;
    char *trigger_str;
    GtkShortcutTrigger *trigger;
    GtkShortcut *shortcut;

    if (accel == NULL || accel[0] == '\0')
        return;

    trigger_str = terminal_accel_to_trigger_string (accel);
    trigger = gtk_shortcut_trigger_parse_string (trigger_str);
    g_free (trigger_str);

    if (trigger == NULL)
        return;

    {
        /* gtk_shortcut_new() takes ownership of trigger and action */
        GtkShortcutAction *shortcut_action =
            gtk_callback_action_new (terminal_window_goto_tab_shortcut_cb,
                                     GINT_TO_POINTER (tab_index), NULL);
        shortcut = gtk_shortcut_new (trigger, shortcut_action);
    }
    /* the controller owns the shortcut; managed_shortcuts tracks it
     * (borrowed) so it can be removed again on resync */
    gtk_shortcut_controller_add_shortcut (priv->shortcut_controller, shortcut);
    g_ptr_array_add (priv->managed_shortcuts, shortcut);
}

/* Rebuild all keybinding-driven shortcuts from the GSettings
 * keybindings (falling back to the static accel strings for actions
 * not covered by the keybindings schema). */
static void
terminal_window_sync_keybinding_shortcuts (TerminalWindow *window)
{
    TerminalWindowPrivate *priv = window->priv;
    guint i;

    for (i = 0; i < priv->managed_shortcuts->len; i++)
    {
        GtkShortcut *shortcut = g_ptr_array_index (priv->managed_shortcuts, i);
        gtk_shortcut_controller_remove_shortcut (priv->shortcut_controller, shortcut);
        g_object_unref (shortcut); /* ownership returned by remove_shortcut() */
    }
    g_ptr_array_set_size (priv->managed_shortcuts, 0);

    for (i = 0; i < priv->n_menu_entries; i++)
    {
        const char *accel = NULL;

        if (priv->menu_entries[i].callback == NULL)
            continue;

        if (terminal_accels_lookup (priv->menu_entries[i].name, &accel))
        {
            if (accel != NULL)
                terminal_window_add_shortcut (window, priv->menu_entries[i].name, accel);
        }
        else
        {
            terminal_window_add_shortcut (window, priv->menu_entries[i].name,
                                          priv->menu_entries[i].accel);
        }
    }

    for (i = 0; i < priv->n_toggle_menu_entries; i++)
    {
        const char *accel = NULL;

        if (priv->toggle_menu_entries[i].callback == NULL)
            continue;

        if (terminal_accels_lookup (priv->toggle_menu_entries[i].name, &accel))
        {
            if (accel != NULL)
                terminal_window_add_shortcut (window, priv->toggle_menu_entries[i].name, accel);
        }
        else
        {
            terminal_window_add_shortcut (window, priv->toggle_menu_entries[i].name,
                                          priv->toggle_menu_entries[i].accel);
        }
    }

    for (i = 0; i < 12; i++)
    {
        const char *accel = terminal_accels_get_tab_switch_accel (i);

        if (accel != NULL)
            terminal_window_add_goto_tab_shortcut (window, i, accel);
    }
}

static void
terminal_window_keybindings_changed_cb (GSettings   *settings,
                                        const gchar *key,
                                        TerminalWindow *window)
{
    terminal_window_sync_keybinding_shortcuts (window);
}

static void
terminal_window_add_action (TerminalWindow *window,
                            const char     *name,
                            GCallback        callback,
                            gboolean         is_toggle)
{
    TerminalWindowPrivate *priv = window->priv;
    GSimpleAction *action;

    if (is_toggle)
        action = g_simple_action_new_stateful (name, NULL,
                                               g_variant_new_boolean (FALSE));
    else
        action = g_simple_action_new (name, NULL);

    if (callback != NULL)
        g_signal_connect (action, "activate", callback, window);

    g_action_map_add_action (G_ACTION_MAP (priv->action_group),
                             G_ACTION (action));
    g_object_unref (action);
}


static GMenuItem *
terminal_menu_item (const char *label,
                    const char *action)
{
    GMenuItem *item;
    char *text = terminal_menu_text (_(label));

    item = g_menu_item_new (text, action);
    g_free (text);
    return item;
}

static GMenuItem *
terminal_menu_separator (void)
{
    GMenuItem *item = g_menu_item_new (NULL, NULL);

    g_menu_item_set_attribute (item, "type", "s", "separator");
    return item;
}

static void
terminal_window_build_menus (TerminalWindow *window)
{
    TerminalWindowPrivate *priv = window->priv;
    GList *profiles;
    gboolean single_profile;
    gboolean show_tabs;

    profiles = terminal_app_get_profile_list (terminal_app_get ());
    single_profile = !profiles || profiles->next == NULL;
    show_tabs = gtk_notebook_get_n_pages (GTK_NOTEBOOK (priv->notebook)) > 1;
    g_list_free (profiles);

    /* ---- File menu ---- */
    g_menu_remove_all (priv->file_menu);

    if (single_profile)
    {
        g_menu_append_item (priv->file_menu,
                            terminal_menu_item (N_("Open _Terminal"), "win.FileNewWindow"));
        g_menu_append_item (priv->file_menu,
                            terminal_menu_item (N_("Open Ta_b"), "win.FileNewTab"));
    }
    else
    {
        g_menu_append_item (priv->file_menu,
                            terminal_menu_item (N_("Open _Terminal"), "win.FileNewWindow"));
        g_menu_append_submenu (priv->file_menu,
                               terminal_menu_text (_("Open _Terminal")),
                               G_MENU_MODEL (priv->new_window_profiles_menu));
        g_menu_append_item (priv->file_menu,
                            terminal_menu_item (N_("Open Ta_b"), "win.FileNewTab"));
        g_menu_append_submenu (priv->file_menu,
                               terminal_menu_text (_("Open Ta_b")),
                               G_MENU_MODEL (priv->new_tab_profiles_menu));
    }

    g_menu_append_item (priv->file_menu, terminal_menu_separator ());
#ifndef ENABLE_SAVE
    /* FileSaveContents is hidden in stable builds */
#else
    g_menu_append_item (priv->file_menu,
                        terminal_menu_item (N_("_Save Contents"), "win.FileSaveContents"));
#endif
    g_menu_append_item (priv->file_menu, terminal_menu_separator ());
    g_menu_append_item (priv->file_menu,
                        terminal_menu_item (N_("C_lose Tab"), "win.FileCloseTab"));
    g_menu_append_item (priv->file_menu,
                        terminal_menu_item (N_("_Close Window"), "win.FileCloseWindow"));

    /* ---- Edit menu ---- */
    g_menu_remove_all (priv->edit_menu);
    g_menu_append_item (priv->edit_menu,
                        terminal_menu_item (N_("_Copy"), "win.EditCopy"));
    g_menu_append_item (priv->edit_menu,
                        terminal_menu_item (N_("_Paste"), "win.EditPaste"));
    if (priv->clipboard_has_uris)
        g_menu_append_item (priv->edit_menu,
                            terminal_menu_item (N_("Paste _Filenames"), "win.EditPasteURIPaths"));
    g_menu_append_item (priv->edit_menu, terminal_menu_separator ());
    g_menu_append_item (priv->edit_menu,
                        terminal_menu_item (N_("Select _All"), "win.EditSelectAll"));
    g_menu_append_item (priv->edit_menu, terminal_menu_separator ());
    g_menu_append_item (priv->edit_menu,
                        terminal_menu_item (N_("P_rofiles…"), "win.EditProfiles"));
    g_menu_append_item (priv->edit_menu,
                        terminal_menu_item (N_("_Keyboard Shortcuts…"), "win.EditKeybindings"));
    g_menu_append_item (priv->edit_menu,
                        terminal_menu_item (N_("Pr_ofile Preferences"), "win.EditCurrentProfile"));

    /* ---- View menu ---- */
    g_menu_remove_all (priv->view_menu);
    g_menu_append_item (priv->view_menu,
                        terminal_menu_item (N_("Show _Menubar"), "win.ViewMenubar"));
    g_menu_append_item (priv->view_menu,
                        terminal_menu_item (N_("_Full Screen"), "win.ViewFullscreen"));
    g_menu_append_item (priv->view_menu, terminal_menu_separator ());
    g_menu_append_item (priv->view_menu,
                        terminal_menu_item (N_("Zoom _In"), "win.ViewZoomIn"));
    g_menu_append_item (priv->view_menu,
                        terminal_menu_item (N_("Zoom _Out"), "win.ViewZoomOut"));
    g_menu_append_item (priv->view_menu,
                        terminal_menu_item (N_("_Normal Size"), "win.ViewZoom100"));

    /* ---- Search menu ---- */
    g_menu_remove_all (priv->search_menu);
    g_menu_append_item (priv->search_menu,
                        terminal_menu_item (N_("_Find..."), "win.SearchFind"));
    g_menu_append_item (priv->search_menu,
                        terminal_menu_item (N_("Find Ne_xt"), "win.SearchFindNext"));
    g_menu_append_item (priv->search_menu,
                        terminal_menu_item (N_("Find Pre_vious"), "win.SearchFindPrevious"));

    /* ---- Terminal menu ---- */
    g_menu_remove_all (priv->terminal_menu);
    g_menu_append_submenu (priv->terminal_menu,
                           terminal_menu_text (_("Change _Profile")),
                           G_MENU_MODEL (priv->profiles_menu));
    g_menu_append_item (priv->terminal_menu,
                        terminal_menu_item (N_("_Set Title…"), "win.TerminalSetTitle"));
    g_menu_append_submenu (priv->terminal_menu,
                           terminal_menu_text (_("Set _Character Encoding")),
                           G_MENU_MODEL (priv->encodings_menu));
    g_menu_append_item (priv->terminal_menu,
                        terminal_menu_item (N_("_Read Only"), "win.TerminalReadOnly"));
    g_menu_append_item (priv->terminal_menu, terminal_menu_separator ());
    g_menu_append_item (priv->terminal_menu,
                        terminal_menu_item (N_("_Reset"), "win.TerminalReset"));
    g_menu_append_item (priv->terminal_menu,
                        terminal_menu_item (N_("Reset and C_lear"), "win.TerminalResetClear"));
    g_menu_append_item (priv->terminal_menu, terminal_menu_separator ());
    if (priv->size_to_menu != NULL)
        g_menu_append_submenu (priv->terminal_menu,
                               terminal_menu_text (_("_Size to")),
                               G_MENU_MODEL (priv->size_to_menu));

    /* ---- Tabs menu ---- */
    g_menu_remove_all (priv->tabs_menu_model);
    g_menu_append_item (priv->tabs_menu_model,
                        terminal_menu_item (N_("_Previous Tab"), "win.TabsPrevious"));
    g_menu_append_item (priv->tabs_menu_model,
                        terminal_menu_item (N_("_Next Tab"), "win.TabsNext"));
    g_menu_append_item (priv->tabs_menu_model, terminal_menu_separator ());
    g_menu_append_item (priv->tabs_menu_model,
                        terminal_menu_item (N_("Move Tab _Left"), "win.TabsMoveLeft"));
    g_menu_append_item (priv->tabs_menu_model,
                        terminal_menu_item (N_("Move Tab _Right"), "win.TabsMoveRight"));
    g_menu_append_item (priv->tabs_menu_model, terminal_menu_separator ());
    g_menu_append_item (priv->tabs_menu_model,
                        terminal_menu_item (N_("_Detach tab"), "win.TabsDetach"));
    if (priv->tabs_menu != NULL)
    {
        g_menu_append_item (priv->tabs_menu_model, terminal_menu_separator ());
        g_menu_append_section (priv->tabs_menu_model, NULL,
                               terminal_tabs_menu_get_model (priv->tabs_menu));
    }

    /* ---- Help menu ---- */
    g_menu_remove_all (priv->help_menu);
    g_menu_append_item (priv->help_menu,
                        terminal_menu_item (N_("_Contents"), "win.HelpContents"));
    g_menu_append_item (priv->help_menu,
                        terminal_menu_item (N_("_About"), "win.HelpAbout"));

    /* ---- menubar root ---- */
    g_menu_remove_all (priv->menubar_menu);
    g_menu_append_submenu (priv->menubar_menu,
                           terminal_menu_text (_("_File")),
                           G_MENU_MODEL (priv->file_menu));
    g_menu_append_submenu (priv->menubar_menu,
                           terminal_menu_text (_("_Edit")),
                           G_MENU_MODEL (priv->edit_menu));
    g_menu_append_submenu (priv->menubar_menu,
                           terminal_menu_text (_("_View")),
                           G_MENU_MODEL (priv->view_menu));
    g_menu_append_submenu (priv->menubar_menu,
                           terminal_menu_text (_("_Search")),
                           G_MENU_MODEL (priv->search_menu));
    g_menu_append_submenu (priv->menubar_menu,
                           terminal_menu_text (_("_Terminal")),
                           G_MENU_MODEL (priv->terminal_menu));
    if (show_tabs)
        g_menu_append_submenu (priv->menubar_menu,
                               terminal_menu_text (_("Ta_bs")),
                               G_MENU_MODEL (priv->tabs_menu_model));
    g_menu_append_submenu (priv->menubar_menu,
                           terminal_menu_text (_("_Help")),
                           G_MENU_MODEL (priv->help_menu));
}

static void
terminal_window_rebuild_menubar (TerminalWindow *window)
{
    terminal_window_rebuild_profile_menus (window);
    terminal_window_rebuild_new_terminal_menus (window);
    terminal_window_rebuild_encoding_menu (window);
    terminal_window_update_size_to_menu (window);
    terminal_window_build_menus (window);
}

static void
terminal_window_init (TerminalWindow *window)
{
    static const TerminalActionEntry menu_entries[] =
    {
        /* Toplevel */
        { "File", NULL, N_("_File"), NULL, NULL, NULL },
        { "FileNewWindowProfiles", "utilities-terminal", N_("Open _Terminal"), NULL, NULL, NULL },
        { "FileNewTabProfiles", STOCK_NEW_TAB, N_("Open Ta_b"), NULL, NULL, NULL },
        { "Edit", NULL, N_("_Edit"), NULL, NULL, NULL },
        { "View", NULL, N_("_View"), NULL, NULL, NULL },
        { "Search", NULL, N_("_Search"), NULL, NULL, NULL },
        { "Terminal", NULL, N_("_Terminal"), NULL, NULL, NULL },
        { "Tabs", NULL, N_("Ta_bs"), NULL, NULL, NULL },
        { "Help", NULL, N_("_Help"), NULL, NULL, NULL },
        { "Popup", NULL, NULL, NULL, NULL, NULL },
        { "NotebookPopup", NULL, "", NULL, NULL, NULL },

        /* File menu */
        {
            "FileNewWindow", "utilities-terminal", N_("Open _Terminal"), "<shift><control>N",
            NULL,
            G_CALLBACK (file_new_window_callback)
        },
        {
            "FileNewTab", STOCK_NEW_TAB, N_("Open Ta_b"), "<shift><control>T",
            NULL,
            G_CALLBACK (file_new_tab_callback)
        },
        {
            "FileNewProfile", "document-open", N_("New _Profile…"), "",
            NULL,
            G_CALLBACK (file_new_profile_callback)
        },
        {
            "FileSaveContents", "document-save", N_("_Save Contents"), "",
            NULL,
            G_CALLBACK (file_save_contents_callback)
        },
        {
            "FileCloseTab", "window-close", N_("C_lose Tab"), "<shift><control>W",
            NULL,
            G_CALLBACK (file_close_tab_callback)
        },
        {
            "FileCloseWindow", "window-close", N_("_Close Window"), "<shift><control>Q",
            NULL,
            G_CALLBACK (file_close_window_callback)
        },

        /* Edit menu */
        {
            "EditCopy", "edit-copy", N_("_Copy"), "<shift><control>C",
            NULL,
            G_CALLBACK (edit_copy_callback)
        },
        {
            "EditPaste", "edit-paste", N_("_Paste"), "<shift><control>V",
            NULL,
            G_CALLBACK (edit_paste_callback)
        },
        {
            "EditPasteURIPaths", "edit-paste", N_("Paste _Filenames"), "",
            NULL,
            G_CALLBACK (edit_paste_callback)
        },
        {
            "EditSelectAll", "edit-select-all", N_("Select _All"), "<shift><control>A",
            NULL,
            G_CALLBACK (edit_select_all_callback)
        },
        {
            "EditProfiles", NULL, N_("P_rofiles…"), NULL,
            NULL,
            G_CALLBACK (edit_profiles_callback)
        },
        {
            "EditKeybindings", NULL, N_("_Keyboard Shortcuts…"), NULL,
            NULL,
            G_CALLBACK (edit_keybindings_callback)
        },
        {
            "EditCurrentProfile", NULL, N_("Pr_ofile Preferences"), NULL,
            NULL,
            G_CALLBACK (edit_current_profile_callback)
        },

        /* View menu */
        {
            "ViewZoomIn", "zoom-in", N_("Zoom _In"), "<control>plus",
            NULL,
            G_CALLBACK (view_zoom_in_callback)
        },
        {
            "ViewZoomOut", "zoom-out", N_("Zoom _Out"), "<control>minus",
            NULL,
            G_CALLBACK (view_zoom_out_callback)
        },
        {
            "ViewZoom100", "zoom-original", N_("_Normal Size"), "<control>0",
            NULL,
            G_CALLBACK (view_zoom_normal_callback)
        },

        /* Search menu */
        {
            "SearchFind", "edit-find", N_("_Find..."), "<shift><control>F",
            NULL,
            G_CALLBACK (search_find_callback)
        },
        {
            "SearchFindNext", NULL, N_("Find Ne_xt"), "<shift><control>H",
            NULL,
            G_CALLBACK (search_find_next_callback)
        },
        {
            "SearchFindPrevious", NULL, N_("Find Pre_vious"), "<shift><control>G",
            NULL,
            G_CALLBACK (search_find_prev_callback)
        },
        {
            "SearchClearHighlight", NULL, N_("_Clear Highlight"), "<shift><control>J",
            NULL,
            G_CALLBACK (search_clear_highlight_callback)
        },
#if 0
        {
            "SearchGoToLine", "go-jump", N_("Go to _Line..."), "<shift><control>I",
            NULL,
            G_CALLBACK (search_goto_line_callback)
        },
        {
            "SearchIncrementalSearch", "edit-find", N_("_Incremental Search..."), "<shift><control>K",
            NULL,
            G_CALLBACK (search_incremental_search_callback)
        },
#endif

        /* Terminal menu */
        { "TerminalProfiles", NULL, N_("Change _Profile"), NULL, NULL, NULL },
        {
            "ProfilePrevious", NULL, N_("_Previous Profile"), "<alt>Page_Up",
            NULL,
            G_CALLBACK (terminal_next_or_previous_profile_cb)
        },
        {
            "ProfileNext", NULL, N_("_Next Profile"), "<alt>Page_Down",
            NULL,
            G_CALLBACK (terminal_next_or_previous_profile_cb)
        },
        {
            "TerminalSetTitle", NULL, N_("_Set Title…"), NULL,
            NULL,
            G_CALLBACK (terminal_set_title_callback)
        },
        { "TerminalSetEncoding", NULL, N_("Set _Character Encoding"), NULL, NULL, NULL },
        {
            "TerminalReset", NULL, N_("_Reset"), NULL,
            NULL,
            G_CALLBACK (terminal_reset_callback)
        },
        {
            "TerminalResetClear", NULL, N_("Reset and C_lear"), NULL,
            NULL,
            G_CALLBACK (terminal_reset_clear_callback)
        },

        /* Terminal/Encodings menu */
        {
            "TerminalAddEncoding", NULL, N_("_Add or Remove…"), NULL,
            NULL,
            G_CALLBACK (terminal_add_encoding_callback)
        },

        /* Tabs menu */
        {
            "TabsPrevious", NULL, N_("_Previous Tab"), "<control>Page_Up",
            NULL,
            G_CALLBACK (tabs_next_or_previous_tab_cb)
        },
        {
            "TabsNext", NULL, N_("_Next Tab"), "<control>Page_Down",
            NULL,
            G_CALLBACK (tabs_next_or_previous_tab_cb)
        },
        {
            "TabsMoveLeft", NULL, N_("Move Tab _Left"), "<shift><control>Page_Up",
            NULL,
            G_CALLBACK (tabs_move_left_callback)
        },
        {
            "TabsMoveRight", NULL, N_("Move Tab _Right"), "<shift><control>Page_Down",
            NULL,
            G_CALLBACK (tabs_move_right_callback)
        },
        {
            "TabsDetach", NULL, N_("_Detach tab"), NULL,
            NULL,
            G_CALLBACK (tabs_detach_tab_callback)
        },

        /* Help menu */
        {
            "HelpContents", "help-browser", N_("_Contents"), "F1",
            NULL,
            G_CALLBACK (help_contents_callback)
        },
        {
            "HelpAbout", "help-about", N_("_About"), NULL,
            NULL,
            G_CALLBACK (help_about_callback)
        },

        /* Popup menu */
        {
            "PopupOpenHyperlink", NULL, N_("_Open Hyperlink"), NULL,
            NULL,
            G_CALLBACK (popup_open_hyperlink_callback)
        },
        {
            "PopupCopyHyperlinkAddress", NULL, N_("_Copy Hyperlink Address"), NULL,
            NULL,
            G_CALLBACK (popup_copy_hyperlink_callback)
        },
        {
            "PopupSendEmail", NULL, N_("_Send Mail To…"), NULL,
            NULL,
            G_CALLBACK (popup_open_url_callback)
        },
        {
            "PopupCopyEmailAddress", NULL, N_("_Copy E-mail Address"), NULL,
            NULL,
            G_CALLBACK (popup_copy_url_callback)
        },
        {
            "PopupCall", NULL, N_("C_all To…"), NULL,
            NULL,
            G_CALLBACK (popup_open_url_callback)
        },
        {
            "PopupCopyCallAddress", NULL, N_("_Copy Call Address"), NULL,
            NULL,
            G_CALLBACK (popup_copy_url_callback)
        },
        {
            "PopupOpenLink", NULL, N_("_Open Link"), NULL,
            NULL,
            G_CALLBACK (popup_open_url_callback)
        },
        {
            "PopupCopyLinkAddress", NULL, N_("_Copy Link Address"), NULL,
            NULL,
            G_CALLBACK (popup_copy_url_callback)
        },
        { "PopupTerminalProfiles", NULL, N_("P_rofiles"), NULL, NULL, NULL },
        {
            "PopupCopy", "edit-copy", N_("_Copy"), "",
            NULL,
            G_CALLBACK (edit_copy_callback)
        },
        {
            "PopupPaste", "edit-paste", N_("_Paste"), "",
            NULL,
            G_CALLBACK (edit_paste_callback)
        },
        {
            "PopupPasteURIPaths", "edit-paste", N_("Paste _Filenames"), "",
            NULL,
            G_CALLBACK (edit_paste_callback)
        },
        {
            "PopupNewTerminal", "utilities-terminal", N_("Open _Terminal"), NULL,
            NULL,
            G_CALLBACK (file_new_window_callback)
        },
        {
            "PopupNewTab", "tab-new", N_("Open Ta_b"), NULL,
            NULL,
            G_CALLBACK (file_new_tab_callback)
        },
        {
            "PopupCloseWindow", "window-close", N_("C_lose Window"), NULL,
            NULL,
            G_CALLBACK (file_close_window_callback)
        },
        {
            "PopupCloseTab", "window-close", N_("C_lose Tab"), NULL,
            NULL,
            G_CALLBACK (file_close_tab_callback)
        },
        {
            "PopupLeaveFullscreen", NULL, N_("L_eave Full Screen"), NULL,
            NULL,
            G_CALLBACK (popup_leave_fullscreen_callback)
        },
        { "PopupInputMethods", NULL, N_("_Input Methods"), NULL, NULL, NULL }
    };

    static const TerminalToggleActionEntry toggle_menu_entries[] =
    {
        /* View Menu */
        {
            "ViewMenubar", NULL, N_("Show _Menubar"), NULL,
            NULL,
            G_CALLBACK (view_menubar_toggled_callback),
            FALSE
        },
        {
            "ViewFullscreen", NULL, N_("_Full Screen"), NULL,
            NULL,
            G_CALLBACK (view_fullscreen_toggled_callback),
            FALSE
        },
        /* Terminal Menu */
        {
            "TerminalReadOnly", NULL, N_("_Read Only"), "<shift><control>R",
            NULL,
            G_CALLBACK (terminal_readonly_toggled_callback),
            FALSE
        }
    };
    TerminalWindowPrivate *priv;
    TerminalApp *app;
    GtkWindowGroup *window_group;
    guint i;

    priv = window->priv = terminal_window_get_instance_private (window);

    priv->menu_entries = menu_entries;
    priv->n_menu_entries = G_N_ELEMENTS (menu_entries);
    priv->toggle_menu_entries = toggle_menu_entries;
    priv->n_toggle_menu_entries = G_N_ELEMENTS (toggle_menu_entries);
    /* Shortcuts are owned by the shortcut controller: add_shortcut()
     * consumes our reference, remove_shortcut() hands it back (we
     * unref below). The array only tracks borrowed pointers. */
    priv->managed_shortcuts = g_ptr_array_new ();

    g_signal_connect (G_OBJECT (window), "close-request",
                      G_CALLBACK(terminal_window_close_request),
                      NULL);

    g_signal_connect (G_OBJECT (window), "notify::is-fullscreen",
                      G_CALLBACK(terminal_window_fullscreen_notify_cb),
                      NULL);

#ifdef Nexaris_ENABLE_DEBUG
    _TERMINAL_DEBUG_IF (TERMINAL_DEBUG_GEOMETRY)
    {
        g_signal_connect_after (window, "size-allocate", G_CALLBACK (terminal_window_size_allocate_cb), NULL);
    }
#endif

    gtk_widget_add_css_class (GTK_WIDGET (window), "nexaris-terminal");

    gtk_window_set_title (GTK_WINDOW (window), _("Terminal"));

    priv->active_screen = NULL;
    priv->menubar_visible = FALSE;

    priv->main_vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);
    gtk_window_set_child (GTK_WINDOW (window), priv->main_vbox);
    gtk_widget_set_visible (priv->main_vbox, TRUE);

    priv->notebook = gtk_notebook_new ();
    gtk_notebook_set_scrollable (GTK_NOTEBOOK (priv->notebook), TRUE);
    gtk_notebook_set_show_border (GTK_NOTEBOOK (priv->notebook), FALSE);
    gtk_notebook_set_show_tabs (GTK_NOTEBOOK (priv->notebook), FALSE);
    gtk_notebook_set_group_name (GTK_NOTEBOOK (priv->notebook), I_("nexaris-terminal-window"));
    {
        GtkGesture *gesture = gtk_gesture_click_new ();
        gtk_gesture_single_set_button (GTK_GESTURE_SINGLE (gesture), 0);
        g_signal_connect (gesture, "pressed",
                          G_CALLBACK (notebook_gesture_pressed_cb), window);
        gtk_widget_add_controller (priv->notebook, GTK_EVENT_CONTROLLER (gesture));

        GtkEventController *key_controller = gtk_event_controller_key_new ();
        g_signal_connect (key_controller, "key-pressed",
                          G_CALLBACK (window_key_press_cb), settings_global);
        gtk_widget_add_controller (GTK_WIDGET (window), key_controller);

        GtkEventController *popup_key = gtk_event_controller_key_new ();
        g_signal_connect (popup_key, "key-pressed",
                          G_CALLBACK (notebook_popup_key_cb), window);
        gtk_widget_add_controller (priv->notebook, popup_key);
    }
    g_signal_connect_after (priv->notebook, "switch-page",
                            G_CALLBACK (notebook_page_selected_callback), window);
    g_signal_connect_after (priv->notebook, "page-added",
                            G_CALLBACK (notebook_page_added_callback), window);
    g_signal_connect_after (priv->notebook, "page-removed",
                            G_CALLBACK (notebook_page_removed_callback), window);
    g_signal_connect_data (priv->notebook, "page-reordered",
                           G_CALLBACK (terminal_window_update_tabs_menu_sensitivity),
                           window, NULL, G_CONNECT_SWAPPED | G_CONNECT_AFTER);

    {
        GtkEventController *scroll = gtk_event_controller_scroll_new (GTK_EVENT_CONTROLLER_SCROLL_VERTICAL);
        g_signal_connect (scroll, "scroll",
                          G_CALLBACK (notebook_scroll_cb), window);
        gtk_widget_add_controller (priv->notebook, scroll);
    }

    g_signal_connect (priv->notebook, "create-window",
                    G_CALLBACK (handle_tab_droped_on_desktop), window);

    /* GTK4: gtk_box_append() does not set expand; the notebook must
     * request it to fill the window. */
    gtk_widget_set_hexpand (priv->notebook, TRUE);
    gtk_widget_set_vexpand (priv->notebook, TRUE);
    gtk_box_append (GTK_BOX (priv->main_vbox), priv->notebook);
    gtk_widget_set_visible (priv->notebook, TRUE);

    priv->old_char_width = -1;
    priv->old_char_height = -1;

    priv->old_chrome_width = -1;
    priv->old_chrome_height = -1;
    priv->old_padding_width = -1;
    priv->old_padding_height = -1;

    /* Create the action group ("win" namespace) and shortcut controller */
    priv->action_group = g_simple_action_group_new ();
    gtk_widget_insert_action_group (GTK_WIDGET (window), "win",
                                    G_ACTION_GROUP (priv->action_group));

    priv->shortcut_controller = GTK_SHORTCUT_CONTROLLER (gtk_shortcut_controller_new ());
    gtk_widget_add_controller (GTK_WIDGET (window),
                               GTK_EVENT_CONTROLLER (priv->shortcut_controller));

    /* Create the actions (shortcuts are synced separately from the
     * keybindings GSettings) */
    for (i = 0; i < G_N_ELEMENTS (menu_entries); i++)
    {
        if (menu_entries[i].callback == NULL)
            continue;
        terminal_window_add_action (window,
                                    menu_entries[i].name,
                                    menu_entries[i].callback,
                                    FALSE);
    }
    for (i = 0; i < G_N_ELEMENTS (toggle_menu_entries); i++)
    {
        if (toggle_menu_entries[i].callback == NULL)
            continue;
        terminal_window_add_action (window,
                                    toggle_menu_entries[i].name,
                                    toggle_menu_entries[i].callback,
                                    TRUE);
    }

    /* Parameterized actions for dynamic menu items */
    {
        GSimpleAction *action;

        action = g_simple_action_new ("set-profile", G_VARIANT_TYPE_INT32);
        g_signal_connect (action, "activate",
                          G_CALLBACK (terminal_set_profile_callback), window);
        g_action_map_add_action (G_ACTION_MAP (priv->action_group), G_ACTION (action));
        g_object_unref (action);

        action = g_simple_action_new ("set-encoding", G_VARIANT_TYPE_STRING);
        g_signal_connect (action, "activate",
                          G_CALLBACK (terminal_set_encoding_callback), window);
        g_action_map_add_action (G_ACTION_MAP (priv->action_group), G_ACTION (action));
        g_object_unref (action);

        action = g_simple_action_new ("new-window-profile", G_VARIANT_TYPE_INT32);
        g_signal_connect (action, "activate",
                          G_CALLBACK (file_new_window_callback), window);
        g_action_map_add_action (G_ACTION_MAP (priv->action_group), G_ACTION (action));
        g_object_unref (action);

        action = g_simple_action_new ("new-tab-profile", G_VARIANT_TYPE_INT32);
        g_signal_connect (action, "activate",
                          G_CALLBACK (file_new_tab_callback), window);
        g_action_map_add_action (G_ACTION_MAP (priv->action_group), G_ACTION (action));
        g_object_unref (action);

        action = g_simple_action_new ("size-to", G_VARIANT_TYPE_STRING);
        g_signal_connect (action, "activate",
                          G_CALLBACK (terminal_size_to_cb), window);
        g_action_map_add_action (G_ACTION_MAP (priv->action_group), G_ACTION (action));
        g_object_unref (action);

        action = g_simple_action_new ("goto-tab", G_VARIANT_TYPE_UINT32);
        g_signal_connect (action, "activate",
                          G_CALLBACK (terminal_window_goto_tab_cb), window);
        g_action_map_add_action (G_ACTION_MAP (priv->action_group), G_ACTION (action));
        g_object_unref (action);
    }

    /* Shortcuts come from the keybindings GSettings; resync on change */
    {
        GSettings *keybindings = terminal_accels_get_settings ();

        if (keybindings != NULL)
            g_signal_connect (keybindings, "changed",
                              G_CALLBACK (terminal_window_keybindings_changed_cb),
                              window);
    }
    terminal_window_sync_keybinding_shortcuts (window);

    /* Build the menu models */
    priv->menubar_menu = g_menu_new ();
    priv->file_menu = g_menu_new ();
    priv->edit_menu = g_menu_new ();
    priv->view_menu = g_menu_new ();
    priv->search_menu = g_menu_new ();
    priv->terminal_menu = g_menu_new ();
    priv->tabs_menu_model = g_menu_new ();
    priv->help_menu = g_menu_new ();
    priv->popup_menu_model = g_menu_new ();
    priv->notebook_popup_menu_model = g_menu_new ();
    priv->new_window_profiles_menu = g_menu_new ();
    priv->new_tab_profiles_menu = g_menu_new ();
    priv->profiles_menu = g_menu_new ();
    priv->popup_profiles_menu = g_menu_new ();
    priv->encodings_menu = g_menu_new ();
    priv->size_to_menu = g_menu_new ();

    /* Notebook popup menu (static items) */
    g_menu_append_item (priv->notebook_popup_menu_model,
                        terminal_menu_item (N_("Move Tab _Left"), "win.TabsMoveLeft"));
    g_menu_append_item (priv->notebook_popup_menu_model,
                        terminal_menu_item (N_("Move Tab _Right"), "win.TabsMoveRight"));
    g_menu_append_item (priv->notebook_popup_menu_model, terminal_menu_separator ());
    g_menu_append_item (priv->notebook_popup_menu_model,
                        terminal_menu_item (N_("_Set Title…"), "win.TerminalSetTitle"));
    g_menu_append_item (priv->notebook_popup_menu_model, terminal_menu_separator ());
    g_menu_append_item (priv->notebook_popup_menu_model,
                        terminal_menu_item (N_("C_lose Tab"), "win.FileCloseTab"));

    /* Menubar: classic look = GtkBox of GtkMenuButtons is handled by
     * GtkPopoverMenuBar, which renders a bar of menu buttons. */
    priv->menubar = gtk_popover_menu_bar_new_from_model (
        G_MENU_MODEL (priv->menubar_menu));
    gtk_widget_set_hexpand (priv->menubar, TRUE);
    gtk_box_append (GTK_BOX (priv->main_vbox), priv->menubar);
    /* The notebook was appended first; the menubar belongs on top */
    gtk_box_reorder_child_after (GTK_BOX (priv->main_vbox), priv->menubar, NULL);

    /* Add tabs menu */
    priv->tabs_menu = terminal_tabs_menu_new (window);

    app = terminal_app_get ();
    terminal_window_profile_list_changed_cb (app, window);
    g_signal_connect (app, "profile-list-changed",
                      G_CALLBACK (terminal_window_profile_list_changed_cb), window);

    terminal_window_encoding_list_changed_cb (app, window);
    g_signal_connect (app, "encoding-list-changed",
                      G_CALLBACK (terminal_window_encoding_list_changed_cb), window);

    /* Initial menu contents; also connects visible-name notifies */
    {
        GList *profiles = terminal_app_get_profile_list (app);
        GList *l;

        for (l = profiles; l != NULL; l = l->next)
        {
            TerminalProfile *profile = (TerminalProfile *) l->data;
            g_signal_connect (profile, "notify::" TERMINAL_PROFILE_VISIBLE_NAME,
                              G_CALLBACK (profile_visible_name_notify_cb), window);
        }
        g_list_free (profiles);
    }

    terminal_window_rebuild_menubar (window);

    terminal_window_set_menubar_visible (window, TRUE);
    priv->use_default_menubar_visibility = TRUE;
    priv->tabs_menu_visible = TRUE;

    terminal_window_update_size_to_menu (window);

    update_edit_menu (window);

    {
        GdkClipboard *clipboard = gdk_display_get_clipboard (
            gtk_widget_get_display (GTK_WIDGET (window)));

        /* GdkClipboard has "changed" since GTK 4.16; older GTK4 only
         * had the (X11-only) contents-changed equivalent missing, so
         * fall back to the lookup-guarded connect. */
        if (g_signal_lookup ("changed", G_TYPE_FROM_INSTANCE (clipboard)) != 0)
            g_signal_connect_data (clipboard, "changed",
                                   G_CALLBACK (update_edit_menu), window, NULL,
                                   G_CONNECT_SWAPPED);
    }

    {
        GtkEventController *focus = gtk_event_controller_focus_new ();
        g_signal_connect (focus, "enter",
                          G_CALLBACK (terminal_window_focus_in_cb), window);
        gtk_widget_add_controller (GTK_WIDGET (window), focus);
    }

    /* We have to explicitly call this, since display-changed is NOT
     * emitted for the toplevel the first time!
     */
    terminal_window_screen_update (window,
        gtk_widget_get_display (GTK_WIDGET (window)));

    window_group = gtk_window_group_new ();
    gtk_window_group_add_window (window_group, GTK_WINDOW (window));
    g_object_unref (window_group);

    terminal_util_set_unique_role (GTK_WINDOW (window), "nexaris-terminal-window");
}

static void
terminal_window_class_init (TerminalWindowClass *klass)
{
    GObjectClass *object_class = G_OBJECT_CLASS (klass);
    GtkWidgetClass *widget_class = GTK_WIDGET_CLASS (klass);

    object_class->dispose = terminal_window_dispose;
    object_class->finalize = terminal_window_finalize;

    widget_class->realize = terminal_window_realize;
    widget_class->snapshot = terminal_window_snapshot;
}

static void
terminal_window_dispose (GObject *object)
{
    TerminalWindow *window = TERMINAL_WINDOW (object);
    TerminalWindowPrivate *priv = window->priv;
    TerminalApp *app;
    GdkClipboard *clipboard;

    remove_popup_info (window);

    priv->disposed = TRUE;

    if (priv->tabs_menu)
    {
        g_object_unref (priv->tabs_menu);
        priv->tabs_menu = NULL;
    }

    app = terminal_app_get ();
    g_signal_handlers_disconnect_by_func (app,
                                          G_CALLBACK (terminal_window_profile_list_changed_cb),
                                          window);
    g_signal_handlers_disconnect_by_func (app,
                                          G_CALLBACK (terminal_window_encoding_list_changed_cb),
                                          window);
    clipboard = gdk_display_get_clipboard (gtk_widget_get_display (GTK_WIDGET (window)));
    g_signal_handlers_disconnect_by_func (clipboard,
                                          G_CALLBACK (update_edit_menu),
                                          window);

    {
        GSettings *keybindings = terminal_accels_get_settings ();

        if (keybindings != NULL)
            g_signal_handlers_disconnect_by_func (keybindings,
                                                  G_CALLBACK (terminal_window_keybindings_changed_cb),
                                                  window);
    }

    if (priv->managed_shortcuts != NULL)
    {
        g_ptr_array_free (priv->managed_shortcuts, TRUE);
        priv->managed_shortcuts = NULL;
    }

    if (priv->action_group != NULL)
    {
        g_object_unref (priv->action_group);
        priv->action_group = NULL;
    }

    G_OBJECT_CLASS (terminal_window_parent_class)->dispose (object);
}

static void
terminal_window_finalize (GObject *object)
{
    TerminalWindow *window = TERMINAL_WINDOW (object);
    TerminalWindowPrivate *priv = window->priv;


    if (priv->confirm_close_dialog)
        gtk_window_destroy (GTK_WINDOW (priv->confirm_close_dialog));

    if (priv->search_find_dialog)
    {
        GtkWidget *dialog = priv->search_find_dialog;

        priv->search_find_dialog = NULL;
        gtk_window_destroy (GTK_WINDOW (dialog));
        g_object_unref (dialog);
    }

    g_free (priv->icon);

    G_OBJECT_CLASS (terminal_window_parent_class)->finalize (object);
}

static gboolean
terminal_window_close_request (GtkWindow *window,
                               gpointer data)
{
    return confirm_close_window_or_tab (TERMINAL_WINDOW (window), NULL);
}

static void
terminal_window_focus_in_cb (GtkEventControllerFocus *controller,
                             TerminalWindow *window)
{
    TerminalWindowPrivate *priv = window->priv;

    priv->focus_time = g_get_real_time () / G_USEC_PER_SEC;
}

static void
terminal_window_goto_tab_cb (GSimpleAction *action,
                             GVariant *parameter,
                             TerminalWindow *window)
{
    TerminalWindowPrivate *priv = window->priv;
    guint page;

    if (parameter == NULL)
        return;

    page = g_variant_get_uint32 (parameter);
    gtk_notebook_set_current_page (GTK_NOTEBOOK (priv->notebook), page);
}

TerminalWindow*
terminal_window_new (void)
{
    return g_object_new (TERMINAL_TYPE_WINDOW, NULL);
}

/**
 * terminal_window_set_is_restored:
 * @window:
 *
 * Marks the window as restored from session.
 */
void
terminal_window_set_is_restored (TerminalWindow *window)
{
    g_return_if_fail (TERMINAL_IS_WINDOW (window));
    g_return_if_fail (!gtk_widget_get_mapped (GTK_WIDGET (window)));
}

static void
profile_set_callback (TerminalScreen *screen,
                      TerminalProfile *old_profile,
                      TerminalWindow *window)
{
    TerminalWindowPrivate *priv = window->priv;

    if (!gtk_widget_get_realized (GTK_WIDGET (window)))
        return;

    if (screen != priv->active_screen)
        return;

    terminal_window_update_set_profile_menu_active_profile (window);
    terminal_window_update_icon (window);
}

static void
sync_screen_title (TerminalScreen *screen,
                   GParamSpec *psepc,
                   TerminalWindow *window)
{
    TerminalWindowPrivate *priv = window->priv;

    if (screen != priv->active_screen)
        return;

    gtk_window_set_title (GTK_WINDOW (window), terminal_screen_get_title (screen));
}

static void
sync_screen_icon_title (TerminalScreen *screen,
                        GParamSpec *psepc,
                        TerminalWindow *window)
{
    TerminalWindowPrivate *priv = window->priv;

    if (!gtk_widget_get_realized (GTK_WIDGET (window)))
        return;

    if (screen != priv->active_screen)
        return;

    if (!terminal_screen_get_icon_title_set (screen))
        return;

    gtk_window_set_icon_name (GTK_WINDOW (window), terminal_screen_get_icon_title (screen));
}

static void
sync_screen_icon_title_set (TerminalScreen *screen,
                            GParamSpec *psepc,
                            TerminalWindow *window)
{
    TerminalWindowPrivate *priv = window->priv;

    if (!gtk_widget_get_realized (GTK_WIDGET (window)))
        return;

    if (screen != priv->active_screen)
        return;

    if (terminal_screen_get_icon_title_set (screen))
        return;

    /* Need to reset the icon name */
    gtk_window_set_icon_name (GTK_WINDOW (window), NULL);

    /* Re-setting the right title will be done by the notify::title handler which comes after this one */
}

static void
screen_hyperlink_hover_uri_changed (TerminalScreen *screen,
                                    const char *uri,
                                    const GdkRectangle *bbox G_GNUC_UNUSED,
                                    TerminalWindow *window G_GNUC_UNUSED)
{
    char *label = NULL;

    if (!gtk_widget_get_realized (GTK_WIDGET (screen)))
        return;

    label = terminal_util_hyperlink_uri_label (uri);

    gtk_widget_set_tooltip_text (GTK_WIDGET (screen), label);
    g_free(label);
}

/* Notebook callbacks */

static void
close_button_clicked_cb (GtkWidget *tab_label,
                         GtkWidget *screen_container)
{
    GtkWidget *toplevel;
    TerminalWindow *window;
    TerminalScreen *screen;

    toplevel = gtk_widget_get_ancestor (screen_container, GTK_TYPE_WINDOW);
    if (toplevel == NULL || !GTK_IS_WINDOW (toplevel))
        return;

    if (!TERMINAL_IS_WINDOW (toplevel))
        return;

    window = TERMINAL_WINDOW (toplevel);

    screen = terminal_screen_container_get_screen (TERMINAL_SCREEN_CONTAINER (screen_container));
    if (confirm_close_window_or_tab (window, screen))
        return;

    terminal_window_remove_screen (window, screen);
}

void
terminal_window_add_screen (TerminalWindow *window,
                            TerminalScreen *screen,
                            int            position)
{
    TerminalWindowPrivate *priv = window->priv;
    GtkWidget *old_window;
    GtkWidget *screen_container, *tab_label;

    old_window = gtk_widget_get_ancestor (GTK_WIDGET (screen), GTK_TYPE_WINDOW);
    if (old_window != NULL && GTK_IS_WINDOW (old_window) &&
            TERMINAL_IS_WINDOW (old_window) &&
            TERMINAL_WINDOW (old_window)== window)
        return;

    if (TERMINAL_IS_WINDOW (old_window))
        terminal_window_remove_screen (TERMINAL_WINDOW (old_window), screen);

    screen_container = terminal_screen_container_new (screen);
    gtk_widget_set_visible (screen_container, TRUE);

    {
        GtkEventController *scroll = gtk_event_controller_scroll_new (GTK_EVENT_CONTROLLER_SCROLL_VERTICAL);
        g_signal_connect (scroll, "scroll",
                          G_CALLBACK (terminal_screen_scroll_cb), screen);
        gtk_widget_add_controller (screen_container, GTK_EVENT_CONTROLLER (scroll));
    }

    update_tab_visibility (window, +1);

    tab_label = terminal_tab_label_new (screen);
    g_signal_connect (tab_label, "close-button-clicked",
                      G_CALLBACK (close_button_clicked_cb), screen_container);

    gtk_notebook_insert_page (GTK_NOTEBOOK (priv->notebook),
                              screen_container,
                              tab_label,
                              position);
    gtk_notebook_set_tab_reorderable (GTK_NOTEBOOK (priv->notebook),
                                      screen_container,
                                      TRUE);
    gtk_notebook_set_tab_detachable (GTK_NOTEBOOK (priv->notebook),
                                     screen_container,
                                     getenv("MT_NODETACH") == NULL);
}

void
terminal_window_remove_screen (TerminalWindow *window,
                               TerminalScreen *screen)
{
    TerminalWindowPrivate *priv = window->priv;
    TerminalScreenContainer *screen_container;

    g_return_if_fail (gtk_widget_get_ancestor (GTK_WIDGET (screen), GTK_TYPE_WINDOW) == GTK_WIDGET (window));

    update_tab_visibility (window, -1);

    screen_container = terminal_screen_container_get_from_screen (screen);
    if (detach_tab)
    {
        gtk_notebook_detach_tab (GTK_NOTEBOOK (priv->notebook),
                                 GTK_WIDGET (screen_container));
        detach_tab = FALSE;
    }
    else
    {
        int page_num = gtk_notebook_page_num (GTK_NOTEBOOK (priv->notebook),
                                              GTK_WIDGET (screen_container));
        if (page_num >= 0)
            gtk_notebook_remove_page (GTK_NOTEBOOK (priv->notebook), page_num);
        else
            gtk_widget_unparent (GTK_WIDGET (screen_container));
    }
}

void
terminal_window_move_screen (TerminalWindow *source_window,
                             TerminalWindow *dest_window,
                             TerminalScreen *screen,
                             int dest_position)
{
    TerminalScreenContainer *screen_container;

    g_return_if_fail (TERMINAL_IS_WINDOW (source_window));
    g_return_if_fail (TERMINAL_IS_WINDOW (dest_window));
    g_return_if_fail (TERMINAL_IS_SCREEN (screen));
    g_return_if_fail (gtk_widget_get_ancestor (GTK_WIDGET (screen), GTK_TYPE_WINDOW) == GTK_WIDGET (source_window));
    g_return_if_fail (dest_position >= -1);

    screen_container = terminal_screen_container_get_from_screen (screen);
    g_assert (TERMINAL_IS_SCREEN_CONTAINER (screen_container));

    /* We have to ref the screen container as well as the screen,
     * because otherwise removing the screen container from the source
     * window's notebook will cause the container and its containing
     * screen to be gtk_widget_destroy()ed!
     */
    g_object_ref_sink (screen_container);
    g_object_ref_sink (screen);

    detach_tab = TRUE;

    terminal_window_remove_screen (source_window, screen);

    /* Now we can safely remove the screen from the container and let the container die */
    gtk_widget_unparent (GTK_WIDGET (screen));
    g_object_unref (screen_container);

    terminal_window_add_screen (dest_window, screen, dest_position);
    if (dest_position >= 0)
        gtk_notebook_set_current_page (GTK_NOTEBOOK (dest_window->priv->notebook), dest_position);
    else
        gtk_notebook_set_current_page (GTK_NOTEBOOK (dest_window->priv->notebook),
                                       gtk_notebook_get_n_pages (GTK_NOTEBOOK (dest_window->priv->notebook)) - 1);
    g_object_unref (screen);
}

GList*
terminal_window_list_screen_containers (TerminalWindow *window)
{
    TerminalWindowPrivate *priv = window->priv;

    /* We are trusting that GtkNotebook will return pages in order */
    {
        GList *pages = NULL;
        GtkNotebook *notebook = GTK_NOTEBOOK (priv->notebook);
        int n_pages = gtk_notebook_get_n_pages (notebook);
        int i;

        for (i = n_pages - 1; i >= 0; i--)
            pages = g_list_prepend (pages,
                                    gtk_notebook_get_nth_page (notebook, i));
        return pages;
    }
}

void
terminal_window_set_menubar_visible (TerminalWindow *window,
                                     gboolean        setting)
{
    TerminalWindowPrivate *priv = window->priv;
    /* it's been set now, so don't override when adding a screen.
     * this side effect must happen before we short-circuit below.
     */
    priv->use_default_menubar_visibility = FALSE;

    if (setting == priv->menubar_visible)
        return;

    priv->menubar_visible = (setting != FALSE);

    terminal_action_set_state (window, "ViewMenubar", setting);

    g_object_set (priv->menubar, "visible", setting, NULL);

    /* FIXMEchpe: use gtk_widget_get_realized instead? */
    if (priv->active_screen)
    {
        _terminal_debug_print (TERMINAL_DEBUG_GEOMETRY,
                               "[window %p] setting size after toggling menubar visibility\n",
                               window);

        terminal_window_update_size (window, priv->active_screen, TRUE);
    }
}

gboolean
terminal_window_get_menubar_visible (TerminalWindow *window)
{
    TerminalWindowPrivate *priv = window->priv;

    return priv->menubar_visible;
}

void
terminal_window_set_icon (TerminalWindow *window,
                          const char     *icon)
{
    if (icon == NULL || icon[0] == '\0')
        return;

    if (g_path_is_absolute (icon))
    {
        /* GTK4 has no icon-from-file API; fall through to icon name */
    }
    else
    {
        gtk_window_set_icon_name (GTK_WINDOW (window), icon);
    }
}

void
terminal_window_set_icon_from_cli (TerminalWindow *window,
                                   const char     *icon)
{
    TerminalWindowPrivate *priv = window->priv;

    g_free (priv->icon);
    priv->icon = g_strdup (icon);

    terminal_window_set_icon (window, icon);
}

void
terminal_window_update_icon (TerminalWindow *window)
{
    TerminalWindowPrivate *priv = window->priv;
    TerminalProfile *profile;
    const char *icon;

    /* The --icon flag takes precedence over the profile icon */
    if (priv->icon != NULL && priv->icon[0] != '\0')
        return;

    if (priv->active_screen == NULL ||
        !(profile = terminal_screen_get_profile (priv->active_screen)))
        return;

    icon = terminal_profile_get_property_string (profile, TERMINAL_PROFILE_ICON);
    if (icon != NULL && icon[0] != '\0')
        terminal_window_set_icon (window, icon);
    else
        gtk_window_set_icon_name (GTK_WINDOW (window), Nexaris_TERMINAL_ICON_NAME);
}

GtkWidget *
terminal_window_get_notebook (TerminalWindow *window)
{
    TerminalWindowPrivate *priv = window->priv;

    g_return_val_if_fail (TERMINAL_IS_WINDOW (window), NULL);

    return GTK_WIDGET (priv->notebook);
}

void
terminal_window_update_size (TerminalWindow *window,
                          TerminalScreen *screen,
                          gboolean        even_if_mapped)
{
    terminal_window_update_size_set_geometry (window, screen,
                                              even_if_mapped, NULL);
}

gboolean
terminal_window_update_size_set_geometry (TerminalWindow *window,
                                          TerminalScreen *screen,
                                          gboolean        even_if_mapped,
                                          gchar          *geometry_string)
{
    TerminalWindowPrivate *priv = window->priv;
    GtkWidget *widget;
    GtkWidget *app;
    gboolean result;
    int geom_result;
    gint force_pos_x = 0, force_pos_y = 0;
    unsigned int force_grid_width = 0, force_grid_height = 0;
    int grid_width, grid_height;
    gint pixel_width, pixel_height;
    GdkToplevelState toplevel_state = 0;
    GdkSurface *surface;

    surface = gtk_native_get_surface (GTK_NATIVE (window));
    if (surface != NULL && GDK_IS_TOPLEVEL (surface))
        toplevel_state = gdk_toplevel_get_state (GDK_TOPLEVEL (surface));
    result = TRUE;

    if (toplevel_state & (GDK_TOPLEVEL_STATE_MAXIMIZED | GDK_TOPLEVEL_STATE_TILED))
    {
        /* Don't adjust the size of maximized or tiled (snapped, half-maximized)
         * windows: if we do, there will be ugly gaps of up to 1 character cell
         * around otherwise tiled windows. */
        return result;
    }

    /* be sure our geometry is up-to-date */
    terminal_window_update_geometry (window);

    if (GTK_IS_WIDGET (screen))
        widget = GTK_WIDGET (screen);
    else
        widget = GTK_WIDGET (window);

    {
        GtkRoot *root = gtk_widget_get_root (widget);
        app = GTK_IS_WINDOW (root) ? GTK_WIDGET (root) : NULL;
    }
    if (app == NULL)
        return result;

    terminal_screen_get_size (screen, &grid_width, &grid_height);
    if (geometry_string != NULL)
    {
        geom_result = terminal_window_XParseGeometry (geometry_string,
                                                      &force_pos_x,
                                                      &force_pos_y,
                                                      &force_grid_width,
                                                      &force_grid_height);
        if (geom_result == NoValue)
            result = FALSE;
    }
    else
        geom_result = NoValue;

    if ((geom_result & WidthValue) != 0)
        grid_width = force_grid_width;
    if ((geom_result & HeightValue) != 0)
        grid_height = force_grid_height;

    /* the "old" struct members were updated by update_geometry */
    pixel_width = priv->old_chrome_width + grid_width * priv->old_char_width;
    pixel_height = priv->old_chrome_height + grid_height * priv->old_char_height;

    _terminal_debug_print (TERMINAL_DEBUG_GEOMETRY,
                           "[window %p] size is %dx%d cells of %dx%d px\n",
                           window, grid_width, grid_height,
                           priv->old_char_width, priv->old_char_height);

    _terminal_debug_print (TERMINAL_DEBUG_GEOMETRY,
                           "[window %p] %dx%d + %dx%d = %dx%d\n",
                           window, grid_width * priv->old_char_width,
                           grid_height * priv->old_char_height,
                           priv->old_chrome_width, priv->old_chrome_height,
                           pixel_width, pixel_height);

    if ((geom_result & XValue) == 0)
        force_pos_x = 0;
    if ((geom_result & YValue) == 0)
        force_pos_y = 0;

    /* we don't let you put a window offscreen; maybe some people would
     * prefer to be able to, but it's kind of a bogus thing to do.
     */
    if (force_pos_x < 0)
        force_pos_x = 0;
    if (force_pos_y < 0)
        force_pos_y = 0;

    gtk_window_set_default_size (GTK_WINDOW (app), pixel_width, pixel_height);

    return result;
}

void
terminal_window_switch_screen (TerminalWindow *window,
                               TerminalScreen *screen)
{
    TerminalWindowPrivate *priv = window->priv;
    TerminalScreenContainer *screen_container;
    int page_num;

    screen_container = terminal_screen_container_get_from_screen (screen);
    g_assert (TERMINAL_IS_SCREEN_CONTAINER (screen_container));
    page_num = gtk_notebook_page_num (GTK_NOTEBOOK (priv->notebook),
                                      GTK_WIDGET (screen_container));
    gtk_notebook_set_current_page (GTK_NOTEBOOK (priv->notebook), page_num);
}

TerminalScreen*
terminal_window_get_active (TerminalWindow *window)
{
    TerminalWindowPrivate *priv = window->priv;

    return priv->active_screen;
}

static void
notebook_gesture_pressed_cb (GtkGestureClick *gesture,
                             gint             n_press,
                             gdouble          x,
                             gdouble          y,
                             gpointer         user_data)
{
    TerminalWindow *window = TERMINAL_WINDOW (user_data);
    TerminalWindowPrivate *priv = window->priv;
    GtkNotebook *notebook = GTK_NOTEBOOK (priv->notebook);
    GtkWidget *tab, *tab_label;
    int tab_clicked;
    int page_num;
    int before_pages;
    int later_pages;
    guint button;
    GdkModifierType state;
    GtkWidget *menu_widget;

    button = gtk_gesture_single_get_current_button (GTK_GESTURE_SINGLE (gesture));
    state = gtk_event_controller_get_current_event_state (GTK_EVENT_CONTROLLER (gesture));

    /* middle-click closes tabs */
    if (button == 2 &&
        g_settings_get_boolean (settings_global, "middle-click-closes-tabs"))
    {
        tab_clicked = find_tab_num_at_pos (notebook, (int) x, (int) y);
        if (tab_clicked >= 0)
        {
            before_pages = gtk_notebook_get_n_pages (notebook);
            page_num = gtk_notebook_get_current_page (notebook);
            gtk_notebook_set_current_page (notebook, tab_clicked);

            if (!(confirm_close_window_or_tab (window, priv->active_screen)))
            {
                update_tab_visibility (window, -1);
                gtk_notebook_remove_page (notebook, tab_clicked);
            }

            later_pages = gtk_notebook_get_n_pages (notebook);

            if (before_pages > later_pages) {
                if (tab_clicked > page_num)
                    gtk_notebook_set_current_page (notebook, page_num);
                else if (tab_clicked < page_num)
                    gtk_notebook_set_current_page (notebook, page_num - 1);
            }
            else
                gtk_notebook_set_current_page (notebook, page_num);
        }
    }

    /* double-click on a tab displays the set title dialog */
    if (n_press == 2 &&
        find_tab_num_at_pos (notebook, (int) x, (int) y) >= 0)
    {
        terminal_set_title_callback (NULL, NULL, window);
        return;
    }

    if (button != 3 ||
        (state & gtk_accelerator_get_default_mod_mask ()) != 0)
        return;

    tab_clicked = find_tab_num_at_pos (notebook, (int) x, (int) y);
    if (tab_clicked < 0)
        return;

    /* switch to the page the mouse is over */
    gtk_notebook_set_current_page (notebook, tab_clicked);

    page_num = tab_clicked;
    tab = gtk_notebook_get_nth_page (notebook, page_num);
    tab_label = gtk_notebook_get_tab_label (notebook, tab);

    menu_widget = priv->notebook_popup_popover;
    if (menu_widget == NULL)
    {
        menu_widget = gtk_popover_menu_new_from_model (
            G_MENU_MODEL (priv->notebook_popup_menu_model));
        gtk_widget_set_parent (menu_widget, GTK_WIDGET (window));
        priv->notebook_popup_popover = menu_widget;
    }

    {
        graphene_rect_t tab_bounds;
        if (gtk_widget_compute_bounds (tab_label, GTK_WIDGET (window), &tab_bounds))
        {
            GdkRectangle pointing = { tab_bounds.origin.x, tab_bounds.origin.y, 1, 1 };
            gtk_popover_set_pointing_to (GTK_POPOVER (menu_widget), &pointing);
        }
    }
    gtk_popover_popup (GTK_POPOVER (menu_widget));
}

static gboolean
window_key_press_cb (GtkWidget *widget,
                     guint      keyval,
                     guint      keycode,
                     GdkModifierType state,
                     GSettings *settings)
{
    if (g_settings_get_boolean (settings, "ctrl-tab-switch-tabs") &&
        (state & GDK_CONTROL_MASK))
    {
        TerminalWindow *window = TERMINAL_WINDOW (widget);
        TerminalWindowPrivate *priv = window->priv;
        GtkNotebook *notebook = GTK_NOTEBOOK (priv->notebook);

        int pages = gtk_notebook_get_n_pages (notebook);
        int page_num = gtk_notebook_get_current_page (notebook);

        if (keyval == GDK_KEY_ISO_Left_Tab)
        {
            if (page_num != 0)
                gtk_notebook_prev_page (notebook);
            else
                gtk_notebook_set_current_page (notebook, (pages - 1));
            return TRUE;
        }

        if (keyval == GDK_KEY_Tab)
        {
            if (page_num != (pages -1))
                gtk_notebook_next_page (notebook);
            else
                gtk_notebook_set_current_page (notebook, 0);
            return TRUE;
        }
    }
    return FALSE;
}

static gboolean
notebook_popup_key_cb (GtkEventControllerKey *controller,
                       guint                  keyval,
                       guint                  keycode,
                       GdkModifierType        state,
                       TerminalWindow        *window)
{
    TerminalWindowPrivate *priv = window->priv;
    GtkNotebook *notebook = GTK_NOTEBOOK (priv->notebook);
    GtkWidget *focus_widget, *tab, *tab_label, *menu_widget;
    int page_num;

    if (keyval != GDK_KEY_Menu)
        return FALSE;

    focus_widget = gtk_root_get_focus (gtk_widget_get_root (GTK_WIDGET (window)));
    if (focus_widget == NULL || focus_widget != priv->notebook)
        return FALSE;

    page_num = gtk_notebook_get_current_page (notebook);
    tab = gtk_notebook_get_nth_page (notebook, page_num);
    tab_label = gtk_notebook_get_tab_label (notebook, tab);

    menu_widget = priv->notebook_popup_popover;
    if (menu_widget == NULL)
    {
        menu_widget = gtk_popover_menu_new_from_model (
            G_MENU_MODEL (priv->notebook_popup_menu_model));
        gtk_widget_set_parent (menu_widget, GTK_WIDGET (window));
        priv->notebook_popup_popover = menu_widget;
    }

    {
        graphene_rect_t tab_bounds;
        if (gtk_widget_compute_bounds (tab_label, GTK_WIDGET (window), &tab_bounds))
        {
            GdkRectangle pointing = { tab_bounds.origin.x, tab_bounds.origin.y, 1, 1 };
            gtk_popover_set_pointing_to (GTK_POPOVER (menu_widget), &pointing);
        }
    }
    gtk_popover_popup (GTK_POPOVER (menu_widget));

    return TRUE;
}

static void
notebook_page_selected_callback (GtkWidget       *notebook,
                                 GtkWidget       *page_widget,
                                 guint            page_num,
                                 TerminalWindow  *window)
{
    TerminalWindowPrivate *priv = window->priv;
    GtkWidget *widget;
    TerminalScreen *screen;
    int old_grid_width, old_grid_height;

    _terminal_debug_print (TERMINAL_DEBUG_MDI,
                           "[window %p] MDI: page-selected %d\n",
                           window, page_num);

    if (priv->disposed)
        return;

    screen = terminal_screen_container_get_screen (TERMINAL_SCREEN_CONTAINER (page_widget));
    widget = GTK_WIDGET (screen);
    g_assert (screen != NULL);

    _terminal_debug_print (TERMINAL_DEBUG_MDI,
                           "[window %p] MDI: setting active tab to screen %p (old active screen %p)\n",
                           window, screen, priv->active_screen);

    if (priv->active_screen == screen)
        return;

    if (priv->active_screen != NULL)
    {
        terminal_screen_get_size (priv->active_screen, &old_grid_width, &old_grid_height);

        /* This is so that we maintain the same grid */
        vte_terminal_set_size (VTE_TERMINAL (screen), old_grid_width, old_grid_height);
    }

    /* Workaround to remove gtknotebook's feature of computing its size based on
     * all pages. When the widget is hidden, its size will not be taken into
     * account.
     */
    if (priv->active_screen)
        gtk_widget_set_visible (GTK_WIDGET (priv->active_screen), FALSE); /* FIXME */

    /* Make sure that the widget is no longer hidden due to the workaround */
    gtk_widget_set_visible (widget, TRUE);

    priv->active_screen = screen;

    /* Override menubar setting if it wasn't restored from session */
    if (priv->use_default_menubar_visibility)
    {
        gboolean setting =
            terminal_profile_get_property_boolean (terminal_screen_get_profile (screen), TERMINAL_PROFILE_DEFAULT_SHOW_MENUBAR);

        terminal_window_set_menubar_visible (window, setting);
    }

    sync_screen_icon_title_set (screen, NULL, window);
    sync_screen_icon_title (screen, NULL, window);
    sync_screen_title (screen, NULL, window);
    terminal_window_update_icon (window);

    /* set size of window to current grid size */
    _terminal_debug_print (TERMINAL_DEBUG_GEOMETRY,
                           "[window %p] setting size after flipping notebook pages\n",
                           window);
    terminal_window_update_size (window, screen, TRUE);

    terminal_window_update_tabs_menu_sensitivity (window);
    terminal_window_update_encoding_menu_active_encoding (window);
    terminal_window_update_readonly_checkbox (window);
    terminal_window_update_set_profile_menu_active_profile (window);
    terminal_window_update_copy_sensitivity (screen, window);
    terminal_window_update_zoom_sensitivity (window);
    terminal_window_update_search_sensitivity (screen, window);
}

static void
notebook_page_added_callback (GtkWidget       *notebook,
                              GtkWidget       *container,
                              guint            page_num,
                              TerminalWindow  *window)
{
    TerminalWindowPrivate *priv = window->priv;
    TerminalScreen *screen;
    int pages;

    screen = terminal_screen_container_get_screen (TERMINAL_SCREEN_CONTAINER (container));

    _terminal_debug_print (TERMINAL_DEBUG_MDI,
                           "[window %p] MDI: screen %p inserted\n",
                           window, screen);

    g_signal_connect (G_OBJECT (screen),
                      "profile-set",
                      G_CALLBACK (profile_set_callback),
                      window);

    /* FIXME: only connect on the active screen, not all screens! */
    g_signal_connect (screen, "notify::title",
                      G_CALLBACK (sync_screen_title), window);
    g_signal_connect (screen, "notify::icon-title",
                      G_CALLBACK (sync_screen_icon_title), window);
    g_signal_connect (screen, "notify::icon-title-set",
                      G_CALLBACK (sync_screen_icon_title_set), window);
    g_signal_connect (screen, "selection-changed",
                      G_CALLBACK (terminal_window_update_copy_sensitivity), window);
    g_signal_connect (screen, "hyperlink-hover-uri-changed",
                      G_CALLBACK (screen_hyperlink_hover_uri_changed), window);

    g_signal_connect (screen, "show-popup-menu",
                      G_CALLBACK (screen_show_popup_menu_callback), window);
    g_signal_connect (screen, "match-clicked",
                      G_CALLBACK (screen_match_clicked_cb), window);
    g_signal_connect (screen, "resize-window",
                      G_CALLBACK (screen_resize_window_cb), window);

    g_signal_connect (screen, "close-screen",
                      G_CALLBACK (screen_close_cb), window);

    update_tab_visibility (window, 0);
    terminal_window_update_tabs_menu_sensitivity (window);
    terminal_window_update_search_sensitivity (screen, window);

#if 0
    /* FIXMEchpe: wtf is this doing? */

    /* If we have an active screen, match its size and zoom */
    if (priv->active_screen)
    {
        int current_width, current_height;
        double scale;

        terminal_screen_get_size (priv->active_screen, &current_width, &current_height);
        vte_terminal_set_size (VTE_TERMINAL (screen), current_width, current_height);

        scale = terminal_screen_get_font_scale (priv->active_screen);
        terminal_screen_set_font_scale (screen, scale);
    }
#endif

    if (priv->present_on_insert)
    {
        gtk_window_present (GTK_WINDOW (window));
        priv->present_on_insert = FALSE;
    }
    pages = gtk_notebook_get_n_pages (GTK_NOTEBOOK (notebook));
    if (pages == 2) terminal_window_update_size (window, priv->active_screen, TRUE);
}

static void
notebook_page_removed_callback (GtkWidget       *notebook,
                                GtkWidget       *container,
                                guint            page_num,
                                TerminalWindow  *window)
{
    TerminalWindowPrivate *priv = window->priv;
    TerminalScreen *screen;
    int pages;

    if (priv->disposed)
        return;

    screen = terminal_screen_container_get_screen (TERMINAL_SCREEN_CONTAINER (container));

    _terminal_debug_print (TERMINAL_DEBUG_MDI,
                           "[window %p] MDI: screen %p removed\n",
                           window, screen);

    g_signal_handlers_disconnect_by_func (G_OBJECT (screen),
                                          G_CALLBACK (profile_set_callback),
                                          window);

    g_signal_handlers_disconnect_by_func (G_OBJECT (screen),
                                          G_CALLBACK (sync_screen_title),
                                          window);

    g_signal_handlers_disconnect_by_func (G_OBJECT (screen),
                                          G_CALLBACK (sync_screen_icon_title),
                                          window);

    g_signal_handlers_disconnect_by_func (G_OBJECT (screen),
                                          G_CALLBACK (sync_screen_icon_title_set),
                                          window);

    g_signal_handlers_disconnect_by_func (G_OBJECT (screen),
                                          G_CALLBACK (terminal_window_update_copy_sensitivity),
                                          window);

    g_signal_handlers_disconnect_by_func (G_OBJECT (screen),
                                          G_CALLBACK (screen_hyperlink_hover_uri_changed),
                                          window);

    g_signal_handlers_disconnect_by_func (screen,
                                          G_CALLBACK (screen_show_popup_menu_callback),
                                          window);

    g_signal_handlers_disconnect_by_func (screen,
                                          G_CALLBACK (screen_match_clicked_cb),
                                          window);
    g_signal_handlers_disconnect_by_func (screen,
                                          G_CALLBACK (screen_resize_window_cb),
                                          window);

    g_signal_handlers_disconnect_by_func (screen,
                                          G_CALLBACK (screen_close_cb),
                                          window);

    terminal_window_update_tabs_menu_sensitivity (window);
    update_tab_visibility (window, 0);
    terminal_window_update_search_sensitivity (screen, window);

    pages = gtk_notebook_get_n_pages (GTK_NOTEBOOK (notebook));
    if (pages == 1)
    {
        terminal_window_update_size (window, priv->active_screen, TRUE);
    }
    else if (pages == 0)
    {
        gtk_window_destroy (GTK_WINDOW (window));
    }
}

void
terminal_window_update_copy_selection (TerminalScreen *screen,
        TerminalWindow *window)
{
    TerminalWindowPrivate *priv = window->priv;
    priv->copy_selection =
        terminal_profile_get_property_boolean (terminal_screen_get_profile (screen),
            TERMINAL_PROFILE_COPY_SELECTION);
}

static gboolean
notebook_scroll_cb (GtkEventControllerScroll *controller,
                    gdouble dx,
                    gdouble dy,
                    TerminalWindow *window)
{
    TerminalWindowPrivate *priv = window->priv;
    GtkNotebook *notebook = GTK_NOTEBOOK (priv->notebook);
    GtkWidget *child;
    double delta_x, delta_y;

    child = gtk_notebook_get_nth_page (notebook,
                                       gtk_notebook_get_current_page (notebook));
    if (child == NULL)
        return FALSE;

    /* Scroll deltas from GtkEventControllerScroll are in pixels;
     * scroll units depend on the device. Use sign only. */
    delta_x = dx;
    delta_y = dy;

    if (delta_y > 0 || delta_x > 0)
        gtk_notebook_next_page (notebook);
    else if (delta_y < 0 || delta_x < 0)
        gtk_notebook_prev_page (notebook);

    return TRUE;
}

void
terminal_window_update_geometry (TerminalWindow *window)
{
    TerminalWindowPrivate *priv = window->priv;
    GtkBorder padding;
    GtkRequisition vbox_request;
    int grid_width, grid_height;
    int char_width, char_height;
    int chrome_width, chrome_height;

    if (priv->active_screen == NULL)
        return;

    /* We set geometry hints from the active term; best thing
     * I can think of to do. Other option would be to try to
     * get some kind of union of all hints from all terms in the
     * window, but that doesn't make too much sense.
     */
    terminal_screen_get_cell_size (priv->active_screen, &char_width, &char_height);

    terminal_screen_get_size (priv->active_screen, &grid_width, &grid_height);
    _terminal_debug_print (TERMINAL_DEBUG_GEOMETRY, "%dx%d cells of %dx%d px = %dx%d px\n",
                           grid_width, grid_height, char_width, char_height,
                           char_width * grid_width, char_height * grid_height);

    /* GTK4 widgets have no style-context padding; margins are
     * per-widget and don't apply here. */
    memset (&padding, 0, sizeof (padding));

    _terminal_debug_print (TERMINAL_DEBUG_GEOMETRY, "padding = %dx%d px\n",
                           padding.left + padding.right,
                           padding.top + padding.bottom);

    gtk_widget_get_preferred_size (priv->main_vbox, NULL, &vbox_request);
    _terminal_debug_print (TERMINAL_DEBUG_GEOMETRY, "content area requests %dx%d px\n",
                           vbox_request.width, vbox_request.height);

    chrome_width = vbox_request.width - (char_width * grid_width);
    chrome_height = vbox_request.height - (char_height * grid_height);
    _terminal_debug_print (TERMINAL_DEBUG_GEOMETRY, "chrome: %dx%d px\n",
                           chrome_width, chrome_height);

    /* We need these for the size calculation in terminal_window_update_size(),
     * so we set them unconditionally. */
    priv->old_char_width = char_width;
    priv->old_char_height = char_height;
    priv->old_chrome_width = chrome_width;
    priv->old_chrome_height = chrome_height;
    priv->old_padding_width = padding.left + padding.right;
    priv->old_padding_height = padding.top + padding.bottom;
}

static void
file_new_window_callback (GSimpleAction *action,
					   GVariant *parameter,
                            TerminalWindow *window)
{
    TerminalWindowPrivate *priv = window->priv;
    TerminalApp *app;
    TerminalWindow *new_window;
    TerminalProfile *profile;
    char *new_working_directory;

    app = terminal_app_get ();

    profile = NULL;
    if (parameter != NULL && g_variant_is_of_type (parameter, G_VARIANT_TYPE_INT32))
        terminal_window_profile_for_index (window, g_variant_get_int32 (parameter), &profile);
    if (!profile)
        profile = terminal_screen_get_profile (priv->active_screen);
    if (!profile)
        profile = terminal_app_get_profile_for_new_term (app);
    if (!profile)
        return;

    if (_terminal_profile_get_forgotten (profile))
        return;

    new_window = terminal_app_new_window (app, gtk_widget_get_display (GTK_WIDGET (window)));

    new_working_directory = terminal_screen_get_current_dir (priv->active_screen);
    terminal_app_new_terminal (app, new_window, profile,
                               NULL, NULL,
                               new_working_directory,
                               terminal_screen_get_initial_environment (priv->active_screen),
                               1.0);
    g_free (new_working_directory);

    gtk_window_present (GTK_WINDOW (new_window));
}

static void
file_new_tab_callback (GSimpleAction *action,
					   GVariant *parameter,
                       TerminalWindow *window)
{
    TerminalWindowPrivate *priv = window->priv;
    TerminalApp *app;
    TerminalProfile *profile;
    char *new_working_directory;

    app = terminal_app_get ();
    profile = NULL;
    if (parameter != NULL && g_variant_is_of_type (parameter, G_VARIANT_TYPE_INT32))
        terminal_window_profile_for_index (window, g_variant_get_int32 (parameter), &profile);
    if (!profile)
        profile = terminal_screen_get_profile (priv->active_screen);
    if (!profile)
        profile = terminal_app_get_profile_for_new_term (app);
    if (!profile)
        return;

    if (_terminal_profile_get_forgotten (profile))
        return;

    new_working_directory = terminal_screen_get_current_dir (priv->active_screen);
    terminal_app_new_terminal (app, window, profile,
                               NULL, NULL,
                               new_working_directory,
                               terminal_screen_get_initial_environment (priv->active_screen),
                               1.0);
    g_free (new_working_directory);
}

static void
confirm_close_response_cb (GtkWidget *dialog,
                           int response,
                           TerminalWindow *window)
{
    TerminalScreen *screen;

    screen = g_object_get_data (G_OBJECT (dialog), "close-screen");

    gtk_window_destroy (GTK_WINDOW (dialog));

    if (response != GTK_RESPONSE_ACCEPT)
        return;

    if (screen)
        terminal_window_remove_screen (window, screen);
    else
        gtk_window_destroy (GTK_WINDOW (window));
}

/* Returns: TRUE if closing needs to wait until user confirmation;
 * FALSE if the terminal or window can close immediately.
 */
static gboolean
confirm_close_window_or_tab (TerminalWindow *window,
                             TerminalScreen *screen)
{
    GtkBuilder *builder;
    TerminalWindowPrivate *priv = window->priv;
    GtkWidget *dialog;
    gboolean has_processes = FALSE;
    int n_tabs;
    char *confirm_msg;

    if (!g_settings_get_boolean (settings_global, "confirm-window-close"))
        return FALSE;

    if (screen)
    {
        has_processes = terminal_screen_has_foreground_process (screen);
        n_tabs = 1;
    }
    else
    {
        GList *tabs, *t;

        tabs = terminal_window_list_screen_containers (window);
        n_tabs = g_list_length (tabs);

        for (t = tabs; t != NULL; t = t->next)
        {
            TerminalScreen *terminal_screen;

            terminal_screen = terminal_screen_container_get_screen (TERMINAL_SCREEN_CONTAINER (t->data));
            has_processes = terminal_screen_has_foreground_process (terminal_screen);
            if (has_processes)
                break;
        }
        g_list_free (tabs);
    }

    if (has_processes)
    {
        if (n_tabs > 1)
            confirm_msg = _("There are still processes running in some terminals in this window.\n"
                            "Closing the window will kill all of them.");
        else
            confirm_msg = _("There is still a process running in this terminal.\n"
                            "Closing the terminal will kill it.");
    } else if (n_tabs > 1)
            confirm_msg = _("There are multiple tabs open in this window.");
    else
        return FALSE;

    builder = gtk_builder_new_from_resource (TERMINAL_RESOURCES_PATH_PREFIX G_DIR_SEPARATOR_S "ui/confirm-close-dialog.ui");
    priv->confirm_close_dialog = dialog = GTK_WIDGET (gtk_builder_get_object (builder, "confirm_close_dialog"));
    if (n_tabs > 1) {
        gtk_label_set_text (GTK_LABEL (gtk_builder_get_object (builder, "question_text")), _("Close this window?"));
        gtk_button_set_label (GTK_BUTTON (gtk_builder_get_object (builder, "button_close")), _("C_lose Window"));
    } else {
        gtk_label_set_text (GTK_LABEL (gtk_builder_get_object (builder, "question_text")), _("Close this terminal?"));
        gtk_button_set_label (GTK_BUTTON (gtk_builder_get_object (builder, "button_close")), _("C_lose Terminal"));
    }
    gtk_label_set_text (GTK_LABEL (gtk_builder_get_object (builder, "description_text")), confirm_msg);

    g_object_set_data (G_OBJECT (dialog), "close-screen", screen);

    g_signal_connect (dialog, "destroy",
                      G_CALLBACK (terminal_window_dialog_destroyed_cb), &priv->confirm_close_dialog);
    terminal_util_connect_dialog_button_response (GTK_WINDOW (dialog),
                                                  GTK_WIDGET (gtk_builder_get_object (builder, "button_cancel")),
                                                  GTK_RESPONSE_CANCEL,
                                                  G_CALLBACK (confirm_close_response_cb), window);
    terminal_util_connect_dialog_button_response (GTK_WINDOW (dialog),
                                                  GTK_WIDGET (gtk_builder_get_object (builder, "button_close")),
                                                  GTK_RESPONSE_ACCEPT,
                                                  G_CALLBACK (confirm_close_response_cb), window);
    terminal_util_connect_dialog_close_response (GTK_WINDOW (dialog),
                                                 G_CALLBACK (confirm_close_response_cb), window);
    g_object_unref (builder);

    gtk_window_set_transient_for (GTK_WINDOW (dialog), GTK_WINDOW (window));
    gtk_window_set_title (GTK_WINDOW (dialog), "");
    gtk_window_present (GTK_WINDOW (dialog));

    return TRUE;
}

static void
file_close_window_callback (GSimpleAction *action,
					   GVariant *parameter,
                            TerminalWindow *window)
{
    if (confirm_close_window_or_tab (window, NULL))
        return;

    gtk_window_destroy (GTK_WINDOW (window));
}

#ifdef ENABLE_SAVE
typedef struct
{
	VteTerminal *terminal;
	GtkWindow   *parent;
} SaveContentsData;

static void
save_contents_dialog_open_cb (GObject      *source,
                              GAsyncResult *result,
                              gpointer      user_data)
{
	SaveContentsData *data = user_data;
	GFile *file;
	GOutputStream *stream;
	GError *error = NULL;

	file = gtk_file_dialog_save_finish (GTK_FILE_DIALOG (source), result, &error);
	if (error != NULL)
	{
		if (!g_error_matches (error, G_IO_ERROR, G_IO_ERROR_CANCELLED))
			terminal_util_show_error_dialog (data->parent, NULL, error,
			                                 "%s", _("Could not save contents"));
		g_error_free (error);
		goto out;
	}

	if (file != NULL)
	{
		stream = G_OUTPUT_STREAM (g_file_replace (file, NULL, FALSE,
		                                        G_FILE_CREATE_NONE, NULL, &error));

		if (stream)
		{
			/* FIXME
			 * Should be replaced with the async version when vte implements that.
			 */
			vte_terminal_write_contents_sync (data->terminal, stream,
			                                  VTE_WRITE_DEFAULT,
			                                  NULL, &error);
			g_object_unref (stream);
		}

		if (error != NULL)
		{
			terminal_util_show_error_dialog (data->parent, NULL, error,
			                                 "%s", _("Could not save contents"));
			g_error_free (error);
		}

		g_object_unref (file);
	}

out:
	g_object_unref (data->terminal);
	g_object_unref (data->parent);
	g_object_unref (source);
	g_free (data);
}
#endif /* ENABLE_SAVE */

static void
file_save_contents_callback (GSimpleAction *action,
					   GVariant *parameter,
                             TerminalWindow *window)
{
#ifdef ENABLE_SAVE
    TerminalWindowPrivate *priv = window->priv;
    VteTerminal *terminal;
    GtkFileDialog *dialog;
    GFile *desktop;
    SaveContentsData *data;

    if (!priv->active_screen)
        return;

    terminal = VTE_TERMINAL (priv->active_screen);
    g_return_if_fail (VTE_IS_TERMINAL (terminal));

    dialog = gtk_file_dialog_new ();
    gtk_file_dialog_set_title (dialog, _("Save as..."));
    gtk_file_dialog_set_accept_label (dialog, _("_Save"));
    gtk_file_dialog_set_modal (dialog, TRUE);

    desktop = g_file_new_for_path (g_get_user_special_dir (G_USER_DIRECTORY_DESKTOP));
    if (desktop != NULL)
    {
        gtk_file_dialog_set_initial_folder (dialog, desktop);
        g_object_unref (desktop);
    }

    data = g_new0 (SaveContentsData, 1);
    data->terminal = g_object_ref (terminal);
    data->parent = GTK_WINDOW (g_object_ref (window));

    gtk_file_dialog_save (dialog, GTK_WINDOW (window), NULL,
                          save_contents_dialog_open_cb, data);
#endif /* ENABLE_SAVE */
}

static void
file_close_tab_callback (GSimpleAction *action,
					   GVariant *parameter,
                         TerminalWindow *window)
{
    TerminalWindowPrivate *priv = window->priv;
    TerminalScreen *active_screen = priv->active_screen;

    if (!active_screen)
        return;

    if (confirm_close_window_or_tab (window, active_screen))
        return;

    terminal_window_remove_screen (window, active_screen);
}

static void
terminal_window_copy_selection (TerminalWindow *window)
{
    TerminalWindowPrivate *priv = window->priv;
    TerminalScreen *screen;
    GdkClipboard *clipboard;
    char *text;
    char *trimmed;
    gsize len;

    if (!priv->active_screen ||
        !vte_terminal_get_has_selection (VTE_TERMINAL (priv->active_screen)))
        return;

    screen = priv->active_screen;

#if VTE_CHECK_VERSION (0, 50, 0)
    text = vte_terminal_get_text_selected (VTE_TERMINAL (screen), VTE_FORMAT_TEXT);
    if (text == NULL)
        return;

    /* Trim trailing whitespace so a copied command is not executed
     * the moment it is pasted. Only ASCII whitespace is stripped so
     * multibyte UTF-8 sequences at the end of the selection are kept
     * intact. */
    len = strlen (text);
    while (len > 0 &&
           (text[len - 1] == '\n' || text[len - 1] == '\r' ||
            text[len - 1] == '\t' || text[len - 1] == ' '))
        len--;

    if (len == strlen (text))
    {
        vte_terminal_copy_clipboard_format (VTE_TERMINAL (screen), VTE_FORMAT_TEXT);
        g_free (text);
        return;
    }

    trimmed = g_strndup (text, len);
    clipboard = gdk_display_get_clipboard (gtk_widget_get_display (GTK_WIDGET (window)));
    gdk_clipboard_set_text (clipboard, trimmed);
    g_free (trimmed);
    g_free (text);
#else
    vte_terminal_copy_clipboard (VTE_TERMINAL (screen));
#endif
}

static void
edit_copy_callback (GSimpleAction *action,
					   GVariant *parameter,
                     TerminalWindow *window)
{
    TerminalWindowPrivate *priv = window->priv;

    if (!priv->active_screen)
        return;

    terminal_window_copy_selection (window);
}

typedef struct
{
    TerminalScreen *screen;
    gboolean uris_as_paths;
} PasteData;

static void
clipboard_uris_received_cb (GdkClipboard *clipboard,
                            GAsyncResult *result,
                            PasteData *data)
{
    const GValue *value;
    char **uris;
    char *text;
    gsize len;

    value = gdk_clipboard_read_value_finish (clipboard, result, NULL);
    if (value == NULL || !G_VALUE_HOLDS (value, G_TYPE_STRV))
    {
        g_object_unref (data->screen);
        g_slice_free (PasteData, data);
        return;
    }

    uris = g_value_dup_boxed (value);
    if (uris == NULL)
    {
        g_object_unref (data->screen);
        g_slice_free (PasteData, data);
        return;
    }

    /* This potentially modifies the strings in |uris| but that's ok */
    terminal_util_transform_uris_to_quoted_fuse_paths (uris);

    text = terminal_util_concat_uris (uris, &len);
    vte_terminal_feed_child (VTE_TERMINAL (data->screen), text, len);
    g_free (text);
    g_strfreev (uris);

    g_object_unref (data->screen);
    g_slice_free (PasteData, data);
}

typedef struct
{
    TerminalScreen *screen;
    GtkWidget *dialog;
    gboolean cleaned;
    gboolean destroying;
} PasteConfirmData;

static void
paste_confirm_release (PasteConfirmData *data)
{
    if (data->cleaned)
        return;

    data->cleaned = TRUE;
    g_object_unref (data->screen);
    g_slice_free (PasteConfirmData, data);
}

static void
paste_confirm_destroy_cb (GtkWidget *widget, gpointer user_data)
{
    PasteConfirmData *data = user_data;

    if (data->destroying)
        return;

    paste_confirm_release (data);
}

static void
paste_confirm_done (PasteConfirmData *data,
                    gboolean          paste)
{
    if (paste)
        vte_terminal_paste_clipboard (VTE_TERMINAL (data->screen));

    data->destroying = TRUE;
    if (data->dialog != NULL)
    {
        gtk_window_destroy (GTK_WINDOW (data->dialog));
        data->dialog = NULL;
    }
    paste_confirm_release (data);
}

static void
paste_confirm_paste_cb (GtkButton *button,
                        gpointer   user_data)
{
    paste_confirm_done (user_data, TRUE);
}

static void
paste_confirm_cancel_cb (GtkButton *button,
                         gpointer   user_data)
{
    paste_confirm_done (user_data, FALSE);
}

static void
terminal_window_confirm_paste_async (TerminalWindow *window,
                                     PasteConfirmData *data)
{
    GtkWidget *content;
    GtkWidget *action_box;
    GtkWidget *paste_button;
    GtkWidget *cancel_button;
    GtkWidget *label;

    data->dialog = gtk_window_new ();
    gtk_window_set_title (GTK_WINDOW (data->dialog), "");
    gtk_window_set_transient_for (GTK_WINDOW (data->dialog), GTK_WINDOW (window));
    gtk_window_set_modal (GTK_WINDOW (data->dialog), TRUE);
    gtk_window_set_destroy_with_parent (GTK_WINDOW (data->dialog), TRUE);
    g_signal_connect (data->dialog, "destroy",
                      G_CALLBACK (paste_confirm_destroy_cb), data);

    content = gtk_box_new (GTK_ORIENTATION_VERTICAL, 12);
    gtk_widget_set_margin_top (content, 12);
    gtk_widget_set_margin_bottom (content, 12);
    gtk_widget_set_margin_start (content, 12);
    gtk_widget_set_margin_end (content, 12);
    gtk_window_set_child (GTK_WINDOW (data->dialog), content);

    label = gtk_label_new (_("The clipboard contains multiple lines. Pasting it may execute multiple commands at once."));
    gtk_label_set_wrap (GTK_LABEL (label), TRUE);
    gtk_label_set_xalign (GTK_LABEL (label), 0.0);
    gtk_box_append (GTK_BOX (content), label);

    action_box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_widget_set_halign (action_box, GTK_ALIGN_END);
    gtk_box_append (GTK_BOX (content), action_box);

    cancel_button = gtk_button_new_with_label (_("Cancel"));
    g_signal_connect (cancel_button, "clicked", G_CALLBACK (paste_confirm_cancel_cb), data);
    gtk_box_append (GTK_BOX (action_box), cancel_button);

    paste_button = gtk_button_new_with_label (_("Paste"));
    gtk_widget_add_css_class (paste_button, "suggested-action");
    g_signal_connect (paste_button, "clicked", G_CALLBACK (paste_confirm_paste_cb), data);
    gtk_box_append (GTK_BOX (action_box), paste_button);

    gtk_window_present (GTK_WINDOW (data->dialog));
}

static void
clipboard_text_received_cb (GObject      *source_object,
                            GAsyncResult *result,
                            gpointer      user_data)
{
    PasteData *data = user_data;
    GdkClipboard *clipboard = GDK_CLIPBOARD (source_object);
    const GValue *value;
    const gchar *text;
    gboolean has_newlines;
    TerminalWindow *window;

    value = gdk_clipboard_read_value_finish (clipboard, result, NULL);
    if (value == NULL || !G_VALUE_HOLDS (value, G_TYPE_STRING))
    {
        g_object_unref (data->screen);
        g_slice_free (PasteData, data);
        return;
    }
    text = g_value_get_string (value);
    has_newlines = text != NULL && strchr (text, '\n') != NULL;

    if (!has_newlines ||
        !g_settings_get_boolean (settings_global, "confirm-paste"))
    {
        vte_terminal_paste_clipboard (VTE_TERMINAL (data->screen));
        g_object_unref (data->screen);
        g_slice_free (PasteData, data);
        return;
    }

    window = TERMINAL_WINDOW (gtk_widget_get_ancestor (GTK_WIDGET (data->screen), GTK_TYPE_WINDOW));
    if (window == NULL)
    {
        g_object_unref (data->screen);
        g_slice_free (PasteData, data);
        return;
    }

    {
        PasteConfirmData *cdata = g_slice_new0 (PasteConfirmData);
        cdata->screen = data->screen;   /* ownership transfers to cdata */
        cdata->dialog = NULL;
        g_slice_free (PasteData, data);
        terminal_window_confirm_paste_async (window, cdata);
    }
}

static void
edit_paste_callback (GSimpleAction *action,
					   GVariant *parameter,
                      TerminalWindow *window)
{
    TerminalWindowPrivate *priv = window->priv;
    GdkClipboard *clipboard;
    PasteData *data;
    const char *name;

    if (!priv->active_screen)
        return;

    clipboard = gdk_display_get_clipboard (gtk_widget_get_display (GTK_WIDGET (window)));
    name = g_action_get_name (G_ACTION (action));

    data = g_slice_new (PasteData);
    data->screen = g_object_ref (priv->active_screen);
    data->uris_as_paths = (name == I_("EditPasteURIPaths") || name == I_("PopupPasteURIPaths"));

    if (data->uris_as_paths)
    {
        GdkContentFormats *formats = gdk_clipboard_get_formats (clipboard);
        gboolean has_uris = formats != NULL &&
            gdk_content_formats_contain_mime_type (formats, "text/uri-list");

        if (has_uris)
        {
            gdk_clipboard_read_value_async (clipboard, G_TYPE_STRV,
                                            G_PRIORITY_DEFAULT, NULL,
                                            (GAsyncReadyCallback) clipboard_uris_received_cb,
                                            data);
            return;
        }
    }

    if (g_settings_get_boolean (settings_global, "confirm-paste"))
    {
        gdk_clipboard_read_value_async (clipboard, G_TYPE_STRING,
                                        G_PRIORITY_DEFAULT, NULL,
                                        (GAsyncReadyCallback) clipboard_text_received_cb,
                                        data);
        return;
    }

    vte_terminal_paste_clipboard (VTE_TERMINAL (priv->active_screen));
    g_object_unref (data->screen);
    g_slice_free (PasteData, data);
}

static void
edit_select_all_callback (GSimpleAction *action,
					   GVariant *parameter,
                          TerminalWindow *window)
{
    TerminalWindowPrivate *priv = window->priv;

    if (!priv->active_screen)
        return;

    vte_terminal_select_all (VTE_TERMINAL (priv->active_screen));
}

static void
edit_keybindings_callback (GSimpleAction *action,
					   GVariant *parameter,
                           TerminalWindow *window)
{
    terminal_app_edit_keybindings (terminal_app_get (),
                                   GTK_WINDOW (window));
}

static void
edit_current_profile_callback (GSimpleAction *action,
					   GVariant *parameter,
                               TerminalWindow *window)
{
    TerminalWindowPrivate *priv = window->priv;

    terminal_app_edit_profile (terminal_app_get (),
                               terminal_screen_get_profile (priv->active_screen),
                               GTK_WINDOW (window),
                               NULL);
}

static void
file_new_profile_callback (GSimpleAction *action,
					   GVariant *parameter,
                           TerminalWindow *window)
{
    TerminalWindowPrivate *priv = window->priv;

    terminal_app_new_profile (terminal_app_get (),
                              terminal_screen_get_profile (priv->active_screen),
                              GTK_WINDOW (window));
}

static void
edit_profiles_callback (GSimpleAction *action,
					   GVariant *parameter,
                        TerminalWindow *window)
{
    terminal_app_manage_profiles (terminal_app_get (),
                                  GTK_WINDOW (window));
}

static void
view_menubar_toggled_callback (GSimpleAction *action,
					   GVariant *parameter,
                               TerminalWindow *window)
{
    {
        GVariant *state = g_action_get_state (G_ACTION (action));
        terminal_window_set_menubar_visible (window, state != NULL && g_variant_get_boolean (state));
    }
}

static void
terminal_window_fullscreen_notify_cb (TerminalWindow *window)
{
    terminal_action_set_state (window, "ViewFullscreen",
                               gtk_window_is_fullscreen (GTK_WINDOW (window)));
}

static void
view_fullscreen_toggled_callback (GSimpleAction *action,
					   GVariant *parameter,
                                  TerminalWindow *window)
{
    g_return_if_fail (gtk_widget_get_realized (GTK_WIDGET (window)));

    if (gtk_window_is_fullscreen (GTK_WINDOW (window)))
        gtk_window_unfullscreen (GTK_WINDOW (window));
    else
        gtk_window_fullscreen (GTK_WINDOW (window));
}

static const double zoom_factors[] =
{
    TERMINAL_SCALE_MINIMUM,
    TERMINAL_SCALE_XXXXX_SMALL,
    TERMINAL_SCALE_XXXX_SMALL,
    TERMINAL_SCALE_XXX_SMALL,
    PANGO_SCALE_XX_SMALL,
    PANGO_SCALE_X_SMALL,
    PANGO_SCALE_SMALL,
    PANGO_SCALE_MEDIUM,
    PANGO_SCALE_LARGE,
    PANGO_SCALE_X_LARGE,
    PANGO_SCALE_XX_LARGE,
    TERMINAL_SCALE_XXX_LARGE,
    TERMINAL_SCALE_XXXX_LARGE,
    TERMINAL_SCALE_XXXXX_LARGE,
    TERMINAL_SCALE_MAXIMUM
};

static gboolean
terminal_screen_scroll_cb (GtkEventControllerScroll *controller,
                           double                    dx G_GNUC_UNUSED,
                           double                    dy,
                           TerminalScreen           *screen)
{
    GdkEvent *event;
    GdkModifierType state;
    double current, scale;
    TerminalWindow *window;

    event = gtk_event_controller_get_current_event (GTK_EVENT_CONTROLLER (controller));
    state = gdk_event_get_modifier_state (event);
    if (!(state & GDK_CONTROL_MASK))
        return FALSE;

    current = terminal_screen_get_font_scale (screen);
    if (dy > 0)
    {
        if (!find_larger_zoom_factor (current, &scale))
            return TRUE;
    }
    else if (dy < 0)
    {
        if (!find_smaller_zoom_factor (current, &scale))
            return TRUE;
    }
    else
        return TRUE;

    terminal_screen_set_font_scale (screen, scale);

    window = TERMINAL_WINDOW (gtk_widget_get_ancestor (GTK_WIDGET (screen), GTK_TYPE_WINDOW));
    if (window != NULL)
        terminal_window_update_zoom_sensitivity (window);

    return TRUE;
}

static gboolean
find_larger_zoom_factor (double  current,
                         double *found)
{
    guint i;

    for (i = 0; i < G_N_ELEMENTS (zoom_factors); ++i)
    {
        /* Find a font that's larger than this one */
        if ((zoom_factors[i] - current) > 1e-6)
        {
            *found = zoom_factors[i];
            return TRUE;
        }
    }

    return FALSE;
}

static gboolean
find_smaller_zoom_factor (double  current,
                          double *found)
{
    int i;

    i = (int) G_N_ELEMENTS (zoom_factors) - 1;
    while (i >= 0)
    {
        /* Find a font that's smaller than this one */
        if ((current - zoom_factors[i]) > 1e-6)
        {
            *found = zoom_factors[i];
            return TRUE;
        }

        --i;
    }

    return FALSE;
}

static void
view_zoom_in_callback (GSimpleAction *action,
					   GVariant *parameter,
                       TerminalWindow *window)
{
    TerminalWindowPrivate *priv = window->priv;
    double current;

    if (priv->active_screen == NULL)
        return;

    current = terminal_screen_get_font_scale (priv->active_screen);
    if (!find_larger_zoom_factor (current, &current))
        return;

    terminal_screen_set_font_scale (priv->active_screen, current);
    terminal_window_update_zoom_sensitivity (window);
}

static void
view_zoom_out_callback (GSimpleAction *action,
					   GVariant *parameter,
                        TerminalWindow *window)
{
    TerminalWindowPrivate *priv = window->priv;
    double current;

    if (priv->active_screen == NULL)
        return;

    current = terminal_screen_get_font_scale (priv->active_screen);
    if (!find_smaller_zoom_factor (current, &current))
        return;

    terminal_screen_set_font_scale (priv->active_screen, current);
    terminal_window_update_zoom_sensitivity (window);
}

static void
view_zoom_normal_callback (GSimpleAction *action,
					   GVariant *parameter,
                           TerminalWindow *window)
{
    TerminalWindowPrivate *priv = window->priv;

    if (priv->active_screen == NULL)
        return;

    terminal_screen_set_font_scale (priv->active_screen, PANGO_SCALE_MEDIUM);
    terminal_window_update_zoom_sensitivity (window);
}

static void
search_find_response_callback (GtkWidget *dialog,
                               int        response,
                               gpointer   user_data)
{
    TerminalWindow *window = TERMINAL_WINDOW (user_data);
    TerminalWindowPrivate *priv = window->priv;
    TerminalSearchFlags flags;
    VteRegex *regex;

    if (response != GTK_RESPONSE_ACCEPT)
        return;

    if (G_UNLIKELY (!priv->active_screen))
        return;

    regex = terminal_search_dialog_get_regex (dialog);
    g_return_if_fail (regex != NULL);

    flags = terminal_search_dialog_get_search_flags (dialog);

    vte_terminal_search_set_regex (VTE_TERMINAL (priv->active_screen), regex, 0);
    vte_terminal_search_set_wrap_around (VTE_TERMINAL (priv->active_screen),
                                         (flags & TERMINAL_SEARCH_FLAG_WRAP_AROUND));

    if (flags & TERMINAL_SEARCH_FLAG_BACKWARDS)
        vte_terminal_search_find_previous (VTE_TERMINAL (priv->active_screen));
    else
        vte_terminal_search_find_next (VTE_TERMINAL (priv->active_screen));

    terminal_window_update_search_sensitivity (priv->active_screen, window);
}

static gboolean
search_dialog_close_request_cb (GtkWindow  *window G_GNUC_UNUSED,
                                gpointer    user_data G_GNUC_UNUSED)
{
    /* prevent destruction */
    return TRUE;
}

static void
search_find_callback (GSimpleAction *action,
					   GVariant *parameter,
                      TerminalWindow *window)
{
    TerminalWindowPrivate *priv = window->priv;

    if (!priv->search_find_dialog)
    {
        GtkWidget *dialog;

        dialog = priv->search_find_dialog = terminal_search_dialog_new (GTK_WINDOW (window));

        g_signal_connect (dialog, "destroy",
                          G_CALLBACK (terminal_window_dialog_destroyed_cb), &priv->search_find_dialog);
        terminal_search_dialog_set_response_callback (dialog,
                                                      G_CALLBACK (search_find_response_callback),
                                                      window);
        g_signal_connect (dialog, "close-request",
                          G_CALLBACK (search_dialog_close_request_cb), NULL);
    }

    terminal_search_dialog_present (priv->search_find_dialog);
}

static void
search_find_next_callback (GSimpleAction *action,
					   GVariant *parameter,
                           TerminalWindow *window)
{
    if (G_UNLIKELY (!window->priv->active_screen))
        return;

    vte_terminal_search_find_next (VTE_TERMINAL (window->priv->active_screen));
}

static void
search_find_prev_callback (GSimpleAction *action,
					   GVariant *parameter,
                           TerminalWindow *window)
{
    if (G_UNLIKELY (!window->priv->active_screen))
        return;

    vte_terminal_search_find_previous (VTE_TERMINAL (window->priv->active_screen));
}

static void
search_clear_highlight_callback (GSimpleAction *action,
					   GVariant *parameter,
                                 TerminalWindow *window)
{
    if (G_UNLIKELY (!window->priv->active_screen))
        return;

    vte_terminal_search_set_regex (VTE_TERMINAL (window->priv->active_screen), NULL, 0);
}

static void
terminal_next_or_previous_profile_cb (GSimpleAction *action,
					   GVariant *parameter,
                              TerminalWindow *window)
{
    TerminalWindowPrivate *priv = window->priv;
    TerminalProfile *active_profile, *new_profile = NULL;
    GList *profiles, *p;

    const char *name;
    guint backwards = 0;

    name = g_action_get_name (G_ACTION (action));
    if (strcmp (name, "ProfilePrevious") == 0)
    {
        backwards = 1;
    }

    profiles = terminal_app_get_profile_list (terminal_app_get ());
    if (profiles == NULL)
        return;

    if (priv->active_screen)
        active_profile = terminal_screen_get_profile (priv->active_screen);
    else
        return;

    for (p = profiles; p != NULL; p = p->next)
    {
        TerminalProfile *profile = (TerminalProfile *) p->data;
        if (profile == active_profile)
        {
            if (backwards) {
                p = p->prev;
                if (p == NULL)
                    p = g_list_last (profiles);
                new_profile = p->data;
                break;
            }
            else
            {
                p = p->next;
                if (p == NULL)
                    p = g_list_first (profiles);
                new_profile = p->data;
                break;
            }
        }
    }

    if (new_profile)
        terminal_screen_set_profile (priv->active_screen, new_profile);

    g_list_free (profiles);
}

static void
terminal_set_title_dialog_response_cb (GtkWidget *dialog,
                                       int response,
                                       TerminalScreen *screen)
{
    if (response == GTK_RESPONSE_OK)
    {
        GtkEntry *entry;
        const char *text;

        entry = GTK_ENTRY (g_object_get_data (G_OBJECT (dialog), "title-entry"));
        text = gtk_editable_get_text (GTK_EDITABLE (entry));
        terminal_screen_set_user_title (screen, text);
    }

    gtk_window_destroy (GTK_WINDOW (dialog));
    gtk_widget_grab_focus (GTK_WIDGET (screen));
}

static void
terminal_set_title_callback (GSimpleAction *action,
					   GVariant *parameter,
                             TerminalWindow *window)
{
    GtkBuilder *builder;
    TerminalWindowPrivate *priv = window->priv;
    GtkWidget *dialog, *entry;

    if (priv->active_screen == NULL)
        return;

    builder = gtk_builder_new_from_resource (TERMINAL_RESOURCES_PATH_PREFIX G_DIR_SEPARATOR_S "ui/set-title-dialog.ui");
    dialog = GTK_WIDGET (gtk_builder_get_object (builder, "dialog"));
    entry = GTK_WIDGET (gtk_builder_get_object (builder, "title_entry"));

    gtk_widget_grab_focus (entry);
    gtk_editable_set_text (GTK_EDITABLE (entry), terminal_screen_get_raw_title (priv->active_screen));
    gtk_editable_select_region (GTK_EDITABLE (entry), 0, -1);
    g_object_set_data (G_OBJECT (dialog), "title-entry", entry);

    terminal_util_connect_dialog_button_response (GTK_WINDOW (dialog),
                                                  GTK_WIDGET (gtk_builder_get_object (builder, "button1")),
                                                  GTK_RESPONSE_CANCEL,
                                                  G_CALLBACK (terminal_set_title_dialog_response_cb),
                                                  priv->active_screen);
    terminal_util_connect_dialog_button_response (GTK_WINDOW (dialog),
                                                  GTK_WIDGET (gtk_builder_get_object (builder, "button2")),
                                                  GTK_RESPONSE_OK,
                                                  G_CALLBACK (terminal_set_title_dialog_response_cb),
                                                  priv->active_screen);
    terminal_util_connect_dialog_close_response (GTK_WINDOW (dialog),
                                                 G_CALLBACK (terminal_set_title_dialog_response_cb),
                                                 priv->active_screen);
    g_object_unref (builder);

    gtk_window_set_transient_for (GTK_WINDOW (dialog), GTK_WINDOW (window));

    gtk_window_present (GTK_WINDOW (dialog));
}

static void
terminal_add_encoding_callback (GSimpleAction *action,
					   GVariant *parameter,
                                TerminalWindow *window)
{
    terminal_app_edit_encodings (terminal_app_get (),
                                 GTK_WINDOW (window));
}

static void
terminal_readonly_toggled_callback (GSimpleAction *action,
					   GVariant *parameter,
                                    TerminalWindow *window)
{
    TerminalScreen *screen = window->priv->active_screen;
    gboolean checked;

    {
        GVariant *state = g_action_get_state (G_ACTION (action));
        checked = state != NULL && g_variant_get_boolean (state);
    }

    vte_terminal_set_input_enabled (VTE_TERMINAL (screen), !checked);

    /* update titles since (Read Only) may be added or removed */
    sync_screen_icon_title_set (screen, NULL, window);
    sync_screen_icon_title (screen, NULL, window);
    sync_screen_title (screen, NULL, window);
}

static void
terminal_reset_callback (GSimpleAction *action,
					   GVariant *parameter,
                         TerminalWindow *window)
{
    TerminalWindowPrivate *priv = window->priv;

    if (priv->active_screen == NULL)
        return;

    vte_terminal_reset (VTE_TERMINAL (priv->active_screen), TRUE, FALSE);
}

static void
terminal_reset_clear_callback (GSimpleAction *action,
					   GVariant *parameter,
                               TerminalWindow *window)
{
    TerminalWindowPrivate *priv = window->priv;

    if (priv->active_screen == NULL)
        return;

    vte_terminal_reset (VTE_TERMINAL (priv->active_screen), TRUE, TRUE);
}

static void
tabs_next_or_previous_tab_cb (GSimpleAction *action,
					   GVariant *parameter,
                              TerminalWindow *window)
{
    TerminalWindowPrivate *priv = window->priv;
    const char *name;
    guint keyval = 0;

    name = g_action_get_name (G_ACTION (action));
    if (strcmp (name, "TabsNext") == 0)
    {
        keyval = GDK_KEY_Page_Down;
    }
    else if (strcmp (name, "TabsPrevious") == 0)
    {
        keyval = GDK_KEY_Page_Up;
    }

    if (keyval == GDK_KEY_Page_Down)
        gtk_notebook_next_page (GTK_NOTEBOOK (priv->notebook));
    else if (keyval == GDK_KEY_Page_Up)
        gtk_notebook_prev_page (GTK_NOTEBOOK (priv->notebook));
}

static void
tabs_move_left_callback (GSimpleAction *action,
					   GVariant *parameter,
                         TerminalWindow *window)
{
    TerminalWindowPrivate *priv = window->priv;
    GtkNotebook *notebook = GTK_NOTEBOOK (priv->notebook);
    gint page_num,last_page;
    GtkWidget *page;

    page_num = gtk_notebook_get_current_page (notebook);
    last_page = gtk_notebook_get_n_pages (notebook) - 1;
    page = gtk_notebook_get_nth_page (notebook, page_num);

    gtk_notebook_reorder_child (notebook, page, page_num == 0 ? last_page : page_num - 1);
}

static void
tabs_move_right_callback (GSimpleAction *action,
					   GVariant *parameter,
                          TerminalWindow *window)
{
    TerminalWindowPrivate *priv = window->priv;
    GtkNotebook *notebook = GTK_NOTEBOOK (priv->notebook);
    gint page_num,last_page;
    GtkWidget *page;

    page_num = gtk_notebook_get_current_page (notebook);
    last_page = gtk_notebook_get_n_pages (notebook) - 1;
    page = gtk_notebook_get_nth_page (notebook, page_num);

    gtk_notebook_reorder_child (notebook, page, page_num == last_page ? 0 : page_num + 1);
}

static void
tabs_detach_tab_callback (GSimpleAction *action,
					   GVariant *parameter,
                          TerminalWindow *window)
{
    TerminalWindowPrivate *priv = window->priv;
    TerminalApp *app;
    TerminalWindow *new_window;
    TerminalScreen *screen;

    app = terminal_app_get ();

    screen = priv->active_screen;

    new_window = terminal_app_new_window (app, gtk_widget_get_display (GTK_WIDGET (window)));

    terminal_window_move_screen (window, new_window, screen, -1);

    /* FIXME: this seems wrong if tabs are shown in the window */
    terminal_window_update_size (new_window, screen, FALSE);

    gtk_window_present (GTK_WINDOW (new_window));
}

static void
help_contents_callback (GSimpleAction *action,
					   GVariant *parameter,
                        TerminalWindow *window)
{
    terminal_util_show_help (NULL, GTK_WINDOW (window));
}

#define ABOUT_GROUP "About"
#define EMAILIFY(string) (g_strdelimit ((string), "%", '@'))

static void
help_about_callback (GSimpleAction *action,
					   GVariant *parameter,
                     TerminalWindow *window)
{
    char *licence_text;
    GBytes *bytes;
    const guint8 *data;
    GKeyFile *key_file;
    GError *error = NULL;
    char **authors, **contributors, **artists, **documenters, **array_strv;
    gchar *comments = NULL;
    gsize data_len, n_authors = 0, n_contributors = 0, n_artists = 0, n_documenters = 0 , i;
    GPtrArray *array;

    bytes = g_resources_lookup_data (TERMINAL_RESOURCES_PATH_PREFIX G_DIR_SEPARATOR_S "ui/terminal.about",
                                     G_RESOURCE_LOOKUP_FLAGS_NONE,
                                     &error);
    g_assert_no_error (error);

    data = g_bytes_get_data (bytes, &data_len);
    key_file = g_key_file_new ();
    g_key_file_load_from_data (key_file, (const char *) data, data_len, 0, &error);
    g_assert_no_error (error);

    authors = g_key_file_get_string_list (key_file, ABOUT_GROUP, "Authors", &n_authors, NULL);
    contributors = g_key_file_get_string_list (key_file, ABOUT_GROUP, "Contributors", &n_contributors, NULL);
    artists = g_key_file_get_string_list (key_file, ABOUT_GROUP, "Artists", &n_artists, NULL);
    documenters = g_key_file_get_string_list (key_file, ABOUT_GROUP, "Documenters", &n_documenters, NULL);
    g_key_file_free (key_file);
    g_bytes_unref (bytes);

    array = g_ptr_array_new ();

    for (i = 0; i < n_authors; ++i)
        g_ptr_array_add (array, EMAILIFY (authors[i]));
    g_free (authors); /* strings are now owned by the array */

    if (n_contributors > 0)
    {
        g_ptr_array_add (array, g_strdup (""));
        g_ptr_array_add (array, g_strdup (_("Contributors:")));
        for (i = 0; i < n_contributors; ++i)
            g_ptr_array_add (array, EMAILIFY (contributors[i]));
    }
    g_free (contributors); /* strings are now owned by the array */

    g_ptr_array_add (array, NULL);
    array_strv = (char **) g_ptr_array_free (array, FALSE);

    for (i = 0; i < n_artists; ++i)
        artists[i] = EMAILIFY (artists[i]);
    for (i = 0; i < n_documenters; ++i)
        documenters[i] = EMAILIFY (documenters[i]);

    licence_text = terminal_util_get_licence_text ();

    comments = g_strdup_printf (_("Nexaris Terminal is a terminal emulator for the Nexaris Desktop Environment.\nPowered by Virtual TErminal %d.%d.%d"),
                                vte_get_major_version (), vte_get_minor_version (), vte_get_micro_version ());

    gtk_show_about_dialog (GTK_WINDOW (window),
                           "program-name", _("Nexaris Terminal"),
                           "version", VERSION,
                           "title", _("About Nexaris Terminal"),
                           "copyright", _("Copyright \xc2\xa9 2002–2004 Havoc Pennington\n"
                                          "Copyright \xc2\xa9 2003–2004, 2007 Mariano Suárez-Alvarez\n"
                                          "Copyright \xc2\xa9 2006 Guilherme de S. Pastore\n"
                                          "Copyright \xc2\xa9 2007–2010 Christian Persch\n"
                                          "Copyright \xc2\xa9 2011 Perberos\n"
                                          "Copyright \xc2\xa9 2012-2021 Nexaris developers"),
                           "comments", comments,
                           "authors", array_strv,
                           "artists", artists,
                           "documenters", documenters,
                           "license", licence_text,
                           "wrap-license", TRUE,
                           "translator-credits", _("translator-credits"),
                           "logo-icon-name", Nexaris_TERMINAL_ICON_NAME,
                           "website", PACKAGE_URL,
                           NULL);

    g_free (comments);
    g_strfreev (array_strv);
    g_strfreev (artists);
    g_strfreev (documenters);
    g_free (licence_text);
}

void
terminal_window_save_state (TerminalWindow *window,
                            GKeyFile *key_file,
                            const char *group)
{
    TerminalWindowPrivate *priv = window->priv;
    GList *tabs, *lt;
    TerminalScreen *active_screen;
    GPtrArray *tab_names_array;
    char **tab_names;
    gsize len;

    g_key_file_set_boolean (key_file, group, TERMINAL_CONFIG_WINDOW_PROP_MENUBAR_VISIBLE,
                            priv->menubar_visible);

    g_key_file_set_string (key_file, group, TERMINAL_CONFIG_WINDOW_PROP_ROLE,
                           "nexaris-terminal");

    if (priv->icon)
        g_key_file_set_string (key_file, group, TERMINAL_CONFIG_WINDOW_PROP_ICON,
                               priv->icon);

    {
        GdkSurface *surface = gtk_native_get_surface (GTK_NATIVE (window));
        GdkToplevelState tstate = 0;
        if (surface != NULL && GDK_IS_TOPLEVEL (surface))
            tstate = gdk_toplevel_get_state (GDK_TOPLEVEL (surface));
        if (tstate & GDK_TOPLEVEL_STATE_MAXIMIZED)
            g_key_file_set_boolean (key_file, group, TERMINAL_CONFIG_WINDOW_PROP_MAXIMIZED, TRUE);
        if (tstate & GDK_TOPLEVEL_STATE_FULLSCREEN)
            g_key_file_set_boolean (key_file, group, TERMINAL_CONFIG_WINDOW_PROP_FULLSCREEN, TRUE);
    }

    active_screen = terminal_window_get_active (window);
    tabs = terminal_window_list_screen_containers (window);

    tab_names_array = g_ptr_array_sized_new (g_list_length (tabs) + 1);

    for (lt = tabs; lt != NULL; lt = lt->next)
    {
        TerminalScreen *screen;
        char *tab_group;

        screen = terminal_screen_container_get_screen (TERMINAL_SCREEN_CONTAINER (lt->data));

        tab_group = g_strdup_printf ("Terminal%p", screen);
        g_ptr_array_add (tab_names_array, tab_group);

        terminal_screen_save_config (screen, key_file, tab_group);

        if (screen == active_screen)
        {
            int w, h;
            char *geometry;

            g_key_file_set_string (key_file, group, TERMINAL_CONFIG_WINDOW_PROP_ACTIVE_TAB, tab_group);

            /* FIXME saving the geometry is not great :-/ */
            terminal_screen_get_size (screen, &w, &h);
            geometry = g_strdup_printf ("%dx%d", w, h);
            g_key_file_set_string (key_file, group, TERMINAL_CONFIG_WINDOW_PROP_GEOMETRY, geometry);
            g_free (geometry);
        }
    }

    g_list_free (tabs);

    len = tab_names_array->len;
    g_ptr_array_add (tab_names_array, NULL);
    tab_names = (char **) g_ptr_array_free (tab_names_array, FALSE);
    g_key_file_set_string_list (key_file, group, TERMINAL_CONFIG_WINDOW_PROP_TABS, (const char * const *) tab_names, len);
    g_strfreev (tab_names);
}

TerminalWindow *
terminal_window_get_latest_focused (TerminalWindow *window1,
                                    TerminalWindow *window2)
{
  TerminalWindowPrivate *priv1 = NULL;
  TerminalWindowPrivate *priv2 = NULL;

  if (!window1)
    return window2;

  if (!window2)
    return window1;

  priv1 = window1->priv;
  priv2 = window2->priv;

  if (priv2->focus_time > priv1->focus_time)
    return window2;

  return window1;
}
