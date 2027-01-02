#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include <string.h>
#include <stdlib.h>

#include <glib/gi18n.h>
#include <gtk/gtk.h>
#include <nexaris-panel-dialog.h>

#include "clock.h"
#include "clock-face.h"
#include "clock-location-tile.h"
#include "clock-location.h"
#include "clock-utils.h"
#include "clock-marshallers.h"
#include "set-timezone.h"

enum {
        TILE_PRESSED,
        NEED_CLOCK_FORMAT,
        LAST_SIGNAL
};

static guint signals[LAST_SIGNAL] = { 0 };

typedef struct {
        ClockLocation *location;

        struct tm last_refresh;
        long last_offset;

        ClockFaceSize size;

        GtkWidget *box;
        GtkWidget *clock_face;
        GtkWidget *city_label;
        GtkWidget *time_label;

        GtkWidget *current_button;
        GtkWidget *current_label;
        GtkWidget *current_marker;
        GtkWidget *current_spacer;
        GtkSizeGroup *current_group;
        GtkSizeGroup *button_group;

        GtkWidget *weather_icon;

        gulong location_weather_updated_id;
} ClockLocationTilePrivate;

G_DEFINE_TYPE_WITH_PRIVATE (ClockLocationTile, clock_location_tile, GTK_TYPE_WIDGET)

static void clock_location_tile_finalize (GObject *);

static void clock_location_tile_fill (ClockLocationTile *this);
static void update_weather_icon (ClockLocation *loc, WeatherInfo *info, gpointer data);
static gboolean weather_tooltip (GtkWidget *widget,
                                 gint x, gint y,
                                 gboolean    keyboard_mode,
                                 GtkTooltip *tooltip,
                                 gpointer    data);

ClockLocationTile *
clock_location_tile_new (ClockLocation *loc,
                         ClockFaceSize size)
{
        ClockLocationTile *this;
        ClockLocationTilePrivate *priv;

        this = g_object_new (CLOCK_LOCATION_TILE_TYPE, NULL);

        priv = clock_location_tile_get_instance_private (this);

        priv->location = g_object_ref (loc);
        priv->size = size;

        clock_location_tile_fill (this);

        update_weather_icon (loc, clock_location_get_weather_info (loc), this);
        gtk_widget_set_has_tooltip (priv->weather_icon, TRUE);

        g_signal_connect (priv->weather_icon, "query-tooltip",
                          G_CALLBACK (weather_tooltip), this);
        priv->location_weather_updated_id = g_signal_connect (loc, "weather-updated",
                                                              G_CALLBACK (update_weather_icon), this);

        return this;
}

static void
clock_location_tile_measure (GtkWidget      *widget,
                             GtkOrientation  orientation,
                             int             for_size,
                             int            *minimum,
                             int            *natural,
                             int            *minimum_baseline,
                             int            *natural_baseline)
{
        ClockLocationTilePrivate *priv = clock_location_tile_get_instance_private (CLOCK_LOCATION_TILE (widget));

        *minimum = *natural = 0;
        *minimum_baseline = *natural_baseline = -1;

        if (priv->box != NULL)
                gtk_widget_measure (priv->box, orientation, for_size,
                                    minimum, natural, minimum_baseline, natural_baseline);
}

static void
clock_location_tile_size_allocate (GtkWidget *widget,
                                   int        width,
                                   int        height,
                                   int        baseline)
{
        ClockLocationTilePrivate *priv = clock_location_tile_get_instance_private (CLOCK_LOCATION_TILE (widget));

        GTK_WIDGET_CLASS (clock_location_tile_parent_class)->size_allocate (widget,
                                                                           width,
                                                                           height,
                                                                           baseline);

        if (priv->box != NULL)
                gtk_widget_allocate (priv->box, width, height, -1, NULL);
}

static void
clock_location_tile_snapshot (GtkWidget   *widget,
                              GtkSnapshot *snapshot)
{
        ClockLocationTilePrivate *priv = clock_location_tile_get_instance_private (CLOCK_LOCATION_TILE (widget));

        if (priv->box != NULL)
                gtk_widget_snapshot_child (widget, priv->box, snapshot);
}

