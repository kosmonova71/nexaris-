/* -*- Mode: C; tab-width: 8; indent-tabs-mode: t; c-basic-offset: 4 -*- */
/* location-entry.c - Location-selecting text entry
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
#include "location-entry.h"

#include <string.h>

/**
 * SECTION:location-entry
 * @Title: NexarisWeatherLocationEntry
 *
 * A subclass of #GtkEntry that provides autocompletion on
 * #NexarisWeatherLocation<!-- -->s
 */

G_DEFINE_TYPE (NexarisWeatherLocationEntry, nexarisweather_location_entry, GTK_TYPE_ENTRY)

enum {
    PROP_0,

    PROP_TOP,
    PROP_LOCATION,

    LAST_PROP
};

/* A single completion candidate: the text shown in the popup, the
 * text used for matching, and the location it resolves to.
 */
typedef struct _LocationEntryItem LocationEntryItem;
typedef struct {
    GObjectClass parent_class;
} LocationEntryItemClass;

struct _LocationEntryItem {
    GObject parent;

    gchar *display_name;
    gchar *compare_name;
    NexarisWeatherLocation *location;
};

G_DEFINE_TYPE (LocationEntryItem, location_entry_item, G_TYPE_OBJECT)

#define LOCATION_ENTRY_ITEM_TYPE (location_entry_item_get_type ())
#define LOCATION_ENTRY_ITEM(obj) (G_TYPE_CHECK_INSTANCE_CAST ((obj), LOCATION_ENTRY_ITEM_TYPE, LocationEntryItem))

static void nexarisweather_location_entry_build_model (NexarisWeatherLocationEntry *entry,
						 NexarisWeatherLocation *top);
static void set_property (GObject *object, guint prop_id,
			  const GValue *value, GParamSpec *pspec);
static void get_property (GObject *object, guint prop_id,
			  GValue *value, GParamSpec *pspec);

static void     entry_changed (NexarisWeatherLocationEntry *entry);
static void     completion_update_visibility (NexarisWeatherLocationEntry *entry);
static void     set_location_internal (NexarisWeatherLocationEntry *entry,
				       LocationEntryItem   *item);
static void     location_entry_item_setup (GtkSignalListItemFactory *factory,
					   GtkListItem             *list_item,
					   gpointer                 user_data);
static void     location_entry_item_bind (GtkSignalListItemFactory *factory,
					  GtkListItem             *list_item,
					  gpointer                 user_data);
static void     location_entry_list_activated (GtkListView             *view,
					       guint                   pos,
					       NexarisWeatherLocationEntry *entry);
static gboolean location_entry_key_pressed (GtkEventControllerKey    *controller,
					    guint                   keyval,
					    guint                   keycode,
					    GdkModifierType         state,
					    NexarisWeatherLocationEntry *entry);

static gboolean matcher (const char *key, LocationEntryItem *item);

static void
location_entry_item_init (LocationEntryItem *item)
{
}

static void
location_entry_item_finalize (GObject *object)
{
    LocationEntryItem *item = LOCATION_ENTRY_ITEM (object);

    g_free (item->display_name);
    g_free (item->compare_name);
    if (item->location)
	nexarisweather_location_unref (item->location);

    G_OBJECT_CLASS (location_entry_item_parent_class)->finalize (object);
}

static void
location_entry_item_class_init (LocationEntryItemClass *klass)
{
    GObjectClass *object_class = G_OBJECT_CLASS (klass);

    object_class->finalize = location_entry_item_finalize;
}

static LocationEntryItem *
location_entry_item_new (const char           *display_name,
			 const char           *compare_name,
			 NexarisWeatherLocation  *location)
{
    LocationEntryItem *item;

    item = g_object_new (LOCATION_ENTRY_ITEM_TYPE, NULL);
    item->display_name = g_strdup (display_name);
    item->compare_name = g_strdup (compare_name);
    item->location = location ? nexarisweather_location_ref (location) : NULL;
    return item;
}

