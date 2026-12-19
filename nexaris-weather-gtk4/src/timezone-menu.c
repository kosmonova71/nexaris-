/* -*- Mode: C; tab-width: 8; indent-tabs-mode: t; c-basic-offset: 4 -*- */
/* timezone-menu.c - Timezone-selecting menu
 *
 * Copyright 2008, Red Hat, Inc.
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public License
 * as published by the Free Software Foundation; either version 2.1 of
 * the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, see
 * <http://www.gnu.org/licenses/>.
 */

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#define NexarisWEATHER_I_KNOW_THIS_IS_UNSTABLE
#include "timezone-menu.h"
#include "weather-priv.h"

#include <string.h>

/**
 * SECTION:timezone-menu
 * @Title: NexarisWeatherTimezoneMenu
 *
 * A #GtkDropDown-based widget for choosing a #NexarisWeatherTimezone
 */

G_DEFINE_TYPE (NexarisWeatherTimezoneMenu, nexarisweather_timezone_menu, GTK_TYPE_BOX)

enum {
    PROP_0,

    PROP_TOP,
    PROP_TZID,

    LAST_PROP
};

/* A single row in the dropdown: display markup, the timezone it
 * resolves to (NULL for section headers and "Unknown"), and whether
 * the row may be selected.
 */
typedef struct _TimezoneMenuItem TimezoneMenuItem;
typedef struct {
    GObjectClass parent_class;
} TimezoneMenuItemClass;

struct _TimezoneMenuItem {
    GObject parent;

    gchar *text;
    NexarisWeatherTimezone *zone;
    gboolean selectable;
};

G_DEFINE_TYPE (TimezoneMenuItem, timezone_menu_item, G_TYPE_OBJECT)

#define TIMEZONE_MENU_ITEM_TYPE (timezone_menu_item_get_type ())
#define TIMEZONE_MENU_ITEM(obj) (G_TYPE_CHECK_INSTANCE_CAST ((obj), TIMEZONE_MENU_ITEM_TYPE, TimezoneMenuItem))

static void set_property (GObject *object, guint prop_id,
			  const GValue *value, GParamSpec *pspec);
static void get_property (GObject *object, guint prop_id,
			  GValue *value, GParamSpec *pspec);

static void dropdown_selected (GtkDropDown *dropdown, GParamSpec *pspec,
			       NexarisWeatherTimezoneMenu *menu);
static void item_setup (GtkSignalListItemFactory *factory,
			GtkListItem             *list_item,
			gpointer                 user_data);
static void item_bind (GtkSignalListItemFactory *factory,
		       GtkListItem             *list_item,
		       gpointer                 user_data);

static GListStore *nexarisweather_timezone_model_new (NexarisWeatherLocation *top);

static void
timezone_menu_item_init (TimezoneMenuItem *item)
{
}

static void
timezone_menu_item_finalize (GObject *object)
{
    TimezoneMenuItem *item = TIMEZONE_MENU_ITEM (object);

    g_free (item->text);
    if (item->zone)
	nexarisweather_timezone_unref (item->zone);

    G_OBJECT_CLASS (timezone_menu_item_parent_class)->finalize (object);
}

static void
timezone_menu_item_class_init (TimezoneMenuItemClass *klass)
{
    GObjectClass *object_class = G_OBJECT_CLASS (klass);

    object_class->finalize = timezone_menu_item_finalize;
}

static TimezoneMenuItem *
timezone_menu_item_new (const char          *text,
			NexarisWeatherTimezone *zone,
			gboolean             selectable)
{
    TimezoneMenuItem *item;

    item = g_object_new (TIMEZONE_MENU_ITEM_TYPE, NULL);
    item->text = g_strdup (text);
    item->zone = zone ? nexarisweather_timezone_ref (zone) : NULL;
    item->selectable = selectable;
    return item;
}

