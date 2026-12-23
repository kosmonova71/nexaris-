/*
 * Copyright © 2001, 2002 Havoc Pennington, Red Hat Inc.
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



#include "terminal-accels.h"
#include "terminal-app.h"
#include "terminal-debug.h"
#include "terminal-intl.h"
#include "terminal-profile.h"
#include "terminal-util.h"

/* NOTES
 *
 * GTK4 removed the GtkAccelMap/GtkAccelGroup machinery this file used
 * to drive.  Keybindings are now stored in GSettings only; each
 * TerminalWindow turns them into GtkShortcuts on its own
 * GtkShortcutController by calling terminal_accels_lookup() and
 * terminal_accels_get_tab_switch_accel(), and re-syncs whenever the
 * keybindings GSettings object emits "changed".
 */

#define KEY_CLOSE_TAB            "close-tab"
#define KEY_CLOSE_WINDOW         "close-window"
#define KEY_COPY                 "copy"
#define KEY_DETACH_TAB           "detach-tab"
#define KEY_FULL_SCREEN          "full-screen"
#define KEY_HELP                 "help"
#define KEY_MOVE_TAB_LEFT        "move-tab-left"
#define KEY_MOVE_TAB_RIGHT       "move-tab-right"
#define KEY_NEW_PROFILE          "new-profile"
#define KEY_NEW_TAB              "new-tab"
#define KEY_NEW_WINDOW           "new-window"
#define KEY_NEXT_PROFILE         "next-profile"
#define KEY_NEXT_TAB             "next-tab"
#define KEY_PASTE                "paste"
#define KEY_PREV_PROFILE         "prev-profile"
#define KEY_PREV_TAB             "prev-tab"
#define KEY_RESET_AND_CLEAR      "reset-and-clear"
#define KEY_RESET                "reset"
#define KEY_SEARCH_FIND          "search-find"
#define KEY_SEARCH_FIND_NEXT     "search-find-next"
#define KEY_SEARCH_FIND_PREVIOUS "search-find-previous"
#define KEY_SELECT_ALL           "select-all"
#define KEY_SAVE_CONTENTS        "save-contents"
#define KEY_SET_TERMINAL_TITLE   "set-terminal-title"
#define KEY_TOGGLE_MENUBAR       "toggle-menubar"
#define KEY_ZOOM_IN              "zoom-in"
#define KEY_ZOOM_NORMAL          "zoom-normal"
#define KEY_ZOOM_OUT             "zoom-out"
#define KEY_SWITCH_TAB_PREFIX    "switch-to-tab-"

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

#define NO_TAB_INDEX G_MAXUINT

typedef struct
{
	const char *user_visible_name;
	const char *gsettings_key;
	/* "win." action name, or NULL for parameterized goto-tab entries */
	const char *action_name;
	/* zero-based tab index for goto-tab entries, NO_TAB_INDEX otherwise */
	guint       tab_index;
	/* whether the GSettings key is writable */
	gboolean    writable;
	/* last values received from GSettings */
	guint keyval;
	GdkModifierType mask;
	/* normalized accelerator string ("<Ctrl><Shift>t") or NULL when disabled */
	char *accel_string;
} KeyEntry;

typedef struct
{
	KeyEntry *key_entry;
	guint n_elements;
	const char *user_visible_name;
} KeyEntryList;

static KeyEntry file_entries[] =
{
	{
		N_("New Tab"),
		KEY_NEW_TAB, "FileNewTab", NO_TAB_INDEX
	},
	{
		N_("New Window"),
		KEY_NEW_WINDOW, "FileNewWindow", NO_TAB_INDEX
	},
	{
		N_("New Profile"),
		KEY_NEW_PROFILE, "FileNewProfile", NO_TAB_INDEX
	},
#ifdef ENABLE_SAVE
	{
		N_("Save Contents"),
		KEY_SAVE_CONTENTS, "FileSaveContents", NO_TAB_INDEX
	},
#endif
	{
		N_("Close Tab"),
		KEY_CLOSE_TAB, "FileCloseTab", NO_TAB_INDEX
	},
	{
		N_("Close Window"),
		KEY_CLOSE_WINDOW, "FileCloseWindow", NO_TAB_INDEX
	},
};

static KeyEntry edit_entries[] =
{
	{
		N_("Copy"),
		KEY_COPY, "EditCopy", NO_TAB_INDEX
	},
	{
		N_("Paste"),
		KEY_PASTE, "EditPaste", NO_TAB_INDEX
	},
	{
		N_("Select All"),
		KEY_SELECT_ALL, "EditSelectAll", NO_TAB_INDEX
	}
};

static KeyEntry view_entries[] =
{
	{
		N_("Hide and Show menubar"),
		KEY_TOGGLE_MENUBAR, "ViewMenubar", NO_TAB_INDEX
	},
	{
		N_("Full Screen"),
		KEY_FULL_SCREEN, "ViewFullscreen", NO_TAB_INDEX
	},
	{
		N_("Zoom In"),
		KEY_ZOOM_IN, "ViewZoomIn", NO_TAB_INDEX
	},
	{
		N_("Zoom Out"),
		KEY_ZOOM_OUT, "ViewZoomOut", NO_TAB_INDEX
	},
	{
		N_("Normal Size"),
		KEY_ZOOM_NORMAL, "ViewZoom100", NO_TAB_INDEX
	}
};

