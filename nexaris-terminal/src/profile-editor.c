/*
 * Copyright © 2002 Havoc Pennington
 * Copyright © 2002 Mathias Hasselmann
 * Copyright © 2008 Christian Persch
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
#include <math.h>

#include <glib.h>
#include <gio/gio.h>

#include "terminal-intl.h"
#include "profile-editor.h"
#include "terminal-util.h"

typedef struct _TerminalColorScheme TerminalColorScheme;

struct _TerminalColorScheme
{
	const char *name;
	const GdkRGBA foreground;
	const GdkRGBA background;
};

static const TerminalColorScheme color_schemes[] =
{
	{
		N_("Black on light yellow"),
		{ 0, 0, 0, 1 },
		{ 1, 1, 0.866667, 1 }
	},
	{
		N_("Black on white"),
		{ 0, 0, 0, 1 },
		{ 1, 1, 1, 1 }
	},
	{
		N_("Gray on black"),
		{ 0.666667, 0.666667, 0.666667, 1 },
		{ 0, 0, 0, 1 }
	},
	{
		N_("Green on black"),
		{ 0, 1, 0, 1 },
		{ 0, 0, 0, 1 }
	},
	{
		N_("White on black"),
		{ 1, 1, 1, 1 },
		{ 0, 0, 0, 1 }
	},
	/* Translators: "Solarized" is the name of a colour scheme, "light" can be translated */
	{ N_("Solarized light"),
		{ 0.396078, 0.482352, 0.513725, 1 },
		{ 0.992156, 0.964705, 0.890196, 1 }
	},
	/* Translators: "Solarized" is the name of a colour scheme, "dark" can be translated */
	{ N_("Solarized dark"),
		{ 0.513725, 0.580392, 0.588235, 1 },
		{ 0,        0.168627, 0.211764, 1 }
	},
};

static void profile_forgotten_cb (TerminalProfile           *profile,
                                  GtkWidget                 *editor);

static void profile_notify_sensitivity_cb (TerminalProfile *profile,
        GParamSpec *pspec,
        GtkWidget *editor);

static void profile_colors_notify_scheme_combo_cb (TerminalProfile *profile,
        GParamSpec *pspec,
        GtkDropDown *combo);

static void profile_palette_notify_scheme_combo_cb (TerminalProfile *profile,
        GParamSpec *pspec,
        GtkDropDown *combo);

static void profile_palette_notify_colorpickers_cb (TerminalProfile *profile,
        GParamSpec *pspec,
        GtkWidget *editor);

static GtkWidget*
profile_editor_get_widget (GtkWidget  *editor,
                           const char *widget_name)
{
	GtkBuilder *builder;

	builder = g_object_get_data (G_OBJECT (editor), "builder");
	g_assert (builder != NULL);

	return (GtkWidget *) gtk_builder_get_object  (builder, widget_name);
}

/* GtkBuilder parents <child> widgets of a GtkGrid but cannot position
 * them (GTK4 has no <packing>), so each grid child must be detached and
 * attached to its cell explicitly.  Positions below mirror the
 * <packing> attributes of the GTK3 profile-preferences.ui. */
typedef struct
{
	const char *grid;
	const char *child;
	int left, top;
} GridChildPos;

static const GridChildPos grid_child_positions[] = {
	/* table31: foreground/background color pickers */
	{ "table31", "foreground-colorpicker-label", 0, 0 },
	{ "table31", "foreground-colorpicker", 1, 0 },
	{ "table31", "background-colorpicker-label", 0, 1 },
	{ "table31", "background-colorpicker", 1, 1 },
	/* grid id is unfortunately the label's name */
	{ "underline-colorpicker-label", "bold-colorpicker-label", 0, 0 },
	{ "underline-colorpicker-label", "bold-colorpicker", 1, 0 },
	{ "underline-colorpicker-label", "label481", 0, 1 },
	{ "underline-colorpicker-label", "underline-colorpicker", 1, 1 },
	{ "underline-colorpicker-label", "bold-color-same-as-fg-checkbox", 2, 0 },
	{ "underline-colorpicker-label", "underline-color-same-as-fg-checkbox", 2, 1 },
	/* table25: palette selector */
	{ "table25", "label44", 0, 0 },
	{ "table25", "palette-combobox", 1, 1 },
	{ "table25", "palette-optionmenu-label", 0, 1 },
	{ "table25", "label43", 0, 2 },
	{ "table25", "palette-table", 1, 2 },
	/* table27: scrolling options */
	{ "table27", "scrollbar-position-combobox-label", 0, 0 },
	{ "table27", "hbox139", 1, 0 },
	{ "table27", "scrollback-label", 0, 1 },
	{ "table27", "scrollback-box", 1, 1 },
	{ "table27", "scrollback-unlimited-checkbutton", 0, 2 },
	{ "table27", "scroll-on-output-checkbutton", 0, 3 },
	{ "table27", "scroll-on-keystroke-checkbutton", 0, 4 },
	/* table30: backspace/delete binding */
	{ "table30", "backspace-binding-combobox-label", 0, 0 },
	{ "table30", "backspace-binding-combobox", 1, 0 },
	{ "table30", "delete-binding-combobox-label", 0, 1 },
	{ "table30", "delete-binding-combobox", 1, 1 },
};

static void
profile_editor_setup_grids (GtkBuilder *builder)
{
	GtkWidget *palette_table;
	guint i;

	for (i = 0; i < G_N_ELEMENTS (grid_child_positions); ++i)
	{
		const GridChildPos *pos = &grid_child_positions[i];
		GtkWidget *grid  = (GtkWidget *) gtk_builder_get_object (builder, pos->grid);
		GtkWidget *child = (GtkWidget *) gtk_builder_get_object (builder, pos->child);

		terminal_util_grid_attach_child (grid, child, pos->left, pos->top, 1, 1);
	}

	/* palette-table: 8 columns x 2 rows of color pickers */
	palette_table = (GtkWidget *) gtk_builder_get_object (builder, "palette-table");
	for (i = 0; i < TERMINAL_PALETTE_SIZE; ++i)
	{
		char name[32];
		GtkWidget *picker;

		g_snprintf (name, sizeof (name), "palette-colorpicker-%u", i + 1);
		picker = (GtkWidget *) gtk_builder_get_object (builder, name);
		terminal_util_grid_attach_child (palette_table, picker, i % 8, i / 8, 1, 1);
	}
}

static void
widget_and_labels_set_sensitive (GtkWidget *widget, gboolean sensitive)
{
	GList *labels, *i;

	labels = gtk_widget_list_mnemonic_labels (widget);
	for (i = labels; i; i = i->next)
	{
		gtk_widget_set_sensitive (GTK_WIDGET (i->data), sensitive);
	}
	g_list_free (labels);

	gtk_widget_set_sensitive (widget, sensitive);
}

static void
profile_forgotten_cb (TerminalProfile *profile,
                      GtkWidget *editor)
{
	gtk_window_destroy (GTK_WINDOW (editor));
}