static void
nexarisweather_timezone_menu_init (NexarisWeatherTimezoneMenu *menu)
{
    GtkWidget *dropdown;
    GtkListItemFactory *button_factory, *list_factory;

    menu->last_selected = GTK_INVALID_LIST_POSITION;

    dropdown = gtk_drop_down_new (NULL, NULL);
    gtk_box_append (GTK_BOX (menu), dropdown);
    menu->dropdown = dropdown;

    button_factory = gtk_signal_list_item_factory_new ();
    g_signal_connect (button_factory, "setup",
		      G_CALLBACK (item_setup), NULL);
    g_signal_connect (button_factory, "bind",
		      G_CALLBACK (item_bind), NULL);
    gtk_drop_down_set_factory (GTK_DROP_DOWN (dropdown), button_factory);
    g_object_unref (button_factory);

    list_factory = gtk_signal_list_item_factory_new ();
    g_signal_connect (list_factory, "setup",
		      G_CALLBACK (item_setup), NULL);
    g_signal_connect (list_factory, "bind",
		      G_CALLBACK (item_bind), NULL);
    gtk_drop_down_set_list_factory (GTK_DROP_DOWN (dropdown), list_factory);
    g_object_unref (list_factory);

    g_signal_connect (dropdown, "notify::selected",
		      G_CALLBACK (dropdown_selected), menu);
}

static void
finalize (GObject *object)
{
    NexarisWeatherTimezoneMenu *menu = NexarisWEATHER_TIMEZONE_MENU (object);

    if (menu->zone)
	nexarisweather_timezone_unref (menu->zone);

    G_OBJECT_CLASS (nexarisweather_timezone_menu_parent_class)->finalize (object);
}

static void
nexarisweather_timezone_menu_class_init (NexarisWeatherTimezoneMenuClass *timezone_menu_class)
{
    GObjectClass *object_class = G_OBJECT_CLASS (timezone_menu_class);

    object_class->finalize = finalize;
    object_class->set_property = set_property;
    object_class->get_property = get_property;

    /* properties */
    g_object_class_install_property (
	object_class, PROP_TOP,
	g_param_spec_pointer ("top",
			      "Top Location",
			      "The NexarisWeatherLocation whose children will be used to fill in the menu",
			      G_PARAM_WRITABLE | G_PARAM_CONSTRUCT_ONLY));
    g_object_class_install_property (
	object_class, PROP_TZID,
	g_param_spec_string ("tzid",
			     "TZID",
			     "The selected TZID",
			     NULL,
			     G_PARAM_READWRITE));
}

static void
set_property (GObject *object, guint prop_id,
	      const GValue *value, GParamSpec *pspec)
{
    switch (prop_id) {
    case PROP_TOP: {
	GListStore *model;

	model = nexarisweather_timezone_model_new (g_value_get_pointer (value));
	gtk_drop_down_set_model (GTK_DROP_DOWN (NexarisWEATHER_TIMEZONE_MENU (object)->dropdown),
				 G_LIST_MODEL (model));
	g_object_unref (model);
	gtk_drop_down_set_selected (GTK_DROP_DOWN (NexarisWEATHER_TIMEZONE_MENU (object)->dropdown), 0);
	break;
    }

    case PROP_TZID:
	nexarisweather_timezone_menu_set_tzid (NexarisWEATHER_TIMEZONE_MENU (object),
					     g_value_get_string (value));
	break;
    default:
	G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
	break;
    }
}

static void
get_property (GObject *object, guint prop_id,
	      GValue *value, GParamSpec *pspec)
{
    NexarisWeatherTimezoneMenu *menu = NexarisWEATHER_TIMEZONE_MENU (object);

    switch (prop_id) {
    case PROP_TZID:
	g_value_set_string (value, nexarisweather_timezone_menu_get_tzid (menu));
	break;
    default:
	G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
	break;
    }
}