static KeyEntry search_entries[] =
{
	{
		N_("Find"),
		KEY_SEARCH_FIND, "SearchFind", NO_TAB_INDEX
	},
	{
		N_("Find Next"),
		KEY_SEARCH_FIND_NEXT, "SearchFindNext", NO_TAB_INDEX
	},
	{
		N_("Find Previous"),
		KEY_SEARCH_FIND_PREVIOUS, "SearchFindPrevious", NO_TAB_INDEX
	}
};

static KeyEntry terminal_entries[] =
{
	{
		N_("Set Title"),
		KEY_SET_TERMINAL_TITLE, "TerminalSetTitle", NO_TAB_INDEX
	},
	{
		N_("Reset"),
		KEY_RESET, "TerminalReset", NO_TAB_INDEX
	},
	{
		N_("Reset and Clear"),
		KEY_RESET_AND_CLEAR, "TerminalResetClear", NO_TAB_INDEX
	},
	{
		N_("Switch to Previous Profile"),
		KEY_PREV_PROFILE, "ProfilePrevious", NO_TAB_INDEX
	},
	{
		N_("Switch to Next Profile"),
		KEY_NEXT_PROFILE, "ProfileNext", NO_TAB_INDEX
	},
};

#define SWITCH_TAB_ENTRY(n, idx) \
	{ \
		N_("Switch to Tab " n), \
		KEY_SWITCH_TAB_PREFIX n, NULL, idx \
	}

static KeyEntry tabs_entries[] =
{
	{
		N_("Switch to Previous Tab"),
		KEY_PREV_TAB, "TabsPrevious", NO_TAB_INDEX
	},
	{
		N_("Switch to Next Tab"),
		KEY_NEXT_TAB, "TabsNext", NO_TAB_INDEX
	},
	{
		N_("Move Tab to the Left"),
		KEY_MOVE_TAB_LEFT, "TabsMoveLeft", NO_TAB_INDEX
	},
	{
		N_("Move Tab to the Right"),
		KEY_MOVE_TAB_RIGHT, "TabsMoveRight", NO_TAB_INDEX
	},
	{
		N_("Detach Tab"),
		KEY_DETACH_TAB, "TabsDetach", NO_TAB_INDEX
	},
	SWITCH_TAB_ENTRY ("1", 0),
	SWITCH_TAB_ENTRY ("2", 1),
	SWITCH_TAB_ENTRY ("3", 2),
	SWITCH_TAB_ENTRY ("4", 3),
	SWITCH_TAB_ENTRY ("5", 4),
	SWITCH_TAB_ENTRY ("6", 5),
	SWITCH_TAB_ENTRY ("7", 6),
	SWITCH_TAB_ENTRY ("8", 7),
	SWITCH_TAB_ENTRY ("9", 8),
	SWITCH_TAB_ENTRY ("10", 9),
	SWITCH_TAB_ENTRY ("11", 10),
	SWITCH_TAB_ENTRY ("12", 11)
};

static KeyEntry help_entries[] =
{
	{ N_("Contents"), KEY_HELP, "HelpContents", NO_TAB_INDEX }
};

static KeyEntryList all_entries[] =
{
	{ file_entries, G_N_ELEMENTS (file_entries), N_("File") },
	{ edit_entries, G_N_ELEMENTS (edit_entries), N_("Edit") },
	{ view_entries, G_N_ELEMENTS (view_entries), N_("View") },
	{ search_entries, G_N_ELEMENTS (search_entries), N_("Search") },
	{ terminal_entries, G_N_ELEMENTS (terminal_entries), N_("Terminal") },
	{ tabs_entries, G_N_ELEMENTS (tabs_entries), N_("Tabs") },
	{ help_entries, G_N_ELEMENTS (help_entries), N_("Help") }
};

/* Item type stored in the keybinding editor's GListStore: one row per
 * section header (entry == NULL) or per keybinding. */

typedef struct
{
	GObject parent_instance;

	char *action;
	char *key_label;
	gboolean key_sensitive;
	gboolean key_visible;
	KeyEntry *entry;
	int section;
} AccelItem;

typedef struct
{
	GObjectClass parent_class;
} AccelItemClass;

GType accel_item_get_type (void);
#define ACCEL_TYPE_ITEM (accel_item_get_type ())
#define ACCEL_ITEM(o)   (G_TYPE_CHECK_INSTANCE_CAST ((o), ACCEL_TYPE_ITEM, AccelItem))

G_DEFINE_TYPE (AccelItem, accel_item, G_TYPE_OBJECT)

enum
{
	ACCEL_ITEM_PROP_0,
	ACCEL_ITEM_PROP_ACTION,
	ACCEL_ITEM_PROP_KEY_LABEL,
	ACCEL_ITEM_PROP_KEY_SENSITIVE,
	ACCEL_ITEM_PROP_KEY_VISIBLE,
	ACCEL_ITEM_PROP_LAST
};

static char *
binding_display_name (guint            keyval,
                      GdkModifierType  mask);

