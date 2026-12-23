/*
 * panel-run-dialog.c:
 *
 * Copyright (C) 2003 Frank Worsley <fworsley@shaw.ca>
 * Copyright (C) 2026 Nexaris Developer Andrew Power
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License as
 * published by the Free Software Foundation; either version 2 of the
 * License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA
 * 02110-1301, USA.

 * Authors:
 *	Frank Worsley <fworsley@shaw.ca>
 *
 * Based on code by:
 *	Havoc Pennington <hp@pobox.com>
 *      George Lebl <jirka@5z.com>
 *	Mark McLoughlin <mark@skynet.ie>
 */

#include <config.h>

#include "panel-run-dialog.h"
#include "nexaris-panel-compat.h"

#include <string.h>
#include <dirent.h>
#include <errno.h>
#include <sys/types.h>
#include <unistd.h>

#include <glib/gi18n.h>
#include <glib.h>
#include <gio/gio.h>
#include <nexarismenu-tree.h>

#define Nexaris_DESKTOP_USE_UNSTABLE_API
#include <libnexaris-desktop/nexaris-desktop-utils.h>
#include <libnexaris-desktop/nexaris-systemd.h>

#include <libpanel-util/panel-error.h>
#include <libpanel-util/panel-glib.h>
#include <libpanel-util/panel-gtk.h>
#include <libpanel-util/panel-keyfile.h>
#include <libpanel-util/panel-show.h>

#include "panel-util.h"
#include "panel-globals.h"
#include "panel-enums.h"
#include "panel-profile.h"
#include "panel-schemas.h"
#include "panel-stock-icons.h"
#include "panel-multimonitor.h"
#include "menu.h"
#include "panel-lockdown.h"
#include "panel-icon-names.h"

#ifdef HAVE_X11
#include "xstuff.h"
#endif

typedef struct {
	GtkWidget        *run_dialog;

	GtkWidget        *main_box;
	GtkWidget        *program_list_box;

	GtkWidget        *entry;
	GtkWidget        *history_button;
	GtkWidget        *history_popover;
	GtkWidget        *history_list;
	GListStore       *history_store;
	GtkWidget        *pixmap;
	GtkWidget        *run_button;
	GtkWidget        *file_button;
	GtkWidget        *list_expander;
	GtkWidget        *terminal_checkbox;
	GtkWidget        *program_label;
	GtkWidget        *program_list;

	long              changed_id;

	GListStore       *program_list_store;
	GtkFilterListModel *program_filter_model;
	GtkCustomFilter    *program_custom_filter;

	GHashTable       *dir_hash;
	GList		 *possible_executables;
	GList		 *completion_items;

	int	          add_items_idle_id;
	int		  find_command_idle_id;
	gboolean	  use_program_list;
	gboolean	  completion_started;

	GIcon		 *icon;
	GtkIconPaintable *icon_paintable;
	GtkDragSource  *run_drag_source;
	char             *desktop_path;
	char		 *item_name;

	GSettings        *settings;
} PanelRunDialog;

#define PANEL_RUN_TYPE_PROGRAM (panel_run_program_get_type ())
G_DECLARE_FINAL_TYPE (PanelRunProgram, panel_run_program, PANEL_RUN, PROGRAM, GObject)

struct _PanelRunProgram {
	GObject  parent;
	GIcon   *icon;
	char    *name;
	char    *comment;
	char    *exec;
	char    *path;
	gboolean visible;
	gint     accel_mods;
	guint    accel_key;
};

G_DEFINE_TYPE (PanelRunProgram, panel_run_program, G_TYPE_OBJECT)

static void
panel_run_program_init (PanelRunProgram *program)
{
}

static void
panel_run_program_dispose (GObject *object);
static void
panel_run_program_finalize (GObject *object);

static void
panel_run_program_class_init (PanelRunProgramClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS (klass);

	object_class->dispose = panel_run_program_dispose;
	object_class->finalize = panel_run_program_finalize;
}

static void
panel_run_program_clear (PanelRunProgram *program)
{
	g_clear_object (&program->icon);
	g_clear_pointer (&program->name, g_free);
	g_clear_pointer (&program->comment, g_free);
	g_clear_pointer (&program->exec, g_free);
	g_clear_pointer (&program->path, g_free);
}

static void
panel_run_program_dispose (GObject *object)
{
	panel_run_program_clear (PANEL_RUN_PROGRAM (object));
	G_OBJECT_CLASS (panel_run_program_parent_class)->dispose (object);
}

static void
panel_run_program_finalize (GObject *object)
{
	panel_run_program_clear (PANEL_RUN_PROGRAM (object));
	G_OBJECT_CLASS (panel_run_program_parent_class)->finalize (object);
}


typedef struct {
        gint list_item_idx;
        GdkModifierType modifier;
        guint key_id;
} AcceleratorKeyMapping;

const AcceleratorKeyMapping accelerator_key_mapping[] =
{
        {0, GDK_ALT_MASK, GDK_KEY_1 },
        {1, GDK_ALT_MASK, GDK_KEY_2 },
        {2, GDK_ALT_MASK, GDK_KEY_3 },
        {3, GDK_ALT_MASK, GDK_KEY_4 },
        {4, GDK_ALT_MASK, GDK_KEY_5 },
        {5, GDK_ALT_MASK, GDK_KEY_6 },
        {6, GDK_ALT_MASK, GDK_KEY_7 },
        {7, GDK_ALT_MASK, GDK_KEY_8 },
        {8, GDK_ALT_MASK, GDK_KEY_9 },
        {9, GDK_ALT_MASK, GDK_KEY_0 },
};

static GHashTable *accelerator_keys_to_program_map = NULL;

static PanelRunDialog *static_dialog = NULL;

static char *remove_parameters (const char *exec);


#define PANEL_RUN_SCHEMA "org.nexaris.panel"
#define PANEL_RUN_HISTORY_KEY "history-nexaris-run"
#define PANEL_RUN_HISTORY_MAX_SIZE_KEY "history-max-size-nexaris-run"
#define PANEL_RUN_HISTORY_REVERSE_KEY "history-reverse-nexaris-run"
#define PANEL_RUN_SHOW_PROGRAM_LIST_KEY "show-program-list"

static GListStore *
_panel_run_get_recent_programs_list (PanelRunDialog *dialog)
{
	GListStore *list;
	gchar      **items;
	guint        history_max_size;
	gboolean     history_reverse = FALSE;
	guint        i = 0;

	list = g_list_store_new (GTK_TYPE_STRING_OBJECT);

	history_max_size = g_settings_get_uint (dialog->settings, PANEL_RUN_HISTORY_MAX_SIZE_KEY);
	history_reverse = g_settings_get_boolean (dialog->settings, PANEL_RUN_HISTORY_REVERSE_KEY);
	items = g_settings_get_strv (dialog->settings, PANEL_RUN_HISTORY_KEY);
	for (i = 0; i < history_max_size && items[i]; i++) {
		GtkStringObject *item = gtk_string_object_new (items[i]);

		/* add history in reverse */
		if (history_reverse)
			g_list_store_insert (list, 0, item);
		else
			g_list_store_append (list, item);
		g_object_unref (item);
	}

	g_strfreev (items);

	return list;
}

static void
_panel_run_save_recent_programs_list (PanelRunDialog *dialog,
				      const char     *lastcommand)
{
	gboolean history_reverse =
		g_settings_get_boolean (dialog->settings, PANEL_RUN_HISTORY_REVERSE_KEY);
	guint history_max_size =
		g_settings_get_uint (dialog->settings, PANEL_RUN_HISTORY_MAX_SIZE_KEY);

	if (history_max_size == 0)
		g_settings_set_strv (dialog->settings, PANEL_RUN_HISTORY_KEY, NULL);
	else {
		guint         n_items, i;
		/* reasonable upper bound for zero-terminated array with new command */
		gchar        *items[512];
		guint         items_added = 0;

		items[0] = (char *) lastcommand;

		n_items = g_list_model_get_n_items (G_LIST_MODEL (dialog->history_store));
		for (i = 0; i < n_items && items_added < G_N_ELEMENTS (items) - 2; i++) {
			g_autoptr (GObject) obj = g_list_model_get_item (G_LIST_MODEL (dialog->history_store), i);
			const char *command = gtk_string_object_get_string (GTK_STRING_OBJECT (obj));

			if (g_strcmp0 (command, lastcommand) == 0)
				continue;
			items[items_added + 1] = g_strdup (command);
			items_added++;
		}

		if (history_reverse) {
			guint pos;
			for (pos = 0; pos < items_added / 2; pos++)
			{
				gchar *tmp = items[pos + 1];
				items[pos + 1] = items[items_added - pos];
				items[items_added - pos] = tmp;
			}
		}

		if (history_max_size < items_added + 1) {
			g_clear_pointer (&items[history_max_size], g_free);
			items[history_max_size] = NULL;
		} else {
			items[items_added + 1] = NULL;
		}
		g_settings_set_strv (dialog->settings, PANEL_RUN_HISTORY_KEY, (const gchar **)items);

		/* free the items */
		for (; items_added; items_added--)
			g_free (items[items_added]);
	}
}