static void
nexarisweather_location_entry_init (NexarisWeatherLocationEntry *entry)
{
    GtkWidget *scrolled, *popover;
    GtkListItemFactory *factory;
    GtkEventController *key_controller;

    factory = gtk_signal_list_item_factory_new ();
    g_signal_connect (factory, "setup",
		      G_CALLBACK (location_entry_item_setup), NULL);
    g_signal_connect (factory, "bind",
		      G_CALLBACK (location_entry_item_bind), NULL);

    entry->list_view = GTK_LIST_VIEW (gtk_list_view_new (NULL, NULL));
    gtk_list_view_set_factory (entry->list_view, factory);
    g_object_unref (factory);
    g_signal_connect (entry->list_view, "activate",
		      G_CALLBACK (location_entry_list_activated), entry);

    scrolled = gtk_scrolled_window_new ();
    gtk_scrolled_window_set_child (GTK_SCROLLED_WINDOW (scrolled),
				   GTK_WIDGET (entry->list_view));
    gtk_scrolled_window_set_max_content_height (GTK_SCROLLED_WINDOW (scrolled), 200);

    popover = gtk_popover_new ();
    gtk_popover_set_autohide (GTK_POPOVER (popover), TRUE);
    gtk_popover_set_child (GTK_POPOVER (popover), scrolled);
    gtk_widget_set_parent (popover, GTK_WIDGET (entry));
    entry->popup = popover;

    key_controller = gtk_event_controller_key_new ();
    gtk_event_controller_set_propagation_phase (key_controller, GTK_PHASE_CAPTURE);
    g_signal_connect (key_controller, "key-pressed",
		      G_CALLBACK (location_entry_key_pressed), entry);
    gtk_widget_add_controller (GTK_WIDGET (entry), key_controller);

    entry->custom_text = FALSE;
    g_signal_connect (entry, "changed",
		      G_CALLBACK (entry_changed), NULL);
}

static void
nexarisweather_location_entry_dispose (GObject *object)
{
    NexarisWeatherLocationEntry *entry = NexarisWEATHER_LOCATION_ENTRY (object);

    if (entry->popup) {
	gtk_widget_unparent (entry->popup);
	entry->popup = NULL;
    }

    G_OBJECT_CLASS (nexarisweather_location_entry_parent_class)->dispose (object);
}

static void
finalize (GObject *object)
{
    NexarisWeatherLocationEntry *entry = NexarisWEATHER_LOCATION_ENTRY (object);

    if (entry->location)
	nexarisweather_location_unref (entry->location);
    if (entry->top)
	nexarisweather_location_unref (entry->top);

    G_OBJECT_CLASS (nexarisweather_location_entry_parent_class)->finalize (object);
}

static void
nexarisweather_location_entry_class_init (NexarisWeatherLocationEntryClass *location_entry_class)
{
    GObjectClass *object_class = G_OBJECT_CLASS (location_entry_class);

    object_class->dispose = nexarisweather_location_entry_dispose;
    object_class->finalize = finalize;
    object_class->set_property = set_property;
    object_class->get_property = get_property;

    /* properties */
    g_object_class_install_property (
	object_class, PROP_TOP,
	g_param_spec_pointer ("top",
			      "Top Location",
			      "The NexarisWeatherLocation whose children will be used to fill in the entry",
			      G_PARAM_WRITABLE | G_PARAM_CONSTRUCT_ONLY));
    g_object_class_install_property (
	object_class, PROP_LOCATION,
	g_param_spec_pointer ("location",
			      "Location",
			      "The selected NexarisWeatherLocation",
			      G_PARAM_READWRITE));
}