static void
accel_item_set_property (GObject      *object,
                         guint         prop_id,
                         const GValue *value,
                         GParamSpec   *pspec)
{
	AccelItem *item = ACCEL_ITEM (object);

	switch (prop_id)
	{
	case ACCEL_ITEM_PROP_ACTION:
		g_free (item->action);
		item->action = g_value_dup_string (value);
		break;
	case ACCEL_ITEM_PROP_KEY_LABEL:
		g_free (item->key_label);
		item->key_label = g_value_dup_string (value);
		break;
	case ACCEL_ITEM_PROP_KEY_SENSITIVE:
		item->key_sensitive = g_value_get_boolean (value);
		break;
	case ACCEL_ITEM_PROP_KEY_VISIBLE:
		item->key_visible = g_value_get_boolean (value);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
		break;
	}
}

static void
accel_item_get_property (GObject    *object,
                         guint       prop_id,
                         GValue     *value,
                         GParamSpec *pspec)
{
	AccelItem *item = ACCEL_ITEM (object);

	switch (prop_id)
	{
	case ACCEL_ITEM_PROP_ACTION:
		g_value_set_string (value, item->action);
		break;
	case ACCEL_ITEM_PROP_KEY_LABEL:
		g_value_set_string (value, item->key_label);
		break;
	case ACCEL_ITEM_PROP_KEY_SENSITIVE:
		g_value_set_boolean (value, item->key_sensitive);
		break;
	case ACCEL_ITEM_PROP_KEY_VISIBLE:
		g_value_set_boolean (value, item->key_visible);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
		break;
	}
}

static void
accel_item_finalize (GObject *object)
{
	AccelItem *item = ACCEL_ITEM (object);

	g_free (item->action);
	g_free (item->key_label);

	G_OBJECT_CLASS (accel_item_parent_class)->finalize (object);
}