static void
profile_notify_sensitivity_cb (TerminalProfile *profile,
                               GParamSpec *pspec,
                               GtkWidget *editor)
{
	TerminalBackgroundType bg_type;
	const char *prop_name;

	if (pspec)
		prop_name = pspec->name;
	else
		prop_name = NULL;

#define SET_SENSITIVE(name, setting) widget_and_labels_set_sensitive (profile_editor_get_widget (editor, name), setting)

	if (!prop_name ||
	        prop_name == I_(TERMINAL_PROFILE_USE_CUSTOM_COMMAND) ||
	        prop_name == I_(TERMINAL_PROFILE_CUSTOM_COMMAND))
	{
		gboolean use_custom_command_locked = terminal_profile_property_locked (profile, TERMINAL_PROFILE_USE_CUSTOM_COMMAND);
		SET_SENSITIVE ("use-custom-command-checkbutton", !use_custom_command_locked);
		SET_SENSITIVE ("custom-command-box",
		               terminal_profile_get_property_boolean (profile, TERMINAL_PROFILE_USE_CUSTOM_COMMAND) &&
		               !terminal_profile_property_locked (profile, TERMINAL_PROFILE_CUSTOM_COMMAND));
	}

	gtk_widget_set_visible (profile_editor_get_widget (editor, "darken-background-transparent-or-image-scale-label"), FALSE);
	gtk_widget_set_visible (profile_editor_get_widget (editor, "darken-background-transparent-scale-label"), TRUE);
	gtk_widget_set_visible (profile_editor_get_widget (editor, "scroll-background-checkbutton"), FALSE);
	if (!prop_name || prop_name == I_(TERMINAL_PROFILE_BACKGROUND_TYPE))
	{
		gboolean bg_type_locked = terminal_profile_property_locked (profile, TERMINAL_PROFILE_BACKGROUND_TYPE);
		SET_SENSITIVE ("solid-radiobutton", !bg_type_locked);
		SET_SENSITIVE ("transparent-radiobutton", !bg_type_locked);

		bg_type = terminal_profile_get_property_enum (profile, TERMINAL_PROFILE_BACKGROUND_TYPE);
		if (bg_type == TERMINAL_BACKGROUND_TRANSPARENT)
		{
			SET_SENSITIVE ("darken-background-vbox", !terminal_profile_property_locked (profile, TERMINAL_PROFILE_BACKGROUND_DARKNESS));
		}
		else
		{
			SET_SENSITIVE ("darken-background-vbox", FALSE);
		}
	}

	if (!prop_name ||
	        prop_name == I_(TERMINAL_PROFILE_USE_SYSTEM_FONT) ||
	        prop_name == I_(TERMINAL_PROFILE_FONT))
	{
		SET_SENSITIVE ("font-hbox",
		               !terminal_profile_get_property_boolean (profile, TERMINAL_PROFILE_USE_SYSTEM_FONT) &&
		               !terminal_profile_property_locked (profile, TERMINAL_PROFILE_FONT));
		SET_SENSITIVE ("system-font-checkbutton",
		               !terminal_profile_property_locked (profile, TERMINAL_PROFILE_USE_SYSTEM_FONT));
	}

	if (!prop_name ||
	        prop_name == I_(TERMINAL_PROFILE_FOREGROUND_COLOR) ||
	        prop_name == I_(TERMINAL_PROFILE_BACKGROUND_COLOR) ||
	        prop_name == I_(TERMINAL_PROFILE_BOLD_COLOR) ||
	        prop_name == I_(TERMINAL_PROFILE_BOLD_COLOR_SAME_AS_FG) ||
	        prop_name == I_(TERMINAL_PROFILE_USE_THEME_COLORS))
	{
		gboolean bg_locked, use_theme_colors, fg_locked;

		use_theme_colors = terminal_profile_get_property_boolean (profile, TERMINAL_PROFILE_USE_THEME_COLORS);
		fg_locked = terminal_profile_property_locked (profile, TERMINAL_PROFILE_FOREGROUND_COLOR);
		bg_locked = terminal_profile_property_locked (profile, TERMINAL_PROFILE_BACKGROUND_COLOR);

		SET_SENSITIVE ("foreground-colorpicker", !use_theme_colors && !fg_locked);
		SET_SENSITIVE ("foreground-colorpicker-label", !use_theme_colors && !fg_locked);
		SET_SENSITIVE ("background-colorpicker", !use_theme_colors && !bg_locked);
		SET_SENSITIVE ("background-colorpicker-label", !use_theme_colors && !bg_locked);
		SET_SENSITIVE ("color-scheme-combobox", !use_theme_colors && !fg_locked && !bg_locked);
		SET_SENSITIVE ("color-scheme-combobox-label", !use_theme_colors && !fg_locked && !bg_locked);
	}

	if (!prop_name ||
	        prop_name == I_(TERMINAL_PROFILE_BOLD_COLOR) ||
	        prop_name == I_(TERMINAL_PROFILE_BOLD_COLOR_SAME_AS_FG) ||
	        prop_name == I_(TERMINAL_PROFILE_USE_THEME_COLORS))
	{
		gboolean bold_locked, bold_same_as_fg_locked, bold_same_as_fg, use_theme_colors;

		use_theme_colors = terminal_profile_get_property_boolean (profile, TERMINAL_PROFILE_USE_THEME_COLORS);
		bold_locked = terminal_profile_property_locked (profile, TERMINAL_PROFILE_BOLD_COLOR);
		bold_same_as_fg_locked = terminal_profile_property_locked (profile, TERMINAL_PROFILE_BOLD_COLOR_SAME_AS_FG);
		bold_same_as_fg = terminal_profile_get_property_boolean (profile, TERMINAL_PROFILE_BOLD_COLOR_SAME_AS_FG);

		SET_SENSITIVE ("bold-color-same-as-fg-checkbox", !use_theme_colors && !bold_same_as_fg_locked);
		SET_SENSITIVE ("bold-colorpicker", !use_theme_colors && !bold_locked && !bold_same_as_fg);
		SET_SENSITIVE ("bold-colorpicker-label", !use_theme_colors && ((!bold_same_as_fg && !bold_locked) || !bold_same_as_fg_locked));
	}

	if (!prop_name || prop_name == I_(TERMINAL_PROFILE_VISIBLE_NAME))
		SET_SENSITIVE ("profile-name-entry",
		               !terminal_profile_property_locked (profile, TERMINAL_PROFILE_VISIBLE_NAME));

	if (!prop_name || prop_name == I_(TERMINAL_PROFILE_DEFAULT_SHOW_MENUBAR))
		SET_SENSITIVE ("show-menubar-checkbutton",
		               !terminal_profile_property_locked (profile, TERMINAL_PROFILE_DEFAULT_SHOW_MENUBAR));

	if (!prop_name || prop_name == I_(TERMINAL_PROFILE_TITLE))
		SET_SENSITIVE ("title-entry",
		               !terminal_profile_property_locked (profile, TERMINAL_PROFILE_TITLE));

	if (!prop_name || prop_name == I_(TERMINAL_PROFILE_TITLE_MODE))
		SET_SENSITIVE ("title-mode-combobox",
		               !terminal_profile_property_locked (profile, TERMINAL_PROFILE_TITLE_MODE));

	if (!prop_name || prop_name == I_(TERMINAL_PROFILE_ALLOW_BOLD))
		SET_SENSITIVE ("allow-bold-checkbutton",
		               !terminal_profile_property_locked (profile, TERMINAL_PROFILE_ALLOW_BOLD));

	if (!prop_name || prop_name == I_(TERMINAL_PROFILE_SILENT_BELL))
		SET_SENSITIVE ("bell-checkbutton",
		               !terminal_profile_property_locked (profile, TERMINAL_PROFILE_SILENT_BELL));

	if (!prop_name || prop_name == I_(TERMINAL_PROFILE_COPY_SELECTION))
		SET_SENSITIVE ("copy-checkbutton",
		               !terminal_profile_property_locked (profile, TERMINAL_PROFILE_COPY_SELECTION));

#ifdef ENABLE_SKEY
	if (!prop_name || prop_name == I_(TERMINAL_PROFILE_USE_SKEY))
		SET_SENSITIVE ("use-skey-checkbutton",
		               !terminal_profile_property_locked (profile, TERMINAL_PROFILE_USE_SKEY));
#endif
	if (!prop_name || prop_name == I_(TERMINAL_PROFILE_USE_URLS))
		SET_SENSITIVE ("use-urls-checkbutton",
		               !terminal_profile_property_locked (profile, TERMINAL_PROFILE_USE_URLS));

	if (!prop_name || prop_name == I_(TERMINAL_PROFILE_WORD_CHARS))
		SET_SENSITIVE ("word-chars-entry",
		               !terminal_profile_property_locked (profile, TERMINAL_PROFILE_WORD_CHARS));

	if (!prop_name ||
	        prop_name == I_(TERMINAL_PROFILE_USE_CUSTOM_DEFAULT_SIZE) ||
	        prop_name == I_(TERMINAL_PROFILE_DEFAULT_SIZE_COLUMNS) ||
	        prop_name == I_(TERMINAL_PROFILE_DEFAULT_SIZE_ROWS))
	{
		gboolean use_custom_default_size_locked = terminal_profile_property_locked (profile, TERMINAL_PROFILE_USE_CUSTOM_DEFAULT_SIZE);
		gboolean use_custom_default_size = terminal_profile_get_property_boolean (profile, TERMINAL_PROFILE_USE_CUSTOM_DEFAULT_SIZE);
		gboolean columns_locked = terminal_profile_property_locked (profile, TERMINAL_PROFILE_DEFAULT_SIZE_COLUMNS);
		gboolean rows_locked = terminal_profile_property_locked (profile, TERMINAL_PROFILE_DEFAULT_SIZE_ROWS);

		SET_SENSITIVE ("use-custom-default-size-checkbutton", !use_custom_default_size_locked);
		SET_SENSITIVE ("default-size-hbox", use_custom_default_size);
		SET_SENSITIVE ("default-size-label", (!columns_locked || !rows_locked));
		SET_SENSITIVE ("default-size-columns-label", !columns_locked);
		SET_SENSITIVE ("default-size-columns-spinbutton", !columns_locked);
		SET_SENSITIVE ("default-size-rows-label", !rows_locked);
		SET_SENSITIVE ("default-size-rows-spinbutton", !rows_locked);
	}

	if (!prop_name || prop_name == I_(TERMINAL_PROFILE_SCROLLBAR_POSITION))
		SET_SENSITIVE ("scrollbar-position-combobox",
		               !terminal_profile_property_locked (profile, TERMINAL_PROFILE_SCROLLBAR_POSITION));

	if (!prop_name ||
	        prop_name == I_(TERMINAL_PROFILE_SCROLLBACK_LINES) ||
	        prop_name == I_(TERMINAL_PROFILE_SCROLLBACK_UNLIMITED))
	{
		gboolean scrollback_lines_locked = terminal_profile_property_locked (profile, TERMINAL_PROFILE_SCROLLBACK_LINES);
		gboolean scrollback_unlimited_locked = terminal_profile_property_locked (profile, TERMINAL_PROFILE_SCROLLBACK_UNLIMITED);
		gboolean scrollback_unlimited = terminal_profile_get_property_boolean (profile, TERMINAL_PROFILE_SCROLLBACK_UNLIMITED);

		SET_SENSITIVE ("scrollback-label", !scrollback_lines_locked);
		SET_SENSITIVE ("scrollback-box", !scrollback_lines_locked && !scrollback_unlimited);
		SET_SENSITIVE ("scrollback-unlimited-checkbutton", !scrollback_lines_locked && !scrollback_unlimited_locked);
	}

	if (!prop_name || prop_name == I_(TERMINAL_PROFILE_SCROLL_ON_KEYSTROKE))
		SET_SENSITIVE ("scroll-on-keystroke-checkbutton",
		               !terminal_profile_property_locked (profile, TERMINAL_PROFILE_SCROLL_ON_KEYSTROKE));

	if (!prop_name || prop_name == I_(TERMINAL_PROFILE_SCROLL_ON_OUTPUT))
		SET_SENSITIVE ("scroll-on-output-checkbutton",
		               !terminal_profile_property_locked (profile, TERMINAL_PROFILE_SCROLL_ON_OUTPUT));

	if (!prop_name || prop_name == I_(TERMINAL_PROFILE_EXIT_ACTION))
		SET_SENSITIVE ("exit-action-combobox",
		               !terminal_profile_property_locked (profile, TERMINAL_PROFILE_EXIT_ACTION));

	if (!prop_name || prop_name == I_(TERMINAL_PROFILE_LOGIN_SHELL))
		SET_SENSITIVE ("login-shell-checkbutton",
		               !terminal_profile_property_locked (profile, TERMINAL_PROFILE_LOGIN_SHELL));

	if (!prop_name || prop_name == I_(TERMINAL_PROFILE_PALETTE))
	{
		gboolean palette_locked = terminal_profile_property_locked (profile, TERMINAL_PROFILE_PALETTE);
		SET_SENSITIVE ("palette-combobox", !palette_locked);
		SET_SENSITIVE ("palette-table", !palette_locked);
	}

	if (!prop_name || prop_name == I_(TERMINAL_PROFILE_BACKSPACE_BINDING))
		SET_SENSITIVE ("backspace-binding-combobox",
		               !terminal_profile_property_locked (profile, TERMINAL_PROFILE_BACKSPACE_BINDING));

	if (!prop_name || prop_name == I_(TERMINAL_PROFILE_DELETE_BINDING))
		SET_SENSITIVE ("delete-binding-combobox",
		               !terminal_profile_property_locked (profile, TERMINAL_PROFILE_DELETE_BINDING));

	if (!prop_name || prop_name == I_(TERMINAL_PROFILE_USE_THEME_COLORS))
		SET_SENSITIVE ("use-theme-colors-checkbutton",
		               !terminal_profile_property_locked (profile, TERMINAL_PROFILE_USE_THEME_COLORS));

#undef SET_INSENSITIVE
}