static void
set_property (GObject *object, guint prop_id,
	      const GValue *value, GParamSpec *pspec)
{
    switch (prop_id) {
    case PROP_TOP:
	nexarisweather_location_entry_build_model (NexarisWEATHER_LOCATION_ENTRY (object),
					     g_value_get_pointer (value));
	break;
    case PROP_LOCATION:
	nexarisweather_location_entry_set_location (NexarisWEATHER_LOCATION_ENTRY (object),
					      g_value_get_pointer (value));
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
    NexarisWeatherLocationEntry *entry = NexarisWEATHER_LOCATION_ENTRY (object);

    switch (prop_id) {
    case PROP_LOCATION:
	g_value_set_pointer (value, entry->location);
	break;
    default:
	G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
	break;
    }
}

static void
entry_changed (NexarisWeatherLocationEntry *entry)
{
    entry->custom_text = TRUE;

    if (!entry->filter)
	return;

    gtk_filter_changed (GTK_FILTER (entry->filter), GTK_FILTER_CHANGE_DIFFERENT);
    if (!entry->suppress_popup)
	completion_update_visibility (entry);
}

static void
completion_update_visibility (NexarisWeatherLocationEntry *entry)
{
    guint n_items;

    n_items = g_list_model_get_n_items (G_LIST_MODEL (entry->filter_model));

    if (n_items == 0) {
	if (entry->popup_shown) {
	    gtk_popover_popdown (GTK_POPOVER (entry->popup));
	    entry->popup_shown = FALSE;
	}
	return;
    }

    if (gtk_single_selection_get_selected (entry->selection) == GTK_INVALID_LIST_POSITION)
	gtk_single_selection_set_selected (entry->selection, 0);

    if (!entry->popup_shown) {
	gtk_popover_popup (GTK_POPOVER (entry->popup));
	entry->popup_shown = TRUE;
    }
}

static void
completion_select (NexarisWeatherLocationEntry *entry, guint pos)
{
    GtkScrollInfo *scroll;

    gtk_single_selection_set_selected (entry->selection, pos);

#if GTK_CHECK_VERSION (4, 12, 0)
    scroll = gtk_scroll_info_new ();
    gtk_list_view_scroll_to (entry->list_view, pos, GTK_LIST_SCROLL_NONE, scroll);
    gtk_scroll_info_unref (scroll);
#endif
}

static void
completion_accept (NexarisWeatherLocationEntry *entry, guint pos)
{
    GObject *obj;

    obj = g_list_model_get_item (G_LIST_MODEL (entry->filter_model), pos);
    if (!obj)
	return;

    set_location_internal (entry, LOCATION_ENTRY_ITEM (obj));
    g_object_unref (obj);

    if (entry->popup_shown) {
	gtk_popover_popdown (GTK_POPOVER (entry->popup));
	entry->popup_shown = FALSE;
    }
}

static gboolean
location_entry_key_pressed (GtkEventControllerKey *controller,
			    guint                  keyval,
			    guint                  keycode,
			    GdkModifierType        state,
			    NexarisWeatherLocationEntry *entry)
{
    guint n_items, pos;

    if (keyval == GDK_KEY_Down && !entry->popup_shown) {
	completion_update_visibility (entry);
	if (!entry->popup_shown)
	    return FALSE;
	completion_select (entry, 0);
	return TRUE;
    }

    if (!entry->popup_shown)
	return FALSE;

    n_items = g_list_model_get_n_items (G_LIST_MODEL (entry->filter_model));
    if (n_items == 0)
	return FALSE;

    switch (keyval) {
    case GDK_KEY_Down:
    case GDK_KEY_Up:
	pos = gtk_single_selection_get_selected (entry->selection);
	if (pos == GTK_INVALID_LIST_POSITION)
	    pos = (keyval == GDK_KEY_Down) ? 0 : n_items - 1;
	else if (keyval == GDK_KEY_Down)
	    pos = MIN (pos + 1, n_items - 1);
	else
	    pos = pos > 0 ? pos - 1 : 0;
	completion_select (entry, pos);
	return TRUE;

    case GDK_KEY_Return:
    case GDK_KEY_KP_Enter:
	pos = gtk_single_selection_get_selected (entry->selection);
	if (pos == GTK_INVALID_LIST_POSITION)
	    return FALSE;
	completion_accept (entry, pos);
	return TRUE;

    case GDK_KEY_Escape:
	gtk_popover_popdown (GTK_POPOVER (entry->popup));
	entry->popup_shown = FALSE;
	return TRUE;

    default:
	return FALSE;
    }
}

static void
location_entry_list_activated (GtkListView            *view,
			       guint                  pos,
			       NexarisWeatherLocationEntry *entry)
{
    completion_accept (entry, pos);
}

static void
location_entry_item_setup (GtkSignalListItemFactory *factory,
			   GtkListItem             *list_item,
			   gpointer                 user_data)
{
    GtkWidget *label;

    label = gtk_label_new (NULL);
    gtk_label_set_xalign (GTK_LABEL (label), 0.0);
    gtk_label_set_ellipsize (GTK_LABEL (label), PANGO_ELLIPSIZE_END);
    gtk_label_set_max_width_chars (GTK_LABEL (label), 60);
    gtk_list_item_set_child (list_item, label);
}

static void
location_entry_item_bind (GtkSignalListItemFactory *factory,
			  GtkListItem             *list_item,
			  gpointer                 user_data)
{
    GtkWidget *label = gtk_list_item_get_child (list_item);
    gpointer item = gtk_list_item_get_item (list_item);

    if (item) {
	LocationEntryItem *loc_item = LOCATION_ENTRY_ITEM (item);

	gtk_label_set_text (GTK_LABEL (label), loc_item->display_name);
    }
}

static void
set_location_internal (NexarisWeatherLocationEntry *entry,
		       LocationEntryItem   *item)
{
    if (entry->location)
	nexarisweather_location_unref (entry->location);

    entry->suppress_popup = TRUE;
    if (item) {
	entry->location = nexarisweather_location_ref (item->location);
	gtk_editable_set_text (GTK_EDITABLE (entry), item->display_name);
	entry->custom_text = FALSE;
    } else {
	entry->location = NULL;
	gtk_editable_set_text (GTK_EDITABLE (entry), "");
	entry->custom_text = TRUE;
    }
    entry->suppress_popup = FALSE;

    gtk_editable_select_region (GTK_EDITABLE (entry), 0, -1);
    g_object_notify (G_OBJECT (entry), "location");
}

/**
 * nexarisweather_location_entry_set_location:
 * @entry: a #NexarisWeatherLocationEntry
 * @loc: (allow-none): a #NexarisWeatherLocation in @entry, or %NULL to
 * clear @entry
 *
 * Sets @entry's location to @loc, and updates the text of the
 * entry accordingly.
 **/
void
nexarisweather_location_entry_set_location (NexarisWeatherLocationEntry *entry,
				      NexarisWeatherLocation      *loc)
{
    guint i, n_items;
    LocationEntryItem *item;

    g_return_if_fail (NexarisWEATHER_IS_LOCATION_ENTRY (entry));

    if (!entry->model) {
	set_location_internal (entry, NULL);
	return;
    }

    n_items = g_list_model_get_n_items (G_LIST_MODEL (entry->model));
    for (i = 0; i < n_items; i++) {
	item = LOCATION_ENTRY_ITEM (g_list_model_get_item (G_LIST_MODEL (entry->model), i));
	if (item && item->location == loc) {
	    set_location_internal (entry, item);
	    g_object_unref (item);
	    return;
	}
	g_clear_object (&item);
    }

    set_location_internal (entry, NULL);
}

/**
 * nexarisweather_location_entry_get_location:
 * @entry: a #NexarisWeatherLocationEntry
 *
 * Gets the location that was set by a previous call to
 * nexarisweather_location_entry_set_location() or was selected by the user.
 *
 * Return value: (transfer full) (allow-none): the selected location
 * (which you must unref when you are done with it), or %NULL if no
 * location is selected.
 **/
NexarisWeatherLocation *
nexarisweather_location_entry_get_location (NexarisWeatherLocationEntry *entry)
{
    g_return_val_if_fail (NexarisWEATHER_IS_LOCATION_ENTRY (entry), NULL);

    if (entry->location)
	return nexarisweather_location_ref (entry->location);
    else
	return NULL;
}

/**
 * nexarisweather_location_entry_has_custom_text:
 * @entry: a #NexarisWeatherLocationEntry
 *
 * Checks whether or not @entry's text has been modified by the user.
 * Note that this does not mean that no location is associated with @entry.
 * nexarisweather_location_entry_get_location() should be used for this.
 *
 * Return value: %TRUE if @entry's text was modified by the user, or %FALSE if
 * it's set to the default text of a location.
 **/
gboolean
nexarisweather_location_entry_has_custom_text (NexarisWeatherLocationEntry *entry)
{
    g_return_val_if_fail (NexarisWEATHER_IS_LOCATION_ENTRY (entry), FALSE);

    return entry->custom_text;
}

/**
 * nexarisweather_location_entry_set_city:
 * @entry: a #NexarisWeatherLocationEntry
 * @city_name: (allow-none): the city name, or %NULL
 * @code: the METAR station code
 *
 * Sets @entry's location to a city with the given @code, and given
 * @city_name, if non-%NULL. If there is no matching city, sets
 * @entry's location to %NULL.
 *
 * Return value: %TRUE if @entry's location could be set to a matching city,
 * %FALSE otherwise.
 **/
gboolean
nexarisweather_location_entry_set_city (NexarisWeatherLocationEntry *entry,
				  const char            *city_name,
				  const char            *code)
{
    guint i, n_items;
    LocationEntryItem *item;
    NexarisWeatherLocation *cmploc;
    const char *cmpcode;
    char *cmpname;

    g_return_val_if_fail (NexarisWEATHER_IS_LOCATION_ENTRY (entry), FALSE);
    g_return_val_if_fail (code != NULL, FALSE);

    if (!entry->model) {
	set_location_internal (entry, NULL);
	return FALSE;
    }

    n_items = g_list_model_get_n_items (G_LIST_MODEL (entry->model));
    for (i = 0; i < n_items; i++) {
	item = LOCATION_ENTRY_ITEM (g_list_model_get_item (G_LIST_MODEL (entry->model), i));
	if (!item)
	    continue;

	cmploc = item->location;
	if (!cmploc) {
	    g_object_unref (item);
	    continue;
	}

	cmpcode = nexarisweather_location_get_code (cmploc);
	if (!cmpcode || strcmp (cmpcode, code) != 0) {
	    g_object_unref (item);
	    continue;
	}

	if (city_name) {
	    cmpname = nexarisweather_location_get_city_name (cmploc);
	    if (!cmpname || strcmp (cmpname, city_name) != 0) {
		g_free (cmpname);
		g_object_unref (item);
		continue;
	    }
	    g_free (cmpname);
	}

	set_location_internal (entry, item);
	g_object_unref (item);
	return TRUE;
    }

    set_location_internal (entry, NULL);

    return FALSE;
}

static void
fill_location_entry_model (GListStore         *store,
			   NexarisWeatherLocation *loc,
			   const char          *parent_display_name,
			   const char          *parent_compare_name)
{
    NexarisWeatherLocation **children;
    char *display_name, *compare_name;
    int i;

    children = nexarisweather_location_get_children (loc);

    switch (nexarisweather_location_get_level (loc)) {
    case NexarisWEATHER_LOCATION_WORLD:
    case NexarisWEATHER_LOCATION_REGION:
    case NexarisWEATHER_LOCATION_ADM2:
	/* Ignore these levels of hierarchy; just recurse, passing on
	 * the names from the parent node.
	 */
	for (i = 0; children[i]; i++) {
	    fill_location_entry_model (store, children[i],
				       parent_display_name,
				       parent_compare_name);
	}
	break;

    case NexarisWEATHER_LOCATION_COUNTRY:
	/* Recurse, initializing the names to the country name */
	for (i = 0; children[i]; i++) {
	    fill_location_entry_model (store, children[i],
				       nexarisweather_location_get_name (loc),
				       nexarisweather_location_get_sort_name (loc));
	}
	break;

    case NexarisWEATHER_LOCATION_ADM1:
	/* Recurse, adding the ADM1 name to the country name */
	display_name = g_strdup_printf ("%s, %s", nexarisweather_location_get_name (loc), parent_display_name);
	compare_name = g_strdup_printf ("%s, %s", nexarisweather_location_get_sort_name (loc), parent_compare_name);

	for (i = 0; children[i]; i++) {
	    fill_location_entry_model (store, children[i],
				       display_name, compare_name);
	}

	g_free (display_name);
	g_free (compare_name);
	break;

    case NexarisWEATHER_LOCATION_CITY:
	if (children[0] && children[1]) {
	    /* If there are multiple (<location>) children, add a line
	     * for each of them.
	     */
	    for (i = 0; children[i]; i++) {
		display_name = g_strdup_printf ("%s (%s), %s",
						nexarisweather_location_get_name (loc),
						nexarisweather_location_get_name (children[i]),
						parent_display_name);
		compare_name = g_strdup_printf ("%s (%s), %s",
						nexarisweather_location_get_sort_name (loc),
						nexarisweather_location_get_sort_name (children[i]),
						parent_compare_name);

		g_list_store_append (store,
				     location_entry_item_new (display_name,
							      compare_name,
							      children[i]));

		g_free (display_name);
		g_free (compare_name);
	    }
	} else if (children[0]) {
	    /* Else there's only one location. This is a mix of the
	     * city-with-multiple-location case above and the
	     * location-with-no-city case below.
	     */
	    display_name = g_strdup_printf ("%s, %s",
					    nexarisweather_location_get_name (loc),
					    parent_display_name);
	    compare_name = g_strdup_printf ("%s, %s",
					    nexarisweather_location_get_sort_name (loc),
					    parent_compare_name);

	    g_list_store_append (store,
				 location_entry_item_new (display_name,
							  compare_name,
							  children[0]));

	    g_free (display_name);
	    g_free (compare_name);
	}
	break;

    case NexarisWEATHER_LOCATION_WEATHER_STATION:
	/* <location> with no parent <city>, or <city> with a single
	 * child <location>.
	 */
	display_name = g_strdup_printf ("%s, %s",
					nexarisweather_location_get_name (loc),
					parent_display_name);
	compare_name = g_strdup_printf ("%s, %s",
					nexarisweather_location_get_sort_name (loc),
					parent_compare_name);

	g_list_store_append (store,
			     location_entry_item_new (display_name,
						      compare_name,
						      loc));

	g_free (display_name);
	g_free (compare_name);
	break;
    }

    nexarisweather_location_free_children (loc, children);
}

static gboolean
location_entry_filter (gpointer item, gpointer user_data)
{
    NexarisWeatherLocationEntry *entry = user_data;
    const char *key;

    key = gtk_editable_get_text (GTK_EDITABLE (entry));
    return matcher (key, LOCATION_ENTRY_ITEM (item));
}

static void
nexarisweather_location_entry_build_model (NexarisWeatherLocationEntry *entry,
				     NexarisWeatherLocation *top)
{
    GListStore *store;
    GtkCustomFilter *filter;
    GtkFilterListModel *filter_model;
    GtkSingleSelection *selection;

    g_return_if_fail (NexarisWEATHER_IS_LOCATION_ENTRY (entry));
    entry->top = nexarisweather_location_ref (top);

    store = g_list_store_new (LOCATION_ENTRY_ITEM_TYPE);
    fill_location_entry_model (store, top, NULL, NULL);

    filter = gtk_custom_filter_new (location_entry_filter, entry, NULL);

    /* These constructors consume the references they're given:
     * filter_model owns store+filter, selection owns filter_model,
     * and the list view owns selection. The entry keeps borrowed
     * pointers for its own use.
     */
    filter_model = gtk_filter_list_model_new (G_LIST_MODEL (store),
					      GTK_FILTER (filter));
    selection = gtk_single_selection_new (G_LIST_MODEL (filter_model));
    gtk_list_view_set_model (entry->list_view, GTK_SELECTION_MODEL (selection));
    g_object_unref (selection);

    entry->model = store;
    entry->filter = filter;
    entry->filter_model = filter_model;
    entry->selection = selection;
}

static char *
find_word (const char *full_name, const char *word, int word_len,
	   gboolean whole_word, gboolean is_first_word)
{
    const char *p = full_name - 1;

    while ((p = strchr (p + 1, *word))) {
	if (strncmp (p, word, word_len) != 0)
	    continue;

	if (p > full_name) {
	    const char *prev = g_utf8_prev_char (p);

	    /* Make sure p points to the start of a word */
	    if (g_unichar_isalpha (g_utf8_get_char (prev)))
		continue;

	    /* If we're matching the first word of the key, it has to
	     * match the first word of the location, city, state, or
	     * country. Eg, it either matches the start of the string
	     * (which we already know it doesn't at this point) or
	     * it is preceded by the string ", " (which isn't actually
	     * a perfect test. FIXME)
	     */
	    if (is_first_word) {
		if (prev == full_name || strncmp (prev - 1, ", ", 2) != 0)
		    continue;
	    }
	}

	if (whole_word && g_unichar_isalpha (g_utf8_get_char (p + word_len)))
	    continue;

	return (char *) p;
    }
    return NULL;
}

static gboolean
matcher (const char *key, LocationEntryItem *item)
{
    const char *name;
    gboolean is_first_word = TRUE, match;
    int len;

    if (!item->location)
	return FALSE;

    name = item->compare_name;

    if (!*key)
	return TRUE;

    /* All but the last word in KEY must match a full word from NAME,
     * in order (but possibly skipping some words from NAME).
     */
    len = strcspn (key, " ");
    while (key[len]) {
	name = find_word (name, key, len, TRUE, is_first_word);
	if (!name)
	    return FALSE;

	key += len;
	while (*key && !g_unichar_isalpha (g_utf8_get_char (key)))
	    key = g_utf8_next_char (key);
	while (*name && !g_unichar_isalpha (g_utf8_get_char (name)))
	    name = g_utf8_next_char (name);

	len = strcspn (key, " ");
	is_first_word = FALSE;
    }

    /* The last word in KEY must match a prefix of a following word in NAME */
    match = find_word (name, key, strlen (key), FALSE, is_first_word) != NULL;
    return match;
}

/**
 * nexarisweather_location_entry_new:
 * @top: the top-level location for the entry.
 *
 * Creates a new #NexarisWeatherLocationEntry.
 *
 * @top will normally be a location returned from
 * nexarisweather_location_new_world(), but you can create an entry that
 * only accepts a smaller set of locations if you want.
 *
 * Return value: the new #NexarisWeatherLocationEntry
 **/
GtkWidget *
nexarisweather_location_entry_new (NexarisWeatherLocation *top)
{
    return g_object_new (NexarisWEATHER_TYPE_LOCATION_ENTRY,
			 "top", top,
			 NULL);
}