static void
accel_item_class_init (AccelItemClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS (klass);

	object_class->set_property = accel_item_set_property;
	object_class->get_property = accel_item_get_property;
	object_class->finalize = accel_item_finalize;

	g_object_class_install_property (object_class,
	                                 ACCEL_ITEM_PROP_ACTION,
	                                 g_param_spec_string ("action", NULL, NULL,
	                                                      NULL,
	                                                      G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
	g_object_class_install_property (object_class,
	                                 ACCEL_ITEM_PROP_KEY_LABEL,
	                                 g_param_spec_string ("key-label", NULL, NULL,
	                                                      NULL,
	                                                      G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
	g_object_class_install_property (object_class,
	                                 ACCEL_ITEM_PROP_KEY_SENSITIVE,
	                                 g_param_spec_boolean ("key-sensitive", NULL, NULL,
	                                                       FALSE,
	                                                       G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
	g_object_class_install_property (object_class,
	                                 ACCEL_ITEM_PROP_KEY_VISIBLE,
	                                 g_param_spec_boolean ("key-visible", NULL, NULL,
	                                                       TRUE,
	                                                       G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
}

static void
accel_item_init (AccelItem *item)
{
}

static char *
accel_key_label (KeyEntry *entry,
                 gboolean *sensitive)
{
	if (entry == NULL)
	{
		*sensitive = FALSE;
		return g_strdup ("");
	}

	*sensitive = entry->writable;
	return binding_display_name (entry->keyval, entry->mask);
}

static AccelItem *
accel_item_new (int section, KeyEntry *entry, const char *action)
{
	AccelItem *item;

	item = g_object_new (ACCEL_TYPE_ITEM,
	                     "action", action,
	                     NULL);
	item->section = section;
	item->entry = entry;
	item->key_label = accel_key_label (entry, &item->key_sensitive);
	item->key_visible = entry != NULL;

	return item;
}

static void
accel_item_update (AccelItem *item)
{
	char *label;
	gboolean sensitive;

	label = accel_key_label (item->entry, &sensitive);
	if (g_strcmp0 (item->key_label, label) != 0)
	{
		g_free (item->key_label);
		item->key_label = label;
		g_object_notify (G_OBJECT (item), "key-label");
	}
	else
		g_free (label);

	if (item->key_sensitive != sensitive)
	{
		item->key_sensitive = sensitive;
		g_object_notify (G_OBJECT (item), "key-sensitive");
	}
}

static void keys_change_notify (GSettings *settings,
                                const gchar *key,
                                gpointer user_data);

static gboolean binding_from_string (const char      *str,
                                     guint           *accelerator_key,
                                     GdkModifierType *accelerator_mods);

static gboolean binding_from_value  (GVariant        *value,
                                     guint           *accelerator_key,
                                     GdkModifierType *accelerator_mods);

static void
update_model_item (GListStore *store,
                   KeyEntry   *key_entry)
{
	guint i, n;

	n = g_list_model_get_n_items (G_LIST_MODEL (store));
	for (i = 0; i < n; ++i)
	{
		AccelItem *item;

		item = g_list_model_get_item (G_LIST_MODEL (store), i);
		if (item != NULL)
		{
			if (ACCEL_ITEM (item)->entry == key_entry)
			{
				accel_item_update (ACCEL_ITEM (item));
				g_object_unref (item);
				return;
			}
			g_object_unref (item);
		}
	}
}

static GtkWidget *edit_keys_dialog = NULL;
static GListStore *edit_keys_store = NULL;
static GtkSingleSelection *edit_keys_selection = NULL;
static GHashTable *gsettings_key_to_entry;
static GHashTable *action_name_to_entry;
static GSettings *settings_keybindings;

/* KeyEntry being captured in the editor, or NULL */
static KeyEntry *capture_entry = NULL;

static char*
binding_display_name (guint            keyval,
                      GdkModifierType  mask)
{
	if (keyval != 0)
		return gtk_accelerator_get_label (keyval, mask);

	return g_strdup (_("Disabled"));
}

static void
key_entry_set_binding (KeyEntry         *key_entry,
                       guint             keyval,
                       GdkModifierType   mask,
                       const char       *accel_string)
{
	key_entry->keyval = keyval;
	key_entry->mask = mask;
	g_free (key_entry->accel_string);
	key_entry->accel_string = accel_string ? g_strdup (accel_string) : NULL;
}

void
terminal_accels_init (void)
{
	guint i, j;

	settings_keybindings = g_settings_new (CONF_KEYS_SCHEMA);

	g_signal_connect (settings_keybindings,
			  "changed",
			  G_CALLBACK(keys_change_notify),
			  NULL);

	gsettings_key_to_entry = g_hash_table_new (g_str_hash, g_str_equal);
	action_name_to_entry = g_hash_table_new (g_str_hash, g_str_equal);

	for (i = 0; i < G_N_ELEMENTS (all_entries); ++i)
	{
		for (j = 0; j < all_entries[i].n_elements; ++j)
		{
			KeyEntry *key_entry;

			key_entry = &(all_entries[i].key_entry[j]);

			g_hash_table_insert (gsettings_key_to_entry,
			                     (gpointer) key_entry->gsettings_key,
			                     key_entry);

			if (key_entry->action_name != NULL)
				g_hash_table_insert (action_name_to_entry,
				                     (gpointer) key_entry->action_name,
				                     key_entry);

			key_entry_set_binding (key_entry, 0, 0, NULL);
			key_entry->writable = g_settings_is_writable (settings_keybindings,
			                                            key_entry->gsettings_key);
			keys_change_notify (settings_keybindings, key_entry->gsettings_key, NULL);
		}
	}
}

void
terminal_accels_shutdown (void)
{
	guint i, j;

	if (settings_keybindings != NULL)
	{
		g_signal_handlers_disconnect_by_func (settings_keybindings,
						      G_CALLBACK(keys_change_notify),
						      NULL);
		g_object_unref (settings_keybindings);
		settings_keybindings = NULL;
	}

	if (gsettings_key_to_entry != NULL)
	{
		g_hash_table_destroy (gsettings_key_to_entry);
		gsettings_key_to_entry = NULL;
	}

	if (action_name_to_entry != NULL)
	{
		g_hash_table_destroy (action_name_to_entry);
		action_name_to_entry = NULL;
	}

	for (i = 0; i < G_N_ELEMENTS (all_entries); ++i)
		for (j = 0; j < all_entries[i].n_elements; ++j)
		{
			g_free (all_entries[i].key_entry[j].accel_string);
			all_entries[i].key_entry[j].accel_string = NULL;
		}

	edit_keys_dialog = NULL;
	edit_keys_store = NULL;
	capture_entry = NULL;
}

GSettings *
terminal_accels_get_settings (void)
{
	return settings_keybindings;
}

/* Look up the effective accelerator string for a "win." action.
 * Returns TRUE if the action is managed by the keybindings settings;
 * in that case *accel is the accelerator string (NULL when disabled)
 * owned by the keybinding store.  Returns FALSE for unmanaged actions,
 * in which case the caller should fall back to its static default. */
gboolean
terminal_accels_lookup (const char  *action_name,
                        const char **accel)
{
	KeyEntry *key_entry;

	if (action_name_to_entry == NULL)
		return FALSE;

	key_entry = g_hash_table_lookup (action_name_to_entry, action_name);
	if (key_entry == NULL)
		return FALSE;

	*accel = key_entry->accel_string;
	return TRUE;
}

/* Accelerator string for the goto-tab action of the given zero-based
 * tab index, or NULL when disabled/unset. */
const char *
terminal_accels_get_tab_switch_accel (guint tab_index)
{
	guint i, j;

	for (i = 0; i < G_N_ELEMENTS (all_entries); ++i)
	{
		for (j = 0; j < all_entries[i].n_elements; ++j)
		{
			KeyEntry *key_entry = &all_entries[i].key_entry[j];

			if (key_entry->tab_index == tab_index)
				return key_entry->accel_string;
		}
	}

	return NULL;
}

static void
keys_change_notify (GSettings *settings,
                    const gchar *key,
                    gpointer user_data)
{
	GVariant *val;
	KeyEntry *key_entry;
	GdkModifierType mask;
	guint keyval;
	const char *str;

	_terminal_debug_print (TERMINAL_DEBUG_ACCELS,
	                       "key %s changed\n",
	                       key);

	val = g_settings_get_value (settings, key);

#ifdef Nexaris_ENABLE_DEBUG
	_TERMINAL_DEBUG_IF (TERMINAL_DEBUG_ACCELS)
	{
		if (val == NULL)
			_terminal_debug_print (TERMINAL_DEBUG_ACCELS, " changed to be unset\n");
		else if (!g_variant_is_of_type (val, G_VARIANT_TYPE_STRING))
			_terminal_debug_print (TERMINAL_DEBUG_ACCELS, " changed to non-string value\n");
		else
			_terminal_debug_print (TERMINAL_DEBUG_ACCELS,
			                       " changed to \"%s\"\n",
			                       g_variant_get_string (val, NULL));
	}
#endif

	key_entry = g_hash_table_lookup (gsettings_key_to_entry, key);
	if (!key_entry)
	{
		/* shouldn't really happen, but let's be safe */
		_terminal_debug_print (TERMINAL_DEBUG_ACCELS,
		                       "  WARNING: KeyEntry for changed key not found, bailing out\n");
		g_variant_unref (val);
		return;
	}

	if (!binding_from_value (val, &keyval, &mask))
	{
		str = g_variant_is_of_type (val, G_VARIANT_TYPE_STRING) ? g_variant_get_string (val, NULL) : NULL;
		g_printerr ("The value \"%s\" of configuration key %s is not a valid accelerator\n",
		            str ? str : "(null)",
		            key_entry->gsettings_key);
		g_variant_unref (val);
		return;
	}

	if (g_variant_is_of_type (val, G_VARIANT_TYPE_STRING) &&
	    g_strcmp0 (g_variant_get_string (val, NULL), "disabled") != 0 &&
	    keyval != 0)
		key_entry_set_binding (key_entry, keyval, mask,
		                       g_variant_get_string (val, NULL));
	else
		key_entry_set_binding (key_entry, keyval, mask, NULL);

	key_entry->writable = g_settings_is_writable (settings, key);

	/* Keep the editor model in sync (it may not exist) */
	if (edit_keys_store)
		update_model_item (edit_keys_store, key_entry);

	g_variant_unref(val);
}

static gboolean
binding_from_string (const char      *str,
                     guint           *accelerator_key,
                     GdkModifierType *accelerator_mods)
{
	if (str == NULL ||
	        strcmp (str, "disabled") == 0)
	{
		*accelerator_key = 0;
		*accelerator_mods = 0;
		return TRUE;
	}

	gtk_accelerator_parse (str, accelerator_key, accelerator_mods);
	if (*accelerator_key == 0 &&
	        *accelerator_mods == 0)
		return FALSE;

	return TRUE;
}

static gboolean
binding_from_value (GVariant         *value,
                    guint            *accelerator_key,
                    GdkModifierType  *accelerator_mods)
{
	if (value == NULL)
	{
		/* unset */
		*accelerator_key = 0;
		*accelerator_mods = 0;
		return TRUE;
	}

	if (!g_variant_is_of_type (value, G_VARIANT_TYPE_STRING))
		return FALSE;

	return binding_from_string (g_variant_get_string (value,NULL),
	                            accelerator_key,
	                            accelerator_mods);
}

/* Find another KeyEntry already using the given binding, or NULL. */
static KeyEntry *
find_conflicting_entry (KeyEntry         *key_entry,
                        guint             keyval,
                        GdkModifierType   mask)
{
	guint i, j;

	if (keyval == 0)
		return NULL;

	for (i = 0; i < G_N_ELEMENTS (all_entries); ++i)
	{
		for (j = 0; j < all_entries[i].n_elements; ++j)
		{
			KeyEntry *other = &all_entries[i].key_entry[j];

			if (other == key_entry)
				continue;
			if (other->keyval == keyval && other->mask == mask)
				return other;
		}
	}

	return NULL;
}

static gboolean
is_modifier_keyval (guint keyval)
{
	switch (keyval)
	{
	case GDK_KEY_Shift_L:
	case GDK_KEY_Shift_R:
	case GDK_KEY_Control_L:
	case GDK_KEY_Control_R:
	case GDK_KEY_Alt_L:
	case GDK_KEY_Alt_R:
	case GDK_KEY_Meta_L:
	case GDK_KEY_Meta_R:
	case GDK_KEY_Super_L:
	case GDK_KEY_Super_R:
	case GDK_KEY_Hyper_L:
	case GDK_KEY_Hyper_R:
		return TRUE;
	default:
		return FALSE;
	}
}

/* Convert a captured key press into a GSettings accelerator string.
 * Returns NULL when the press should be ignored (modifier-only keys). */
static char *
accel_string_from_key_press (guint           keyval,
                             GdkModifierType state)
{
	GdkModifierType mask;
	guint lower_keyval;
	const char *key_name;
	GString *str;

	if (is_modifier_keyval (keyval))
		return NULL;

	mask = state & (GDK_SHIFT_MASK |
	                GDK_CONTROL_MASK |
	                GDK_ALT_MASK |
	                GDK_META_MASK |
	                GDK_SUPER_MASK |
	                GDK_HYPER_MASK);
	mask &= ~GDK_LOCK_MASK;

	/* For letters, GTK reports the shifted keyval; accelerator strings
	 * want the unshifted key plus the Shift modifier. */
	lower_keyval = gdk_keyval_to_lower (keyval);
	if (lower_keyval != keyval)
		keyval = lower_keyval;

	str = g_string_new (NULL);
	if (mask & GDK_CONTROL_MASK) g_string_append (str, "<Control>");
	if (mask & GDK_SHIFT_MASK)   g_string_append (str, "<Shift>");
	if (mask & GDK_ALT_MASK)     g_string_append (str, "<Alt>");
	if (mask & GDK_META_MASK)    g_string_append (str, "<Meta>");
	if (mask & GDK_SUPER_MASK)   g_string_append (str, "<Super>");
	if (mask & GDK_HYPER_MASK)   g_string_append (str, "<Hyper>");

	key_name = gdk_keyval_name (keyval);
	if (key_name == NULL)
	{
		g_string_free (str, TRUE);
		return NULL;
	}
	g_string_append (str, key_name);

	return g_string_free (str, FALSE);
}

enum
{
	ACCEL_SORT_ACTION,
	ACCEL_SORT_KEY
};

/* Sort rows by section first so the flattened list keeps the original
 * menu grouping, then by the requested column within each section. */
static gint
accel_item_compare (gconstpointer a,
                    gconstpointer b,
                    gpointer      user_data)
{
	const AccelItem *ia = a;
	const AccelItem *ib = b;
	gboolean by_key = GPOINTER_TO_INT (user_data) == ACCEL_SORT_KEY;
	const char *sa, *sb;

	if (ia->section != ib->section)
		return ia->section < ib->section ? -1 : 1;

	/* Section header rows stay at the top of their section */
	if ((ia->entry == NULL) != (ib->entry == NULL))
		return ia->entry == NULL ? -1 : 1;
	if (ia->entry == NULL)
		return 0;

	sa = by_key ? ia->key_label : ia->action;
	sb = by_key ? ib->key_label : ib->action;

	return g_utf8_collate (sa ? sa : "", sb ? sb : "");
}

static void
accel_binding_free (gpointer data)
{
	GBinding *binding = data;

	g_binding_unbind (binding);
	g_object_unref (binding);
}

static void
accel_bind (GObject   *item,
            const char *item_property,
            GtkWidget *label,
            const char *label_property)
{
	GBinding *binding;

	binding = g_object_bind_property (item, item_property, label, label_property,
	                                  G_BINDING_SYNC_CREATE);
	g_object_set_data_full (G_OBJECT (label), item_property, binding, accel_binding_free);
}

static void
accel_label_setup (GtkSignalListItemFactory *factory,
                   GtkListItem *list_item,
                   gpointer user_data)
{
	GtkWidget *label;

	label = gtk_label_new ("");
	gtk_label_set_xalign (GTK_LABEL (label), 0.0);
	gtk_label_set_ellipsize (GTK_LABEL (label), PANGO_ELLIPSIZE_END);
	gtk_widget_set_hexpand (label, TRUE);

	gtk_list_item_set_child (list_item, label);
}

static void
accel_action_bind (GtkSignalListItemFactory *factory,
                   GtkListItem *list_item,
                   gpointer user_data)
{
	GtkWidget *label = gtk_list_item_get_child (list_item);
	GObject *item = gtk_list_item_get_item (list_item);

	accel_bind (item, "action", label, "label");
}

static void
accel_action_unbind (GtkSignalListItemFactory *factory,
                     GtkListItem *list_item,
                     gpointer user_data)
{
	GtkWidget *label = gtk_list_item_get_child (list_item);

	g_object_set_data (G_OBJECT (label), "action", NULL);
}

static void
accel_key_bind (GtkSignalListItemFactory *factory,
                GtkListItem *list_item,
                gpointer user_data)
{
	GtkWidget *label = gtk_list_item_get_child (list_item);
	GObject *item = gtk_list_item_get_item (list_item);

	accel_bind (item, "key-label", label, "label");
	accel_bind (item, "key-sensitive", label, "sensitive");
	accel_bind (item, "key-visible", label, "visible");
}

static void
accel_key_unbind (GtkSignalListItemFactory *factory,
                  GtkListItem *list_item,
                  gpointer user_data)
{
	GtkWidget *label = gtk_list_item_get_child (list_item);

	g_object_set_data (G_OBJECT (label), "key-label", NULL);
	g_object_set_data (G_OBJECT (label), "key-sensitive", NULL);
	g_object_set_data (G_OBJECT (label), "key-visible", NULL);
}

static GtkColumnViewColumn *
accel_create_column (const char *title,
                     GtkListItemFactory *factory,
                     int sort_column)
{
	GtkColumnViewColumn *column;
	GtkCustomSorter *sorter;

	column = gtk_column_view_column_new (title, factory);

	gtk_column_view_column_set_resizable (column, TRUE);
	gtk_column_view_column_set_expand (column, TRUE);

	sorter = gtk_custom_sorter_new (accel_item_compare,
	                                GUINT_TO_POINTER (sort_column), NULL);
	gtk_column_view_column_set_sorter (column, (GtkSorter *) sorter);
	g_object_unref (sorter);

	return column;
}

static void
edit_keys_capture_start (KeyEntry *key_entry)
{
	capture_entry = key_entry;
	gtk_widget_set_tooltip_text (edit_keys_dialog,
	                             _("Press the new shortcut key, or Escape to cancel."));
}

static void
edit_keys_capture_stop (void)
{
	capture_entry = NULL;
	if (edit_keys_dialog != NULL)
		gtk_widget_set_tooltip_text (edit_keys_dialog, NULL);
}

static gboolean
edit_keys_key_pressed_cb (GtkEventControllerKey *controller,
                          guint                  keyval,
                          guint                  keycode,
                          GdkModifierType        state,
                          gpointer                user_data)
{
	GtkWidget *view = user_data;
	KeyEntry *ke;
	char *str;

	if (capture_entry != NULL)
	{
		if (keyval == GDK_KEY_Escape)
		{
			edit_keys_capture_stop ();
			return TRUE;
		}

		str = accel_string_from_key_press (keyval, state);
		if (str == NULL)
			return FALSE;

		{
			guint new_keyval = 0;
			GdkModifierType new_mask = 0;
			KeyEntry *other = NULL;

			if (gtk_accelerator_parse (str, &new_keyval, &new_mask))
				other = find_conflicting_entry (capture_entry, new_keyval, new_mask);

			if (other != NULL)
			{
				GtkAlertDialog *dialog;
				char *name;
				GtkWindow *parent;

				name = gtk_accelerator_get_label (new_keyval, new_mask);
				parent = GTK_WINDOW (gtk_widget_get_ancestor (view,
				                                            GTK_TYPE_WINDOW));
				dialog = gtk_alert_dialog_new (_("The shortcut key “%s” is already bound to the “%s” action"),
				                                  name,
				                                  other->user_visible_name ? _(other->user_visible_name) : other->gsettings_key);
				gtk_alert_dialog_set_buttons (GTK_ALERT_DIALOG (dialog),
				                              (const char * const []) { _("OK"), NULL });
				gtk_alert_dialog_show (GTK_ALERT_DIALOG (dialog), parent);
				g_object_unref (dialog);
				g_free (name);

				g_free (str);
				edit_keys_capture_stop ();
				return TRUE;
			}
		}

		g_settings_set_string (settings_keybindings,
		                       capture_entry->gsettings_key,
		                       str);
		g_free (str);

		edit_keys_capture_stop ();
		return TRUE;
	}

	{
		GtkSelectionModel *selection;
		AccelItem *item;

		selection = gtk_column_view_get_model (GTK_COLUMN_VIEW (user_data));
		item = gtk_single_selection_get_selected_item (GTK_SINGLE_SELECTION (selection));
		ke = item != NULL ? ACCEL_ITEM (item)->entry : NULL;

		if (ke == NULL)
			return FALSE;
	}

	if (keyval == GDK_KEY_Delete || keyval == GDK_KEY_BackSpace ||
	    keyval == GDK_KEY_KP_Delete)
	{
		/* Clear the binding */
		g_settings_set_string (settings_keybindings,
		                       ke->gsettings_key,
		                       "disabled");
		return TRUE;
	}

	if (keyval == GDK_KEY_Return || keyval == GDK_KEY_KP_Enter ||
	    keyval == GDK_KEY_ISO_Enter)
	{
		if (ke->writable)
			edit_keys_capture_start (ke);
		return TRUE;
	}

	return FALSE;
}

static void
edit_keys_dialog_destroy_cb (GtkWidget *widget,
                             gpointer user_data)
{
	edit_keys_dialog = NULL;
	g_clear_object (&edit_keys_store);
	g_clear_object (&edit_keys_selection);
	capture_entry = NULL;
}

static void
edit_keys_dialog_response_cb (GtkWidget *editor,
                              int response,
                              gpointer use_data)
{
	if (response == GTK_RESPONSE_HELP)
	{
		terminal_util_show_help ("nexaris-terminal-shortcuts", GTK_WINDOW (editor));
		return;
	}

	gtk_window_destroy (GTK_WINDOW (editor));
}

void
terminal_edit_keys_dialog_show (GtkWindow *transient_parent)
{
	TerminalApp *app;
	GtkWidget *dialog, *tree_view, *disable_mnemonics_button, *disable_menu_accel_button;
	GtkWidget *help_button, *close_button;
	GtkWidget *grid, *scrolled_window, *shortcut_label;
	GtkColumnViewColumn *action_column, *key_column;
	GtkListItemFactory *action_factory, *key_factory;
	GtkEventController *key_controller;
	guint i, j;

	if (edit_keys_dialog != NULL)
		goto done;

	if (!terminal_util_load_builder_resource (TERMINAL_RESOURCES_PATH_PREFIX G_DIR_SEPARATOR_S "ui/keybinding-editor.ui",
	                                      "keybindings-dialog", &dialog,
	                                      "disable-mnemonics-checkbutton", &disable_mnemonics_button,
	                                      "disable-menu-accel-checkbutton", &disable_menu_accel_button,
	                                      "accelerators-treeview", &tree_view,
	                                      "button1", &help_button,
	                                      "close_button1", &close_button,
	                                      "table32", &grid,
	                                      "scrolledwindow1", &scrolled_window,
	                                      "label59", &shortcut_label,
	                                      NULL))
		return;

	app = terminal_app_get ();
	terminal_util_bind_object_property_to_widget (G_OBJECT (app), TERMINAL_APP_ENABLE_MNEMONICS,
	        disable_mnemonics_button, 0);
	terminal_util_bind_object_property_to_widget (G_OBJECT (app), TERMINAL_APP_ENABLE_MENU_BAR_ACCEL,
	        disable_menu_accel_button, 0);

	/* GtkBuilder parents <child> widgets of a GtkGrid but cannot
	 * position them (GTK4 has no <packing>), so attach each
	 * child to its cell here. */
	terminal_util_grid_attach_child (grid, disable_mnemonics_button, 0, 0, 1, 1);
	terminal_util_grid_attach_child (grid, disable_menu_accel_button, 0, 1, 1, 1);
	terminal_util_grid_attach_child (grid, shortcut_label, 0, 2, 1, 1);
	terminal_util_grid_attach_child (grid, scrolled_window, 0, 3, 1, 1);

	/* Column 1: the action name */
	action_factory = gtk_signal_list_item_factory_new ();
	g_signal_connect (action_factory, "setup",
	                  G_CALLBACK (accel_label_setup), NULL);
	g_signal_connect (action_factory, "bind",
	                  G_CALLBACK (accel_action_bind), NULL);
	g_signal_connect (action_factory, "unbind",
	                  G_CALLBACK (accel_action_unbind), NULL);

	/* gtk_column_view_column_new() takes ownership of the factory */
	action_column = accel_create_column (_("_Action"), action_factory, ACCEL_SORT_ACTION);
	gtk_column_view_append_column (GTK_COLUMN_VIEW (tree_view), action_column);

	/* Column 2: the binding, bound to the item's key-* properties */
	key_factory = gtk_signal_list_item_factory_new ();
	g_signal_connect (key_factory, "setup",
	                  G_CALLBACK (accel_label_setup), NULL);
	g_signal_connect (key_factory, "bind",
	                  G_CALLBACK (accel_key_bind), NULL);
	g_signal_connect (key_factory, "unbind",
	                  G_CALLBACK (accel_key_unbind), NULL);

	key_column = accel_create_column (_("Shortcut _Key"), key_factory, ACCEL_SORT_KEY);
	gtk_column_view_append_column (GTK_COLUMN_VIEW (tree_view), key_column);

	/* Capture/clear keys: Return starts capture, Delete clears */
	key_controller = gtk_event_controller_key_new ();
	g_signal_connect (key_controller, "key-pressed",
	                  G_CALLBACK (edit_keys_key_pressed_cb), tree_view);
	gtk_widget_add_controller (tree_view, key_controller);

	/* Add the data */

	edit_keys_store = g_list_store_new (ACCEL_TYPE_ITEM);

	for (i = 0; i < G_N_ELEMENTS (all_entries); ++i)
	{
		AccelItem *header;

		header = accel_item_new (i, NULL, _(all_entries[i].user_visible_name));
		g_list_store_append (edit_keys_store, header);
		g_object_unref (header);

		for (j = 0; j < all_entries[i].n_elements; ++j)
		{
			KeyEntry *key_entry = &(all_entries[i].key_entry[j]);
			AccelItem *item;

			item = accel_item_new (i, key_entry, _(key_entry->user_visible_name));
			g_list_store_append (edit_keys_store, item);
			g_object_unref (item);
		}
	}

	/* GtkColumnView does not own its selection model; keep a ref
	 * until the dialog is destroyed. */
	edit_keys_selection = gtk_single_selection_new (G_LIST_MODEL (edit_keys_store));
	gtk_single_selection_set_autoselect (edit_keys_selection, TRUE);
	gtk_single_selection_set_can_unselect (edit_keys_selection, FALSE);
	gtk_column_view_set_model (GTK_COLUMN_VIEW (tree_view),
	                           GTK_SELECTION_MODEL (edit_keys_selection));

	/* Sort by action within each section, like the old tree view did */
	gtk_column_view_sort_by_column (GTK_COLUMN_VIEW (tree_view), action_column, GTK_SORT_ASCENDING);
	g_object_unref (action_column);
	g_object_unref (key_column);

	edit_keys_dialog = dialog;
	/* GTK4's gtk_window_destroy() emits no "destroy" signal; "unrealize"
	 * is emitted when the window is hidden and unrealized for destruction. */
	g_signal_connect (dialog, "unrealize",
	                  G_CALLBACK (edit_keys_dialog_destroy_cb), NULL);
	terminal_util_connect_dialog_button_response (GTK_WINDOW (dialog), help_button,
	                                              GTK_RESPONSE_HELP,
	                                              G_CALLBACK (edit_keys_dialog_response_cb), NULL);
	terminal_util_connect_dialog_button_response (GTK_WINDOW (dialog), close_button,
	                                              GTK_RESPONSE_CLOSE,
	                                              G_CALLBACK (edit_keys_dialog_response_cb), NULL);
	terminal_util_connect_dialog_close_response (GTK_WINDOW (dialog),
	                                             G_CALLBACK (edit_keys_dialog_response_cb), NULL);
	gtk_window_set_default_size (GTK_WINDOW (dialog), -1, 350);

done:
	gtk_window_set_transient_for (GTK_WINDOW (edit_keys_dialog), transient_parent);
	gtk_window_present (GTK_WINDOW (edit_keys_dialog));
}