static void
panel_run_dialog_destroy (PanelRunDialog *dialog)
{
	GList *l;

	dialog->changed_id = 0;

	g_object_unref (dialog->program_list_box);

	g_clear_object (&dialog->icon);
	g_clear_pointer (&dialog->desktop_path, g_free);
	g_clear_pointer (&dialog->item_name, g_free);

	if (dialog->add_items_idle_id)
		g_source_remove (dialog->add_items_idle_id);
	dialog->add_items_idle_id = 0;

	if (dialog->find_command_idle_id)
		g_source_remove (dialog->find_command_idle_id);
	dialog->find_command_idle_id = 0;

	g_clear_object (&dialog->settings);

	if (dialog->dir_hash)
		g_hash_table_destroy (dialog->dir_hash);
	dialog->dir_hash = NULL;

	if (accelerator_keys_to_program_map)
		g_hash_table_destroy (accelerator_keys_to_program_map);
	accelerator_keys_to_program_map = NULL;

	g_clear_object (&dialog->program_list_store);
	g_clear_object (&dialog->program_filter_model);
	g_clear_object (&dialog->history_store);

	for (l = dialog->possible_executables; l; l = l->next)
		g_free (l->data);
	g_list_free (dialog->possible_executables);
	dialog->possible_executables = NULL;

	for (l = dialog->completion_items; l; l = l->next)
		g_free (l->data);
	g_list_free (dialog->completion_items);
	dialog->completion_items = NULL;

	g_free (dialog);
}

static const char *
panel_run_dialog_get_combo_text (PanelRunDialog *dialog)
{
	return gtk_editable_get_text (GTK_EDITABLE (dialog->entry));
}

static void
panel_run_dialog_set_default_icon (PanelRunDialog *dialog, gboolean set_drag)
{
	gtk_image_set_from_icon_name (GTK_IMAGE (dialog->pixmap),
				      PANEL_ICON_RUN);

	gtk_window_set_icon_name (GTK_WINDOW (dialog->run_dialog),
				  PANEL_ICON_RUN);

	if (set_drag) {
		GtkDragSource *drag = gtk_drag_source_new ();
		gtk_drag_source_set_actions (drag, GDK_ACTION_COPY);
		gtk_widget_add_controller (GTK_WIDGET (dialog->run_dialog),
					   GTK_EVENT_CONTROLLER (drag));
	}
}

static void
panel_run_dialog_set_icon (PanelRunDialog *dialog,
			   GIcon          *icon,
			   gboolean        force)
{
	if (!force && g_icon_equal (icon, dialog->icon))
		return;

	g_clear_object (&(dialog->icon));
	g_clear_object (&(dialog->icon_paintable));

	if (icon) {
		GtkIconTheme     *icon_theme;
		GtkIconPaintable *paintable;
		GdkDisplay       *display;

		display = gtk_widget_get_display (GTK_WIDGET (dialog->run_dialog));
		icon_theme = gtk_icon_theme_get_for_display (display);
		paintable = gtk_icon_theme_lookup_by_gicon (icon_theme, icon, 48, 1,
							    GTK_TEXT_DIR_LTR,
							    GTK_ICON_LOOKUP_FORCE_SYMBOLIC);
		if (paintable) {
			dialog->icon = g_object_ref (icon);
			dialog->icon_paintable = paintable;

			gtk_image_set_from_paintable (GTK_IMAGE (dialog->pixmap),
						      GDK_PAINTABLE (paintable));
			gtk_window_set_icon_name (GTK_WINDOW (dialog->run_dialog),
						  NULL);
			return;
		}
	}

	panel_run_dialog_set_default_icon (dialog, TRUE);
}

static gboolean
command_is_executable (const char   *command,
		       int          *argcp,
		       char       ***argvp)
{
	gboolean   result;
	GRegex    *regex = NULL;
	gsize      argv_len;
	g_autofree gchar *home_path = NULL;
	char     **argv;
	char      *path;
	int        argc;

	result = g_shell_parse_argv (command, &argc, &argv, NULL);

	if (!result)
		return FALSE;

	regex = g_regex_new ("^~/", 0, 0, NULL);
	argv_len = g_strv_length (argv);
	home_path = g_build_filename (g_get_home_dir (), "/", NULL);
	for (gsize i = 0; i < argv_len; i++)
	{
		gchar *tmp_argv = NULL;

		tmp_argv = g_regex_replace_literal (regex, argv[i], -1, 0, home_path, 0, NULL);
		g_free (argv[i]);
		argv[i] = tmp_argv;
	}
	g_regex_unref (regex);
	path = g_find_program_in_path (argv[0]);

	if (!path) {
		g_strfreev (argv);
		return FALSE;
	}

	/* If we pass an absolute path to g_find_program it just returns
	 * that absolute path without checking if it is executable. Also
	 * make sure its a regular file so we don't try to launch
	 * directories or device nodes.
	 */
	if (!g_file_test (path, G_FILE_TEST_IS_EXECUTABLE) ||
	    !g_file_test (path, G_FILE_TEST_IS_REGULAR)) {
		g_free (path);
		g_strfreev (argv);
		return FALSE;
	}

	g_free (path);

	if (argcp)
		*argcp = argc;
	if (argvp)
		*argvp = argv;

	return TRUE;
}

static void
dummy_child_watch (GPid         pid,
		   		   gint         status,
		  		   gpointer user_data)
{
	/* Nothing, this is just to ensure we don't double fork
	 * and break pkexec:
	 * https://bugzilla.gnome.org/show_bug.cgi?id=675789
	 */
}

static gboolean
panel_run_dialog_launch_command (PanelRunDialog *dialog,
				 const char     *command,
				 const char     *locale_command)
{
	gboolean    result;
	GError     *error = NULL;
	char      **argv;
	int         argc;
	GPid        pid;

	if (!command_is_executable (locale_command, &argc, &argv))
		return FALSE;

	if (gtk_toggle_button_get_active (GTK_TOGGLE_BUTTON (dialog->terminal_checkbox)))
		nexaris_desktop_prepend_terminal_to_vector (&argc, &argv);

	result = g_spawn_async (NULL, /* working directory */
				argv,
				NULL, /* envp */
				G_SPAWN_SEARCH_PATH | G_SPAWN_DO_NOT_REAP_CHILD,
				NULL,
				NULL,
				&pid,
				&error);

	if (!result) {
		char *primary;

		primary = g_markup_printf_escaped (_("Could not run command '%s'"),
						   command);
		panel_error_dialog (GTK_WINDOW (dialog->run_dialog), NULL,
				    "cannot_spawn_command", TRUE,
				    primary, error->message);
		g_free (primary);

		g_error_free (error);
	} else {
		g_child_watch_add (pid, dummy_child_watch, NULL);

		nexaris_start_systemd_scope (locale_command,
					  pid,
					  NULL,
					  NULL,
					  NULL,
					  NULL,
					  NULL);
	}

	g_strfreev (argv);

	return result;
}

static void
panel_run_dialog_execute (PanelRunDialog *dialog)
{
	GError   *error;
	gboolean  result;
	char     *command;
	char     *disk;
	char     *scheme;

	command = g_strdup (panel_run_dialog_get_combo_text (dialog));
	command = g_strchug (command);

	if (!command || !command [0]) {
		g_free (command);
		return;
	}

	error = NULL;
	disk = g_locale_from_utf8 (command, -1, NULL, NULL, &error);

	if (!disk || error) {
		char *primary;

		primary = g_strdup_printf (_("Could not convert '%s' from UTF-8"),
					   command);
		panel_error_dialog (GTK_WINDOW (dialog->run_dialog), NULL,
				    "cannot_convert_command_from_utf8", TRUE,
				    primary, error->message);
		g_free (primary);
		g_free (command);
		g_free (disk);

		g_error_free (error);
		return;
	}

	result = FALSE;

	scheme = g_uri_parse_scheme (disk);
	/* if it's an absolute path or not a URI, it's possibly an executable,
	 * so try it before displaying it */
	if (g_path_is_absolute (disk) || !scheme)
		result = panel_run_dialog_launch_command (dialog, command, disk);

	if (!result) {
		GFile     *file;
		char      *uri;
		file = panel_util_get_file_optional_homedir (command);
		uri = g_file_get_uri (file);
		g_object_unref (file);

		result = panel_show_uri (gtk_widget_get_display (GTK_WIDGET (dialog->run_dialog)),
					 uri, 0, NULL);

		g_free (uri);
	}

	if (result) {
		/* only save working commands in history */
		_panel_run_save_recent_programs_list (dialog, command);

		/* only close the dialog if we successfully showed or launched
		 * something */
		gtk_window_destroy (GTK_WINDOW (dialog->run_dialog));
	}

	g_free (command);
	g_free (disk);
	g_free (scheme);
}

static void
panel_run_dialog_response (PanelRunDialog *dialog,
			   int             response,
			   GtkWidget      *run_dialog)
{

	dialog->completion_started = FALSE;

	switch (response) {
	case GTK_RESPONSE_OK:
		panel_run_dialog_execute (dialog);
		break;
	case GTK_RESPONSE_CANCEL:
		gtk_window_destroy (GTK_WINDOW (dialog->run_dialog));
		break;
	case GTK_RESPONSE_HELP:
		panel_show_help (gtk_widget_get_display (GTK_WIDGET (run_dialog)),
				 "nexaris-user-guide", "gospanel-23", NULL);
		break;
	default:
		break;
	}
}

/* only quote the string if really needed */
static char *
quote_string (const char *s)
{
	const char *p;

	for (p = s; *p != '\0'; p++) {
		if ((*p >= 'a' && *p <= 'z') ||
		    (*p >= 'A' && *p <= 'Z') ||
		    (*p >= '0' && *p <= '9') ||
		    strchr ("-_./=:", *p) != NULL)
			;
		else
			return g_shell_quote (s);
	}

	return g_strdup (s);
}

