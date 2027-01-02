/* $Id$ */

/*
 *  Papadimitriou Spiros <spapadim+@cs.cmu.edu>
 *
 *  This code released under the GNU GPL.
 *  Read the file COPYING for more information.
 *
 *  Preferences dialog
 *
 */

/* Radar map on by default. */
#define RADARMAP

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include <ctype.h>
#include <locale.h>

#include <nexaris-panel-applet.h>
#include <gio/gio.h>

#define NexarisWEATHER_I_KNOW_THIS_IS_UNSTABLE

#include <libnexaris-weather/nexarisweather-xml.h>
#include "nexarisweather.h"
#include "nexarisweather-pref.h"
#include "nexarisweather-applet.h"
#include "nexarisweather-dialog.h"

#define NEVER_SENSITIVE "never_sensitive"

WeatherLocation *nexarisweather_location_to_weather_location (NexarisWeatherLocation *gloc,
                                                           const char          *name);

struct _NexarisWeatherPrefPrivate {
	GtkWidget* notebook;

	GtkWidget* basic_temp_combo;
	GtkWidget* basic_speed_combo;
	GtkWidget* basic_dist_combo;
	GtkWidget* basic_pres_combo;
	GtkWidget* find_entry;
	GtkWidget* find_next_btn;

#ifdef RADARMAP
	GtkWidget* basic_radar_btn;
	GtkWidget* basic_radar_url_btn;
	GtkWidget* basic_radar_url_hbox;
	GtkWidget* basic_radar_url_entry;
#endif /* RADARMAP */

#ifdef HAVE_LIBNOTIFY
	GtkWidget* basic_show_notifications_btn;
#endif /* HAVE_LIBNOTIFY */

	GtkWidget* basic_update_spin;
	GtkWidget* basic_update_btn;
	GtkWidget* tree;

	GtkStringList* location_strings;
	GtkSingleSelection* selection;
	NexarisWeatherLocation **locations;
	guint n_locations;
	NexarisWeatherLocation *world;

	NexarisWeatherApplet* applet;
};

enum {
	PROP_0,
	PROP_NexarisWEATHER_APPLET,
};

G_DEFINE_TYPE_WITH_PRIVATE (NexarisWeatherPref, nexarisweather_pref, GTK_TYPE_WINDOW);

/* set sensitive and setup NEVER_SENSITIVE appropriately */
static void hard_set_sensitive(GtkWidget* w, gboolean sensitivity)
{
	gtk_widget_set_sensitive(w, sensitivity);
	g_object_set_data(G_OBJECT(w), NEVER_SENSITIVE, GINT_TO_POINTER(!sensitivity));
}

/* set sensitive, but always insensitive if NEVER_SENSITIVE is set */
static void soft_set_sensitive(GtkWidget* w, gboolean sensitivity)
{
	if (g_object_get_data(G_OBJECT(w), NEVER_SENSITIVE))
	{
		gtk_widget_set_sensitive(w, FALSE);
	}
	else
	{
		gtk_widget_set_sensitive(w, sensitivity);
	}
}

/* GTK4 dropped ATK; relations are expressed with GtkAccessible.
 * ATK_RELATION_CONTROLLER_FOR maps to CONTROLS on widget1 -> widget2,
 * ATK_RELATION_CONTROLLED_BY is the inverse. */
#define ATK_RELATION_CONTROLLER_FOR 1
#define ATK_RELATION_CONTROLLED_BY  2

static void add_atk_relation(GtkWidget* widget1, GtkWidget* widget2, int type)
{
	if (type == ATK_RELATION_CONTROLLER_FOR)
		gtk_accessible_update_relation(GTK_ACCESSIBLE(widget1),
					       GTK_ACCESSIBLE_RELATION_CONTROLS,
					       GTK_ACCESSIBLE(widget2), -1);
	else if (type == ATK_RELATION_CONTROLLED_BY)
		gtk_accessible_update_relation(GTK_ACCESSIBLE(widget2),
					       GTK_ACCESSIBLE_RELATION_CONTROLS,
					       GTK_ACCESSIBLE(widget1), -1);
}

/* sets accessible name and description */
void set_access_namedesc(GtkWidget* widget, const gchar* name, const gchar* desc)
{
	AtkObject* obj = gtk_widget_get_accessible(widget);

	if (!GTK_IS_ACCESSIBLE(obj))
	{
		return;
	}

	if (desc)
	{
		atk_object_set_description(obj, desc);
	}

	if (name)
	{
		atk_object_set_name(obj, name);
	}
}

/* sets accessible name, description, CONTROLLED_BY
 * and CONTROLLER_FOR relations for the components
 * in nexarisweather preference dialog.
 */
static void nexarisweather_pref_set_accessibility(NexarisWeatherPref* pref)
{
    /* Relation between components in General page */
    add_atk_relation(pref->priv->basic_update_btn, pref->priv->basic_update_spin, ATK_RELATION_CONTROLLER_FOR);
    add_atk_relation(pref->priv->basic_radar_btn, pref->priv->basic_radar_url_btn, ATK_RELATION_CONTROLLER_FOR);
    add_atk_relation(pref->priv->basic_radar_btn, pref->priv->basic_radar_url_entry, ATK_RELATION_CONTROLLER_FOR);

    add_atk_relation(pref->priv->basic_update_spin, pref->priv->basic_update_btn, ATK_RELATION_CONTROLLED_BY);
    add_atk_relation(pref->priv->basic_radar_url_btn, pref->priv->basic_radar_btn, ATK_RELATION_CONTROLLED_BY);
    add_atk_relation(pref->priv->basic_radar_url_entry, pref->priv->basic_radar_btn, ATK_RELATION_CONTROLLED_BY);

    /* Accessible Name and Description for the components in Preference Dialog */
    set_access_namedesc(pref->priv->tree, _("Location view"), _("Select Location from the list"));
    set_access_namedesc(pref->priv->basic_update_spin, _("Update spin button"), _("Spinbutton for updating"));
    set_access_namedesc(pref->priv->basic_radar_url_entry, _("Address Entry"), _("Enter the URL"));
}

static void
show_error (GtkWindow *parent, const gchar *summary, const gchar *detail)
{
	GtkAlertDialog *dialog = gtk_alert_dialog_new ("%s", summary);

	gtk_alert_dialog_set_detail (dialog, detail);
	gtk_alert_dialog_set_modal (dialog, TRUE);
	gtk_alert_dialog_show (dialog, parent);
}

