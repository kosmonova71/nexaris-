/* stub.c - GTK4 stub implementation of libmateweather
 *
 * The real libmateweather is GTK3-only (GtkTreeModel/GtkEntryCompletion
 * usage in its widgets). This file provides compile-only stub
 * implementations of the public API so GTK4 consumers can link.
 * No real weather data is fetched; all queries report invalid.
 *
 * Copyright (C) 2026 MATE Developers
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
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

#include <glib.h>
#include <gdk-pixbuf/gdk-pixbuf.h>
#include <gtk/gtk.h>
#include <gio/gio.h>

#define MATEWEATHER_I_KNOW_THIS_IS_UNSTABLE
#include <libmateweather/weather.h>
#include <libmateweather/mateweather-location.h>
#include <libmateweather/mateweather-timezone.h>
#include <libmateweather/location-entry.h>
#include <libmateweather/timezone-menu.h>
#include <libmateweather/mateweather-prefs.h>

/* ------------------------------------------------------------------ */
/* WeatherLocation (plain struct, defined in weather.h)                */
/* ------------------------------------------------------------------ */

static void
weather_location_init_fields (WeatherLocation *location,
			      const gchar     *trans_name,
			      const gchar     *code,
			      const gchar     *zone,
			      const gchar     *radar,
			      const gchar     *coordinates,
			      const gchar     *country_code,
			      const gchar     *tz_hint)
{
	location->name = g_strdup (trans_name);
	location->code = g_strdup (code);
	location->zone = g_strdup (zone);
	location->radar = g_strdup (radar);
	location->coordinates = g_strdup (coordinates);
	location->country_code = g_strdup (country_code);
	location->tz_hint = g_strdup (tz_hint);
	location->zone_valid = FALSE;
	location->latlon_valid = FALSE;
	location->latitude = 0;
	location->longitude = 0;
}

WeatherLocation *
weather_location_new (const gchar *trans_name,
		      const gchar *code,
		      const gchar *zone,
		      const gchar *radar,
		      const gchar *coordinates,
		      const gchar *country_code,
		      const gchar *tz_hint)
{
	WeatherLocation *location;

	location = g_new0 (WeatherLocation, 1);
	weather_location_init_fields (location, trans_name, code, zone,
				      radar, coordinates, country_code, tz_hint);
	return location;
}

WeatherLocation *
weather_location_clone (const WeatherLocation *location)
{
	WeatherLocation *clone;

	clone = g_new0 (WeatherLocation, 1);
	weather_location_init_fields (clone, location->name, location->code,
				      location->zone, location->radar,
				      location->coordinates, location->country_code,
				      location->tz_hint);
	clone->zone_valid = location->zone_valid;
	clone->latlon_valid = location->latlon_valid;
	clone->latitude = location->latitude;
	clone->longitude = location->longitude;
	return clone;
}

void
weather_location_free (WeatherLocation *location)
{
	if (location == NULL)
		return;
	g_free (location->name);
	g_free (location->code);
	g_free (location->zone);
	g_free (location->radar);
	g_free (location->coordinates);
	g_free (location->country_code);
	g_free (location->tz_hint);
	g_free (location);
}

gboolean
weather_location_equal (const WeatherLocation *location1,
			const WeatherLocation *location2)
{
	if (location1 == location2)
		return TRUE;
	if (location1 == NULL || location2 == NULL)
		return FALSE;
	return g_strcmp0 (location1->code, location2->code) == 0;
}

/* ------------------------------------------------------------------ */
/* WeatherInfo (opaque in weather.h)                                   */
/* ------------------------------------------------------------------ */

struct _WeatherInfo
{
	WeatherLocation *location;
	WeatherPrefs     prefs;
};

WeatherInfo *
_weather_info_fill (WeatherInfo       *info,
		    WeatherLocation   *location,
		    const WeatherPrefs *prefs,
		    WeatherInfoFunc     cb,
		    gpointer            data)
{
	if (info == NULL) {
		info = g_new0 (WeatherInfo, 1);
		info->location = location ? weather_location_clone (location) : NULL;
	} else if (location != NULL) {
		weather_location_free (info->location);
		info->location = weather_location_clone (location);
	}
	if (prefs)
		info->prefs = *prefs;
	return info;
}

void
weather_info_abort (WeatherInfo *info)
{
}

WeatherInfo *
weather_info_clone (const WeatherInfo *info)
{
	WeatherInfo *clone;

	clone = g_new0 (WeatherInfo, 1);
	clone->location = info->location ? weather_location_clone (info->location) : NULL;
	clone->prefs = info->prefs;
	return clone;
}