static void
clock_location_tile_class_init (ClockLocationTileClass *this_class)
{
        GObjectClass *g_obj_class = G_OBJECT_CLASS (this_class);
        GtkWidgetClass *widget_class = GTK_WIDGET_CLASS (g_obj_class);

        g_obj_class->finalize = clock_location_tile_finalize;

        widget_class->measure = clock_location_tile_measure;
        widget_class->size_allocate = clock_location_tile_size_allocate;
        widget_class->snapshot = clock_location_tile_snapshot;

        signals[TILE_PRESSED] = g_signal_new ("tile-pressed",
                                              G_TYPE_FROM_CLASS (g_obj_class),
                                              G_SIGNAL_RUN_FIRST,
                                              G_STRUCT_OFFSET (ClockLocationTileClass, tile_pressed),
                                              NULL,
                                              NULL,
                                              g_cclosure_marshal_VOID__VOID,
                                              G_TYPE_NONE, 0);
        signals[NEED_CLOCK_FORMAT] = g_signal_new ("need-clock-format",
                                                   G_TYPE_FROM_CLASS (g_obj_class),
                                                   G_SIGNAL_RUN_LAST,
                                                   G_STRUCT_OFFSET (ClockLocationTileClass, need_clock_format),
                                                   NULL,
                                                   NULL,
                                                   _clock_marshal_INT__VOID,
                                                   G_TYPE_INT, 0);
}

static void
clock_location_tile_init (ClockLocationTile *this)
{
        ClockLocationTilePrivate *priv = clock_location_tile_get_instance_private (this);

        priv->location = NULL;

        memset (&(priv->last_refresh), 0, sizeof (struct tm));
        priv->last_offset = 0;

        priv->size = CLOCK_FACE_SMALL;

        priv->clock_face = NULL;
        priv->city_label = NULL;
        priv->time_label = NULL;
}

static void
clock_location_tile_finalize (GObject *g_obj)
{
        ClockLocationTile *this;
        ClockLocationTilePrivate *priv;

        this = CLOCK_LOCATION_TILE (g_obj);
        priv = clock_location_tile_get_instance_private (this);

        if (priv->location) {
#if GLIB_CHECK_VERSION(2,62,0)
                g_clear_signal_handler (&priv->location_weather_updated_id,
                                        priv->location);
#else
                if (priv->location_weather_updated_id != 0) {
                        g_signal_handler_disconnect (priv->location,
                                                     priv->location_weather_updated_id);
                        priv->location_weather_updated_id = 0;
                }
#endif

                g_clear_object (&priv->location);
        }

        g_clear_object (&priv->button_group);
        g_clear_object (&priv->current_group);

        G_OBJECT_CLASS (clock_location_tile_parent_class)->finalize (g_obj);
}

static void
press_on_tile      (GtkGestureClick       *gesture,
                    gint                   n_press,
                    gdouble                x,
                    gdouble                y,
                    ClockLocationTile     *tile)
{
        g_signal_emit (tile, signals[TILE_PRESSED], 0);
}

static void
make_current_cb (gpointer data, GError *error)
{
        if (error) {
                GtkWidget *dialog = nexaris_panel_message_dialog_new (NULL,
                                                                   GTK_MESSAGE_ERROR,
                                                                   _("Failed to set the system timezone"));
                nexaris_panel_message_dialog_set_secondary_text (dialog, error->message);
                nexaris_panel_dialog_add_button (Nexaris_PANEL_DIALOG (dialog),
                                              _("_Close"), "window-close",
                                              GTK_RESPONSE_CLOSE);
                g_signal_connect (dialog, "response",
                                  G_CALLBACK (gtk_window_destroy), NULL);
                gtk_window_present (GTK_WINDOW (dialog));
        }
}

static void
make_current (GtkWidget *widget, ClockLocationTile *tile)
{
        ClockLocationTilePrivate *priv = clock_location_tile_get_instance_private (tile);

        clock_location_make_current (priv->location,
                                     (GFunc)make_current_cb, tile, NULL);
}