static void
dropdown_selected (GtkDropDown           *dropdown,
		   GParamSpec            *pspec,
		   NexarisWeatherTimezoneMenu *menu)
{
    guint pos;
    GListModel *model;
    TimezoneMenuItem *item;

    if (menu->updating)
	return;

    pos = gtk_drop_down_get_selected (dropdown);
    if (pos == GTK_INVALID_LIST_POSITION)
	return;

    model = gtk_drop_down_get_model (dropdown);
    item = TIMEZONE_MENU_ITEM (g_list_model_get_item (model, pos));
    if (!item)
	return;

    if (!item->selectable) {
	/* Section headers can't be chosen; snap back to the last
	 * selectable row.
	 */
	menu->updating = TRUE;
	gtk_drop_down_set_selected (dropdown,
				    menu->last_selected == GTK_INVALID_LIST_POSITION ? 0
									   : menu->last_selected);
	menu->updating = FALSE;
	g_object_unref (item);
	return;
    }

    menu->last_selected = pos;

    if (menu->zone)
	nexarisweather_timezone_unref (menu->zone);
    menu->zone = item->zone ? nexarisweather_timezone_ref (item->zone) : NULL;
    g_object_unref (item);

    g_object_notify (G_OBJECT (menu), "tzid");
}

static void
append_offset (GString *desc, int offset)
{
    int hours, minutes;

    hours = offset / 60;
    minutes = (offset > 0) ? offset % 60 : -offset % 60;

    if (minutes)
	g_string_append_printf (desc, "GMT%+d:%02d", hours, minutes);
    else if (hours)
	g_string_append_printf (desc, "GMT%+d", hours);
    else
	g_string_append (desc, "GMT");
}

static char *
get_offset (NexarisWeatherTimezone *zone)
{
    GString *desc;

    desc = g_string_new (NULL);
    append_offset (desc, nexarisweather_timezone_get_offset (zone));
    if (nexarisweather_timezone_has_dst (zone)) {
	g_string_append (desc, " / ");
	append_offset (desc, nexarisweather_timezone_get_dst_offset (zone));
    }
    return g_string_free (desc, FALSE);
}

static void
insert_location (GListStore *store, NexarisWeatherTimezone *zone, const char *loc_name)
{
    char *name, *offset;
    TimezoneMenuItem *item;

    offset = get_offset (zone);
    name = g_strdup_printf ("%s <small>(%s)</small>",
                            loc_name ? loc_name : nexarisweather_timezone_get_name (zone),
                            offset);
    item = timezone_menu_item_new (name, zone, TRUE);
    g_list_store_append (store, item);
    g_object_unref (item);
    g_free (name);
    g_free (offset);
}

static void
insert_locations (GListStore *store, NexarisWeatherLocation *loc)
{
    int i;

    if (nexarisweather_location_get_level (loc) < NexarisWEATHER_LOCATION_COUNTRY) {
	NexarisWeatherLocation **children;

	children = nexarisweather_location_get_children (loc);
	for (i = 0; children[i]; i++)
	    insert_locations (store, children[i]);
	nexarisweather_location_free_children (loc, children);
    } else {
	NexarisWeatherTimezone **zones;
	TimezoneMenuItem *item;

	zones = nexarisweather_location_get_timezones (loc);
	if (zones[1]) {
	    /* A location with several timezones gets a non-selectable
	     * header row followed by the zones themselves.
	     */
	    item = timezone_menu_item_new (nexarisweather_location_get_name (loc),
					   NULL, FALSE);
	    g_list_store_append (store, item);
	    g_object_unref (item);

	    for (i = 0; zones[i]; i++) {
		insert_location (store, zones[i], NULL);
	    }
	} else if (zones[0]) {
	    insert_location (store, zones[0], nexarisweather_location_get_name (loc));
	}

	nexarisweather_location_free_timezones (loc, zones);
    }
}

static GListStore *
nexarisweather_timezone_model_new (NexarisWeatherLocation *top)
{
    GListStore *store;
    char *unknown;
    NexarisWeatherTimezone *utc;
    TimezoneMenuItem *item;

    store = g_list_store_new (TIMEZONE_MENU_ITEM_TYPE);

    unknown = g_markup_printf_escaped ("<i>%s</i>", C_("timezone", "Unknown"));
    item = timezone_menu_item_new (unknown, NULL, TRUE);
    g_list_store_append (store, item);
    g_object_unref (item);
    g_free (unknown);

    utc = nexarisweather_timezone_get_utc ();
    if (utc) {
	insert_location (store, utc, NULL);
	nexarisweather_timezone_unref (utc);
    }

    insert_locations (store, top);

    return store;
}