static void
panel_run_dialog_append_file_utf8 (PanelRunDialog *dialog,
				   const char     *file)
{
	const char *text;
	char       *quoted;
	GtkWidget  *entry;

	/* Don't allow filenames beginning with '-' */
	if (!file || !file[0] || file[0] == '-')
		return;

	quoted = quote_string (file);
	entry = dialog->entry;
	text = gtk_editable_get_text (GTK_EDITABLE (entry));
	if (text && text [0]) {
		char *temp = g_strconcat (text, " ", quoted, NULL);
		gtk_editable_set_text (GTK_EDITABLE (entry), temp);
		g_free (temp);
	} else
		gtk_editable_set_text (GTK_EDITABLE (entry), quoted);

	g_free (quoted);
}

static void
panel_run_dialog_append_file (PanelRunDialog *dialog,
			      const char *file)
{
	char *utf8_file;

	if (!file)
		return;

	utf8_file = g_filename_to_utf8 (file, -1, NULL, NULL, NULL);

	if (utf8_file)
		panel_run_dialog_append_file_utf8 (dialog, utf8_file);

	g_free (utf8_file);
}

static gboolean
fuzzy_command_match (const char *cmd1,
		     const char *cmd2,
		     gboolean   *fuzzy)
{
	char **tokens;
	char  *word1, *word2;

	g_return_val_if_fail (cmd1 && cmd2, TRUE);

	*fuzzy = FALSE;

	if (!strcmp (cmd1, cmd2))
		return TRUE;

	/* find basename of exec from desktop item.
	   strip of all arguments after the initial command */
	tokens = g_strsplit (cmd1, " ", -1);
	if (!tokens || !tokens [0]) {
		g_strfreev (tokens);
		return FALSE;
	}

	word1 = g_path_get_basename (tokens [0]);
	g_strfreev (tokens);

	/* same for the user command */
	tokens = g_strsplit (cmd2, " ", -1);
	if (!tokens || !tokens [0]) {
		g_free (word1);
		g_strfreev (tokens);
		return FALSE;
	}

	word2 = g_path_get_basename (tokens [0]);
	g_strfreev (tokens);

	if (!strcmp (word1, word2)) {
		g_free (word1);
		g_free (word2);
		*fuzzy = TRUE;
		return TRUE;
	}

	g_free (word1);
	g_free (word2);

	return FALSE;
}

static gboolean
panel_run_dialog_find_command_idle (PanelRunDialog *dialog)
{
	guint          n_items, i;
	char          *text;
	GIcon         *found_icon;
	char          *found_name;
	gboolean       fuzzy;
	gint           visible_program_idx = 0;

	n_items = g_list_model_get_n_items (G_LIST_MODEL (dialog->program_list_store));

	if (n_items == 0) {
		panel_run_dialog_set_icon (dialog, NULL, FALSE);

		dialog->find_command_idle_id = 0;
		return FALSE;
	}

	text = g_strdup (panel_run_dialog_get_combo_text (dialog));
	found_icon = NULL;
	found_name = NULL;
	fuzzy = FALSE;
	g_hash_table_remove_all (accelerator_keys_to_program_map);

	for (i = 0; i < n_items; i++) {
		g_autoptr (GObject) obj =
			g_list_model_get_item (G_LIST_MODEL (dialog->program_list_store), i);
		PanelRunProgram *program = PANEL_RUN_PROGRAM (obj);

		if (!fuzzy && program->exec && program->icon &&
		    fuzzy_command_match (text, program->exec, &fuzzy)) {
			g_clear_object (&found_icon);
			g_free (found_name);

			found_icon = g_object_ref (program->icon);
			found_name = g_strdup (program->name);

			program->visible = TRUE;
		} else if (panel_g_utf8_strstrcase (program->exec, text) != NULL ||
			   panel_g_utf8_strstrcase (program->name, text) != NULL ||
			   panel_g_utf8_strstrcase (program->comment, text) != NULL) {
			program->visible = TRUE;
		} else {
			program->visible = FALSE;
		}

		if (program->visible &&
		    visible_program_idx < G_N_ELEMENTS (accelerator_key_mapping)) {
			program->accel_mods = (gint) accelerator_key_mapping[visible_program_idx].modifier;
			program->accel_key  = accelerator_key_mapping[visible_program_idx].key_id;
			g_hash_table_insert (accelerator_keys_to_program_map,
					     GUINT_TO_POINTER (program->accel_key),
					     program);
			visible_program_idx++;
		} else {
			program->accel_mods = (gint) GDK_ALT_MASK;
			program->accel_key  = 0;
		}
	}

	gtk_filter_changed (GTK_FILTER (dialog->program_custom_filter),
			    GTK_FILTER_CHANGE_DIFFERENT);
	gtk_list_view_scroll_to (GTK_LIST_VIEW (dialog->program_list), 0,
				 GTK_LIST_SCROLL_NONE, NULL);

	panel_run_dialog_set_icon (dialog, found_icon, FALSE);
	/* FIXME update dialog->program_label */

	g_clear_object (&found_icon);
	g_free (text);

	g_free (dialog->item_name);
	dialog->item_name = found_name;

	dialog->find_command_idle_id = 0;
	return FALSE;
}

static int
compare_applications (NexarisMenuTreeEntry *a,
		      NexarisMenuTreeEntry *b)
{
	GDesktopAppInfo *infoa, *infob;
	const gchar* name1;
	const gchar* name2;
	gint compare;

	infoa = nexarismenu_tree_entry_get_app_info (a);
	infob = nexarismenu_tree_entry_get_app_info (b);
	name1 = g_app_info_get_name(G_APP_INFO(infoa));
	name2 = g_app_info_get_name(G_APP_INFO(infob));
	compare = g_utf8_collate(name1, name2);
	return compare;
}

static GSList *get_all_applications_from_dir (NexarisMenuTreeDirectory *directory,
					      GSList            *list);

static GSList *
get_all_applications_from_alias (NexarisMenuTreeAlias *alias,
				 GSList         *list)
{
	gpointer item;
	switch (nexarismenu_tree_alias_get_aliased_item_type (alias)) {
		case NEXARIS_MENU_TREE_ITEM_ENTRY:
			item = nexarismenu_tree_alias_get_aliased_entry (alias);
			list = g_slist_append (list, (NexarisMenuTreeEntry*) item);
			break;
		case NEXARIS_MENU_TREE_ITEM_DIRECTORY:
			item = nexarismenu_tree_alias_get_aliased_directory (alias);
			list = get_all_applications_from_dir ((NexarisMenuTreeDirectory*) item, list);
			nexarismenu_tree_item_unref(item);
			break;
		default:
			break;
	}
	return list;
}

static GSList *
get_all_applications_from_dir (NexarisMenuTreeDirectory *directory,
			       GSList             *list)
{
	NexarisMenuTreeIter *iter;
	NexarisMenuTreeItemType type;

	iter = nexarismenu_tree_directory_iter (directory);
	while ((type = nexarismenu_tree_iter_next (iter)) != NEXARIS_MENU_TREE_ITEM_INVALID) {
		gpointer item;
		switch (type) {
			case NEXARIS_MENU_TREE_ITEM_ENTRY:
				item = nexarismenu_tree_iter_get_entry (iter);
				list = g_slist_append (list, (NexarisMenuTreeEntry*) item);
				break;

			case NEXARIS_MENU_TREE_ITEM_DIRECTORY:
				item = nexarismenu_tree_iter_get_directory (iter);
				list = get_all_applications_from_dir ((NexarisMenuTreeDirectory*)item, list);
				nexarismenu_tree_item_unref(item);
				break;

			case NEXARIS_MENU_TREE_ITEM_ALIAS:
				item = nexarismenu_tree_iter_get_alias (iter);
				list = get_all_applications_from_alias ((NexarisMenuTreeAlias *)item, list);
				nexarismenu_tree_item_unref(item);
				break;

			default:
				break;
		}
	}
	nexarismenu_tree_iter_unref (iter);
	return list;
}

static GSList* get_all_applications(void)
{
	NexarisMenuTree* tree;
	NexarisMenuTreeDirectory* root;
	GError        *error = NULL;
	GSList* retval;

	tree = nexarismenu_tree_new ("nexaris-applications.menu", NEXARIS_MENU_TREE_FLAGS_SORT_DISPLAY_NAME);
	if (!nexarismenu_tree_load_sync (tree, &error)) {
		g_printerr ("Failed to load tree: %s\n", error->message);
		g_error_free(error);
		g_object_unref(tree);
		return NULL;
	}

	root = nexarismenu_tree_get_root_directory (tree);
	if (root == NULL){
		g_object_unref(tree);
		return NULL;
	}

	retval = get_all_applications_from_dir(root, NULL);

	nexarismenu_tree_item_unref(root);
	g_object_unref(tree);

	retval = g_slist_sort(retval, (GCompareFunc) compare_applications);

	return retval;
}

static gboolean
panel_run_program_filter (gpointer item,
			  gpointer user_data)
{
	PanelRunProgram *program = item;

	return program->visible;
}