void
weather_info_free (WeatherInfo *info)
{
	if (info == NULL)
		return;
	weather_location_free (info->location);
	g_free (info);
}

gboolean
weather_info_is_valid (WeatherInfo *info)
{
	return FALSE;
}

gboolean
weather_info_network_error (WeatherInfo *info)
{
	return FALSE;
}

void
weather_info_to_metric (WeatherInfo *info)
{
}

void
weather_info_to_imperial (WeatherInfo *info)
{
}

const WeatherLocation *
weather_info_get_location (WeatherInfo *info)
{
	return info ? info->location : NULL;
}

const gchar *
weather_info_get_location_name (WeatherInfo *info)
{
	return "";
}

const gchar *
weather_info_get_update (WeatherInfo *info)
{
	return "";
}

const gchar *
weather_info_get_sky (WeatherInfo *info)
{
	return "";
}

const gchar *
weather_info_get_conditions (WeatherInfo *info)
{
	return "";
}

const gchar *
weather_info_get_temp (WeatherInfo *info)
{
	return "";
}

const gchar *
weather_info_get_temp_min (WeatherInfo *info)
{
	return "";
}

const gchar *
weather_info_get_temp_max (WeatherInfo *info)
{
	return "";
}

const gchar *
weather_info_get_dew (WeatherInfo *info)
{
	return "";
}

const gchar *
weather_info_get_humidity (WeatherInfo *info)
{
	return "";
}

const gchar *
weather_info_get_wind (WeatherInfo *info)
{
	return "";
}

const gchar *
weather_info_get_pressure (WeatherInfo *info)
{
	return "";
}

const gchar *
weather_info_get_visibility (WeatherInfo *info)
{
	return "";
}

const gchar *
weather_info_get_apparent (WeatherInfo *info)
{
	return "";
}

const gchar *
weather_info_get_sunrise (WeatherInfo *info)
{
	return "";
}

const gchar *
weather_info_get_sunset (WeatherInfo *info)
{
	return "";
}

const gchar *
weather_info_get_forecast (WeatherInfo *info)
{
	return "";
}

GSList *
weather_info_get_forecast_list (WeatherInfo *info)
{
	return NULL;
}

GdkPixbufAnimation *
weather_info_get_radar (WeatherInfo *info)
{
	return NULL;
}

const gchar *
weather_info_get_temp_summary (WeatherInfo *info)
{
	return "";
}

gchar *
weather_info_get_weather_summary (WeatherInfo *info)
{
	return g_strdup ("");
}

const gchar *
weather_info_get_icon_name (WeatherInfo *info)
{
	return "";
}

gint
weather_info_next_sun_event (WeatherInfo *info)
{
	return 0;
}

gboolean
weather_info_get_value_update (WeatherInfo *info, time_t *value)
{
	return FALSE;
}

gboolean
weather_info_get_value_sky (WeatherInfo *info, WeatherSky *sky)
{
	return FALSE;
}

gboolean
weather_info_get_value_conditions (WeatherInfo                 *info,
				   WeatherConditionPhenomenon  *phenomenon,
				   WeatherConditionQualifier   *qualifier)
{
	return FALSE;
}

gboolean
weather_info_get_value_temp (WeatherInfo *info, TempUnit unit, gdouble *value)
{
	return FALSE;
}

gboolean
weather_info_get_value_temp_min (WeatherInfo *info, TempUnit unit, gdouble *value)
{
	return FALSE;
}

gboolean
weather_info_get_value_temp_max (WeatherInfo *info, TempUnit unit, gdouble *value)
{
	return FALSE;
}

gboolean
weather_info_get_value_dew (WeatherInfo *info, TempUnit unit, gdouble *value)
{
	return FALSE;
}

gboolean
weather_info_get_value_apparent (WeatherInfo *info, TempUnit unit, gdouble *value)
{
	return FALSE;
}

gboolean
weather_info_get_value_wind (WeatherInfo      *info,
			     SpeedUnit          unit,
			     gdouble           *speed,
			     WeatherWindDirection *direction)
{
	return FALSE;
}

gboolean
weather_info_get_value_pressure (WeatherInfo *info, PressureUnit unit, gdouble *value)
{
	return FALSE;
}

gboolean
weather_info_get_value_visibility (WeatherInfo *info, DistanceUnit unit, gdouble *value)
{
	return FALSE;
}

gboolean
weather_info_get_value_sunrise (WeatherInfo *info, time_t *value)
{
	return FALSE;
}

gboolean
weather_info_get_value_sunset (WeatherInfo *info, time_t *value)
{
	return FALSE;
}