static void
set_dropdown_unit (GtkDropDown *combo, gint unit)
{
	if (unit >= 2)
		gtk_drop_down_set_selected (combo, unit - 2);
}

static gboolean
update_dialog(NexarisWeatherPref* pref)
{
    NexarisWeatherApplet* gw_applet = pref->priv->applet;

    g_return_val_if_fail(gw_applet->nexarisweather_pref.location != NULL, FALSE);

    gtk_spin_button_set_value(GTK_SPIN_BUTTON(pref->priv->basic_update_spin), gw_applet->nexarisweather_pref.update_interval / 60);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pref->priv->basic_update_btn), gw_applet->nexarisweather_pref.update_enabled);
    soft_set_sensitive(pref->priv->basic_update_spin, gw_applet->nexarisweather_pref.update_enabled);

    set_dropdown_unit(GTK_DROP_DOWN(pref->priv->basic_temp_combo),
                      (gint) gw_applet->nexarisweather_pref.temperature_unit);

    set_dropdown_unit(GTK_DROP_DOWN(pref->priv->basic_speed_combo),
                      (gint) gw_applet->nexarisweather_pref.speed_unit);

    set_dropdown_unit(GTK_DROP_DOWN(pref->priv->basic_pres_combo),
                      (gint) gw_applet->nexarisweather_pref.pressure_unit);

    set_dropdown_unit(GTK_DROP_DOWN(pref->priv->basic_dist_combo),
                      (gint) gw_applet->nexarisweather_pref.distance_unit);

	#ifdef RADARMAP
		gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pref->priv->basic_radar_btn), gw_applet->nexarisweather_pref.radar_enabled);

		soft_set_sensitive(pref->priv->basic_radar_url_btn, gw_applet->nexarisweather_pref.radar_enabled);
		gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pref->priv->basic_radar_url_btn), gw_applet->nexarisweather_pref.use_custom_radar_url);
		soft_set_sensitive(pref->priv->basic_radar_url_hbox, gw_applet->nexarisweather_pref.radar_enabled);

		if (gw_applet->nexarisweather_pref.radar)
		{
			gtk_entry_set_text(GTK_ENTRY(pref->priv->basic_radar_url_entry), gw_applet->nexarisweather_pref.radar);
		}

	#endif /* RADARMAP */

	#ifdef HAVE_LIBNOTIFY
		gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pref->priv->basic_show_notifications_btn), gw_applet->nexarisweather_pref.show_notifications);
	#endif
    return TRUE;
}

static void
item_setup (GtkListItem *list_item, gpointer user_data)
{
	GtkWidget *label = gtk_label_new (NULL);

	gtk_label_set_xalign (GTK_LABEL (label), 0.0);
	gtk_list_item_set_child (list_item, label);
}

static void
item_bind (GtkListItem *list_item, gpointer user_data)
{
	GtkWidget *label = gtk_list_item_get_child (list_item);
	const gchar *text = gtk_list_item_get_item (list_item);

	gtk_label_set_text (GTK_LABEL (label), text);
}

static gchar *
make_location_text (const gchar *name, guint depth)
{
	GString *text = g_string_new (NULL);

	for (guint i = 0; i < depth; i++)
		g_string_append (text, "\u00a0\u00a0\u00a0\u00a0");

	g_string_append (text, name ? name : "");

	return g_string_free (text, FALSE);
}

static void
flat_add_location (NexarisWeatherPref *pref, NexarisWeatherLocation *loc, guint depth)
{
	const gchar *name = nexarisweather_location_get_name (loc);
	gchar *text = make_location_text (name, depth);

	pref->priv->locations = g_renew (NexarisWeatherLocation *,
	                                pref->priv->locations,
	                                pref->priv->n_locations + 1);
	pref->priv->locations[pref->priv->n_locations] = loc;
	pref->priv->n_locations++;

	gtk_string_list_append (pref->priv->location_strings, text);
	g_free (text);
}

static void
flat_build_recursive (NexarisWeatherPref *pref, NexarisWeatherLocation *loc, guint depth)
{
	flat_add_location (pref, loc, depth);

	NexarisWeatherLocation **children = nexarisweather_location_get_children (loc);
	if (children)
	{
		for (NexarisWeatherLocation **child = children; *child; child++)
			flat_build_recursive (pref, *child, depth + 1);

		nexarisweather_location_free_children (loc, children);
	}
}

static gint
flat_find_location (NexarisWeatherPref *pref, const gchar *location, gint start)
{
	guint n, i;

	if (pref->priv->n_locations == 0 || location == NULL || location[0] == '\0')
		return -1;

	if (start < 0)
		start = 0;

	n = pref->priv->n_locations;

	for (i = 0; i < n; i++)
	{
		gint index = (start + i) % (gint) n;
		const gchar *name = nexarisweather_location_get_name (pref->priv->locations[index]);

		if (name != NULL && g_ascii_strncasecmp (name, location, strlen (location)) == 0)
			return index;
	}

	return -1;
}

static void
select_flat_location (NexarisWeatherPref *pref, gint index)
{
	gtk_single_selection_set_selected (pref->priv->selection, index);
	gtk_list_view_scroll_to (GTK_LIST_VIEW (pref->priv->tree), index, GTK_LIST_SCROLL_NONE, NULL);
}

static void
load_locations(NexarisWeatherPref* pref)
{
	NexarisWeatherLocation *world;
	GtkStringList *strings;
	GtkSingleSelection *selection;
	GtkListItemFactory *factory;
	gint i;

	world = nexarisweather_xml_load_locations ();
	if (world == NULL)
	{
		show_error (GTK_WINDOW (pref),
			    _("Failed to load the Locations XML database."),
			    _("Please report this as a bug."));
		return;
	}

	strings = gtk_string_list_new (NULL);
	pref->priv->world = world;
	pref->priv->location_strings = strings;
	pref->priv->locations = NULL;
	pref->priv->n_locations = 0;

	flat_build_recursive (pref, world, 0);

	selection = gtk_single_selection_new (G_LIST_MODEL (strings));
	factory = gtk_signal_list_item_factory_new ();
	g_signal_connect (factory, "setup", G_CALLBACK (item_setup), NULL);
	g_signal_connect (factory, "bind", G_CALLBACK (item_bind), NULL);

	pref->priv->selection = selection;
	gtk_list_view_set_model (GTK_LIST_VIEW (pref->priv->tree), (GtkSelectionModel *) selection);
	gtk_list_view_set_factory (GTK_LIST_VIEW (pref->priv->tree), factory);
	g_object_unref (factory);

	if (pref->priv->applet->nexarisweather_pref.location)
	{
		WeatherLocation *current = pref->priv->applet->nexarisweather_pref.location;

		for (i = 0; i < (gint) pref->priv->n_locations; i++)
		{
			WeatherLocation *wloc = nexarisweather_location_to_weather_location (pref->priv->locations[i], NULL);

			if (wloc != NULL && weather_location_equal (wloc, current))
			{
				weather_location_free (wloc);
				gtk_single_selection_set_selected (selection, i);
				gtk_list_view_scroll_to (GTK_LIST_VIEW (pref->priv->tree), i, GTK_LIST_SCROLL_NONE, NULL);
				break;
			}

			weather_location_free (wloc);
		}
	}
}