static void
panel_run_program_apply (PanelRunDialog   *dialog,
			 PanelRunProgram *program)
{
	char      *path;
	GKeyFile  *key_file;
	char      *temp;
	GIcon     *icon = NULL;
	gboolean   terminal;
	GtkWidget *entry;

	path = program->path;
	if (!path)
		return;

	key_file = g_key_file_new ();

	if (!g_key_file_load_from_file (key_file, path,
					G_KEY_FILE_NONE, NULL)) {
		g_key_file_free (key_file);
		return;
	}

	dialog->use_program_list = TRUE;
	g_free (dialog->desktop_path);
	dialog->desktop_path = g_strdup (path);
	g_clear_pointer (&dialog->item_name, g_free);

	/* Order is important here. We have to set the text first so that the
	 * drag source is enabled, otherwise the drag icon can't be set by
	 * panel_run_dialog_set_icon.
	 */
	entry = dialog->entry;
	temp = panel_key_file_get_string (key_file, "Exec");
	if (temp) {
		char *stripped = remove_parameters (temp);
		gtk_editable_set_text (GTK_EDITABLE (entry), stripped);
		g_free (stripped);
	} else {
		temp = panel_key_file_get_string (key_file, "URL");
		gtk_editable_set_text (GTK_EDITABLE (entry), sure_string (temp));
	}
	g_free (temp);

	temp = panel_key_file_get_locale_string (key_file, "Icon");
	icon = panel_gicon_from_icon_name (temp);
	panel_run_dialog_set_icon (dialog, icon, FALSE);
	if (icon != NULL)
		g_object_unref (icon);
	g_free (temp);

	temp = panel_key_file_get_locale_string (key_file, "Comment");
	/* FIXME: if sure_string () == "", we should display "Will run..." as in entry_changed() */
	gtk_label_set_text (GTK_LABEL (dialog->program_label),
			    sure_string (temp));
	g_free (temp);

	terminal = panel_key_file_get_boolean (key_file, "Terminal", FALSE);
	gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (dialog->terminal_checkbox),
				      terminal);

	g_key_file_free (key_file);
}

static void
panel_run_program_activate (PanelRunDialog   *dialog,
			    PanelRunProgram *program)
{
	/* update the entry with the info from the selection */
	panel_run_program_apply (dialog, program);

	/* now launch the command */
	panel_run_dialog_response (dialog, GTK_RESPONSE_OK, dialog->run_dialog);
}

static void
program_list_selection_changed (GtkSingleSelection *selection,
				GParamSpec         *pspec,
				PanelRunDialog     *dialog)
{
	GtkSelectionModel *model;
	guint              pos;
	g_autoptr (GObject) obj = NULL;
	PanelRunProgram   *program;

	model = gtk_list_view_get_model (GTK_LIST_VIEW (dialog->program_list));
	if (model == NULL)
		return;

	pos = gtk_single_selection_get_selected (GTK_SINGLE_SELECTION (model));
	if (pos == GTK_INVALID_LIST_POSITION)
		return;

	obj = g_list_model_get_item (G_LIST_MODEL (dialog->program_filter_model), pos);
	if (obj == NULL)
		return;

	program = PANEL_RUN_PROGRAM (obj);
	panel_run_program_apply (dialog, program);
}

static void
program_list_row_activated (GtkGestureClick *gesture,
			    int              n_press,
			    double           x,
			    double           y,
			    PanelRunDialog  *dialog)
{
	GtkWidget        *row  = gtk_event_controller_get_widget (GTK_EVENT_CONTROLLER (gesture));
	PanelRunProgram  *program;

	if (n_press != 2)
		return;

	program = g_object_get_data (G_OBJECT (row), "program");
	if (program != NULL)
		panel_run_program_activate (dialog, program);
}

static void
program_list_item_setup (GtkSignalListItemFactory *factory,
			 GtkListItem               *list_item,
			 gpointer                   user_data)
{
	GtkWidget       *row   = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
	GtkWidget       *image = gtk_image_new ();
	GtkWidget       *name  = gtk_label_new (NULL);
	GtkWidget       *accel = gtk_label_new (NULL);
	GtkGesture      *gesture;

	gtk_label_set_xalign (GTK_LABEL (name), 0.0);
	gtk_widget_set_hexpand (name, TRUE);
	gtk_label_set_ellipsize (GTK_LABEL (name), PANGO_ELLIPSIZE_END);
	gtk_label_set_xalign (GTK_LABEL (accel), 1.0);
	gtk_widget_set_valign (accel, GTK_ALIGN_CENTER);

	gtk_box_append (GTK_BOX (row), image);
	gtk_box_append (GTK_BOX (row), name);
	gtk_box_append (GTK_BOX (row), accel);

	g_object_set_data (G_OBJECT (row), "image", image);
	g_object_set_data (G_OBJECT (row), "name", name);
	g_object_set_data (G_OBJECT (row), "accel", accel);

	gesture = gtk_gesture_click_new ();
	gtk_gesture_single_set_button (GTK_GESTURE_SINGLE (gesture), 0);
	gtk_widget_add_controller (row, GTK_EVENT_CONTROLLER (gesture));
	g_signal_connect (gesture, "pressed",
			  G_CALLBACK (program_list_row_activated), user_data);

	gtk_list_item_set_child (list_item, row);
}

static void
program_list_item_bind (GtkSignalListItemFactory *factory,
			GtkListItem               *list_item,
			gpointer                   user_data)
{
	PanelRunProgram *program = gtk_list_item_get_item (list_item);
	GtkWidget       *row     = gtk_list_item_get_child (list_item);
	GtkWidget       *image   = g_object_get_data (G_OBJECT (row), "image");
	GtkWidget       *name    = g_object_get_data (G_OBJECT (row), "name");
	GtkWidget       *accel   = g_object_get_data (G_OBJECT (row), "accel");
	char            *accel_text = NULL;

	g_object_set_data (G_OBJECT (row), "program", program);

	if (program->icon)
		gtk_image_set_from_gicon (GTK_IMAGE (image), program->icon);
	else
		gtk_image_clear (GTK_IMAGE (image));

	gtk_label_set_text (GTK_LABEL (name), program->name ? program->name : "");

	if (program->accel_key)
		accel_text = gtk_accelerator_get_label (program->accel_key,
							program->accel_mods);
	gtk_label_set_text (GTK_LABEL (accel), accel_text ? accel_text : "");
	g_free (accel_text);
}

static void
program_list_item_unbind (GtkSignalListItemFactory *factory,
			  GtkListItem               *list_item,
			  gpointer                   user_data)
{
	GtkWidget *row   = gtk_list_item_get_child (list_item);
	GtkWidget *image = g_object_get_data (G_OBJECT (row), "image");
	GtkWidget *name  = g_object_get_data (G_OBJECT (row), "name");
	GtkWidget *accel = g_object_get_data (G_OBJECT (row), "accel");

	g_object_set_data (G_OBJECT (row), "program", NULL);
	gtk_image_clear (GTK_IMAGE (image));
	gtk_label_set_text (GTK_LABEL (name), "");
	gtk_label_set_text (GTK_LABEL (accel), "");
}

static char *
remove_parameters (const char *exec)
{
	GString *str;
	char    *p;

	str = g_string_new (exec);

	while ((p = strstr (str->str, "%"))) {
		switch (p [1]) {
		case '%':
			g_string_erase (str, p - str->str, 1);
			break;
		case 'U':
		case 'F':
		case 'N':
		case 'D':
		case 'f':
		case 'u':
		case 'd':
		case 'n':
		case 'm':
		case 'i':
		case 'c':
		case 'k':
		case 'v':
			g_string_erase (str, p - str->str, 2);
			break;
		default:
			break;
		}
	}

	return g_string_free_and_steal (str);
}

static gboolean
panel_run_dialog_add_items_idle (PanelRunDialog *dialog)
{
	GSList            *all_applications;
	GSList            *l;
	GSList            *next;
	const char        *prev_name;
	gint               i = 0;

	/* create list store */
	dialog->program_list_store = g_list_store_new (PANEL_RUN_TYPE_PROGRAM);

	all_applications = get_all_applications ();

	/* Strip duplicates */
	prev_name = NULL;
	for (l = all_applications; l; l = next) {
		NexarisMenuTreeEntry *entry = l->data;
		const char     *entry_name;

		next = l->next;
		GDesktopAppInfo *ginfo;
		ginfo = nexarismenu_tree_entry_get_app_info (entry);

		entry_name = g_app_info_get_display_name(G_APP_INFO(ginfo));
		if (prev_name && entry_name && strcmp (entry_name, prev_name) == 0) {
			nexarismenu_tree_item_unref (entry);

			all_applications = g_slist_delete_link (all_applications, l);
		} else {
			prev_name = entry_name;
		}
	}

	g_hash_table_remove_all (accelerator_keys_to_program_map);

	for (l = all_applications; l; l = l->next) {
		NexarisMenuTreeEntry *entry = l->data;
		GDesktopAppInfo   *ginfo;
		GIcon             *gicon = NULL;
		PanelRunProgram   *program;

		ginfo = nexarismenu_tree_entry_get_app_info (entry);
		gicon = g_app_info_get_icon(G_APP_INFO(ginfo));

		program = g_object_new (PANEL_RUN_TYPE_PROGRAM, NULL);
		program->icon    = gicon ? g_object_ref (gicon) : NULL;
		program->name    = g_strdup (g_app_info_get_display_name(G_APP_INFO(ginfo)));
		program->comment = g_strdup (g_app_info_get_description(G_APP_INFO(ginfo)));
		program->exec    = g_strdup (g_app_info_get_commandline(G_APP_INFO(ginfo)));
		program->path    = g_strdup (nexarismenu_tree_entry_get_desktop_file_path (entry));
		program->visible = TRUE;
		program->accel_mods = (gint) GDK_ALT_MASK;
		program->accel_key  = 0;

		if (i < G_N_ELEMENTS (accelerator_key_mapping)) {
			program->accel_mods = (gint) accelerator_key_mapping[i].modifier;
			program->accel_key  = accelerator_key_mapping[i].key_id;
			g_hash_table_insert (accelerator_keys_to_program_map,
					     GUINT_TO_POINTER (program->accel_key),
					     program);
			i++;
		}

		g_list_store_append (dialog->program_list_store, program);
		g_object_unref (program);
	}
	g_slist_free_full (all_applications, nexarismenu_tree_item_unref);

	dialog->program_custom_filter = gtk_custom_filter_new (panel_run_program_filter,
								     NULL, NULL);
	dialog->program_filter_model = gtk_filter_list_model_new (G_LIST_MODEL (dialog->program_list_store),
								 GTK_FILTER (dialog->program_custom_filter));
	g_object_unref (dialog->program_custom_filter);

	{
		GtkSingleSelection *selection;

		selection = gtk_single_selection_new (G_LIST_MODEL (dialog->program_filter_model));
		g_signal_connect (selection, "notify::selected",
				  G_CALLBACK (program_list_selection_changed), dialog);
		gtk_list_view_set_model (GTK_LIST_VIEW (dialog->program_list),
					 GTK_SELECTION_MODEL (selection));
		g_object_unref (selection);
	}

	dialog->add_items_idle_id = 0;
	return G_SOURCE_REMOVE;
}