static void
color_scheme_combo_changed_cb (GtkWidget *combo,
                               GParamSpec *pspec,
                               TerminalProfile *profile)
{
	guint i;

	i = gtk_drop_down_get_selected (GTK_DROP_DOWN (combo));
	if (i == GTK_INVALID_LIST_POSITION)
		i = G_N_ELEMENTS (color_schemes);

	if (i < G_N_ELEMENTS (color_schemes))
	{
		g_signal_handlers_block_by_func (profile, G_CALLBACK (profile_colors_notify_scheme_combo_cb), combo);
		g_object_set (profile,
		              TERMINAL_PROFILE_FOREGROUND_COLOR, &color_schemes[i].foreground,
		              TERMINAL_PROFILE_BACKGROUND_COLOR, &color_schemes[i].background,
		              NULL);
		g_signal_handlers_unblock_by_func (profile, G_CALLBACK (profile_colors_notify_scheme_combo_cb), combo);
	}
	else
	{
		/* "custom" selected, no change */
	}
}

static void
profile_colors_notify_scheme_combo_cb (TerminalProfile *profile,
                                       GParamSpec *pspec,
                                       GtkDropDown *combo)
{
	const GdkRGBA *fg, *bg;
	guint i;

	fg = terminal_profile_get_property_boxed (profile, TERMINAL_PROFILE_FOREGROUND_COLOR);
	bg = terminal_profile_get_property_boxed (profile, TERMINAL_PROFILE_BACKGROUND_COLOR);

	if (fg && bg)
	{
		for (i = 0; i < G_N_ELEMENTS (color_schemes); ++i)
		{
			if (rgba_equal (fg, &color_schemes[i].foreground) &&
			        rgba_equal (bg, &color_schemes[i].background))
				break;
		}
	}
	else
	{
		i = G_N_ELEMENTS (color_schemes);
	}
	/* If we didn't find a match, then we get the last combo box item which is "custom" */

	g_signal_handlers_block_by_func (combo, G_CALLBACK (color_scheme_combo_changed_cb), profile);
	gtk_drop_down_set_selected (GTK_DROP_DOWN (combo), i);
	g_signal_handlers_unblock_by_func (combo, G_CALLBACK (color_scheme_combo_changed_cb), profile);
}