static void
on_row_selected (GtkSingleSelection *selection,
                 GParamSpec *pspec,
                 NexarisWeatherPref *pref)
{
	gint index = gtk_single_selection_get_selected (selection);
	WeatherLocation *wloc;
	WeatherLocation *new_location;
	NexarisWeatherApplet* gw_applet = pref->priv->applet;

	if (index < 0 || index >= (gint) pref->priv->n_locations)
		return;

	wloc = nexarisweather_location_to_weather_location (pref->priv->locations[index], NULL);
	if (wloc == NULL)
		return;

	new_location = weather_location_new (wloc->name, wloc->code, wloc->zone, wloc->radar,
	                                    wloc->coordinates, NULL, NULL);

	g_settings_set_string (gw_applet->settings, "location1", wloc->code);
	g_settings_set_string (gw_applet->settings, "location2", wloc->zone);
	g_settings_set_string (gw_applet->settings, "location3", wloc->radar);
	g_settings_set_string (gw_applet->settings, "location4", wloc->name);
	g_settings_set_string (gw_applet->settings, "coordinates", wloc->coordinates);

	weather_location_free (gw_applet->nexarisweather_pref.location);
	gw_applet->nexarisweather_pref.location = new_location;

	weather_location_free (wloc);

	nexarisweather_update(gw_applet);
}

static void
on_temp_combo_changed (GtkDropDown     *combo,
                       GParamSpec *pspec,
                       NexarisWeatherPref *pref)
{
	NexarisWeatherApplet* gw_applet = pref->priv->applet;
	TempUnit new_unit, old_unit;
	gint selected = gtk_drop_down_get_selected (combo);

	g_return_if_fail(gw_applet != NULL);

	if (selected < 0)
		return;

	new_unit = (TempUnit) (selected + 2);
	old_unit = gw_applet->nexarisweather_pref.temperature_unit;

	if (new_unit == old_unit)
	{
		return;
	}

	gw_applet->nexarisweather_pref.temperature_unit = new_unit;

	g_settings_set_enum (gw_applet->settings, "temperature-unit", new_unit);

	gtk_label_set_text(GTK_LABEL(gw_applet->label), weather_info_get_temp_summary(gw_applet->nexarisweather_info));

	if (gw_applet->details_dialog)
	{
		nexarisweather_dialog_update(NexarisWEATHER_DIALOG(gw_applet->details_dialog));
	}
}

static void
on_speed_combo_changed (GtkDropDown     *combo,
                       GParamSpec *pspec,
                       NexarisWeatherPref *pref)
{
	NexarisWeatherApplet* gw_applet = pref->priv->applet;
	SpeedUnit new_unit, old_unit;
	gint selected = gtk_drop_down_get_selected (combo);

	g_return_if_fail(gw_applet != NULL);

	if (selected < 0)
		return;

	new_unit = (SpeedUnit) (selected + 2);
	old_unit = gw_applet->nexarisweather_pref.speed_unit;

	if (new_unit == old_unit)
	{
		return;
	}

	gw_applet->nexarisweather_pref.speed_unit = new_unit;

	g_settings_set_enum (gw_applet->settings, "speed-unit", new_unit);

	if (gw_applet->details_dialog)
	{
		nexarisweather_dialog_update(NexarisWEATHER_DIALOG(gw_applet->details_dialog));
	}
}

static void
on_pres_combo_changed (GtkDropDown     *combo,
                      GParamSpec *pspec,
                      NexarisWeatherPref *pref)
{
	NexarisWeatherApplet* gw_applet = pref->priv->applet;
	PressureUnit new_unit, old_unit;
	gint selected = gtk_drop_down_get_selected (combo);

	g_return_if_fail(gw_applet != NULL);

	if (selected < 0)
		return;

	new_unit = (PressureUnit) (selected + 2);
	old_unit = gw_applet->nexarisweather_pref.pressure_unit;

	if (new_unit == old_unit)
	{
		return;
	}

	gw_applet->nexarisweather_pref.pressure_unit = new_unit;

	g_settings_set_enum (gw_applet->settings, "pressure-unit", new_unit);

	if (gw_applet->details_dialog)
	{
		nexarisweather_dialog_update(NexarisWEATHER_DIALOG(gw_applet->details_dialog));
	}
}

static void
on_dist_combo_changed (GtkDropDown     *combo,
                      GParamSpec *pspec,
                      NexarisWeatherPref *pref)
{
	NexarisWeatherApplet* gw_applet = pref->priv->applet;
	DistanceUnit new_unit, old_unit;
	gint selected = gtk_drop_down_get_selected (combo);

	g_return_if_fail(gw_applet != NULL);

	if (selected < 0)
		return;

	new_unit = (DistanceUnit) (selected + 2);
	old_unit = gw_applet->nexarisweather_pref.distance_unit;

	if (new_unit == old_unit)
	{
		return;
	}

	gw_applet->nexarisweather_pref.distance_unit = new_unit;

	g_settings_set_enum (gw_applet->settings, "distance-unit", new_unit);

	if (gw_applet->details_dialog)
	{
		nexarisweather_dialog_update(NexarisWEATHER_DIALOG(gw_applet->details_dialog));
	}
}

static void
on_radar_toggled (GtkToggleButton *button,
                  NexarisWeatherPref *pref)
{
    NexarisWeatherApplet* gw_applet = pref->priv->applet;
    gboolean toggled;

    toggled = gtk_toggle_button_get_active(button);
    gw_applet->nexarisweather_pref.radar_enabled = toggled;
    g_settings_set_boolean (gw_applet->settings, "enable-radar-map", toggled);
    soft_set_sensitive(pref->priv->basic_radar_url_btn, toggled);

    if (toggled == FALSE || gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON (pref->priv->basic_radar_url_btn)) == TRUE)
    {
		soft_set_sensitive (pref->priv->basic_radar_url_hbox, toggled);
	}
}

