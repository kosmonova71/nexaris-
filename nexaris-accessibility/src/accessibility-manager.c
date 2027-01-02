#include "accessibility-manager.h"
#include "accessibility-settings.h"

#include <gio/gio.h>
#include <string.h>

static const gchar *introspection_xml =
"<node>"
"  <interface name='org.nexaris.Accessibility'>"
"    <property name='HighContrast' type='b' access='readwrite'/>"
"    <property name='ScreenMagnifier' type='b' access='readwrite'/>"
"    <property name='ColorFilters' type='b' access='readwrite'/>"
"    <property name='ColorFilterType' type='s' access='readwrite'/>"
"    <property name='TextScaling' type='b' access='readwrite'/>"
"    <property name='VisualAlerts' type='b' access='readwrite'/>"
"    <property name='SpeechNotifications' type='b' access='readwrite'/>"
"    <property name='OnScreenKeyboard' type='b' access='readwrite'/>"
"    <property name='StickyKeys' type='b' access='readwrite'/>"
"    <property name='SlowKeys' type='b' access='readwrite'/>"
"    <property name='BounceKeys' type='b' access='readwrite'/>"
"    <property name='ScreenReader' type='b' access='readwrite'/>"
"    <property name='ScreenReaderEngine' type='s' access='readwrite'/>"
"    <property name='MagnifierFactor' type='d' access='readwrite'/>"
"    <property name='ActiveProfile' type='s' access='readwrite'/>"
"    <method name='SetProfile'>"
"      <arg name='profile' type='s' direction='in'/>"
"    </method>"
"    <method name='GetProfile'>"
"      <arg name='profile' type='s' direction='out'/>"
"    </method>"
"    <method name='ListProfiles'>"
"      <arg name='profiles' type='as' direction='out'/>"
"    </method>"
"    <method name='ApplyProfile'>"
"      <arg name='profile' type='s' direction='in'/>"
"    </method>"
"    <signal name='SettingsChanged'/>"
"  </interface>"
"</node>";

struct _NexarisAccessibilityManager {
  GMainLoop *loop;
  GSettings *settings;
  GDBusNodeInfo *node_info;
  GDBusConnection *connection;
  guint owner_id;
  guint registration_id;
  gulong settings_changed_id;
  gboolean registered;
};

typedef struct {
  const gchar *name;
  gboolean high_contrast;
  gboolean screen_magnifier;
  gboolean color_filters;
  gboolean text_scaling;
  gboolean visual_alerts;
  gboolean speech_notifications;
  gboolean on_screen_keyboard;
  gboolean sticky_keys;
  gboolean slow_keys;
  gboolean bounce_keys;
  gboolean screen_reader;
} NexarisAccessProfile;

static const NexarisAccessProfile profiles[] = {
  { "default",            FALSE, FALSE, FALSE, FALSE, FALSE, FALSE, FALSE, FALSE, FALSE, FALSE, FALSE },
  { "vision",             TRUE,  TRUE,  TRUE,  TRUE,  FALSE, FALSE, FALSE, FALSE, FALSE, FALSE, FALSE },
  { "hearing",            FALSE, FALSE, FALSE, FALSE, TRUE,  TRUE,  FALSE, FALSE, FALSE, FALSE, FALSE },
  { "keyboard",           FALSE, FALSE, FALSE, FALSE, FALSE, FALSE, TRUE,  TRUE,  TRUE,  TRUE,  FALSE },
  { "screen-reader",      FALSE, FALSE, FALSE, FALSE, FALSE, FALSE, FALSE, FALSE, FALSE, FALSE, TRUE  },
  { "all",                TRUE,  TRUE,  TRUE,  TRUE,  TRUE,  TRUE,  TRUE,  TRUE,  TRUE,  TRUE,  TRUE  },
};

#define N_PROFILES (sizeof(profiles) / sizeof(profiles[0]))

static gboolean apply_profile_locked(GSettings *settings, const gchar *profile);