static void
panel_run_dialog_setup_program_list (PanelRunDialog *dialog,
				     GtkBuilder     *gui)
{
	GtkListItemFactory *factory;

	dialog->program_list = PANEL_GTK_BUILDER_GET (gui, "program_list");
	dialog->program_list_box = PANEL_GTK_BUILDER_GET (gui, "program_list_box");
	dialog->program_label = PANEL_GTK_BUILDER_GET (gui, "program_label");
	dialog->main_box = PANEL_GTK_BUILDER_GET (gui, "main_box");

	gtk_widget_set_can_focus (dialog->program_label, FALSE);

	/* Ref the box so it doesn't get destroyed when it is
	 * removed from the visible area of the dialog box.
	 */
	g_object_ref (dialog->program_list_box);

	factory = gtk_signal_list_item_factory_new ();
	g_signal_connect (factory, "setup",
			  G_CALLBACK (program_list_item_setup), dialog);
	g_signal_connect (factory, "bind",
			  G_CALLBACK (program_list_item_bind), dialog);
	g_signal_connect (factory, "unbind",
			  G_CALLBACK (program_list_item_unbind), dialog);
	gtk_list_view_set_factory (GTK_LIST_VIEW (dialog->program_list),
				   GTK_LIST_ITEM_FACTORY (factory));
	g_object_unref (factory);

	if (panel_profile_get_enable_program_list ()) {
		/* start loading the list of applications */
		dialog->add_items_idle_id =
			g_idle_add_full (G_PRIORITY_LOW, (GSourceFunc) panel_run_dialog_add_items_idle,
					 dialog, NULL);
	}
}

static void
panel_run_dialog_update_content (PanelRunDialog *dialog,
				 gboolean        show_list)
{

	if (!panel_profile_get_enable_program_list ()) {
		GtkWidget *parent;

		parent = gtk_widget_get_parent (dialog->list_expander);
		if (parent)
			gtk_widget_unparent (dialog->list_expander);

		gtk_window_set_resizable (GTK_WINDOW (dialog->run_dialog), FALSE);
                gtk_widget_grab_focus (dialog->entry);

	} else {

        /* the following two conditions occur, when the user clicks the expander in the dialog
         * if the list is closed and the user wants to see it */
        if (show_list && gtk_expander_get_expanded (GTK_EXPANDER (dialog->list_expander))) {

            /* open the expander, this shows the list */
            gtk_expander_set_expanded (GTK_EXPANDER (dialog->list_expander), TRUE);

            gtk_widget_set_size_request (dialog->run_dialog, -1, 300);
            gtk_window_set_resizable (GTK_WINDOW (dialog->run_dialog), TRUE);
            gtk_widget_grab_focus (dialog->program_list);

        /* if the list is open and the user wants to close it */
        } else if (!show_list && !gtk_expander_get_expanded (GTK_EXPANDER (dialog->list_expander))) {

            /* close the expander, this hides the list */
            gtk_expander_set_expanded (GTK_EXPANDER (dialog->list_expander), FALSE);

            gtk_window_set_resizable (GTK_WINDOW (dialog->run_dialog), FALSE);
            gtk_widget_grab_focus (dialog->entry);
        }

        /* the following two conditions occur, when the user changes the expander setting in GSettings */
        if (show_list && !gtk_expander_get_expanded (GTK_EXPANDER (dialog->list_expander))) {

            /* open the expander, this shows the list */
            gtk_expander_set_expanded (GTK_EXPANDER (dialog->list_expander), TRUE);

        /* if the list is open and the user wants to close it */
        } else if (!show_list && gtk_expander_get_expanded (GTK_EXPANDER (dialog->list_expander))) {

            /* close the expander, this hides the list */
            gtk_expander_set_expanded (GTK_EXPANDER (dialog->list_expander), FALSE);
        }
    }
}

static void
panel_run_dialog_content_notify (GSettings      *settings,
				 gchar          *key,
				 PanelRunDialog *dialog)
{
	panel_run_dialog_update_content (dialog, g_settings_get_boolean (settings, key));
}

static void
list_expander_toggled (GtkExpander    *expander,
		       GParamSpec     *pspec,
		       PanelRunDialog *dialog)
{
	panel_profile_set_show_program_list (gtk_expander_get_expanded (expander));
}

static void
panel_run_dialog_setup_list_expander (PanelRunDialog *dialog,
				      GtkBuilder     *gui)
{
	dialog->list_expander = PANEL_GTK_BUILDER_GET (gui, "list_expander");

	if (panel_profile_get_enable_program_list ()) {
		gtk_expander_set_expanded (GTK_EXPANDER (dialog->list_expander),
					   panel_profile_get_show_program_list ());

		if ( ! panel_profile_is_writable_show_program_list ())
			gtk_widget_set_sensitive (dialog->list_expander, FALSE);

	        g_signal_connect (dialog->list_expander, "notify::expanded",
				  G_CALLBACK (list_expander_toggled),
				  dialog);

		g_signal_connect (dialog->settings,
				  "changed::" PANEL_RUN_SHOW_PROGRAM_LIST_KEY,
				  G_CALLBACK (panel_run_dialog_content_notify),
				  dialog);
	}
}

static void
file_button_browse_response (GObject      *source_object,
			     GAsyncResult *result,
			     gpointer      user_data)
{
	PanelRunDialog *dialog = user_data;
	GFile          *gfile;

	gfile = gtk_file_dialog_open_finish (GTK_FILE_DIALOG (source_object),
					     result, NULL);
	if (gfile) {
		char *file = g_file_get_path (gfile);
		panel_run_dialog_append_file (dialog, file);
		g_free (file);
		g_object_unref (gfile);
	}

	gtk_widget_grab_focus (dialog->entry);
}

static void
file_button_clicked (GtkButton      *button,
		     PanelRunDialog *dialog)
{
	GtkFileDialog *file_dialog;

	file_dialog = gtk_file_dialog_new ();
	gtk_file_dialog_set_title (file_dialog,
				   _("Choose a file to append to the command..."));
	gtk_file_dialog_set_accept_label (file_dialog, _("Open"));

	gtk_file_dialog_open (file_dialog,
			      GTK_WINDOW (dialog->run_dialog),
			      NULL,
			      file_button_browse_response,
			      dialog);

	g_object_unref (file_dialog);
}

static void
panel_run_dialog_setup_file_button (PanelRunDialog *dialog,
				    GtkBuilder     *gui)
{
	dialog->file_button = PANEL_GTK_BUILDER_GET (gui, "file_button");

        g_signal_connect (dialog->file_button, "clicked",
			  G_CALLBACK (file_button_clicked),
			  dialog);
}

static GList *
fill_files_from (const char *dirname,
		 const char *dirprefix,
		 char        prefix,
		 GList      *existing_items)
{
	GList         *list;
	DIR           *dir;
	struct dirent *dent;

	list = NULL;
	dir = opendir (dirname);

	if (!dir)
		return list;

	while ((dent = readdir (dir))) {
		char       *file;
		char       *item;
		const char *suffix;

		if (dent->d_name [0] != prefix)
			continue;

		file = g_build_filename (dirname, dent->d_name, NULL);

		suffix = NULL;
		if (
#ifdef HAVE_STRUCT_DIRENT_D_TYPE
		/* don't use g_file_test at first so we don't stat() */
		    dent->d_type == DT_DIR ||
		    (dent->d_type == DT_LNK &&
		     g_file_test (file, G_FILE_TEST_IS_DIR))
#else
		    g_file_test (file, G_FILE_TEST_IS_DIR)
#endif
		   )
			suffix = "/";

		g_free (file);

		item = g_build_filename (dirprefix, dent->d_name, suffix, NULL);

		list = g_list_prepend (list, item);
	}

	closedir (dir);

	return list;
}

static GList *
fill_possible_executables (void)
{
	GList         *list;
	const char    *path;
	char         **pathv;
	int            i;

	list = NULL;
	path = g_getenv ("PATH");

	if (!path || !path [0])
		return list;

	pathv = g_strsplit (path, ":", 0);

	for (i = 0; pathv [i]; i++) {
		const char *file;
		GDir       *dir;

		dir = g_dir_open (pathv [i], 0, NULL);

		if (!dir)
			continue;

		while ((file = g_dir_read_name (dir))) {
			list = g_list_prepend (list, g_build_filename (pathv [i], file, NULL));
		}

		g_dir_close (dir);
	}

	g_strfreev (pathv);

	return list;
}

static GList *
fill_executables (GList *possible_executables,
		  GList *existing_items,
		  char   prefix)
{
	GList *list;
	GList *l;

	list = NULL;

	for (l = possible_executables; l; l = l->next) {
		const char *filename;
		char       *basename;

		filename = l->data;
		basename = g_path_get_basename (filename);

		if (basename [0] == prefix &&
		    g_file_test (filename, G_FILE_TEST_IS_REGULAR) &&
		    g_file_test (filename, G_FILE_TEST_IS_EXECUTABLE)) {

			if (g_list_find_custom (existing_items, basename,
						(GCompareFunc) strcmp)) {
				g_free (basename);
				return NULL;
			}

			list = g_list_prepend (list, basename);
		 } else {
			g_free (basename);
		 }
	}

	return list;
}