static void
on_use_radar_url_toggled (GtkToggleButton *button,
                          NexarisWeatherPref *pref)
{
    NexarisWeatherApplet* gw_applet = pref->priv->applet;
    gboolean toggled;

    toggled = gtk_toggle_button_get_active(button);
    gw_applet->nexarisweather_pref.use_custom_radar_url = toggled;
    g_settings_set_boolean (gw_applet->settings, "use-custom-radar-url", toggled);
    soft_set_sensitive(pref->priv->basic_radar_url_hbox, toggled);
}

static gboolean
on_radar_url_changed  (GtkWidget       *widget,
                       GdkEventFocus   *event,
                       NexarisWeatherPref *pref)
{
	NexarisWeatherApplet* gw_applet = pref->priv->applet;
	gchar *text;

	text = gtk_editable_get_chars(GTK_EDITABLE(widget), 0, -1);

	if (gw_applet->nexarisweather_pref.radar)
	{
		g_free(gw_applet->nexarisweather_pref.radar);
	}

	if (text)
	{
		gw_applet->nexarisweather_pref.radar = g_strdup(text);
		g_free (text);
	}
	else
	{
		gw_applet->nexarisweather_pref.radar = NULL;
	}

	g_settings_set_string (gw_applet->settings, "radar", gw_applet->nexarisweather_pref.radar);

	return FALSE;
}

static void
on_show_notifications_toggled (GtkToggleButton *button,
                               NexarisWeatherPref *pref)
{
	NexarisWeatherApplet* gw_applet = pref->priv->applet;

	gboolean toggled = gtk_toggle_button_get_active(button);

	if (toggled != gw_applet->nexarisweather_pref.show_notifications)
	{
		/* sync with nexarisweather_pref struct */
		gw_applet->nexarisweather_pref.show_notifications = toggled;

		/* sync with gsettings */
		g_settings_set_boolean (gw_applet->settings, "show-notifications", toggled);
	}
}

static void
on_auto_update_toggled (GtkToggleButton *button,
                        NexarisWeatherPref *pref)
{
	NexarisWeatherApplet* gw_applet = pref->priv->applet;
	gboolean toggled;
	gint nxtSunEvent;

	toggled = gtk_toggle_button_get_active(button);
	gw_applet->nexarisweather_pref.update_enabled = toggled;
	soft_set_sensitive(pref->priv->basic_update_spin, toggled);
	g_settings_set_boolean (gw_applet->settings, "auto-update", toggled);

	if (gw_applet->timeout_tag > 0)
	{
		g_source_remove(gw_applet->timeout_tag);
	}

	if (gw_applet->suncalc_timeout_tag > 0)
	{
		g_source_remove(gw_applet->suncalc_timeout_tag);
	}

	if (gw_applet->nexarisweather_pref.update_enabled)
	{
		gw_applet->timeout_tag
			= g_timeout_add_seconds ((guint) gw_applet->nexarisweather_pref.update_interval,
		                                 timeout_cb, gw_applet);

		nxtSunEvent = weather_info_next_sun_event (gw_applet->nexarisweather_info);
		if (nxtSunEvent >= 0)
		{
			gw_applet->suncalc_timeout_tag
				= g_timeout_add_seconds ((guint) nxtSunEvent,
				                         suncalc_timeout_cb, gw_applet);
		}
	}
}

static void
on_update_interval_changed (GtkSpinButton   *button,
                            NexarisWeatherPref *pref)
{
	NexarisWeatherApplet* gw_applet = pref->priv->applet;

	gw_applet->nexarisweather_pref.update_interval = gtk_spin_button_get_value_as_int(button)*60;
	g_settings_set_int (gw_applet->settings, "auto-update-interval", gw_applet->nexarisweather_pref.update_interval);

	if (gw_applet->timeout_tag > 0)
	{
		g_source_remove(gw_applet->timeout_tag);
	}

	if (gw_applet->nexarisweather_pref.update_enabled)
	{
		gw_applet->timeout_tag
			= g_timeout_add_seconds ((guint) gw_applet->nexarisweather_pref.update_interval,
			                         timeout_cb, gw_applet);
	}
}

static GtkWidget* create_hig_category(GtkWidget* main_box, gchar* title)
{
	GtkWidget* vbox;
	GtkWidget* vbox2;
	GtkWidget* hbox;
	GtkWidget*label;
	gchar* tmp;

	vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 6);
	gtk_box_pack_start (GTK_BOX (main_box), vbox, FALSE, FALSE, 0);

	tmp = g_markup_printf_escaped ("<b>%s</b>", title);
	label = gtk_label_new (NULL);
	gtk_label_set_xalign (GTK_LABEL (label), 0.0);
	gtk_label_set_markup (GTK_LABEL (label), tmp);
	g_free (tmp);
	gtk_box_pack_start (GTK_BOX (vbox), label, TRUE, FALSE, 0);

	hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 0);
	gtk_box_pack_start (GTK_BOX (vbox), hbox, FALSE, FALSE, 0);

	label = gtk_label_new ("    ");
	gtk_box_pack_start (GTK_BOX (hbox), label, FALSE, FALSE, 0);

	vbox2 = gtk_box_new (GTK_ORIENTATION_VERTICAL, 6);
	gtk_box_pack_start (GTK_BOX (hbox), vbox2, TRUE, TRUE, 0);

	return vbox2;
}

static void
on_find_next_clicked (GtkButton       *button,
                      NexarisWeatherPref *pref)
{
	GtkEntry *entry;
	const gchar *location;
	gint current, start, index;

	entry = GTK_ENTRY (pref->priv->find_entry);
	location = gtk_entry_get_text (entry);

	current = gtk_single_selection_get_selected (pref->priv->selection);

	if (current >= 0)
		start = (current + 1) % (gint) pref->priv->n_locations;
	else
		start = 0;

	index = flat_find_location (pref, location, start);

	if (index >= 0)
	{
		gtk_widget_set_sensitive (pref->priv->find_next_btn, TRUE);
		select_flat_location (pref, index);
	}
	else
	{
		gtk_widget_set_sensitive (pref->priv->find_next_btn, FALSE);
	}
}

static void
find_entry_changed (GtkEditable     *entry,
                    NexarisWeatherPref *pref)
{
	const gchar *location = gtk_entry_get_text (GTK_ENTRY (entry));
	gint index = flat_find_location (pref, location, 0);

	if (index >= 0)
	{
		gtk_widget_set_sensitive (pref->priv->find_next_btn, TRUE);
		select_flat_location (pref, index);
	}
	else
	{
		gtk_widget_set_sensitive (pref->priv->find_next_btn, FALSE);
	}
}