static void
palette_scheme_combo_changed_cb (GtkDropDown *combo,
                                 GParamSpec *pspec,
                                 TerminalProfile *profile)
{
	guint i;

	i = gtk_drop_down_get_selected (GTK_DROP_DOWN (combo));
	if (i == GTK_INVALID_LIST_POSITION)
		i = TERMINAL_PALETTE_N_BUILTINS;

	g_signal_handlers_block_by_func (profile, G_CALLBACK (profile_colors_notify_scheme_combo_cb), combo);
	if (i < TERMINAL_PALETTE_N_BUILTINS)
		terminal_profile_set_palette_builtin (profile, i);
	else
	{
		/* "custom" selected, no change */
	}
	g_signal_handlers_unblock_by_func (profile, G_CALLBACK (profile_colors_notify_scheme_combo_cb), combo);
}

static void
profile_palette_notify_scheme_combo_cb (TerminalProfile *profile,
                                        GParamSpec *pspec,
                                        GtkDropDown *combo)
{
	guint i;

	if (!terminal_profile_get_palette_is_builtin (profile, &i))
		/* If we didn't find a match, then we want the last combo
		 * box item which is "custom"
		 */
		i = TERMINAL_PALETTE_N_BUILTINS;

	g_signal_handlers_block_by_func (combo, G_CALLBACK (palette_scheme_combo_changed_cb), profile);
	gtk_drop_down_set_selected (GTK_DROP_DOWN (combo), i);
	g_signal_handlers_unblock_by_func (combo, G_CALLBACK (palette_scheme_combo_changed_cb), profile);
}

static void
palette_color_notify_cb (GtkWidget *button,
                         GParamSpec *pspec,
                         TerminalProfile *profile)
{
	GtkWidget *editor;
	const GdkRGBA *rgba;
	guint i;

	rgba = gtk_color_dialog_button_get_rgba (GTK_COLOR_DIALOG_BUTTON (button));
	i = GPOINTER_TO_UINT (g_object_get_data (G_OBJECT (button), "palette-entry-index"));

	editor = gtk_widget_get_ancestor (button, GTK_TYPE_WINDOW);
	g_signal_handlers_block_by_func (profile, G_CALLBACK (profile_palette_notify_colorpickers_cb), editor);
	terminal_profile_modify_palette_entry (profile, i, (GdkRGBA *) rgba);
	g_signal_handlers_unblock_by_func (profile, G_CALLBACK (profile_palette_notify_colorpickers_cb), editor);
}

static void
profile_palette_notify_colorpickers_cb (TerminalProfile *profile,
                                        GParamSpec *pspec,
                                        GtkWidget *editor)
{
	GtkWidget *w;
	GdkRGBA colors[TERMINAL_PALETTE_SIZE];
	guint n_colors, i;

	n_colors = G_N_ELEMENTS (colors);
	terminal_profile_get_palette (profile, colors, &n_colors);

	n_colors = MIN (n_colors, TERMINAL_PALETTE_SIZE);
	for (i = 0; i < n_colors; i++)
	{
		char name[32];

		g_snprintf (name, sizeof (name), "palette-colorpicker-%d", i + 1);
		w = profile_editor_get_widget (editor, name);

		g_signal_handlers_block_by_func (w, G_CALLBACK (palette_color_notify_cb), profile);
		gtk_color_dialog_button_set_rgba (GTK_COLOR_DIALOG_BUTTON (w), &colors[i]);
		g_signal_handlers_unblock_by_func (w, G_CALLBACK (palette_color_notify_cb), profile);
	}
}

static void
custom_command_entry_changed_cb (GtkEntry *entry)
{
	const char *command;
	GError *error = NULL;

	command = gtk_editable_get_text (GTK_EDITABLE (entry));

	if (g_shell_parse_argv (command, NULL, NULL, &error))
	{
		gtk_entry_set_icon_from_icon_name (entry, GTK_ENTRY_ICON_SECONDARY, NULL);
	}
	else
	{
		char *tooltip;

		gtk_entry_set_icon_from_icon_name (entry, GTK_ENTRY_ICON_SECONDARY, "dialog-warning");

		tooltip = g_strdup_printf (_("Error parsing command: %s"), error->message);
		gtk_entry_set_icon_tooltip_text (entry, GTK_ENTRY_ICON_SECONDARY, tooltip);
		g_free (tooltip);

		g_error_free (error);
	}
}

static void
visible_name_entry_changed_cb (GtkEntry *entry,
                               GtkWindow *window)
{
	const char *visible_name;
	char *text;

	visible_name = gtk_editable_get_text (GTK_EDITABLE (entry));

	text = g_strdup_printf (_("Editing Profile “%s”"), visible_name);
	gtk_window_set_title (window, text);
	g_free (text);
}