static void
tile_pointer_enter (GtkEventControllerMotion *controller,
                    gdouble                    x,
                    gdouble                    y,
                    ClockLocationTile         *tile)
{
        ClockLocationTilePrivate *priv = clock_location_tile_get_instance_private (tile);

        if (clock_location_is_current (priv->location)) {
                gtk_widget_set_visible (priv->current_button, FALSE);
                gtk_widget_set_visible (priv->current_spacer, FALSE);
                gtk_widget_set_visible (priv->current_marker, TRUE);
                return;
        }

        gint can_set;

        if (clock_location_is_current_timezone (priv->location))
                can_set = 2;
        else
                can_set = can_set_system_timezone ();
        if (can_set != 0) {
                gtk_label_set_markup (GTK_LABEL (priv->current_label),
                                        can_set == 1 ?
                                                _("<small>Set...</small>") :
                                                _("<small>Set</small>"));
                gtk_widget_set_visible (priv->current_spacer, FALSE);
                gtk_widget_set_visible (priv->current_marker, FALSE);
                gtk_widget_set_visible (priv->current_button, TRUE);
        }
        else {
                gtk_widget_set_visible (priv->current_marker, FALSE);
                gtk_widget_set_visible (priv->current_button, FALSE);
                gtk_widget_set_visible (priv->current_spacer, TRUE);
        }
}

static void
tile_pointer_leave (GtkEventControllerMotion *controller,
                    ClockLocationTile         *tile)
{
        ClockLocationTilePrivate *priv = clock_location_tile_get_instance_private (tile);

        gtk_widget_set_visible (priv->current_button, FALSE);
        gtk_widget_set_visible (priv->current_marker, FALSE);
        gtk_widget_set_visible (priv->current_spacer, TRUE);
}