static void
on_close_clicked (GtkButton *button, NexarisWeatherPref *pref)
{
	gtk_window_destroy (GTK_WINDOW (pref));
}

static void
help_cb(GtkWindow *window, NexarisWeatherPref* pref);

static void
on_help_clicked (GtkButton *button, NexarisWeatherPref *pref)
{
	help_cb (GTK_WINDOW (pref), pref);
}

static void
help_cb(GtkWindow *window, NexarisWeatherPref* pref)
{
	gint current_page;
	gchar *uri;
	GError* error = NULL;

	current_page = gtk_notebook_get_current_page (GTK_NOTEBOOK (pref->priv->notebook));
	uri = g_strdup_printf ("help:nexarisweather/nexarisweather-prefs#nexarisweather-%s", (current_page == 0) ? "metric" : "change-location");
	gtk_show_uri_on_window (window,
	                        uri,
	                        gtk_get_current_event_time (),
	                        &error);
	g_free (uri);

	if (error)
	{
		show_error (window, _("There was an error displaying help"), error->message);
		g_error_free (error);
		error = NULL;
	}
}

static void
nexarisweather_pref_create (NexarisWeatherPref* pref)
{
	GtkWidget* pref_basic_update_lbl;
	GtkWidget* pref_basic_update_hbox;
	GtkAdjustment* pref_basic_update_spin_adj;
	GtkWidget* pref_basic_update_sec_lbl;
	GtkWidget* pref_basic_note_lbl;
	GtkWidget* pref_loc_hbox;
		GtkWidget* scrolled_window;
	GtkWidget* label;
	GtkWidget* value_hbox;
	GtkWidget* tree_label;
	GtkWidget* pref_basic_vbox;
	GtkWidget* vbox;
	GtkWidget* frame;
	GtkWidget* temp_label;
	GtkWidget* temp_combo;
	GtkWidget* speed_label;
	GtkWidget* speed_combo;
	GtkWidget* pres_label;
	GtkWidget* pres_combo;
	GtkWidget* dist_label;
	GtkWidget* dist_combo;
	GtkWidget* unit_grid;
	GtkWidget* pref_find_label;
	GtkWidget* pref_find_hbox;
	GtkWidget* image;
	GtkWidget* content;
	GtkWidget* header;
	GtkWidget* close_button;
	GtkWidget* help_button;
	GtkWidget* radar_toggle_hbox;
	const gchar *temp_units[3];
	const gchar *speed_units[5];
	const gchar *pres_units[6];
	const gchar *dist_units[3];

	gtk_window_set_destroy_with_parent (GTK_WINDOW (pref), TRUE);
	gtk_window_set_title (GTK_WINDOW (pref), _("Weather Preferences"));
	gtk_window_set_resizable (GTK_WINDOW (pref), TRUE);
	gtk_window_set_default_size (GTK_WINDOW (pref), 520, 600);

	header = gtk_header_bar_new ();
		gtk_window_set_titlebar (GTK_WINDOW (pref), header);

	close_button = gtk_button_new_with_label (_("Close"));
	g_signal_connect (close_button, "clicked", G_CALLBACK (on_close_clicked), pref);
	help_button = gtk_button_new_with_label (_("Help"));
	g_signal_connect (help_button, "clicked", G_CALLBACK (on_help_clicked), pref);
	gtk_header_bar_pack_end (GTK_HEADER_BAR (header), close_button);
	gtk_header_bar_pack_end (GTK_HEADER_BAR (header), help_button);

	content = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_set_margin_start (content, 5);
	gtk_widget_set_margin_end (content, 5);
	gtk_widget_set_margin_top (content, 5);
	gtk_widget_set_margin_bottom (content, 5);
	gtk_window_set_child (GTK_WINDOW (pref), content);

	pref->priv->notebook = gtk_notebook_new ();
	gtk_box_pack_start (GTK_BOX (content), pref->priv->notebook, TRUE, TRUE, 0);

  /*
   * General settings page.
   */

	pref_basic_vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 18);
	gtk_widget_set_margin_start (pref_basic_vbox, 12);
	gtk_widget_set_margin_end (pref_basic_vbox, 12);
	gtk_widget_set_margin_top (pref_basic_vbox, 12);
	gtk_widget_set_margin_bottom (pref_basic_vbox, 12);
	gtk_notebook_append_page (GTK_NOTEBOOK (pref->priv->notebook), pref_basic_vbox, gtk_label_new (_("General")));

	pref->priv->basic_update_btn = gtk_check_button_new_with_mnemonic (_("_Automatically update every:"));
	gtk_widget_set_halign (pref->priv->basic_update_btn, GTK_ALIGN_START);
	gtk_widget_set_vexpand (pref->priv->basic_update_btn, TRUE);
	gtk_widget_set_visible (pref->priv->basic_update_btn, TRUE);

	if (!g_settings_is_writable (pref->priv->applet->settings, "auto-update"))
	{
		hard_set_sensitive (pref->priv->basic_update_btn, FALSE);
	}

	/*
	 * Units settings page.
	 */

	temp_label = gtk_label_new_with_mnemonic (_("_Temperature unit:"));
	gtk_label_set_use_markup (GTK_LABEL (temp_label), TRUE);
	gtk_label_set_justify (GTK_LABEL (temp_label), GTK_JUSTIFY_LEFT);
	gtk_label_set_xalign (GTK_LABEL (temp_label), 0.0);
	gtk_widget_set_visible (temp_label, TRUE);

	temp_units[0] = _("Kelvin");
	temp_units[1] = _("Celsius");
	temp_units[2] = _("Fahrenheit");
	temp_combo = gtk_drop_down_new (G_LIST_MODEL (gtk_string_list_new (temp_units)), NULL);
	pref->priv->basic_temp_combo = temp_combo;
	gtk_label_set_mnemonic_widget (GTK_LABEL (temp_label), temp_combo);
	gtk_widget_set_visible (temp_combo, TRUE);

	if ( ! g_settings_is_writable (pref->priv->applet->settings, "temperature-unit"))
	{
		hard_set_sensitive (pref->priv->basic_temp_combo, FALSE);
	}

	speed_label = gtk_label_new_with_mnemonic (_("_Wind speed unit:"));
	gtk_label_set_use_markup (GTK_LABEL (speed_label), TRUE);
	gtk_label_set_justify (GTK_LABEL (speed_label), GTK_JUSTIFY_LEFT);
	gtk_label_set_xalign (GTK_LABEL (speed_label), 0.0);
	gtk_widget_set_visible (speed_label, TRUE);

	speed_units[0] = _("m/s");
	speed_units[1] = _("km/h");
	speed_units[2] = _("mph");
	speed_units[3] = _("knots");
	speed_units[4] = _("Beaufort scale");
	speed_combo = gtk_drop_down_new (G_LIST_MODEL (gtk_string_list_new (speed_units)), NULL);
	pref->priv->basic_speed_combo = speed_combo;
	gtk_label_set_mnemonic_widget (GTK_LABEL (speed_label), speed_combo);
	gtk_widget_set_visible (speed_combo, TRUE);

	if (!g_settings_is_writable (pref->priv->applet->settings, "speed-unit"))
	{
		hard_set_sensitive (pref->priv->basic_speed_combo, FALSE);
	}

	pres_label = gtk_label_new_with_mnemonic (_("_Pressure unit:"));
	gtk_label_set_use_markup (GTK_LABEL (pres_label), TRUE);
	gtk_label_set_justify (GTK_LABEL (pres_label), GTK_JUSTIFY_LEFT);
	gtk_label_set_xalign (GTK_LABEL (pres_label), 0.0);
	gtk_widget_set_visible (pres_label, TRUE);

	pres_units[0] = _("kPa");
	pres_units[1] = _("hPa");
	pres_units[2] = _("mb");
	pres_units[3] = _("mmHg");
	pres_units[4] = _("inHg");
	pres_units[5] = _("atm");
	pres_combo = gtk_drop_down_new (G_LIST_MODEL (gtk_string_list_new (pres_units)), NULL);
	pref->priv->basic_pres_combo = pres_combo;
	gtk_label_set_mnemonic_widget (GTK_LABEL (pres_label), pres_combo);
	gtk_widget_set_visible (pres_combo, TRUE);

	if (!g_settings_is_writable(pref->priv->applet->settings, "pressure-unit"))
	{
		hard_set_sensitive(pref->priv->basic_pres_combo, FALSE);
	}

	dist_label = gtk_label_new_with_mnemonic (_("_Visibility unit:"));
	gtk_label_set_use_markup (GTK_LABEL (dist_label), TRUE);
	gtk_label_set_justify (GTK_LABEL (dist_label), GTK_JUSTIFY_LEFT);
	gtk_label_set_xalign (GTK_LABEL (dist_label), 0.0);
	gtk_widget_set_visible (dist_label, TRUE);

	dist_units[0] = _("meters");
	dist_units[1] = _("km");
	dist_units[2] = _("miles");
	dist_combo = gtk_drop_down_new (G_LIST_MODEL (gtk_string_list_new (dist_units)), NULL);
	pref->priv->basic_dist_combo = dist_combo;
	gtk_label_set_mnemonic_widget (GTK_LABEL (dist_label), dist_combo);
	gtk_widget_set_visible (dist_combo, TRUE);

	if ( ! g_settings_is_writable (pref->priv->applet->settings, "distance-unit"))
		hard_set_sensitive (pref->priv->basic_dist_combo, FALSE);

	unit_grid = gtk_grid_new ();
	gtk_grid_set_row_spacing(GTK_GRID(unit_grid), 6);
	gtk_grid_set_column_spacing(GTK_GRID(unit_grid), 12);
	gtk_widget_set_halign (temp_label, GTK_ALIGN_START);
	gtk_grid_attach(GTK_GRID(unit_grid), temp_label, 0, 0, 1, 1);
	gtk_grid_attach(GTK_GRID(unit_grid), temp_combo,  1, 0, 1, 1);
	gtk_widget_set_halign (speed_label, GTK_ALIGN_START);
	gtk_grid_attach(GTK_GRID(unit_grid), speed_label, 0, 1, 1, 1);
	gtk_grid_attach(GTK_GRID(unit_grid), speed_combo, 1, 1, 1, 1);
	gtk_widget_set_halign (pres_label, GTK_ALIGN_START);
	gtk_grid_attach(GTK_GRID(unit_grid), pres_label, 0, 2, 1, 1);
	gtk_grid_attach(GTK_GRID(unit_grid), pres_combo,  1, 2, 1, 1);
	gtk_widget_set_halign (dist_label, GTK_ALIGN_START);
	gtk_grid_attach(GTK_GRID(unit_grid), dist_label, 0, 3, 1, 1);
	gtk_grid_attach(GTK_GRID(unit_grid), dist_combo,  1, 3, 1, 1);
	gtk_widget_set_visible (unit_grid, TRUE);

	#ifdef RADARMAP
		pref->priv->basic_radar_btn = gtk_check_button_new_with_mnemonic (_("Enable _radar map"));
		gtk_widget_set_visible (pref->priv->basic_radar_btn, TRUE);

		if (!g_settings_is_writable (pref->priv->applet->settings, "enable-radar-map"))
		{
			hard_set_sensitive(pref->priv->basic_radar_btn, FALSE);
		}

		radar_toggle_hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 12);
		gtk_widget_set_visible (radar_toggle_hbox, TRUE);

		label = gtk_label_new ("    ");
		gtk_widget_set_visible (label, TRUE);
		gtk_box_pack_start (GTK_BOX (radar_toggle_hbox), label, FALSE, FALSE, 0);

		pref->priv->basic_radar_url_btn = gtk_check_button_new_with_mnemonic (_("Use _custom address for radar map"));
		gtk_widget_set_visible (pref->priv->basic_radar_url_btn, TRUE);
		gtk_box_pack_start (GTK_BOX (radar_toggle_hbox), pref->priv->basic_radar_url_btn, FALSE, FALSE, 0);

		if ( ! g_settings_is_writable (pref->priv->applet->settings, "use-custom-radar-url"))
		{
			hard_set_sensitive (pref->priv->basic_radar_url_btn, FALSE);
		}

		pref->priv->basic_radar_url_hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 12);
		gtk_widget_set_visible (pref->priv->basic_radar_url_hbox, TRUE);

		label = gtk_label_new ("    ");
		gtk_widget_set_visible (label, TRUE);
		gtk_box_pack_start (GTK_BOX (pref->priv->basic_radar_url_hbox), label, FALSE, FALSE, 0);
		label = gtk_label_new_with_mnemonic (_("A_ddress:"));
		gtk_widget_set_visible (label, TRUE);
		gtk_box_pack_start (GTK_BOX (pref->priv->basic_radar_url_hbox), label, FALSE, FALSE, 0);
		pref->priv->basic_radar_url_entry = gtk_entry_new ();
		gtk_label_set_mnemonic_widget (GTK_LABEL (label), pref->priv->basic_radar_url_entry);
		gtk_widget_set_visible (pref->priv->basic_radar_url_entry, TRUE);
		gtk_box_pack_start (GTK_BOX (pref->priv->basic_radar_url_hbox), pref->priv->basic_radar_url_entry, TRUE, TRUE, 0);

		if ( ! g_settings_is_writable (pref->priv->applet->settings, "radar"))
		{
			hard_set_sensitive (pref->priv->basic_radar_url_entry, FALSE);
		}
	#endif /* RADARMAP */