static void
panel_run_dialog_update_completion (PanelRunDialog *dialog,
				    const char     *text)
{
	GList *list;
	GList *executables;
	char   prefix;
	char  *buf;
	char  *dirname;
	char  *dirprefix;
	char  *key;

	g_assert (text != NULL && *text != '\0' && !g_ascii_isspace (*text));

	list = NULL;
	executables = NULL;

	buf = g_path_get_basename (text);
	prefix = buf[0];
	g_free (buf);
	if (prefix == '/' || prefix == '.')
		return;

	if (text [0] == '/') {
		/* complete against absolute path */
		dirname = g_path_get_dirname (text);
		dirprefix = g_strdup (dirname);
	} else {
		/* complete against relative path and executable name */
		if (!strchr (text, '/')) {
			executables = fill_executables (dialog->possible_executables,
							dialog->completion_items,
							text [0]);
			dirprefix = g_strdup ("");
		} else {
			dirprefix = g_path_get_dirname (text);
		}

		dirname = g_build_filename (g_get_home_dir (), dirprefix, NULL);
	}

	key = g_strdup_printf ("%s%c%c", dirprefix, G_DIR_SEPARATOR, prefix);

	if (!g_hash_table_lookup (dialog->dir_hash, key)) {
		g_hash_table_insert (dialog->dir_hash, key, dialog);

		list = fill_files_from (dirname, dirprefix, prefix,
					dialog->completion_items);
	} else {
		g_free (key);
	}

	list = g_list_concat (list, executables);

	g_free (dirname);
	g_free (dirprefix);

	if (list == NULL)
		return;

	dialog->completion_items = g_list_concat (dialog->completion_items,
						  list);
}

static void
panel_run_dialog_inline_complete (PanelRunDialog *dialog)
{
	const char *text;
	const char *match = NULL;
	GList      *l;
	gsize       text_len;

	text = gtk_editable_get_text (GTK_EDITABLE (dialog->entry));
	text_len = strlen (text);

	for (l = dialog->completion_items; l; l = l->next) {
		const char *item = l->data;

		if (g_str_has_prefix (item, text) && item[text_len] != '\0') {
			match = item;
			break;
		}
	}

	if (match != NULL) {
		gtk_editable_set_text (GTK_EDITABLE (dialog->entry), match);
		gtk_editable_select_region (GTK_EDITABLE (dialog->entry),
					    text_len, -1);
		dialog->completion_started = TRUE;
	} else {
		dialog->completion_started = FALSE;
	}
}

static gboolean
entry_event (GtkEditable    *entry,
	     guint            keyval,
	     const char      *key_string,
	     PanelRunDialog  *dialog)
{
	char             *prefix;
	char             *nospace_prefix;
	char             *temp;
	int               pos, tmp;

	/* if user typed something we're not using the list anymore
	   (but only if it is enabled anyway)
	*/
	dialog->use_program_list = FALSE;
	if (panel_profile_get_enable_program_list () &&
	    dialog->program_filter_model != NULL) {
		GtkSelectionModel *model;

		model = gtk_list_view_get_model (GTK_LIST_VIEW (dialog->program_list));
		if (model)
			gtk_selection_model_unselect_all (model);
	}

	if (!panel_profile_get_enable_autocompletion ())
		return FALSE;

	/* tab completion */
	if (keyval == GDK_KEY_Tab) {
		gtk_editable_get_selection_bounds (entry, &pos, &tmp);

		if (dialog->completion_started &&
		    pos != tmp &&
		    pos != 1 &&
		    ((size_t) tmp) == strlen (gtk_editable_get_text (GTK_EDITABLE (entry)))) {
	    		gtk_editable_select_region (entry, 0, 0);
			gtk_editable_set_position (entry, -1);

			return TRUE;
		}
	} else if (key_string && key_string[0]) {

		gtk_editable_get_selection_bounds (entry, &pos, &tmp);

		if (dialog->completion_started &&
		    pos != tmp &&
		    pos != 0 &&
		    ((size_t) tmp) == strlen (gtk_editable_get_text (GTK_EDITABLE (entry)))) {
			temp = gtk_editable_get_chars (entry, 0, pos);
			prefix = g_strconcat (temp, key_string, NULL);
			g_free (temp);
		} else if (pos == tmp &&
			   ((size_t) tmp) == strlen (gtk_editable_get_text (GTK_EDITABLE (entry)))) {
			prefix = g_strconcat (gtk_editable_get_text (GTK_EDITABLE (entry)),
					      key_string, NULL);
		} else {
			return FALSE;
		}

		nospace_prefix = prefix;
		while (*nospace_prefix != '\0' &&
		       g_ascii_isspace (*nospace_prefix))
			nospace_prefix++;
		if (*nospace_prefix == '\0')
			return FALSE;

		panel_run_dialog_update_completion (dialog, nospace_prefix);
		panel_run_dialog_inline_complete (dialog);

		g_free (prefix);
	}

	return FALSE;
}

static void
run_dialog_drag_begin (GtkDragSource   *source,
		       GdkDrag        *drag,
		       PanelRunDialog *dialog);

static void
combobox_changed (GtkEditable   *editable,
		  PanelRunDialog *dialog)
{
	char *text = g_strdup (panel_run_dialog_get_combo_text (dialog));
	char *start = text;

	while (*start != '\0' && g_ascii_isspace (*start))
		start++;

	/* update item name to use for dnd */
	if (!dialog->use_program_list) {
		if (dialog->desktop_path) {
			g_free (dialog->desktop_path);
			dialog->desktop_path = NULL;
		}
		if (dialog->item_name) {
			g_free (dialog->item_name);
			dialog->item_name = NULL;
		}
	}

	/* desensitize run button if no text entered */
	if (!start [0]) {
		g_free (text);

		gtk_widget_set_sensitive (dialog->run_button, FALSE);
		if (dialog->run_drag_source) {
			gtk_widget_remove_controller (dialog->run_dialog,
						    GTK_EVENT_CONTROLLER (dialog->run_drag_source));
			dialog->run_drag_source = NULL;
		}

		if (panel_profile_get_enable_program_list ())
			gtk_label_set_text (GTK_LABEL (dialog->program_label),
					    _("Select an application to view its description."));

		panel_run_dialog_set_default_icon (dialog, FALSE);

		if (dialog->find_command_idle_id) {
			g_source_remove (dialog->find_command_idle_id);
			dialog->find_command_idle_id = 0;
		}

		if (panel_profile_get_enable_program_list () &&
		    dialog->program_list_store != NULL) {
			guint  n_items, i;
			gint   accel_idx = 0;

			g_hash_table_remove_all (accelerator_keys_to_program_map);
			n_items = g_list_model_get_n_items (G_LIST_MODEL (dialog->program_list_store));
			for (i = 0; i < n_items; i++) {
				g_autoptr (GObject) obj =
					g_list_model_get_item (G_LIST_MODEL (dialog->program_list_store), i);
				PanelRunProgram *program = PANEL_RUN_PROGRAM (obj);

				program->visible = TRUE;
				if (accel_idx < G_N_ELEMENTS (accelerator_key_mapping)) {
					program->accel_mods = (gint) accelerator_key_mapping[accel_idx].modifier;
					program->accel_key  = accelerator_key_mapping[accel_idx].key_id;
					g_hash_table_insert (accelerator_keys_to_program_map,
							     GUINT_TO_POINTER (program->accel_key),
							     program);
					accel_idx++;
				} else {
					program->accel_mods = (gint) GDK_ALT_MASK;
					program->accel_key  = 0;
				}
			}

			gtk_filter_changed (GTK_FILTER (dialog->program_custom_filter),
					    GTK_FILTER_CHANGE_DIFFERENT);
			gtk_list_view_scroll_to (GTK_LIST_VIEW (dialog->program_list), 0,
						 GTK_LIST_SCROLL_NONE, NULL);
		}

		return;
	}

	gtk_widget_set_sensitive (dialog->run_button, TRUE);
	if (!dialog->run_drag_source) {
		dialog->run_drag_source = gtk_drag_source_new ();
		gtk_drag_source_set_actions (dialog->run_drag_source, GDK_ACTION_COPY);
		g_signal_connect (dialog->run_drag_source, "drag-begin",
				  G_CALLBACK (run_dialog_drag_begin), dialog);
		gtk_widget_add_controller (dialog->run_dialog,
					   GTK_EVENT_CONTROLLER (dialog->run_drag_source));
	}

	if (panel_profile_get_enable_program_list () &&
	    !dialog->use_program_list) {
		char *msg = g_strdup_printf (_("Will run command: '%s'"),
		                             start);
		gtk_label_set_text (GTK_LABEL (dialog->program_label), msg);
		g_free (msg);
	}

	/* look up icon for the command */
	if (panel_profile_get_enable_program_list () &&
	    !dialog->use_program_list &&
	    !dialog->find_command_idle_id)
		dialog->find_command_idle_id =
			g_idle_add_full (G_PRIORITY_LOW,
					 (GSourceFunc) panel_run_dialog_find_command_idle,
					 dialog, NULL);

	g_free (text);
}

static void
run_dialog_drag_begin (GtkDragSource   *source,
		       GdkDrag        *drag,
		       PanelRunDialog *dialog);