static void
reset_compat_defaults_cb (GtkWidget       *button,
                          TerminalProfile *profile)
{
	terminal_profile_reset_property (profile, TERMINAL_PROFILE_DELETE_BINDING);
	terminal_profile_reset_property (profile, TERMINAL_PROFILE_BACKSPACE_BINDING);
}

/*
 * initialize widgets
 */

static void
dropdown_set_strings (GtkWidget *widget, const char * const *strings)
{
	GtkStringList *list;
	gsize i;

	list = gtk_string_list_new (NULL);
	for (i = 0; strings[i] != NULL; ++i)
		gtk_string_list_append (list, _(strings[i]));
	gtk_drop_down_set_model (GTK_DROP_DOWN (widget), G_LIST_MODEL (list));
	g_object_unref (list);
}

static void
init_color_scheme_menu (GtkWidget *widget)
{
	GtkStringList *model;
	gsize i;

	model = gtk_string_list_new (NULL);
	for (i = 0; i < G_N_ELEMENTS (color_schemes); ++i)
		gtk_string_list_append (model, _(color_schemes[i].name));
	gtk_string_list_append (model, _("Custom"));

	gtk_drop_down_set_model (GTK_DROP_DOWN (widget), G_LIST_MODEL (model));
	g_object_unref (model);
}

static void
profile_editor_enum_check_toggled_cb (GtkCheckButton *button,
                                      GtkWidget       *editor)
{
	static const char * const names[] = {
		"image-radiobutton", "solid-radiobutton", "transparent-radiobutton", NULL
	};
	GtkBuilder *builder;
	guint i;

	if (!gtk_check_button_get_active (button))
		return;

	builder = g_object_get_data (G_OBJECT (editor), "builder");
	if (builder == NULL)
		return;

	for (i = 0; names[i] != NULL; ++i)
	{
		GtkWidget *other = GTK_WIDGET (gtk_builder_get_object (builder, names[i]));

		if (other != NULL && other != GTK_WIDGET (button))
			gtk_check_button_set_active (GTK_CHECK_BUTTON (other), FALSE);
	}
}

static void
init_profile_editor_combos (GtkBuilder *builder)
{
	static const char * const cursor_blink_items[] = {
		N_("Use system settings"), N_("Always blink"), N_("Never blink"), NULL
	};
	static const char * const cursor_shape_items[] = {
		N_("Block"), N_("I-Beam"), N_("Underline"), NULL
	};
	static const char * const title_mode_items[] = {
		N_("Replace initial title"), N_("Append initial title"),
		N_("Prepend initial title"), N_("Keep initial title"), NULL
	};
	static const char * const exit_action_items[] = {
		N_("Exit the terminal"), N_("Restart the command"),
		N_("Hold the terminal open"), NULL
	};
	static const char * const palette_items[] = {
		N_("Tango"), N_("Linux console"), N_("XTerm"), N_("Rxvt"),
		N_("Solarized"), N_("Custom"), NULL
	};
	static const char * const scrollbar_position_items[] = {
		N_("On the left side"), N_("On the right side"), N_("Disabled"), NULL
	};
	static const char * const binding_items[] = {
		N_("Automatic"), N_("Control-H"), N_("ASCII DEL"),
		N_("Escape sequence"), N_("TTY Erase"), NULL
	};

	dropdown_set_strings ((GtkWidget *) gtk_builder_get_object (builder, "cursor-blink-combobox"), cursor_blink_items);
	dropdown_set_strings ((GtkWidget *) gtk_builder_get_object (builder, "cursor-shape-combobox"), cursor_shape_items);
	dropdown_set_strings ((GtkWidget *) gtk_builder_get_object (builder, "title-mode-combobox"), title_mode_items);
	dropdown_set_strings ((GtkWidget *) gtk_builder_get_object (builder, "exit-action-combobox"), exit_action_items);
	dropdown_set_strings ((GtkWidget *) gtk_builder_get_object (builder, "palette-combobox"), palette_items);
	dropdown_set_strings ((GtkWidget *) gtk_builder_get_object (builder, "scrollbar-position-combobox"), scrollbar_position_items);
	dropdown_set_strings ((GtkWidget *) gtk_builder_get_object (builder, "backspace-binding-combobox"), binding_items);
	dropdown_set_strings ((GtkWidget *) gtk_builder_get_object (builder, "delete-binding-combobox"), binding_items);
}

static char*
format_percent_value (GtkScale *scale,
                      double    val,
                      void     *data)
{
	return g_strdup_printf ("%d%%", (int) (val * 100.0 + 0.5));
}

static void
init_background_darkness_scale (GtkWidget *scale)
{
	gtk_scale_set_format_value_func (GTK_SCALE (scale),
	                                 format_percent_value,
	                                 NULL, NULL);
}

static void
editor_help_button_clicked_cb (GtkWidget *button,
                               GtkWindow *editor)
{
	terminal_util_show_help ("nexaris-terminal-prefs", editor);
}

static void
editor_close_button_clicked_cb (GtkWidget *button,
                                gpointer   user_data)
{
	gtk_window_destroy (GTK_WINDOW (user_data));
}

static void
icon_file_dialog_open_cb (GObject      *source,
                          GAsyncResult *result,
                          gpointer      user_data)
{
	GFile *file;
	const char *path;
	GError *error = NULL;

	file = gtk_file_dialog_open_finish (GTK_FILE_DIALOG (source), result, &error);
	if (error != NULL)
	{
		g_error_free (error);
	}
	else if (file != NULL)
	{
		path = g_file_peek_path (file);
		if (path != NULL)
			gtk_editable_set_text (GTK_EDITABLE (user_data), path);
		g_object_unref (file);
	}

	g_object_unref (source);
}

static void
icon_browse_button_clicked_cb (GtkWidget *button,
                               GtkWidget *entry)
{
	GtkFileDialog *dialog;
	const char *current;
	GFile *initial_file = NULL;

	dialog = gtk_file_dialog_new ();
	gtk_file_dialog_set_title (dialog, _("Choose A Profile Icon"));
	gtk_file_dialog_set_accept_label (dialog, _("_Open"));
	gtk_file_dialog_set_modal (dialog, TRUE);

	current = gtk_editable_get_text (GTK_EDITABLE (entry));
	if (current != NULL && g_path_is_absolute (current) &&
	    g_file_test (current, G_FILE_TEST_EXISTS))
	{
		initial_file = g_file_new_for_path (current);
		gtk_file_dialog_set_initial_file (dialog, initial_file);
	}

	gtk_file_dialog_open (dialog,
	                      GTK_WINDOW (gtk_widget_get_ancestor (button, GTK_TYPE_WINDOW)),
	                      NULL,
	                      icon_file_dialog_open_cb,
	                      entry);

	if (initial_file != NULL)
		g_object_unref (initial_file);
}