#ifdef HAVE_LIBNOTIFY
	/* setup show-notifications button */
	pref->priv->basic_show_notifications_btn = gtk_check_button_new_with_mnemonic (_("Show _notifications"));

	if (!g_settings_is_writable (pref->priv->applet->settings, "show-notifications"))
	{
		hard_set_sensitive (pref->priv->basic_show_notifications_btn, FALSE);
	}
#endif

	frame = create_hig_category (pref_basic_vbox, _("Update"));

	pref_basic_update_hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 12);

	pref_basic_update_lbl = gtk_label_new_with_mnemonic (_("_Automatically update every:"));
	gtk_widget_set_visible (pref_basic_update_lbl, TRUE);

	gtk_widget_set_visible (pref_basic_update_hbox, TRUE);

	pref_basic_update_spin_adj = gtk_adjustment_new (30, 1, 3600, 5, 25, 1);
	pref->priv->basic_update_spin = gtk_spin_button_new (pref_basic_update_spin_adj, 1, 0);
	gtk_widget_set_visible (pref->priv->basic_update_spin, TRUE);

	gtk_spin_button_set_numeric (GTK_SPIN_BUTTON (pref->priv->basic_update_spin), TRUE);
	gtk_spin_button_set_update_policy (GTK_SPIN_BUTTON (pref->priv->basic_update_spin), GTK_UPDATE_IF_VALID);

	pref_basic_update_sec_lbl = gtk_label_new (_("minutes"));
	gtk_label_set_mnemonic_widget (GTK_LABEL (pref_basic_update_sec_lbl),
				       pref->priv->basic_update_spin);
	gtk_widget_set_visible (pref_basic_update_sec_lbl, TRUE);

	if ( ! g_settings_is_writable (pref->priv->applet->settings, "auto-update-interval"))
	{
		hard_set_sensitive (pref->priv->basic_update_spin, FALSE);
		hard_set_sensitive (pref_basic_update_sec_lbl, FALSE);
	}

	value_hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);

	gtk_box_pack_start (GTK_BOX (pref_basic_update_hbox), pref->priv->basic_update_btn, FALSE, TRUE, 0);
	gtk_box_pack_start (GTK_BOX (pref_basic_update_hbox), value_hbox, FALSE, FALSE, 0);
	gtk_box_pack_start (GTK_BOX (value_hbox), pref->priv->basic_update_spin, FALSE, FALSE, 0);
	gtk_box_pack_start (GTK_BOX (value_hbox), pref_basic_update_sec_lbl, FALSE, FALSE, 0);

	gtk_box_pack_start (GTK_BOX (frame), pref_basic_update_hbox, FALSE, FALSE, 0);

	frame = create_hig_category (pref_basic_vbox, _("Display"));

	vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 6);

	gtk_box_pack_start (GTK_BOX (vbox), unit_grid, TRUE, TRUE, 0);

	#ifdef RADARMAP
		gtk_box_pack_start (GTK_BOX (vbox), pref->priv->basic_radar_btn, TRUE, TRUE, 0);
		gtk_box_pack_start (GTK_BOX (vbox), radar_toggle_hbox, TRUE, TRUE, 0);
		gtk_box_pack_start (GTK_BOX (vbox), pref->priv->basic_radar_url_hbox, TRUE, TRUE, 0);
	#endif /* RADARMAP */