static void
clock_location_tile_fill (ClockLocationTile *this)
{
        ClockLocationTilePrivate *priv = clock_location_tile_get_instance_private (this);
        GtkWidget *strut;
        GtkWidget *box;
        GtkWidget *tile;
        GtkWidget *head_section;

        priv->box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);

        {
                GtkGesture *gesture = gtk_gesture_click_new ();
                g_signal_connect (gesture, "pressed",
                                  G_CALLBACK (press_on_tile), this);
                gtk_widget_add_controller (priv->box, GTK_EVENT_CONTROLLER (gesture));

                GtkEventController *motion = gtk_event_controller_motion_new ();
                g_signal_connect (motion, "enter",
                                  G_CALLBACK (tile_pointer_enter), this);
                g_signal_connect (motion, "leave",
                                  G_CALLBACK (tile_pointer_leave), this);
                gtk_widget_add_controller (priv->box, motion);
        }

        tile = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
        gtk_widget_set_margin_top (tile, 3);
        gtk_widget_set_margin_bottom (tile, 3);
        gtk_widget_set_margin_start (tile, 3);

        priv->city_label = gtk_label_new (NULL);
        gtk_widget_set_margin_end (priv->city_label, 3);
        gtk_label_set_xalign (GTK_LABEL (priv->city_label), 0.0);
        gtk_label_set_yalign (GTK_LABEL (priv->city_label), 0.0);

        head_section = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);
        gtk_box_append (GTK_BOX (head_section), priv->city_label);

        priv->time_label = gtk_label_new (NULL);
        gtk_label_set_width_chars (GTK_LABEL (priv->time_label), 20);
        gtk_widget_set_margin_end (priv->time_label, 3);
        gtk_label_set_xalign (GTK_LABEL (priv->time_label), 0.0);
        gtk_label_set_yalign (GTK_LABEL (priv->time_label), 0.0);

        priv->weather_icon = gtk_image_new ();
        gtk_widget_set_valign (priv->weather_icon, GTK_ALIGN_START);

        box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 0);
        gtk_box_append (GTK_BOX (head_section), box);
        gtk_box_append (GTK_BOX (box), priv->weather_icon);
        gtk_box_append (GTK_BOX (box), priv->time_label);

        priv->current_button = gtk_button_new ();
        /* The correct label is set on EnterNotify events */
        priv->current_label = gtk_label_new ("");
        gtk_widget_set_visible (priv->current_label, TRUE);
        gtk_widget_set_valign (priv->current_button, GTK_ALIGN_CENTER);
        gtk_button_set_child (GTK_BUTTON (priv->current_button), priv->current_label);
        gtk_widget_set_tooltip_text (priv->current_button,
                                     _("Set location as current location and use its timezone for this computer"));

        priv->current_marker = gtk_image_new_from_icon_name ("go-home");
        gtk_image_set_pixel_size (GTK_IMAGE (priv->current_marker), 16);
        gtk_widget_set_halign (priv->current_marker, GTK_ALIGN_END);
        gtk_widget_set_valign (priv->current_marker, GTK_ALIGN_CENTER);
        gtk_widget_set_margin_start (priv->current_marker, 75);

        priv->current_spacer = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);

        strut = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);
        gtk_box_append (GTK_BOX (box), strut);
        gtk_box_append (GTK_BOX (box), priv->current_marker);
        gtk_box_append (GTK_BOX (box), priv->current_spacer);
        priv->button_group = gtk_size_group_new (GTK_SIZE_GROUP_VERTICAL);
        gtk_size_group_add_widget (priv->button_group, strut);

        /*
         * Avoid resizing the popup as the tiles display the current marker,
         * set button or nothing. For that purpose, replace 'nothing' with
         * an event box, and force the button, marker and spacer to have the
         * same size via a size group. The visibility of the three is managed
         * manually to ensure that only one of them is shown at any time.
         * (The all have to be shown initially to get the sizes worked out,
         * but they are never visible together).
         */
        priv->current_group = gtk_size_group_new (GTK_SIZE_GROUP_BOTH);
        gtk_size_group_add_widget (priv->current_group, priv->current_marker);
        gtk_size_group_add_widget (priv->current_group, priv->current_spacer);

        gtk_widget_set_visible (priv->current_button, TRUE);
        gtk_widget_set_visible (priv->current_marker, TRUE);
        gtk_widget_set_visible (priv->current_spacer, TRUE);

        g_signal_connect (priv->current_button, "clicked",
                          G_CALLBACK (make_current), this);

        priv->clock_face = clock_face_new_with_location (
                priv->size, priv->location, head_section);

        gtk_box_append (GTK_BOX (tile), priv->clock_face);
        gtk_box_append (GTK_BOX (tile), head_section);
        gtk_box_append (GTK_BOX (tile), priv->current_button);

        gtk_box_append (GTK_BOX (priv->box), tile);
        gtk_widget_set_parent (priv->box, GTK_WIDGET (this));
}

static gboolean
clock_needs_face_refresh (ClockLocationTile *this)
{
        ClockLocationTilePrivate *priv = clock_location_tile_get_instance_private (this);
        struct tm now;

        clock_location_localtime (priv->location, &now);

        if (now.tm_year > priv->last_refresh.tm_year
            || now.tm_mon > priv->last_refresh.tm_mon
            || now.tm_mday > priv->last_refresh.tm_mday
            || now.tm_hour > priv->last_refresh.tm_hour
            || now.tm_min > priv->last_refresh.tm_min) {
                return TRUE;
        }

        if ((priv->size == CLOCK_FACE_LARGE)
            && now.tm_sec > priv->last_refresh.tm_sec) {
                return TRUE;
        }

        return FALSE;
}

static gboolean
clock_needs_label_refresh (ClockLocationTile *this)
{
        ClockLocationTilePrivate *priv = clock_location_tile_get_instance_private (this);
        struct tm now;
        long offset;

        clock_location_localtime (priv->location, &now);
        offset = clock_location_get_offset (priv->location);

        if (now.tm_year > priv->last_refresh.tm_year
            || now.tm_mon > priv->last_refresh.tm_mon
            || now.tm_mday > priv->last_refresh.tm_mday
            || now.tm_hour > priv->last_refresh.tm_hour
            || now.tm_min > priv->last_refresh.tm_min
            || offset != priv->last_offset) {
                return TRUE;
        }

        return FALSE;
}