gboolean
weather_info_get_value_moonphase (WeatherInfo       *info,
				  WeatherMoonPhase  *value,
				  WeatherMoonLatitude *lat)
{
	return FALSE;
}

gboolean
weather_info_get_upcoming_moonphases (WeatherInfo *info, time_t *phases)
{
	return FALSE;
}

/* ------------------------------------------------------------------ */
/* MateWeatherTimezone (boxed)                                         */
/* ------------------------------------------------------------------ */

struct _MateWeatherTimezone
{
	char   *id;
	char   *name;
	int     offset;
	gboolean has_dst;
	int     dst_offset;
	int     ref_count;
};

static MateWeatherTimezone *
mateweather_timezone_new_internal (const char *id,
				   const char *name,
				   int         offset,
				   gboolean    has_dst,
				   int         dst_offset)
{
	MateWeatherTimezone *zone;

	zone = g_slice_new0 (MateWeatherTimezone);
	zone->ref_count = 1;
	zone->id = g_strdup (id);
	zone->name = g_strdup (name);
	zone->offset = offset;
	zone->has_dst = has_dst;
	zone->dst_offset = dst_offset;
	return zone;
}

GType
mateweather_timezone_get_type (void)
{
	static gsize initialization_value = 0;

	if (g_once_init_enter (&initialization_value)) {
		GType type = g_boxed_type_register_static (
			g_intern_static_string ("MateWeatherTimezone"),
			(GBoxedCopyFunc) mateweather_timezone_ref,
			(GBoxedFreeFunc) mateweather_timezone_unref);
		g_once_init_leave (&initialization_value, type);
	}
	return initialization_value;
}

const char *
mateweather_timezone_get_name (MateWeatherTimezone *zone)
{
	return zone ? zone->name : NULL;
}

const char *
mateweather_timezone_get_tzid (MateWeatherTimezone *zone)
{
	return zone ? zone->id : NULL;
}

int
mateweather_timezone_get_offset (MateWeatherTimezone *zone)
{
	return zone ? zone->offset : 0;
}

gboolean
mateweather_timezone_has_dst (MateWeatherTimezone *zone)
{
	return zone ? zone->has_dst : FALSE;
}

int
mateweather_timezone_get_dst_offset (MateWeatherTimezone *zone)
{
	return zone ? zone->dst_offset : 0;
}

MateWeatherTimezone *
mateweather_timezone_ref (MateWeatherTimezone *zone)
{
	if (zone)
		zone->ref_count++;
	return zone;
}

void
mateweather_timezone_unref (MateWeatherTimezone *zone)
{
	if (zone == NULL)
		return;
	if (--zone->ref_count <= 0) {
		g_free (zone->id);
		g_free (zone->name);
		g_slice_free (MateWeatherTimezone, zone);
	}
}

MateWeatherTimezone *
mateweather_timezone_get_utc (void)
{
	return mateweather_timezone_new_internal ("GMT", "Greenwich Mean Time", 0, FALSE, 0);
}

/* ------------------------------------------------------------------ */
/* MateWeatherLocation (boxed)                                         */
/* ------------------------------------------------------------------ */

struct _MateWeatherLocation
{
	char                     *name;
	char                     *sort_name;
	MateWeatherLocationLevel  level;
	MateWeatherLocation      *parent;
	gboolean                  has_coords;
	double                    latitude;
	double                    longitude;
	char                     *country;
	MateWeatherTimezone      *zone;
	MateWeatherTimezone     **zones;
	char                     *code;
	WeatherInfo              *weather;
	int                       ref_count;
};

GType
mateweather_location_get_type (void)
{
	static gsize initialization_value = 0;

	if (g_once_init_enter (&initialization_value)) {
		GType type = g_boxed_type_register_static (
			g_intern_static_string ("MateWeatherLocation"),
			(GBoxedCopyFunc) mateweather_location_ref,
			(GBoxedFreeFunc) mateweather_location_unref);
		g_once_init_leave (&initialization_value, type);
	}
	return initialization_value;
}

MateWeatherLocation *
mateweather_location_new_world (gboolean use_regions)
{
	MateWeatherLocation *loc;

	loc = g_slice_new0 (MateWeatherLocation);
	loc->ref_count = 1;
	loc->name = g_strdup ("World");
	loc->sort_name = g_strdup ("World");
	loc->level = MATEWEATHER_LOCATION_WORLD;
	loc->has_coords = FALSE;
	loc->latitude = 0;
	loc->longitude = 0;
	return loc;
}

MateWeatherLocation *
mateweather_location_ref (MateWeatherLocation *loc)
{
	if (loc)
		loc->ref_count++;
	return loc;
}