static const gchar *
property_name_for_key(const gchar *key) {
  if (g_strcmp0(key, "high-contrast") == 0)
    return "HighContrast";
  if (g_strcmp0(key, "screen-magnifier") == 0)
    return "ScreenMagnifier";
  if (g_strcmp0(key, "color-filters") == 0)
    return "ColorFilters";
  if (g_strcmp0(key, "color-filter-type") == 0)
    return "ColorFilterType";
  if (g_strcmp0(key, "text-scaling") == 0)
    return "TextScaling";
  if (g_strcmp0(key, "visual-alerts") == 0)
    return "VisualAlerts";
  if (g_strcmp0(key, "speech-notifications") == 0)
    return "SpeechNotifications";
  if (g_strcmp0(key, "on-screen-keyboard") == 0)
    return "OnScreenKeyboard";
  if (g_strcmp0(key, "sticky-keys") == 0)
    return "StickyKeys";
  if (g_strcmp0(key, "slow-keys") == 0)
    return "SlowKeys";
  if (g_strcmp0(key, "bounce-keys") == 0)
    return "BounceKeys";
  if (g_strcmp0(key, "screen-reader") == 0)
    return "ScreenReader";
  if (g_strcmp0(key, "screen-reader-engine") == 0)
    return "ScreenReaderEngine";
  if (g_strcmp0(key, "magnifier-factor") == 0)
    return "MagnifierFactor";
  if (g_strcmp0(key, "active-profile") == 0)
    return "ActiveProfile";
  return NULL;
}

static void
on_settings_changed(GSettings *settings,
                    const gchar *key,
                    gpointer user_data) {
  NexarisAccessibilityManager *self = (NexarisAccessibilityManager *)user_data;
  const gchar *property_name;
  GVariant *value;
  GVariantBuilder changed_properties;
  GVariantBuilder invalidated_properties;

  if (self->connection == NULL)
    return;

  g_dbus_connection_emit_signal(self->connection, NULL, NEXARIS_ACCESSIBILITY_PATH,
      NEXARIS_ACCESSIBILITY_INTERFACE, "SettingsChanged",
      g_variant_new_tuple(NULL, 0), NULL);

  property_name = property_name_for_key(key);
  if (property_name == NULL)
    return;

  value = g_settings_get_value(settings, key);
  g_variant_builder_init(&changed_properties, G_VARIANT_TYPE("a{sv}"));
  g_variant_builder_add(&changed_properties, "{sv}", property_name, value);
  g_variant_unref(value);
  g_variant_builder_init(&invalidated_properties, G_VARIANT_TYPE("as"));
  g_dbus_connection_emit_signal(self->connection, NULL, NEXARIS_ACCESSIBILITY_PATH,
      "org.freedesktop.DBus.Properties", "PropertiesChanged",
      g_variant_new("(s@a{sv}@as)", NEXARIS_ACCESSIBILITY_INTERFACE,
                    g_variant_builder_end(&changed_properties),
                    g_variant_builder_end(&invalidated_properties)), NULL);
}

static GVariant *get_property(GDBusConnection *connection,
                              const gchar *sender,
                              const gchar *object_path,
                              const gchar *interface_name,
                              const gchar *property_name,
                              GError **error,
                              gpointer user_data) {
  GSettings *settings = nexaris_accessibility_settings_ref();
  GVariant *value = NULL;

  if (g_strcmp0(property_name, "HighContrast") == 0)
    value = g_variant_new_boolean(g_settings_get_boolean(settings, "high-contrast"));
  else if (g_strcmp0(property_name, "ScreenMagnifier") == 0)
    value = g_variant_new_boolean(g_settings_get_boolean(settings, "screen-magnifier"));
  else if (g_strcmp0(property_name, "ColorFilters") == 0)
    value = g_variant_new_boolean(g_settings_get_boolean(settings, "color-filters"));
  else if (g_strcmp0(property_name, "ColorFilterType") == 0)
    value = g_variant_new_take_string(g_settings_get_string(settings, "color-filter-type"));
  else if (g_strcmp0(property_name, "TextScaling") == 0)
    value = g_variant_new_boolean(g_settings_get_boolean(settings, "text-scaling"));
  else if (g_strcmp0(property_name, "VisualAlerts") == 0)
    value = g_variant_new_boolean(g_settings_get_boolean(settings, "visual-alerts"));
  else if (g_strcmp0(property_name, "SpeechNotifications") == 0)
    value = g_variant_new_boolean(g_settings_get_boolean(settings, "speech-notifications"));
  else if (g_strcmp0(property_name, "OnScreenKeyboard") == 0)
    value = g_variant_new_boolean(g_settings_get_boolean(settings, "on-screen-keyboard"));
  else if (g_strcmp0(property_name, "StickyKeys") == 0)
    value = g_variant_new_boolean(g_settings_get_boolean(settings, "sticky-keys"));
  else if (g_strcmp0(property_name, "SlowKeys") == 0)
    value = g_variant_new_boolean(g_settings_get_boolean(settings, "slow-keys"));
  else if (g_strcmp0(property_name, "BounceKeys") == 0)
    value = g_variant_new_boolean(g_settings_get_boolean(settings, "bounce-keys"));
  else if (g_strcmp0(property_name, "ScreenReader") == 0)
    value = g_variant_new_boolean(g_settings_get_boolean(settings, "screen-reader"));
  else if (g_strcmp0(property_name, "ScreenReaderEngine") == 0)
    value = g_variant_new_take_string(g_settings_get_string(settings, "screen-reader-engine"));
  else if (g_strcmp0(property_name, "MagnifierFactor") == 0)
    value = g_variant_new_double(g_settings_get_double(settings, "magnifier-factor"));
  else if (g_strcmp0(property_name, "ActiveProfile") == 0)
    value = g_variant_new_take_string(g_settings_get_string(settings, "active-profile"));
  else {
    g_set_error(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
                "No such property '%s'", property_name);
    return NULL;
  }

  return value;
}