static void
copy_tm (struct tm *from, struct tm *to)
{
        to->tm_sec = from->tm_sec;
        to->tm_min = from->tm_min;
        to->tm_hour = from->tm_hour;
        to->tm_mday = from->tm_mday;
        to->tm_mon = from->tm_mon;
        to->tm_year = from->tm_year;
        to->tm_wday = from->tm_wday;
        to->tm_yday = from->tm_yday;
}

static char *
format_time (struct tm   *now,
             char        *tzname,
             ClockFormat  clock_format,
             long         offset)
{
        char buf[256];
        char *format;
        time_t local_t;
        struct tm local_now;
        char *utf8;
        char *tmp;
        long hours, minutes;

        time (&local_t);
        localtime_r (&local_t, &local_now);

        if (local_now.tm_wday != now->tm_wday) {
                if (clock_format == CLOCK_FORMAT_12) {
                        /* Translators: This is a strftime format string.
                         * It is used to display the time in 12-hours format
                         * (eg, like in the US: 8:10 am), when the local
                         * weekday differs from the weekday at the location
                         * (the %A expands to the weekday). The %p expands to
                         * am/pm. */
                        format = _("%_I:%M <small>%p (%A)</small>");
                }
                else {
                        /* Translators: This is a strftime format string.
                         * It is used to display the time in 24-hours format
                         * (eg, like in France: 20:10), when the local
                         * weekday differs from the weekday at the location
                         * (the %A expands to the weekday). */
                        format = _("%H:%M <small>(%A)</small>");
                }
        }
        else {
                if (clock_format == CLOCK_FORMAT_12) {
                        /* Translators: This is a strftime format string.
                         * It is used to display the time in 12-hours format
                         * (eg, like in the US: 8:10 am). The %p expands to
                         * am/pm. */
                        format = _("%_I:%M <small>%p</small>");
                }
                else {
                        /* Translators: This is a strftime format string.
                         * It is used to display the time in 24-hours format
                         * (eg, like in France: 20:10). */
                        format = _("%H:%M");
                }
        }

        if (strftime (buf, sizeof (buf), format, now) == 0) {
                strcpy (buf, "???");
        }

        hours = offset / 3600;
        minutes = labs (offset % 3600) / 60;

        {
                char *escaped_tz = g_markup_escape_text (tzname, -1);
                if (minutes != 0) {
                        tmp = g_strdup_printf ("%s <small>%s %+ld:%ld</small>", buf, escaped_tz, hours, minutes);
                }
                else if (hours != 0) {
                        tmp = g_strdup_printf ("%s <small>%s %+ld</small>", buf, escaped_tz, hours);
                }
                else {
                        tmp = g_strdup_printf ("%s <small>%s</small>", buf, escaped_tz);
                }
                g_free (escaped_tz);
        }

        utf8 = g_locale_to_utf8 (tmp, -1, NULL, NULL, NULL);

        g_free (tmp);

        return utf8;
}

static char *
convert_time_to_str (time_t now, ClockFormat clock_format)
{
        const gchar *format;
        struct tm *tm;
        gchar buf[128];

        if (clock_format == CLOCK_FORMAT_12) {
                /* Translators: This is a strftime format string.
                 * It is used to display the time in 12-hours format (eg, like
                 * in the US: 8:10 am). The %p expands to am/pm.
                 */
                format = _("%_I:%M %p");
        }
        else {
                /* Translators: This is a strftime format string.
                 * It is used to display the time in 24-hours format (eg, like
                 * in France: 20:10).
                 */
                format = _("%H:%M");
        }

        tm = localtime (&now);
        strftime (buf, sizeof (buf) - 1, format, tm);

        return g_locale_to_utf8 (buf, -1, NULL, NULL, NULL);
}