static void
background_image_browse_button_clicked_cb (GtkWidget *button,
                                           GtkWidget *entry)
{
	GtkFileDialog *dialog;
	GtkFileFilter *filter;
	GListStore *filters;
	const char *current;
	GFile *initial_file = NULL;

	dialog = gtk_file_dialog_new ();
	gtk_file_dialog_set_title (dialog, _("Choose a background image"));
	gtk_file_dialog_set_accept_label (dialog, _("_Open"));
	gtk_file_dialog_set_modal (dialog, TRUE);

	filter = gtk_file_filter_new ();
	gtk_file_filter_add_mime_type (filter, "image/png");
	gtk_file_filter_add_mime_type (filter, "image/jpeg");
	gtk_file_filter_add_mime_type (filter, "image/gif");
	gtk_file_filter_add_mime_type (filter, "image/bmp");
	gtk_file_filter_add_mime_type (filter, "image/webp");
	gtk_file_filter_add_mime_type (filter, "image/svg+xml");
	gtk_file_filter_add_mime_type (filter, "image/tiff");
	gtk_file_filter_add_mime_type (filter, "image/x-portable-pixmap");
	gtk_file_filter_add_mime_type (filter, "image/x-xpixmap");
	gtk_file_filter_set_name (filter, _("Images"));
	filters = g_list_store_new (GTK_TYPE_FILE_FILTER);
	g_list_store_append (filters, filter);
	gtk_file_dialog_set_filters (dialog, G_LIST_MODEL (filters));
	g_object_unref (filters);
	g_object_unref (filter);

	current = gtk_editable_get_text (GTK_EDITABLE (entry));
	if (current != NULL && g_path_is_absolute (current) &&
	    g_file_test (current, G_FILE_TEST_EXISTS))
	{
		initial_file = g_file_new_for_path (current);
		gtk_file_dialog_set_initial_file (dialog, initial_file);
	}

	gtk_file_dialog_open (dialog,
	                      GTK_WINDOW (gtk_widget_get_ancestor (button, GTK_TYPE_WINDOW)),
	                      NULL,
	                      icon_file_dialog_open_cb,
	                      entry);

	if (initial_file != NULL)
		g_object_unref (initial_file);
}


static void
profile_editor_destroyed (GtkWidget       *editor,
                          TerminalProfile *profile)
{
	g_signal_handlers_disconnect_by_func (profile, G_CALLBACK (profile_forgotten_cb), editor);
	g_signal_handlers_disconnect_by_func (profile, G_CALLBACK (profile_notify_sensitivity_cb), editor);
	g_signal_handlers_disconnect_matched (profile, G_SIGNAL_MATCH_FUNC, 0, 0, NULL,
	                                      G_CALLBACK (profile_colors_notify_scheme_combo_cb), NULL);
	g_signal_handlers_disconnect_matched (profile, G_SIGNAL_MATCH_FUNC, 0, 0, NULL,
	                                      G_CALLBACK (profile_palette_notify_scheme_combo_cb), NULL);
	g_signal_handlers_disconnect_matched (profile, G_SIGNAL_MATCH_FUNC, 0, 0, NULL,
	                                      G_CALLBACK (profile_palette_notify_colorpickers_cb), NULL);

	g_object_set_data (G_OBJECT (profile), "editor-window", NULL);
	g_object_set_data (G_OBJECT (editor), "builder", NULL);
}

static void
terminal_profile_editor_focus_widget (GtkWidget *editor,
                                      const char *widget_name)
{
	GtkBuilder *builder;
	GtkWidget *widget, *page, *page_parent;

	if (widget_name == NULL)
		return;

	builder = g_object_get_data (G_OBJECT (editor), "builder");
	widget = GTK_WIDGET (gtk_builder_get_object (builder, widget_name));
	if (widget == NULL)
		return;

	page = widget;
	while (page != NULL &&
	        (page_parent = gtk_widget_get_parent (page)) != NULL &&
	        !GTK_IS_NOTEBOOK (page_parent))
		page = page_parent;

	page_parent = gtk_widget_get_parent (page);
	if (page != NULL && GTK_IS_NOTEBOOK (page_parent))
	{
		GtkNotebook *notebook;

		notebook = GTK_NOTEBOOK (page_parent);
		gtk_notebook_set_current_page (notebook, gtk_notebook_page_num (notebook, page));
	}

	if (gtk_widget_is_sensitive (widget))
		gtk_widget_grab_focus (widget);
}

static gboolean
on_profile_editor_notebook_scroll_event (GtkEventControllerScroll *controller,
                                         gdouble                   dx,
                                         gdouble                   dy,
                                         GtkWidget                *widget)
{
    GtkNotebook *notebook = GTK_NOTEBOOK (widget);
    GtkWidget *child, *event_widget, *action_widget;
    GtkWidget *toplevel;
    GdkEvent *event;
    graphene_point_t origin = GRAPHENE_POINT_INIT (0, 0);
    graphene_point_t local;
    double sx = 0.0, sy = 0.0;

    child = gtk_notebook_get_nth_page (notebook, gtk_notebook_get_current_page (notebook));
    if (child == NULL)
        return FALSE;

    event = gtk_event_controller_get_current_event (GTK_EVENT_CONTROLLER (controller));
    if (event != NULL)
        gdk_event_get_position (event, &sx, &sy);

    toplevel = gtk_widget_get_ancestor (widget, GTK_TYPE_WINDOW);
    if (toplevel != NULL &&
        gtk_widget_compute_point (widget, toplevel,
                                  &(graphene_point_t){ .x = 0, .y = 0 },
                                  &origin))
    {
        local.x = sx - origin.x;
        local.y = sy - origin.y;
    }
    else
    {
        local.x = sx;
        local.y = sy;
    }

    event_widget = gtk_widget_pick (widget, local.x, local.y, GTK_PICK_DEFAULT);

    /* Ignore scroll events from the content of the page */
    if (event_widget == NULL || event_widget == child || gtk_widget_is_ancestor (event_widget, child))
        return FALSE;

    /* And also from the action widgets */
    action_widget = gtk_notebook_get_action_widget (notebook, GTK_PACK_START);
    if (event_widget == action_widget || (action_widget != NULL && gtk_widget_is_ancestor (event_widget, action_widget)))
        return FALSE;

    action_widget = gtk_notebook_get_action_widget (notebook, GTK_PACK_END);
    if (event_widget == action_widget || (action_widget != NULL && gtk_widget_is_ancestor (event_widget, action_widget)))
        return FALSE;

    if (fabs (dy) >= fabs (dx))
    {
        if (dy > 0)
            gtk_notebook_next_page (notebook);
        else if (dy < 0)
            gtk_notebook_prev_page (notebook);
    }
    else
    {
        if (dx > 0)
            gtk_notebook_next_page (notebook);
        else if (dx < 0)
            gtk_notebook_prev_page (notebook);
    }

    return TRUE;
}

/**
 * terminal_profile_edit:
 * @profile: a #TerminalProfile
 * @transient_parent: a #GtkWindow, or %NULL
 * @widget_name: a widget name in the profile editor's UI, or %NULL
 *
 * Shows the profile editor with @profile, anchored to @transient_parent.
 * If @widget_name is non-%NULL, focuses the corresponding widget and
 * switches the notebook to its containing page.
 */