static gboolean set_property(GDBusConnection *connection,
                             const gchar *sender,
                             const gchar *object_path,
                             const gchar *interface_name,
                             const gchar *property_name,
                             GVariant *value,
                             GError **error,
                             gpointer user_data G_GNUC_UNUSED) {
  GSettings *settings = nexaris_accessibility_settings_ref();

  if (g_strcmp0(property_name, "HighContrast") == 0)
    g_settings_set_boolean(settings, "high-contrast", g_variant_get_boolean(value));
  else if (g_strcmp0(property_name, "ScreenMagnifier") == 0)
    g_settings_set_boolean(settings, "screen-magnifier", g_variant_get_boolean(value));
  else if (g_strcmp0(property_name, "ColorFilters") == 0)
    g_settings_set_boolean(settings, "color-filters", g_variant_get_boolean(value));
  else if (g_strcmp0(property_name, "ColorFilterType") == 0)
    g_settings_set_string(settings, "color-filter-type", g_variant_get_string(value, NULL));
  else if (g_strcmp0(property_name, "TextScaling") == 0)
    g_settings_set_boolean(settings, "text-scaling", g_variant_get_boolean(value));
  else if (g_strcmp0(property_name, "VisualAlerts") == 0)
    g_settings_set_boolean(settings, "visual-alerts", g_variant_get_boolean(value));
  else if (g_strcmp0(property_name, "SpeechNotifications") == 0)
    g_settings_set_boolean(settings, "speech-notifications", g_variant_get_boolean(value));
  else if (g_strcmp0(property_name, "OnScreenKeyboard") == 0)
    g_settings_set_boolean(settings, "on-screen-keyboard", g_variant_get_boolean(value));
  else if (g_strcmp0(property_name, "StickyKeys") == 0)
    g_settings_set_boolean(settings, "sticky-keys", g_variant_get_boolean(value));
  else if (g_strcmp0(property_name, "SlowKeys") == 0)
    g_settings_set_boolean(settings, "slow-keys", g_variant_get_boolean(value));
  else if (g_strcmp0(property_name, "BounceKeys") == 0)
    g_settings_set_boolean(settings, "bounce-keys", g_variant_get_boolean(value));
  else if (g_strcmp0(property_name, "ScreenReader") == 0)
    g_settings_set_boolean(settings, "screen-reader", g_variant_get_boolean(value));
  else if (g_strcmp0(property_name, "ScreenReaderEngine") == 0)
    g_settings_set_string(settings, "screen-reader-engine", g_variant_get_string(value, NULL));
  else if (g_strcmp0(property_name, "MagnifierFactor") == 0)
    g_settings_set_double(settings, "magnifier-factor", g_variant_get_double(value));
  else if (g_strcmp0(property_name, "ActiveProfile") == 0) {
    const gchar *profile = g_variant_get_string(value, NULL);
    if (!apply_profile_locked(settings, profile)) {
      g_set_error(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
                  "Unknown accessibility profile '%s'", profile);
      return FALSE;
    }
    g_settings_set_string(settings, "active-profile", profile);
  } else {
    g_set_error(error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
                "No such property '%s'", property_name);
    return FALSE;
  }

  return TRUE;
}