void
clock_location_tile_refresh (ClockLocationTile *this, gboolean force_refresh)
{
        ClockLocationTilePrivate *priv = clock_location_tile_get_instance_private (this);
        gchar *tmp, *tzname;
        struct tm now;
        long offset;
        int format;

        g_return_if_fail (IS_CLOCK_LOCATION_TILE (this));

        if (clock_location_is_current (priv->location)) {
                gtk_widget_set_visible (priv->current_spacer, FALSE);
                gtk_widget_set_visible (priv->current_button, FALSE);
                gtk_widget_set_visible (priv->current_marker, TRUE);
        }
        else {
                if (gtk_widget_get_visible (priv->current_marker)) {
                        gtk_widget_set_visible (priv->current_marker, FALSE);
                        gtk_widget_set_visible (priv->current_button, FALSE);
                        gtk_widget_set_visible (priv->current_spacer, TRUE);
                }
        }

        if (clock_needs_face_refresh (this)) {
                clock_face_refresh (CLOCK_FACE (priv->clock_face));
        }

        if (!force_refresh && !clock_needs_label_refresh (this)) {
                return;
        }

        clock_location_localtime (priv->location, &now);
        tzname = clock_location_get_tzname (priv->location);

        copy_tm (&now, &(priv->last_refresh));
        priv->last_offset = clock_location_get_offset (priv->location);

        {
                char *escaped_name = g_markup_escape_text (clock_location_get_display_name (priv->location), -1);
                tmp = g_strdup_printf ("<big><b>%s</b></big>", escaped_name);
                g_free (escaped_name);
        }
        gtk_label_set_markup (GTK_LABEL (priv->city_label), tmp);
        g_free (tmp);

        g_signal_emit (this, signals[NEED_CLOCK_FORMAT], 0, &format);

        offset = - priv->last_offset;

        tmp = format_time (&now, tzname, format, offset);

        gtk_label_set_markup (GTK_LABEL (priv->time_label), tmp);

        g_free (tmp);
}

void
weather_info_setup_tooltip (WeatherInfo *info, ClockLocation *location, GtkTooltip *tooltip,
                            ClockFormat clock_format)
{
        GtkIconTheme *theme = NULL;
        const gchar *conditions, *wind;
        gchar *temp, *apparent;
        gchar *line1, *line2, *line3, *line4, *tip;
        const gchar *icon_name;
        const gchar *sys_timezone;
        time_t sunrise_time, sunset_time;
        gchar *sunrise_str, *sunset_str;
        gint icon_scale;

        {
                GListModel *monitors = gdk_display_get_monitors (gdk_display_get_default ());
                GdkMonitor *monitor = monitors != NULL && g_list_model_get_n_items (monitors) > 0
                                      ? g_list_model_get_item (monitors, 0) : NULL;
                icon_scale = monitor ? gdk_monitor_get_scale_factor (monitor) : 1;
                g_clear_object (&monitor);
        }
        theme = gtk_icon_theme_get_for_display (gdk_display_get_default ());
        icon_name = weather_info_get_icon_name (info);

        {
                GtkIconPaintable *paintable;
                paintable = gtk_icon_theme_lookup_icon (theme, icon_name, NULL, 48,
                                                        icon_scale, GTK_TEXT_DIR_NONE,
                                                        GTK_ICON_LOOKUP_NONE);
                if (paintable)
                        gtk_tooltip_set_icon (tooltip, GDK_PAINTABLE (paintable));
                g_clear_object (&paintable);
        }

        conditions = weather_info_get_conditions (info);
        if (strcmp (conditions, "-") != 0)
                line1 = g_strdup_printf (_("%s, %s"),
                                         conditions,
                                         weather_info_get_sky (info));
        else
                line1 = g_strdup (weather_info_get_sky (info));

        /* we need to g_strdup() since both functions return the same address
         * of a static buffer */
        temp = g_strdup (weather_info_get_temp (info));
        apparent = g_strdup (weather_info_get_apparent (info));
        if (strcmp (apparent, temp) != 0 &&
            /* FMQ: it's broken to read from another module's translations; add some API to libnexaris-weather. */
            strcmp (apparent, dgettext ("nexaris-applets-2.0", "Unknown")) != 0)
                /* Translators: The two strings are temperatures. */
                line2 = g_strdup_printf (_("%s, feels like %s"), temp, apparent);
        else
                line2 = g_strdup (temp);
        g_free (temp);
        g_free (apparent);

        wind = weather_info_get_wind (info);
        if (strcmp (wind, dgettext ("nexaris-applets-2.0", "Unknown")) != 0)
                line3 = g_strdup_printf ("%s\n", wind);
        else
                line3 = g_strdup ("");

        sys_timezone = getenv ("TZ");
        setenv ("TZ", clock_location_get_timezone (location), 1);
        tzset ();
        if (weather_info_get_value_sunrise (info, &sunrise_time))
                sunrise_str = convert_time_to_str (sunrise_time, clock_format);
        else
                sunrise_str = g_strdup ("???");
        if (weather_info_get_value_sunset (info, &sunset_time))
                sunset_str = convert_time_to_str (sunset_time, clock_format);
        else
                sunset_str = g_strdup ("???");
        line4 = g_strdup_printf (_("Sunrise: %s / Sunset: %s"),
                                 sunrise_str, sunset_str);
        g_free (sunrise_str);
        g_free (sunset_str);

        if (sys_timezone)
                setenv ("TZ", sys_timezone, 1);
        else
                unsetenv ("TZ");
        tzset ();

        tip = g_strdup_printf ("<b>%s</b>\n%s\n%s%s", line1, line2, line3, line4);
        gtk_tooltip_set_markup (tooltip, tip);
        g_free (line1);
        g_free (line2);
        g_free (line3);
        g_free (line4);
        g_free (tip);
}