#ifdef HAVE_LIBNOTIFY
		gtk_box_pack_start (GTK_BOX (vbox), pref->priv->basic_show_notifications_btn, TRUE, TRUE, 0);
#endif

	gtk_box_pack_start (GTK_BOX (frame), vbox, TRUE, TRUE, 0);

	pref_basic_note_lbl = gtk_label_new (_("General"));
	gtk_widget_set_visible (pref_basic_note_lbl, TRUE);
	gtk_notebook_set_tab_label (GTK_NOTEBOOK (pref->priv->notebook), 0, pref_basic_note_lbl);

  /*
   * Location page.
   */
	pref_loc_hbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 6);
	gtk_widget_set_margin_start (pref_loc_hbox, 12);
	gtk_widget_set_margin_end (pref_loc_hbox, 12);
	gtk_widget_set_margin_top (pref_loc_hbox, 12);
	gtk_widget_set_margin_bottom (pref_loc_hbox, 12);
	gtk_notebook_append_page (GTK_NOTEBOOK (pref->priv->notebook), pref_loc_hbox, gtk_label_new (_("Location")));

	tree_label = gtk_label_new_with_mnemonic (_("_Select a location:"));
	gtk_label_set_xalign (GTK_LABEL (tree_label), 0.0);
	gtk_box_pack_start (GTK_BOX (pref_loc_hbox), tree_label, FALSE, FALSE, 0);

	scrolled_window = gtk_scrolled_window_new (NULL, NULL);
	gtk_scrolled_window_set_policy (GTK_SCROLLED_WINDOW (scrolled_window), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);

	pref->priv->tree = gtk_list_view_new (NULL, NULL);
	gtk_label_set_mnemonic_widget (GTK_LABEL (tree_label), GTK_WIDGET (pref->priv->tree));
	gtk_container_add (GTK_CONTAINER (scrolled_window), pref->priv->tree);
	gtk_widget_set_visible (pref->priv->tree, TRUE);
	gtk_widget_set_visible (scrolled_window, TRUE);
	gtk_box_pack_start (GTK_BOX (pref_loc_hbox), scrolled_window, TRUE, TRUE, 0);
	load_locations(pref);

	pref_find_hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
	pref_find_label = gtk_label_new (_("_Find:"));
	gtk_label_set_use_underline (GTK_LABEL (pref_find_label), TRUE);

	pref->priv->find_entry = gtk_entry_new ();
	gtk_label_set_mnemonic_widget (GTK_LABEL (pref_find_label), pref->priv->find_entry);

	pref->priv->find_next_btn = gtk_button_new_with_mnemonic (_("Find _Next"));
	gtk_widget_set_sensitive (pref->priv->find_next_btn, FALSE);

	image = gtk_image_new_from_icon_name ("edit-find", GTK_ICON_SIZE_BUTTON);
	gtk_button_set_image (GTK_BUTTON (pref->priv->find_next_btn), image);

	gtk_box_pack_start (GTK_BOX (pref_find_hbox), pref_find_label, FALSE, FALSE, 0);
	gtk_box_pack_start (GTK_BOX (pref_find_hbox), pref->priv->find_entry, TRUE, TRUE, 0);
	gtk_box_pack_start (GTK_BOX (pref_find_hbox), pref->priv->find_next_btn, FALSE, FALSE, 0);

	gtk_box_pack_start (GTK_BOX (pref_loc_hbox), pref_find_hbox, FALSE, FALSE, 0);

	if ( ! g_settings_is_writable (pref->priv->applet->settings, "location0"))
	{
		hard_set_sensitive (scrolled_window, FALSE);
	}

	nexarisweather_pref_set_accessibility (pref);
	gtk_label_set_mnemonic_widget (GTK_LABEL (pref_basic_update_sec_lbl), pref->priv->basic_update_spin);

    /* Set the initial values */
    update_dialog (pref);

    /* signals */
    g_signal_connect (temp_combo,  "notify::selected", G_CALLBACK (on_temp_combo_changed), pref);
    g_signal_connect (speed_combo, "notify::selected", G_CALLBACK (on_speed_combo_changed), pref);
    g_signal_connect (dist_combo,  "notify::selected", G_CALLBACK (on_dist_combo_changed), pref);
    g_signal_connect (pres_combo,  "notify::selected", G_CALLBACK (on_pres_combo_changed), pref);
    g_signal_connect (pref->priv->basic_update_btn, "toggled", G_CALLBACK (on_auto_update_toggled), pref);