static void method_call(GDBusConnection *connection,
                        const gchar *sender,
                        const gchar *object_path,
                        const gchar *interface_name,
                        const gchar *method_name,
                        GVariant *parameters,
                        GDBusMethodInvocation *invocation,
                        gpointer user_data) {
  GSettings *settings = nexaris_accessibility_settings_ref();

  if (g_strcmp0(method_name, "SetProfile") == 0) {
    const gchar *profile = NULL;
    g_variant_get(parameters, "(s)", &profile);
    if (!apply_profile_locked(settings, profile)) {
      g_dbus_method_invocation_return_error(invocation, G_IO_ERROR,
          G_IO_ERROR_INVALID_ARGUMENT, "Unknown accessibility profile '%s'", profile);
      return;
    }
    g_settings_set_string(settings, "active-profile", profile);
    g_dbus_method_invocation_return_value(invocation, NULL);
  } else if (g_strcmp0(method_name, "GetProfile") == 0) {
    gchar *profile = g_settings_get_string(settings, "active-profile");
    GVariant *value = g_variant_new("(s)", profile);
    g_free(profile);
    g_dbus_method_invocation_return_value(invocation, value);
  } else if (g_strcmp0(method_name, "ListProfiles") == 0) {
    GVariantBuilder tb;
    GVariantBuilder ab;
    g_variant_builder_init(&tb, G_VARIANT_TYPE("(as)"));
    g_variant_builder_init(&ab, G_VARIANT_TYPE("as"));
    for (guint i = 0; i < N_PROFILES; i++)
      g_variant_builder_add_value(&ab, g_variant_new_string(profiles[i].name));
    g_variant_builder_add_value(&tb, g_variant_builder_end(&ab));
    g_dbus_method_invocation_return_value(invocation, g_variant_builder_end(&tb));
  } else if (g_strcmp0(method_name, "ApplyProfile") == 0) {
    const gchar *profile = NULL;
    g_variant_get(parameters, "(s)", &profile);
    if (!apply_profile_locked(settings, profile)) {
      g_dbus_method_invocation_return_error(invocation, G_IO_ERROR,
          G_IO_ERROR_INVALID_ARGUMENT, "Unknown accessibility profile '%s'", profile);
      return;
    }
    g_dbus_method_invocation_return_value(invocation, NULL);
  } else {
    g_dbus_method_invocation_return_error(invocation, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
                                          "No such method '%s'", method_name);
  }
}

static const GDBusInterfaceVTable vtable = {
  .method_call = method_call,
  .get_property = get_property,
  .set_property = set_property,
};

static gboolean apply_profile_locked(GSettings *settings, const gchar *profile) {
  gboolean hc = FALSE, sm = FALSE, cf = FALSE, ts = FALSE;
  gboolean va = FALSE, sn = FALSE, osk = FALSE, sk = FALSE, sl = FALSE, bk = FALSE, sr = FALSE;
  gboolean profile_found = FALSE;

  for (guint i = 0; i < N_PROFILES; i++) {
    if (g_strcmp0(profiles[i].name, profile) == 0) {
      hc = profiles[i].high_contrast;
      sm = profiles[i].screen_magnifier;
      cf = profiles[i].color_filters;
      ts = profiles[i].text_scaling;
      va = profiles[i].visual_alerts;
      sn = profiles[i].speech_notifications;
      osk = profiles[i].on_screen_keyboard;
      sk = profiles[i].sticky_keys;
      sl = profiles[i].slow_keys;
      bk = profiles[i].bounce_keys;
      sr = profiles[i].screen_reader;
      profile_found = TRUE;
      break;
    }
  }

  if (!profile_found) {
    return FALSE;
  }

  g_settings_set_boolean(settings, "high-contrast", hc);
  g_settings_set_boolean(settings, "screen-magnifier", sm);
  g_settings_set_boolean(settings, "color-filters", cf);
  g_settings_set_boolean(settings, "text-scaling", ts);
  g_settings_set_boolean(settings, "visual-alerts", va);
  g_settings_set_boolean(settings, "speech-notifications", sn);
  g_settings_set_boolean(settings, "on-screen-keyboard", osk);
  g_settings_set_boolean(settings, "sticky-keys", sk);
  g_settings_set_boolean(settings, "slow-keys", sl);
  g_settings_set_boolean(settings, "bounce-keys", bk);
  g_settings_set_boolean(settings, "screen-reader", sr);

  gboolean any = hc || sm || cf || ts || va || sn || osk || sk || sl || bk || sr;
  g_settings_set_boolean(settings, "enable", any);
  return TRUE;
}

static void on_bus_acquired(GDBusConnection *connection,
                            const gchar *name,
                            gpointer user_data) {
  NexarisAccessibilityManager *self = (NexarisAccessibilityManager *)user_data;
  GError *error = NULL;
  self->connection = g_object_ref(connection);
  self->registration_id = g_dbus_connection_register_object(connection,
      NEXARIS_ACCESSIBILITY_PATH, self->node_info->interfaces[0],
      &vtable, self, NULL, &error);
  if (error != NULL) {
    g_critical("Failed to register accessibility object: %s", error->message);
    g_error_free(error);
  } else {
    self->registered = TRUE;
  }
  g_info("Accessibility manager registered on session bus");
}