static gboolean
entry_key_pressed (GtkEventControllerKey *controller,
		   guint                 keyval,
		   guint                 keycode,
		   GdkModifierType       state,
		   PanelRunDialog       *dialog)
{
	GtkWidget *entry = dialog->entry;
	const char *ustr = NULL;

	/* build unicode string for the key */
	{
		gunichar ch = gdk_keyval_to_unicode (keyval);
		if (ch != 0) {
			char buf[8];
			int n = g_unichar_to_utf8 (ch, buf);
			buf[n] = 0;
			ustr = g_strdup (buf);
		}
	}
	{
		gboolean ret = entry_event (GTK_EDITABLE (entry), keyval, ustr, dialog);
		g_free ((char *) ustr);
		return ret;
	}
}

typedef struct {
	GdkDrop         *drop;
	PanelRunDialog  *dialog;
} EntryDropRead;

static void
entry_drop_read_done (GObject      *source,
		      GAsyncResult *result,
		      gpointer      user_data)
{
	EntryDropRead *read = user_data;
	const GValue  *value;
	GSList        *files, *l;

	value = gdk_drop_read_value_finish (read->drop, result, NULL);
	if (value && G_VALUE_HOLDS (value, GDK_TYPE_FILE_LIST)) {
		GdkFileList *file_list = g_value_get_object (value);
		files = gdk_file_list_get_files (file_list);
		for (l = files; l; l = l->next) {
			GFile *file = l->data;
			char  *path = g_file_get_path (file);
			if (path) {
				panel_run_dialog_append_file_utf8 (read->dialog, path);
				g_free (path);
			}
		}
		g_slist_free (files);
		gdk_drop_finish (read->drop, TRUE);
	} else {
		gdk_drop_finish (read->drop, FALSE);
	}
	g_object_unref (read->drop);
	g_free (read);
}

static gboolean
entry_drop_target (GtkDropTarget  *drop_target,
		   GdkDrop       *drop,
		   gdouble        x,
		   gdouble        y,
		   PanelRunDialog *dialog)
{
	EntryDropRead *read = g_new0 (EntryDropRead, 1);

	read->drop = g_object_ref (drop);
	read->dialog = dialog;
	gdk_drop_read_value_async (drop, GDK_TYPE_FILE_LIST, G_PRIORITY_DEFAULT,
				   NULL, entry_drop_read_done, read);
	return TRUE;
}

static void
history_item_activated (GtkGestureClick *gesture,
			int              n_press,
			double           x,
			double           y,
			PanelRunDialog  *dialog)
{
	GtkWidget        *row   = gtk_event_controller_get_widget (GTK_EVENT_CONTROLLER (gesture));
	GtkStringObject  *item;
	const char       *command;

	if (n_press != 1)
		return;

	item = g_object_get_data (G_OBJECT (row), "history-item");
	if (item == NULL)
		return;

	command = gtk_string_object_get_string (item);
	gtk_editable_set_text (GTK_EDITABLE (dialog->entry), command);
	gtk_editable_set_position (GTK_EDITABLE (dialog->entry), -1);

	gtk_popover_popdown (GTK_POPOVER (dialog->history_popover));
	gtk_widget_grab_focus (dialog->entry);
}

static void
history_list_item_setup (GtkSignalListItemFactory *factory,
			 GtkListItem               *list_item,
			 gpointer                   user_data)
{
	GtkWidget *label = gtk_label_new (NULL);
	GtkGesture *gesture;

	gtk_label_set_xalign (GTK_LABEL (label), 0.0);
	gtk_label_set_ellipsize (GTK_LABEL (label), PANGO_ELLIPSIZE_END);

	gesture = gtk_gesture_click_new ();
	gtk_gesture_single_set_button (GTK_GESTURE_SINGLE (gesture), 0);
	gtk_widget_add_controller (label, GTK_EVENT_CONTROLLER (gesture));
	g_signal_connect (gesture, "pressed",
			  G_CALLBACK (history_item_activated), user_data);

	gtk_list_item_set_child (list_item, label);
}

static void
history_list_item_bind (GtkSignalListItemFactory *factory,
			GtkListItem               *list_item,
			gpointer                   user_data)
{
	GtkStringObject *item = gtk_list_item_get_item (list_item);
	GtkWidget       *label = gtk_list_item_get_child (list_item);

	g_object_set_data (G_OBJECT (label), "history-item", item);
	gtk_label_set_text (GTK_LABEL (label), gtk_string_object_get_string (item));
}

static void
history_list_item_unbind (GtkSignalListItemFactory *factory,
			  GtkListItem               *list_item,
			  gpointer                   user_data)
{
	GtkWidget *label = gtk_list_item_get_child (list_item);

	g_object_set_data (G_OBJECT (label), "history-item", NULL);
	gtk_label_set_text (GTK_LABEL (label), "");
}

static void
history_button_toggled (GtkToggleButton *button,
			PanelRunDialog  *dialog)
{
	if (gtk_toggle_button_get_active (button))
		gtk_popover_popup (GTK_POPOVER (dialog->history_popover));
}

static void
history_popover_closed (GtkPopover     *popover,
			PanelRunDialog *dialog)
{
	gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (dialog->history_button), FALSE);
}

static void
panel_run_dialog_setup_history (PanelRunDialog *dialog,
				GtkBuilder     *gui)
{
	GtkListItemFactory *factory;
	GtkSingleSelection *selection;

	dialog->history_button  = PANEL_GTK_BUILDER_GET (gui, "history_button");
	dialog->history_popover = PANEL_GTK_BUILDER_GET (gui, "history_popover");
	dialog->history_list    = PANEL_GTK_BUILDER_GET (gui, "history_list");
	dialog->history_store   = _panel_run_get_recent_programs_list (dialog);

	factory = gtk_signal_list_item_factory_new ();
	g_signal_connect (factory, "setup",
			  G_CALLBACK (history_list_item_setup), dialog);
	g_signal_connect (factory, "bind",
			  G_CALLBACK (history_list_item_bind), dialog);
	g_signal_connect (factory, "unbind",
			  G_CALLBACK (history_list_item_unbind), dialog);
	gtk_list_view_set_factory (GTK_LIST_VIEW (dialog->history_list),
				   GTK_LIST_ITEM_FACTORY (factory));
	g_object_unref (factory);

	selection = gtk_single_selection_new (G_LIST_MODEL (dialog->history_store));
	gtk_list_view_set_model (GTK_LIST_VIEW (dialog->history_list),
				 GTK_SELECTION_MODEL (selection));
	g_object_unref (selection);

	g_signal_connect (dialog->history_button, "toggled",
			  G_CALLBACK (history_button_toggled), dialog);
	g_signal_connect (dialog->history_popover, "closed",
			  G_CALLBACK (history_popover_closed), dialog);
}

static void
panel_run_dialog_setup_entry (PanelRunDialog *dialog,
			      GtkBuilder     *gui)
{
	int                    width_request;

	dialog->entry = PANEL_GTK_BUILDER_GET (gui, "comboboxentry");
	dialog->possible_executables = fill_possible_executables ();
	dialog->dir_hash = g_hash_table_new_full (g_str_hash, g_str_equal, g_free, NULL);

	gtk_entry_set_activates_default (GTK_ENTRY (dialog->entry), TRUE);

        /* 1/4 the width of the first monitor should be a good value */
	width_request = panel_multimonitor_width (0) / 4;
	gtk_widget_set_size_request (dialog->entry, width_request, -1);

	panel_run_dialog_setup_history (dialog, gui);

	{
		GtkEventController *key = gtk_event_controller_key_new ();
		g_signal_connect (key, "key-pressed",
				  G_CALLBACK (entry_key_pressed), dialog);
		gtk_widget_add_controller (dialog->entry, key);
	}

        dialog->changed_id = g_signal_connect (dialog->entry, "changed",
					       G_CALLBACK (combobox_changed),
					       dialog);

	{
		GtkDropTarget *target;
		target = gtk_drop_target_new (GDK_TYPE_FILE_LIST, GDK_ACTION_COPY);
		g_signal_connect (target, "drop",
				  G_CALLBACK (entry_drop_target), dialog);
		gtk_widget_add_controller (dialog->entry,
					   GTK_EVENT_CONTROLLER (target));
	}
}

static char *
panel_run_dialog_create_desktop_file (PanelRunDialog *dialog)
{
	GKeyFile *key_file;
	gboolean  exec = FALSE;
	char     *text;
	char     *name;
	char     *disk;
	char     *scheme;
	char     *save_uri;

	text = g_strdup (panel_run_dialog_get_combo_text (dialog));

	if (!text || !text [0]) {
		g_free (text);
		return NULL;
	}

	key_file = panel_key_file_new_desktop ();
	disk = g_locale_from_utf8 (text, -1, NULL, NULL, NULL);

	scheme = g_uri_parse_scheme (disk);
	/* if it's an absolute path or not a URI, it's possibly an executable */
	if (g_path_is_absolute (disk) || !scheme)
		exec = command_is_executable (disk, NULL, NULL);
	g_free (scheme);

	if (exec) {
		panel_key_file_set_string (key_file, "Type", "Application");
		panel_key_file_set_string (key_file, "Exec", text);
		name = g_strdup (text);
	} else {
		GFile *file;
		char  *uri;

		file = panel_util_get_file_optional_homedir (disk);
		uri = g_file_get_uri (file);
		g_object_unref (file);

		panel_key_file_set_string (key_file, "Type", "Link");
		panel_key_file_set_string (key_file, "URL", uri);
		name = uri;
	}

	g_free (disk);

	panel_key_file_set_locale_string (key_file, "Name",
					  (dialog->item_name) ?
					  dialog->item_name : text);

	panel_key_file_set_boolean (key_file, "Terminal",
				    gtk_toggle_button_get_active (GTK_TOGGLE_BUTTON (dialog->terminal_checkbox)));

	if (dialog->icon) {
		gchar *icon_path = g_icon_to_string (dialog->icon);
		panel_key_file_set_locale_string (key_file, "Icon", icon_path);
		g_free (icon_path);
	}
	else
		panel_key_file_set_locale_string (key_file, "Icon",
						  PANEL_ICON_LAUNCHER);

	save_uri = panel_make_unique_desktop_uri (g_get_tmp_dir (), name);
	disk = g_filename_from_uri (save_uri, NULL, NULL);

	if (!disk || !panel_key_file_to_file (key_file, disk, NULL))
		g_clear_pointer (&save_uri, g_free);

	g_key_file_free (key_file);
	g_free (disk);
	g_free (name);
	g_free (text);

	return save_uri;
}