void
terminal_profile_edit (TerminalProfile *profile,
                       GtkWindow       *transient_parent,
                       const char      *widget_name)
{
	GtkBuilder *builder;
	GError *error = NULL;
	GtkWidget *editor, *w;
	guint i;

	editor = g_object_get_data (G_OBJECT (profile), "editor-window");
	if (editor)
	{
		terminal_profile_editor_focus_widget (editor, widget_name);

		gtk_window_set_transient_for (GTK_WINDOW (editor),
		                              GTK_WINDOW (transient_parent));
		gtk_window_present (GTK_WINDOW (editor));
		return;
	}

	builder = gtk_builder_new ();
	gtk_builder_add_from_resource (builder, TERMINAL_RESOURCES_PATH_PREFIX G_DIR_SEPARATOR_S "ui/profile-preferences.ui", &error);
	g_assert_no_error (error);

	editor = (GtkWidget *) gtk_builder_get_object  (builder, "profile-editor-dialog");
	g_object_set_data_full (G_OBJECT (editor), "builder",
	                        builder, (GDestroyNotify) g_object_unref);
#ifndef ENABLE_SKEY
	gtk_widget_set_visible (profile_editor_get_widget (editor, "use-skey-checkbutton"), FALSE);
#endif
	/* Store the dialogue on the profile, so we can acccess it above to check if
	 * there's already a profile editor for this profile.
	 */
	g_object_set_data (G_OBJECT (profile), "editor-window", editor);

	/* GTK4's gtk_window_destroy() only drops GTK's internal toplevel
	 * reference: it hides and unrealizes the window but emits no
	 * "destroy" signal.  "unrealize" is the reliable notification that
	 * the window is going away, and dropping the builder reference here
	 * also breaks the editor<->builder reference cycle so the window
	 * can actually be finalized. */
	g_signal_connect (editor, "unrealize",
	                  G_CALLBACK (profile_editor_destroyed),
	                  profile);

	g_signal_connect (gtk_builder_get_object (builder, "helpbutton2"), "clicked",
	                  G_CALLBACK (editor_help_button_clicked_cb), editor);
	g_signal_connect (gtk_builder_get_object (builder, "closebutton2"), "clicked",
	                  G_CALLBACK (editor_close_button_clicked_cb), editor);

	init_profile_editor_combos (builder);
	profile_editor_setup_grids (builder);

	w = (GtkWidget *) gtk_builder_get_object  (builder, "color-scheme-combobox");
	init_color_scheme_menu (w);

	w = (GtkWidget *) gtk_builder_get_object  (builder, "darken-background-scale");
	init_background_darkness_scale (w);

	w = (GtkWidget *) gtk_builder_get_object  (builder, "background-image-filechooser");

	/* Hook up the palette colorpickers and combo box */

	for (i = 0; i < TERMINAL_PALETTE_SIZE; ++i)
	{
		char name[32];
		char *text;

		g_snprintf (name, sizeof (name), "palette-colorpicker-%u", i + 1);
		w = (GtkWidget *) gtk_builder_get_object  (builder, name);

		g_object_set_data (G_OBJECT (w), "palette-entry-index", GUINT_TO_POINTER (i));

		text = g_strdup_printf (_("Choose Palette Color %d"), i + 1);
		gtk_widget_set_tooltip_text (w, text);
		g_free (text);

		text = g_strdup_printf (_("Palette entry %d"), i + 1);
		gtk_widget_set_tooltip_text (w, text);
		g_free (text);

		g_signal_connect (w, "notify::rgba",
		                  G_CALLBACK (palette_color_notify_cb),
		                  profile);
	}

	profile_palette_notify_colorpickers_cb (profile, NULL, editor);
	g_signal_connect (profile, "notify::" TERMINAL_PROFILE_PALETTE,
	                  G_CALLBACK (profile_palette_notify_colorpickers_cb),
	                  editor);

	w = (GtkWidget *) gtk_builder_get_object  (builder, "palette-combobox");
	g_signal_connect (w, "notify::selected",
	                  G_CALLBACK (palette_scheme_combo_changed_cb),
	                  profile);

	profile_palette_notify_scheme_combo_cb (profile, NULL, GTK_DROP_DOWN (w));
	g_signal_connect (profile, "notify::" TERMINAL_PROFILE_PALETTE,
	                  G_CALLBACK (profile_palette_notify_scheme_combo_cb),
	                  w);

	/* Hook up the color scheme pickers and combo box */
	w = (GtkWidget *) gtk_builder_get_object  (builder, "color-scheme-combobox");
	g_signal_connect (w, "notify::selected",
	                  G_CALLBACK (color_scheme_combo_changed_cb),
	                  profile);

	profile_colors_notify_scheme_combo_cb (profile, NULL, GTK_DROP_DOWN (w));
	g_signal_connect (profile, "notify::" TERMINAL_PROFILE_FOREGROUND_COLOR,
	                  G_CALLBACK (profile_colors_notify_scheme_combo_cb),
	                  w);
	g_signal_connect (profile, "notify::" TERMINAL_PROFILE_BACKGROUND_COLOR,
	                  G_CALLBACK (profile_colors_notify_scheme_combo_cb),
	                  w);

#define CONNECT_WITH_FLAGS(name, prop, flags) terminal_util_bind_object_property_to_widget (G_OBJECT (profile), prop, (GtkWidget *) gtk_builder_get_object (builder, name), flags)
#define CONNECT(name, prop) CONNECT_WITH_FLAGS (name, prop, 0)
/* "enum-value" alone cannot mark presence: enum value 0 (SOLID) stores
 * NULL via GINT_TO_POINTER, which the binding code would mistake for a
 * plain boolean checkbutton.  "has-enum-value" is the real marker. */
#define SET_ENUM_VALUE(name, value) do { \
		GObject *_o = gtk_builder_get_object (builder, name); \
		g_object_set_data (_o, "enum-value", GINT_TO_POINTER (value)); \
		g_object_set_data (_o, "has-enum-value", GINT_TO_POINTER (1)); \
	} while (0)

	w = GTK_WIDGET (gtk_builder_get_object (builder, "custom-command-entry"));
	custom_command_entry_changed_cb (GTK_ENTRY (w));
	g_signal_connect (w, "changed",
	                  G_CALLBACK (custom_command_entry_changed_cb), NULL);
	w = GTK_WIDGET (gtk_builder_get_object (builder, "profile-name-entry"));
	g_signal_connect (w, "changed",
	                  G_CALLBACK (visible_name_entry_changed_cb), editor);

	w = GTK_WIDGET (gtk_builder_get_object (builder, "profile-icon-browse-button"));
	g_signal_connect (w, "clicked",
	                  G_CALLBACK (icon_browse_button_clicked_cb),
	                  gtk_builder_get_object (builder, "profile-icon-entry"));

	w = GTK_WIDGET (gtk_builder_get_object (builder, "background-image-browse-button"));
	g_signal_connect (w, "clicked",
	                  G_CALLBACK (background_image_browse_button_clicked_cb),
	                  gtk_builder_get_object (builder, "background-image-filechooser"));

	g_signal_connect (gtk_builder_get_object  (builder, "reset-compat-defaults-button"),
	                  "clicked",
	                  G_CALLBACK (reset_compat_defaults_cb),
	                  profile);

	SET_ENUM_VALUE ("image-radiobutton", TERMINAL_BACKGROUND_IMAGE);
	SET_ENUM_VALUE ("solid-radiobutton", TERMINAL_BACKGROUND_SOLID);
	SET_ENUM_VALUE ("transparent-radiobutton", TERMINAL_BACKGROUND_TRANSPARENT);

	g_signal_connect (gtk_builder_get_object (builder, "image-radiobutton"), "toggled",
	                  G_CALLBACK (profile_editor_enum_check_toggled_cb), editor);
	g_signal_connect (gtk_builder_get_object (builder, "solid-radiobutton"), "toggled",
	                  G_CALLBACK (profile_editor_enum_check_toggled_cb), editor);
	g_signal_connect (gtk_builder_get_object (builder, "transparent-radiobutton"), "toggled",
	                  G_CALLBACK (profile_editor_enum_check_toggled_cb), editor);
	CONNECT ("allow-bold-checkbutton", TERMINAL_PROFILE_ALLOW_BOLD);
	CONNECT ("background-colorpicker", TERMINAL_PROFILE_BACKGROUND_COLOR);
	CONNECT ("background-image-filechooser", TERMINAL_PROFILE_BACKGROUND_IMAGE_FILE);
	CONNECT ("backspace-binding-combobox", TERMINAL_PROFILE_BACKSPACE_BINDING);
	CONNECT ("bold-color-same-as-fg-checkbox", TERMINAL_PROFILE_BOLD_COLOR_SAME_AS_FG);
	CONNECT ("bold-colorpicker", TERMINAL_PROFILE_BOLD_COLOR);
	CONNECT ("cursor-shape-combobox", TERMINAL_PROFILE_CURSOR_SHAPE);
	CONNECT ("cursor-blink-combobox", TERMINAL_PROFILE_CURSOR_BLINK_MODE);
	CONNECT ("custom-command-entry", TERMINAL_PROFILE_CUSTOM_COMMAND);
	CONNECT ("darken-background-scale", TERMINAL_PROFILE_BACKGROUND_DARKNESS);
	CONNECT ("default-size-columns-spinbutton", TERMINAL_PROFILE_DEFAULT_SIZE_COLUMNS);
	CONNECT ("default-size-rows-spinbutton", TERMINAL_PROFILE_DEFAULT_SIZE_ROWS);
	CONNECT ("delete-binding-combobox", TERMINAL_PROFILE_DELETE_BINDING);
	CONNECT ("exit-action-combobox", TERMINAL_PROFILE_EXIT_ACTION);
	CONNECT ("font-selector", TERMINAL_PROFILE_FONT);
	CONNECT ("foreground-colorpicker", TERMINAL_PROFILE_FOREGROUND_COLOR);
	CONNECT ("image-radiobutton", TERMINAL_PROFILE_BACKGROUND_TYPE);
	CONNECT ("login-shell-checkbutton", TERMINAL_PROFILE_LOGIN_SHELL);
	CONNECT ("profile-icon-entry", TERMINAL_PROFILE_ICON);
	CONNECT ("profile-name-entry", TERMINAL_PROFILE_VISIBLE_NAME);
	CONNECT ("scrollback-lines-spinbutton", TERMINAL_PROFILE_SCROLLBACK_LINES);
	CONNECT ("scrollback-unlimited-checkbutton", TERMINAL_PROFILE_SCROLLBACK_UNLIMITED);
	CONNECT ("scroll-background-checkbutton", TERMINAL_PROFILE_SCROLL_BACKGROUND);
	CONNECT ("scrollbar-position-combobox", TERMINAL_PROFILE_SCROLLBAR_POSITION);
	CONNECT ("scroll-on-keystroke-checkbutton", TERMINAL_PROFILE_SCROLL_ON_KEYSTROKE);
	CONNECT ("scroll-on-output-checkbutton", TERMINAL_PROFILE_SCROLL_ON_OUTPUT);
	CONNECT ("show-menubar-checkbutton", TERMINAL_PROFILE_DEFAULT_SHOW_MENUBAR);
	CONNECT ("solid-radiobutton", TERMINAL_PROFILE_BACKGROUND_TYPE);
	CONNECT ("system-font-checkbutton", TERMINAL_PROFILE_USE_SYSTEM_FONT);
	CONNECT ("title-entry", TERMINAL_PROFILE_TITLE);
	CONNECT ("title-mode-combobox", TERMINAL_PROFILE_TITLE_MODE);
	CONNECT ("transparent-radiobutton", TERMINAL_PROFILE_BACKGROUND_TYPE);
	CONNECT ("use-custom-command-checkbutton", TERMINAL_PROFILE_USE_CUSTOM_COMMAND);
	CONNECT ("use-custom-default-size-checkbutton", TERMINAL_PROFILE_USE_CUSTOM_DEFAULT_SIZE);
	CONNECT ("use-theme-colors-checkbutton", TERMINAL_PROFILE_USE_THEME_COLORS);
	CONNECT ("word-chars-entry", TERMINAL_PROFILE_WORD_CHARS);
	CONNECT_WITH_FLAGS ("bell-checkbutton", TERMINAL_PROFILE_SILENT_BELL, FLAG_INVERT_BOOL);
	/* CONNECT_WITH_FLAGS ("copy-checkbutton", TERMINAL_PROFILE_COPY_SELECTION, FLAG_INVERT_BOOL); */
	CONNECT ("copy-checkbutton", TERMINAL_PROFILE_COPY_SELECTION);