void
mateweather_location_unref (MateWeatherLocation *loc)
{
	if (loc == NULL)
		return;
	if (--loc->ref_count <= 0) {
		g_free (loc->name);
		g_free (loc->sort_name);
		g_free (loc->country);
		g_free (loc->code);
		mateweather_timezone_unref (loc->zone);
		if (loc->zones) {
			int i;
			for (i = 0; loc->zones[i]; i++)
				mateweather_timezone_unref (loc->zones[i]);
			g_free (loc->zones);
		}
		weather_info_free (loc->weather);
		if (loc->parent)
			mateweather_location_unref (loc->parent);
		g_slice_free (MateWeatherLocation, loc);
	}
}

const char *
mateweather_location_get_name (MateWeatherLocation *loc)
{
	return loc ? loc->name : NULL;
}

const char *
mateweather_location_get_sort_name (MateWeatherLocation *loc)
{
	return loc ? loc->sort_name : NULL;
}

MateWeatherLocationLevel
mateweather_location_get_level (MateWeatherLocation *loc)
{
	return loc ? loc->level : MATEWEATHER_LOCATION_WORLD;
}

MateWeatherLocation *
mateweather_location_get_parent (MateWeatherLocation *loc)
{
	return loc ? loc->parent : NULL;
}

MateWeatherLocation **
mateweather_location_get_children (MateWeatherLocation *loc)
{
	return NULL;
}

void
mateweather_location_free_children (MateWeatherLocation  *loc,
				    MateWeatherLocation **children)
{
}

gboolean
mateweather_location_has_coords (MateWeatherLocation *loc)
{
	return loc ? loc->has_coords : FALSE;
}

void
mateweather_location_get_coords (MateWeatherLocation *loc,
				 double          *latitude,
				 double          *longitude)
{
	if (latitude)
		*latitude = loc ? loc->latitude : 0;
	if (longitude)
		*longitude = loc ? loc->longitude : 0;
}

double
mateweather_location_get_distance (MateWeatherLocation *loc,
				   MateWeatherLocation *loc2)
{
	return 0;
}

const char *
mateweather_location_get_country (MateWeatherLocation *loc)
{
	return loc ? loc->country : NULL;
}

MateWeatherTimezone *
mateweather_location_get_timezone (MateWeatherLocation *loc)
{
	return loc ? loc->zone : NULL;
}

MateWeatherTimezone **
mateweather_location_get_timezones (MateWeatherLocation *loc)
{
	return loc ? loc->zones : NULL;
}

void
mateweather_location_free_timezones (MateWeatherLocation  *loc,
				     MateWeatherTimezone **zones)
{
}

const char *
mateweather_location_get_code (MateWeatherLocation *loc)
{
	return loc ? loc->code : NULL;
}

char *
mateweather_location_get_city_name (MateWeatherLocation *loc)
{
	return g_strdup (loc && loc->name ? loc->name : "");
}

WeatherInfo *
mateweather_location_get_weather (MateWeatherLocation *loc)
{
	return loc ? loc->weather : NULL;
}

/* ------------------------------------------------------------------ */
/* MateWeatherLocationEntry (GtkEntry subclass)                        */
/* ------------------------------------------------------------------ */

G_DEFINE_TYPE (MateWeatherLocationEntry, mateweather_location_entry, GTK_TYPE_ENTRY)

static void
mateweather_location_entry_init (MateWeatherLocationEntry *entry)
{
}

static void
mateweather_location_entry_class_init (MateWeatherLocationEntryClass *klass)
{
}

GtkWidget *
mateweather_location_entry_new (MateWeatherLocation *top)
{
	MateWeatherLocationEntry *entry;

	entry = g_object_new (MATEWEATHER_TYPE_LOCATION_ENTRY, NULL);
	entry->top = top ? mateweather_location_ref (top) : NULL;
	return GTK_WIDGET (entry);
}

void
mateweather_location_entry_set_location (MateWeatherLocationEntry *entry,
					 MateWeatherLocation      *loc)
{
	if (entry->location)
		mateweather_location_unref (entry->location);
	entry->location = loc ? mateweather_location_ref (loc) : NULL;
	entry->custom_text = FALSE;
	if (loc && loc->name)
		gtk_editable_set_text (GTK_EDITABLE (entry), loc->name);
}

MateWeatherLocation *
mateweather_location_entry_get_location (MateWeatherLocationEntry *entry)
{
	return entry->location;
}

gboolean
mateweather_location_entry_has_custom_text (MateWeatherLocationEntry *entry)
{
	return entry->custom_text;
}