static void
item_setup (GtkSignalListItemFactory *factory,
	    GtkListItem             *list_item,
	    gpointer                 user_data)
{
    GtkWidget *label;

    label = gtk_label_new (NULL);
    gtk_label_set_xalign (GTK_LABEL (label), 0.0);
    gtk_label_set_use_markup (GTK_LABEL (label), TRUE);
    gtk_label_set_ellipsize (GTK_LABEL (label), PANGO_ELLIPSIZE_END);
    gtk_label_set_max_width_chars (GTK_LABEL (label), 60);
    gtk_list_item_set_child (list_item, label);
}

static void
item_bind (GtkSignalListItemFactory *factory,
	   GtkListItem             *list_item,
	   gpointer                 user_data)
{
    GtkWidget *label = gtk_list_item_get_child (list_item);
    gpointer item = gtk_list_item_get_item (list_item);

    if (item) {
	TimezoneMenuItem *tz_item = TIMEZONE_MENU_ITEM (item);

	gtk_label_set_markup (GTK_LABEL (label), tz_item->text);
    }
}

/**
 * nexarisweather_timezone_menu_new:
 * @top: the top-level location for the menu.
 *
 * Creates a new #NexarisWeatherTimezoneMenu.
 *
 * @top will normally be a location returned from
 * nexarisweather_location_new_world(), but you can create a menu that
 * contains the timezones from a smaller set of locations if you want.
 *
 * Return value: the new #NexarisWeatherTimezoneMenu
 **/
GtkWidget *
nexarisweather_timezone_menu_new (NexarisWeatherLocation *top)
{
    return g_object_new (NexarisWEATHER_TYPE_TIMEZONE_MENU,
			 "top", top,
			 NULL);
}

/**
 * nexarisweather_timezone_menu_set_tzid:
 * @menu: a #NexarisWeatherTimezoneMenu
 * @tzid: (allow-none): a tzdata id (eg, "America/New_York")
 *
 * Sets @menu to the given @tzid. If @tzid is %NULL, sets @menu to
 * "Unknown".
 **/
void
nexarisweather_timezone_menu_set_tzid (NexarisWeatherTimezoneMenu *menu,
				    const char           *tzid)
{
    GListModel *model;
    guint i, n_items;

    g_return_if_fail (NexarisWEATHER_IS_TIMEZONE_MENU (menu));

    if (!tzid) {
	gtk_drop_down_set_selected (GTK_DROP_DOWN (menu->dropdown), 0);
	return;
    }

    model = gtk_drop_down_get_model (GTK_DROP_DOWN (menu->dropdown));
    n_items = g_list_model_get_n_items (model);
    for (i = 0; i < n_items; i++) {
	TimezoneMenuItem *item;

	item = TIMEZONE_MENU_ITEM (g_list_model_get_item (model, i));
	if (!item)
	    continue;

	if (item->zone &&
	    !strcmp (nexarisweather_timezone_get_tzid (item->zone), tzid)) {
	    gtk_drop_down_set_selected (GTK_DROP_DOWN (menu->dropdown), i);
	    g_object_unref (item);
	    return;
	}
	g_object_unref (item);
    }
}

/**
 * nexarisweather_timezone_menu_get_tzid:
 * @menu: a #NexarisWeatherTimezoneMenu
 *
 * Gets @menu's timezone id.
 *
 * Return value: (allow-none): @menu's tzid, or %NULL if no timezone
 * is selected.
 **/
const char *
nexarisweather_timezone_menu_get_tzid (NexarisWeatherTimezoneMenu *menu)
{
    g_return_val_if_fail (NexarisWEATHER_IS_TIMEZONE_MENU (menu), NULL);

    if (!menu->zone)
	return NULL;
    return nexarisweather_timezone_get_tzid (menu->zone);
}