#ifdef ENABLE_SKEY
	CONNECT ("use-skey-checkbutton", TERMINAL_PROFILE_USE_SKEY);
#endif
	CONNECT ("use-urls-checkbutton", TERMINAL_PROFILE_USE_URLS);

#undef CONNECT
#undef CONNECT_WITH_FLAGS
#undef SET_ENUM_VALUE

	profile_notify_sensitivity_cb (profile, NULL, editor);
	g_signal_connect (profile, "notify",
	                  G_CALLBACK (profile_notify_sensitivity_cb),
	                  editor);
	g_signal_connect (profile,
	                  "forgotten",
	                  G_CALLBACK (profile_forgotten_cb),
	                  editor);

	terminal_profile_editor_focus_widget (editor, widget_name);

    w = GTK_WIDGET (gtk_builder_get_object (builder, "profile-editor-notebook"));
    {
        GtkEventController *scroll;

        scroll = gtk_event_controller_scroll_new (GTK_EVENT_CONTROLLER_SCROLL_BOTH_AXES);
        g_signal_connect (scroll, "scroll",
                          G_CALLBACK (on_profile_editor_notebook_scroll_event), w);
        gtk_widget_add_controller (w, scroll);
    }

	gtk_window_set_transient_for (GTK_WINDOW (editor),
	                              GTK_WINDOW (transient_parent));
	gtk_window_present (GTK_WINDOW (editor));
}