/* Wayfire screen magnifier integration hooks.
 * These functions provide entry points for the Wayfire compositor
 * to apply screen magnification based on the accessibility settings.
 * The actual implementation would be in a Wayfire plugin or extension.
 */

/* Apply screen magnification to the compositor output.
 * @workarea: the workarea rectangle of the primary monitor
 * @factor: magnification factor (1.0 = no magnification, 2.0 = 2x, etc.)
 * @enabled: whether magnification is enabled
 */
void nexaris_accessibility_magnifier_apply(GdkRectangle *workarea,
                                            gdouble factor,
                                            gboolean enabled) {
  if (!enabled) {
    g_info("Screen magnifier disabled - no magnification applied");
    return;
  }
  g_info("Screen magnifier applying factor=%.1f to workarea "
         "x=%d y=%d w=%d h=%d",
         factor, workarea->x, workarea->y, workarea->width, workarea->height);
  /* TODO: Actual Wayfire integration would go here */
}

/* Set the screen magnifier enabled state.
 * @enabled: TRUE to enable, FALSE to disable
 *
 * Wayfire plugin should implement the actual magnification logic.
 * This function is called when the D-Bus ScreenMagnifier property changes.
 */
void nexaris_accessibility_magnifier_set_enabled(gboolean enabled) {
  g_info("Screen magnifier enabled state set to %s",
         enabled ? "TRUE" : "FALSE");
  /* TODO: Wayfire plugin would handle the actual enable/disable */
}

/* Get the current magnifier factor.
 * @returns: the current magnifier-factor setting (1.0 to 8.0, default 1.5)
 *
 * Wayfire plugin can use this to synchronize its internal state.
 * This function is called when needed by the Wayfire extension.
 * @returns: current magnifier factor
 */
gdouble nexaris_accessibility_magnifier_get_factor(void) {
  GSettings *settings = nexaris_accessibility_settings_ref();
  return g_settings_get_double(settings, "magnifier-factor");
}

/* Register the magnifier integration functions for external use.
 * Wayfire plugins should call this during initialization to set up
 * the magnifier hooks.
 */
void nexaris_accessibility_magnifier_register_hooks(void) {
  g_info("Screen magnifier integration hooks registered");
  /* TODO: Wayfire plugin registration logic */
}

static void on_name_lost(GDBusConnection *connection,
                         const gchar *name,
                         gpointer user_data) {
  NexarisAccessibilityManager *self = (NexarisAccessibilityManager *)user_data;
  self->registered = FALSE;
  if (self->loop != NULL)
    g_main_loop_quit(self->loop);
}

NexarisAccessibilityManager *nexaris_accessibility_manager_new(void) {
  NexarisAccessibilityManager *self = g_new0(NexarisAccessibilityManager, 1);
  self->settings = nexaris_accessibility_settings_ref();
  self->settings_changed_id = g_signal_connect(self->settings, "changed",
                                                G_CALLBACK(on_settings_changed), self);
  self->node_info = g_dbus_node_info_new_for_xml(introspection_xml, NULL);
  if (self->node_info == NULL)
    g_error("Failed to parse D-Bus introspection XML");
  self->loop = g_main_loop_new(NULL, FALSE);
  self->owner_id = g_bus_own_name(G_BUS_TYPE_SESSION, NEXARIS_ACCESSIBILITY_SERVICE,
      G_BUS_NAME_OWNER_FLAGS_NONE, on_bus_acquired, NULL, on_name_lost, self, NULL);
  return self;
}

void nexaris_accessibility_manager_run(NexarisAccessibilityManager *manager) {
  if (manager->loop != NULL)
    g_main_loop_run(manager->loop);
}

void nexaris_accessibility_manager_free(NexarisAccessibilityManager *manager) {
  if (manager == NULL)
    return;
  if (manager->owner_id != 0)
    g_bus_unown_name(manager->owner_id);
  if (manager->settings_changed_id != 0)
    g_signal_handler_disconnect(manager->settings, manager->settings_changed_id);
  if (manager->registered && manager->connection != NULL && manager->registration_id != 0)
    g_dbus_connection_unregister_object(manager->connection, manager->registration_id);
  if (manager->connection != NULL)
    g_object_unref(manager->connection);
  if (manager->settings != NULL)
    g_object_unref(manager->settings);
  if (manager->node_info != NULL)
    g_dbus_node_info_unref(manager->node_info);
  if (manager->loop != NULL)
    g_main_loop_unref(manager->loop);
  g_free(manager);
}