#ifdef RADARMAP
    g_signal_connect (pref->priv->basic_radar_btn, "toggled", G_CALLBACK (on_radar_toggled), pref);
    g_signal_connect (pref->priv->basic_radar_url_btn, "toggled", G_CALLBACK (on_use_radar_url_toggled), pref);
    g_signal_connect (pref->priv->basic_radar_url_entry, "focus-out-event", G_CALLBACK (on_radar_url_changed), pref);
#endif /* RADARMAP */
#ifdef HAVE_LIBNOTIFY
    g_signal_connect (pref->priv->basic_show_notifications_btn, "toggled", G_CALLBACK (on_show_notifications_toggled), pref);
#endif
    g_signal_connect (pref->priv->find_next_btn, "clicked", G_CALLBACK (on_find_next_clicked), pref);
    g_signal_connect (pref->priv->find_entry, "changed", G_CALLBACK (find_entry_changed), pref);
    if (pref->priv->selection != NULL)
        g_signal_connect (pref->priv->selection, "notify::selected", G_CALLBACK (on_row_selected), pref);
    else
        gtk_widget_set_sensitive (pref->priv->find_next_btn, FALSE);

    g_signal_connect (pref->priv->basic_update_spin, "value-changed", G_CALLBACK (on_update_interval_changed), pref);
}

static void nexarisweather_pref_set_property(GObject* object, guint prop_id, const GValue* value, GParamSpec *pspec)
{
    NexarisWeatherPref* pref = NexarisWEATHER_PREF(object);

    switch (prop_id) {
        case PROP_NexarisWEATHER_APPLET:
            pref->priv->applet = g_value_get_pointer(value);
            break;
        default:
            G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
            break;
    }
}

static void nexarisweather_pref_get_property(GObject* object, guint prop_id, GValue* value, GParamSpec* pspec)
{
    NexarisWeatherPref* pref = NexarisWEATHER_PREF(object);

    switch (prop_id) {
        case PROP_NexarisWEATHER_APPLET:
            g_value_set_pointer(value, pref->priv->applet);
            break;
        default:
            G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
            break;
    }
}

static void nexarisweather_pref_init(NexarisWeatherPref* self)
{
	self->priv = nexarisweather_pref_get_instance_private(self);
}

static GObject*
nexarisweather_pref_constructor (GType                  type,
                              guint                  n_construct_params,
                              GObjectConstructParam *construct_params)
{
    GObject *object;
    NexarisWeatherPref *self;

    object = G_OBJECT_CLASS (nexarisweather_pref_parent_class)->constructor(type, n_construct_params, construct_params);
    self = NexarisWEATHER_PREF (object);

    nexarisweather_pref_create (self);

    return object;
}

GtkWidget* nexarisweather_pref_new(NexarisWeatherApplet* applet)
{
    return g_object_new(NexarisWEATHER_TYPE_PREF, "nexarisweather-applet", applet, NULL);
}

static void nexarisweather_pref_finalize(GObject* object)
{
	NexarisWeatherPref* self = NexarisWEATHER_PREF(object);

	if (self->priv->tree != NULL)
		gtk_list_view_set_model (GTK_LIST_VIEW (self->priv->tree), NULL);

	if (self->priv->selection != NULL)
		g_object_unref (self->priv->selection);

	if (self->priv->location_strings != NULL)
		g_object_unref (self->priv->location_strings);

	if (self->priv->world != NULL)
		nexarisweather_location_unref (self->priv->world);

	g_free (self->priv->locations);

	G_OBJECT_CLASS(nexarisweather_pref_parent_class)->finalize(object);
}

static void nexarisweather_pref_class_init(NexarisWeatherPrefClass* klass)
{
    GObjectClass* object_class = G_OBJECT_CLASS(klass);

    nexarisweather_pref_parent_class = g_type_class_peek_parent(klass);

    object_class->set_property = nexarisweather_pref_set_property;
    object_class->get_property = nexarisweather_pref_get_property;
    object_class->constructor = nexarisweather_pref_constructor;
    object_class->finalize = nexarisweather_pref_finalize;

    /* This becomes an OBJECT property when NexarisWeatherApplet is redone */
    g_object_class_install_property(object_class, PROP_NexarisWEATHER_APPLET, g_param_spec_pointer("nexarisweather-applet", "NexarisWeather Applet", "The NexarisWeather Applet", G_PARAM_READWRITE | G_PARAM_CONSTRUCT_ONLY));
}