gboolean
mateweather_location_entry_set_city (MateWeatherLocationEntry *entry,
				     const char            *city_name,
				     const char            *code)
{
	if (city_name)
		gtk_editable_set_text (GTK_EDITABLE (entry), city_name);
	return TRUE;
}

/* ------------------------------------------------------------------ */
/* MateWeatherTimezoneMenu (GtkComboBox subclass)                      */
/* ------------------------------------------------------------------ */

G_DEFINE_TYPE (MateWeatherTimezoneMenu, mateweather_timezone_menu, GTK_TYPE_COMBO_BOX)

static void
mateweather_timezone_menu_init (MateWeatherTimezoneMenu *menu)
{
}

static void
mateweather_timezone_menu_class_init (MateWeatherTimezoneMenuClass *klass)
{
}

GtkWidget *
mateweather_timezone_menu_new (MateWeatherLocation *top)
{
	return GTK_WIDGET (g_object_new (MATEWEATHER_TYPE_TIMEZONE_MENU, NULL));
}

void
mateweather_timezone_menu_set_tzid (MateWeatherTimezoneMenu *menu,
				    const char           *tzid)
{
	g_free (menu->zone ? menu->zone->id : NULL);
	if (tzid) {
		if (menu->zone == NULL)
			menu->zone = mateweather_timezone_new_internal (tzid, tzid, 0, FALSE, 0);
		else {
			g_free (menu->zone->id);
			menu->zone->id = g_strdup (tzid);
		}
	}
}

const char *
mateweather_timezone_menu_get_tzid (MateWeatherTimezoneMenu *menu)
{
	return menu->zone ? menu->zone->id : NULL;
}

/* ------------------------------------------------------------------ */
/* MateWeatherPrefs                                                   */
/* ------------------------------------------------------------------ */

void
mateweather_prefs_load (MateWeatherPrefs *prefs,
			GSettings       *settings)
{
	if (prefs == NULL)
		return;
	memset (prefs, 0, sizeof (*prefs));
	prefs->temperature_unit = TEMP_UNIT_CENTIGRADE;
	prefs->speed_unit = SPEED_UNIT_KPH;
	prefs->pressure_unit = PRESSURE_UNIT_HPA;
	prefs->distance_unit = DISTANCE_UNIT_KM;
	prefs->update_interval = 1800;
	prefs->update_enabled = TRUE;
}

static const char *
temp_display_name (TempUnit temp)
{
	switch (temp) {
	case TEMP_UNIT_CENTIGRADE: return "°C";
	case TEMP_UNIT_FAHRENHEIT: return "°F";
	case TEMP_UNIT_KELVIN:     return "K";
	default:                   return "";
	}
}

static const char *
speed_display_name (SpeedUnit speed)
{
	switch (speed) {
	case SPEED_UNIT_KPH:   return "km/h";
	case SPEED_UNIT_MPH:   return "mph";
	case SPEED_UNIT_MS:    return "m/s";
	case SPEED_UNIT_KNOTS: return "knots";
	case SPEED_UNIT_BFT:   return "Bft";
	default:               return "";
	}
}

static const char *
pressure_display_name (PressureUnit pressure)
{
	switch (pressure) {
	case PRESSURE_UNIT_HPA:     return "hPa";
	case PRESSURE_UNIT_KPA:     return "kPa";
	case PRESSURE_UNIT_MB:      return "mbar";
	case PRESSURE_UNIT_MM_HG:   return "mmHg";
	case PRESSURE_UNIT_INCH_HG: return "inHg";
	case PRESSURE_UNIT_ATM:     return "atm";
	default:                    return "";
	}
}

static const char *
distance_display_name (DistanceUnit distance)
{
	switch (distance) {
	case DISTANCE_UNIT_KM:    return "km";
	case DISTANCE_UNIT_MILES: return "miles";
	case DISTANCE_UNIT_METERS:return "m";
	default:                  return "";
	}
}

const char *
mateweather_prefs_get_temp_display_name (TempUnit temp)
{
	return temp_display_name (temp);
}

const char *
mateweather_prefs_get_speed_display_name (SpeedUnit speed)
{
	return speed_display_name (speed);
}

const char *
mateweather_prefs_get_pressure_display_name (PressureUnit pressure)
{
	return pressure_display_name (pressure);
}

const char *
mateweather_prefs_get_distance_display_name (DistanceUnit distance)
{
	return distance_display_name (distance);
}

/* Warn once at load time that this is a non-functional stub so weather
 * breakage is visible in logs instead of silently dead.
 */
__attribute__((constructor))
static void
mateweather_stub_warn (void)
{
	g_warning ("libmateweather-gtk4: loaded COMPILE-ONLY STUB - "
	           "weather features are non-functional");
}