static gboolean
weather_tooltip (GtkWidget  *widget,
                 gint        x,
                 gint        y,
                 gboolean    keyboard_mode,
                 GtkTooltip *tooltip,
                 gpointer    data)
{
        ClockLocationTile *tile;
        ClockLocationTilePrivate *priv;
        WeatherInfo *info;
        int clock_format;

        tile = CLOCK_LOCATION_TILE (data);
        priv = clock_location_tile_get_instance_private (tile);
        info = clock_location_get_weather_info (priv->location);

        if (!info || !weather_info_is_valid (info))
                return FALSE;

        g_signal_emit (tile, signals[NEED_CLOCK_FORMAT], 0, &clock_format);

        weather_info_setup_tooltip (info, priv->location, tooltip, clock_format);

        return TRUE;
}

static void
update_weather_icon (ClockLocation *loc, WeatherInfo *info, gpointer data)
{
        ClockLocationTile *tile;
        ClockLocationTilePrivate *priv;
        GtkIconTheme *theme = NULL;
        const gchar *icon_name;
        gint icon_scale;

        if (!info || !weather_info_is_valid (info))
                return;

        tile = CLOCK_LOCATION_TILE (data);
        priv = clock_location_tile_get_instance_private (tile);
        theme = gtk_icon_theme_get_for_display (gtk_widget_get_display (GTK_WIDGET (priv->weather_icon)));
        icon_name = weather_info_get_icon_name (info);
        icon_scale = gtk_widget_get_scale_factor (GTK_WIDGET (priv->weather_icon));

        {
                GtkIconPaintable *paintable;
                paintable = gtk_icon_theme_lookup_icon (theme, icon_name, NULL, 16,
                                                        icon_scale, GTK_TEXT_DIR_NONE,
                                                        GTK_ICON_LOOKUP_NONE);
                if (paintable) {
                        gtk_image_set_from_paintable (GTK_IMAGE (priv->weather_icon),
                                                      GDK_PAINTABLE (paintable));
                        gtk_widget_set_margin_end (priv->weather_icon, 6);
                        g_object_unref (paintable);
                }
        }
}

ClockLocation *
clock_location_tile_get_location (ClockLocationTile *this)
{
        ClockLocationTilePrivate *priv;

        g_return_val_if_fail (IS_CLOCK_LOCATION_TILE (this), NULL);

        priv = clock_location_tile_get_instance_private (this);

        return g_object_ref (priv->location);
}