static void
run_dialog_drag_begin (GtkDragSource *source,
		       GdkDrag      *drag,
		       PanelRunDialog *dialog)
{
	char *uri;
	GBytes *bytes;
	GdkContentProvider *provider;

	if (dialog->use_program_list && dialog->desktop_path)
		uri = g_filename_to_uri (dialog->desktop_path, NULL, NULL);
	else
		uri = panel_run_dialog_create_desktop_file (dialog);

	if (!uri)
		return;

	bytes = g_bytes_new_take (uri, strlen (uri) + 1);
	provider = gdk_content_provider_new_for_bytes ("text/uri-list", bytes);
	g_bytes_unref (bytes);
	gtk_drag_source_set_content (source, provider);
	g_object_unref (provider);
}

static void
panel_run_dialog_setup_pixmap (PanelRunDialog *dialog,
			       GtkBuilder     *gui)
{
	dialog->pixmap = PANEL_GTK_BUILDER_GET (gui, "icon_pixmap");

	/* drag source is created lazily in combobox_changed */
}

/* this runs after entry_event() */
static gboolean
key_press_event (GtkEventControllerKey *controller,
		 guint                 keyval,
		 guint                 keycode,
		 GdkModifierType       state,
		 PanelRunDialog       *dialog)
{

	/* If the program list is enabled and open and the user presses the F6 key
	 * the focus should jump between GtkComboBoxText and the program list  */
	if (panel_profile_get_enable_program_list () && panel_profile_get_show_program_list () && keyval == GDK_KEY_F6) {

		/* jump to the program list from anywhere */
		if (!gtk_widget_has_focus (dialog->program_list)) {
			gtk_widget_grab_focus (dialog->program_list);
		/* on the program list, jump to the entry box */
		} else {
			gtk_widget_grab_focus (dialog->entry);
		}

		return TRUE;
	}

	return FALSE;
}

static void
run_dialog_accel_key_pressed (GtkEventControllerKey *controller,
			      guint                 keyval,
			      guint                 keycode,
			      GdkModifierType       modifier,
			      PanelRunDialog       *dialog)
{
	gpointer program_ptr;
	gboolean found;
	guint     pos, n_items, i;

	found = g_hash_table_lookup_extended (accelerator_keys_to_program_map,
					      GUINT_TO_POINTER (keyval),
					      NULL, &program_ptr);
	if (!found || dialog->program_filter_model == NULL)
		return;

	/* find the position of the program in the filtered model */
	n_items = g_list_model_get_n_items (G_LIST_MODEL (dialog->program_filter_model));
	pos = GTK_INVALID_LIST_POSITION;
	for (i = 0; i < n_items; i++) {
		g_autoptr (GObject) obj = g_list_model_get_item (G_LIST_MODEL (dialog->program_filter_model), i);
		if (obj == program_ptr) {
			pos = i;
			break;
		}
	}

	if (pos != GTK_INVALID_LIST_POSITION) {
		GtkSelectionModel *model = gtk_list_view_get_model (GTK_LIST_VIEW (dialog->program_list));

		gtk_single_selection_set_selected (GTK_SINGLE_SELECTION (model), pos);
		gtk_list_view_scroll_to (GTK_LIST_VIEW (dialog->program_list), pos,
					 GTK_LIST_SCROLL_FOCUS, NULL);
	}
	gtk_widget_grab_focus (dialog->program_list);
}

static void
panel_run_dialog_button_clicked (GtkButton      *button,
				 PanelRunDialog *dialog)
{
	int response = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (button),
							   "response-id"));

	panel_run_dialog_response (dialog, response, dialog->run_dialog);
}

static PanelRunDialog *
panel_run_dialog_new (GdkDisplay *display,
		      GtkBuilder *gui,
		      guint32    activate_time)
{
	PanelRunDialog *dialog;

	dialog = g_new0 (PanelRunDialog, 1);

	dialog->run_dialog = PANEL_GTK_BUILDER_GET (gui, "panel_run_dialog");

	g_signal_connect_swapped (dialog->run_dialog, "destroy",
				  G_CALLBACK (panel_run_dialog_destroy), dialog);

	{
		GtkWidget *buttons[] = {
			PANEL_GTK_BUILDER_GET (gui, "help_button"),
			PANEL_GTK_BUILDER_GET (gui, "cancel_button"),
			NULL
		};
		int i;

		for (i = 0; buttons[i]; i++) {
			g_object_set_data (G_OBJECT (buttons[i]), "response-id",
					   GINT_TO_POINTER (i == 0 ? GTK_RESPONSE_HELP
							    : GTK_RESPONSE_CANCEL));
			g_signal_connect (buttons[i], "clicked",
					  G_CALLBACK (panel_run_dialog_button_clicked), dialog);
		}

		g_object_set_data (G_OBJECT (dialog->run_button), "response-id",
				   GINT_TO_POINTER (GTK_RESPONSE_OK));
		g_signal_connect (dialog->run_button, "clicked",
				  G_CALLBACK (panel_run_dialog_button_clicked), dialog);
	}

	{
		GtkEventController *accel_key = gtk_event_controller_key_new ();
		g_signal_connect (accel_key, "key-pressed",
				  G_CALLBACK (run_dialog_accel_key_pressed), dialog);
		gtk_widget_add_controller (dialog->run_dialog, accel_key);
	}

	dialog->run_button = PANEL_GTK_BUILDER_GET (gui, "run_button");
	dialog->terminal_checkbox = PANEL_GTK_BUILDER_GET (gui, "terminal_checkbox");

	dialog->settings = g_settings_new (PANEL_RUN_SCHEMA);

	panel_run_dialog_setup_pixmap        (dialog, gui);
	panel_run_dialog_setup_entry         (dialog, gui);
	panel_run_dialog_setup_file_button   (dialog, gui);
	panel_run_dialog_setup_program_list  (dialog, gui);
	panel_run_dialog_setup_list_expander (dialog, gui);

    /* key press event signal for the whole dialog */
	{
		GtkEventController *key = gtk_event_controller_key_new ();
		g_signal_connect (key, "key-pressed",
				  G_CALLBACK (key_press_event), dialog);
		gtk_widget_add_controller (dialog->run_dialog, key);
	}

	panel_run_dialog_set_default_icon    (dialog, FALSE);

	panel_run_dialog_update_content (dialog, panel_profile_get_show_program_list ());

	gtk_widget_set_sensitive (dialog->run_button, FALSE);

	gtk_window_set_default_widget (GTK_WINDOW (dialog->run_dialog),
				       dialog->run_button);



	gtk_widget_grab_focus (dialog->entry);
	gtk_widget_realize (dialog->run_dialog);
#ifdef HAVE_X11
	if (is_using_x11 () && gtk_widget_get_native (dialog->run_dialog)) {
		GdkSurface *surface = gtk_native_get_surface
			(gtk_widget_get_native (dialog->run_dialog));
		if (GDK_IS_X11_SURFACE (surface))
			panel_x11_surface_set_user_time (GDK_X11_SURFACE (surface),
						       activate_time);
	}
#endif
	gtk_widget_set_visible (dialog->run_dialog, TRUE);

	return dialog;
}


static void
panel_run_dialog_static_dialog_destroyed (PanelRunDialog *dialog)
{
	/* just reset the static dialog to NULL for next time */
	static_dialog = NULL;
}

void
panel_run_dialog_present (GdkDisplay *display,
			  guint32    activate_time)
{
	GtkBuilder *gui;
	accelerator_keys_to_program_map = g_hash_table_new_full (g_direct_hash, g_direct_equal, NULL, NULL);

	if (panel_lockdown_get_disable_command_line ()) {
		g_hash_table_destroy (accelerator_keys_to_program_map);
		accelerator_keys_to_program_map = NULL;
		return;
	}

	if (static_dialog) {

		gtk_window_present (GTK_WINDOW (static_dialog->run_dialog));
		gtk_widget_grab_focus (static_dialog->entry);
		return;
	}

	gui = gtk_builder_new ();
	gtk_builder_set_translation_domain (gui, GETTEXT_PACKAGE);
	gtk_builder_add_from_resource (gui,
	                               PANEL_RESOURCE_PATH "panel-run-dialog.ui",
	                               NULL);

	static_dialog = panel_run_dialog_new (display, gui, activate_time);

	g_signal_connect_swapped (static_dialog->run_dialog, "destroy",
				  G_CALLBACK (panel_run_dialog_static_dialog_destroyed),
				  static_dialog);

	gtk_window_present (GTK_WINDOW (static_dialog->run_dialog));

	g_object_unref (gui);
}

static GMainLoop *run_dialog_main_loop;

static gboolean
run_dialog_close_request (GtkWindow *window, gpointer user_data)
{
	if (run_dialog_main_loop)
		g_main_loop_quit (run_dialog_main_loop);
	return FALSE;
}

void
panel_run_dialog_quit_on_destroy (GMainLoop *loop)
{
	run_dialog_main_loop = loop;
	g_signal_connect (static_dialog->run_dialog, "close-request",
			  G_CALLBACK (run_dialog_close_request), NULL);
}
