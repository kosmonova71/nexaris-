#include <config.h>

#include <string.h>

#include <gio/gio.h>
#include <glib/gi18n.h>

#include "display-profiles.h"

struct DisplayProfiles
{
    GSettings *settings;
};

static char **
profile_names_get (DisplayProfiles *profiles)
{
    return g_settings_get_strv (profiles->settings, "profile-names");
}

static void
profile_names_set (DisplayProfiles *profiles, char **names)
{
    g_settings_set_strv (profiles->settings, "profile-names", (const gchar *const *) names);
}

static gboolean
strv_contains (char **strv, const char *str)
{
    guint i;

    if (strv == NULL)
        return FALSE;

    for (i = 0; strv[i] != NULL; i++)
    {
        if (g_strcmp0 (strv[i], str) == 0)
            return TRUE;
    }

    return FALSE;
}

static char **
strv_add (char **strv, const char *str)
{
    guint len = 0;
    char **new_strv;

    if (strv != NULL)
    {
        while (strv[len] != NULL)
            len++;
    }

    new_strv = g_new0 (char *, len + 2);
    for (guint i = 0; i < len; i++)
        new_strv[i] = g_strdup (strv[i]);
    new_strv[len] = g_strdup (str);

    g_strfreev (strv);
    return new_strv;
}

static char **
strv_remove (char **strv, const char *str)
{
    guint len = 0, j = 0;
    char **new_strv;

    if (strv == NULL)
        return NULL;

    while (strv[len] != NULL)
        len++;

    new_strv = g_new0 (char *, len + 1);
    for (guint i = 0; i < len; i++)
    {
        if (g_strcmp0 (strv[i], str) != 0)
            new_strv[j++] = g_strdup (strv[i]);
    }

    g_strfreev (strv);
    return new_strv;
}

static void
heads_to_variant (GArray *heads, GVariantBuilder *builder)
{
    guint i;

    for (i = 0; i < heads->len; i++)
    {
        OutputHead *head = &g_array_index (heads, OutputHead, i);
        int w, h;

        GVariantBuilder head_builder;
        g_variant_builder_init (&head_builder, G_VARIANT_TYPE ("a{sv}"));

        g_variant_builder_add (&head_builder, "{sv}", "name", g_variant_new_string (head->name ? head->name : ""));
        g_variant_builder_add (&head_builder, "{sv}", "description",
                               g_variant_new_string (head->description ? head->description : ""));
        g_variant_builder_add (&head_builder, "{sv}", "enabled", g_variant_new_boolean (head->enabled));
        g_variant_builder_add (&head_builder, "{sv}", "x", g_variant_new_int32 (head->x));
        g_variant_builder_add (&head_builder, "{sv}", "y", g_variant_new_int32 (head->y));
        g_variant_builder_add (&head_builder, "{sv}", "transform", g_variant_new_int32 (head->transform));
        g_variant_builder_add (&head_builder, "{sv}", "scale", g_variant_new_double (head->scale));
        g_variant_builder_add (&head_builder, "{sv}", "adaptive_sync", g_variant_new_boolean (head->adaptive_sync));
        display_head_get_size (head, &w, &h);
        g_variant_builder_add (&head_builder, "{sv}", "width", g_variant_new_int32 (w));
        g_variant_builder_add (&head_builder, "{sv}", "height", g_variant_new_int32 (h));
        g_variant_builder_add (&head_builder, "{sv}", "rate", g_variant_new_int32 (head->rate));
        g_variant_builder_add (&head_builder, "{sv}", "primary", g_variant_new_boolean (head->primary));
        g_variant_builder_add (&head_builder, "{sv}", "internal", g_variant_new_boolean (head->internal));
        g_variant_builder_add (&head_builder, "{sv}", "mirror_of",
                               g_variant_new_string (head->mirror_of ? head->mirror_of : ""));

        g_variant_builder_add (builder, "a{sv}", &head_builder);
    }
}

static GArray *
variant_to_heads (GVariant *value)
{
    GArray *heads = g_array_new (FALSE, FALSE, sizeof (OutputHead));
    GVariantIter iter;
    gpointer value_ptr;

    g_variant_iter_init (&iter, value);

    while (g_variant_iter_next (&iter, "@a{sv}", &value_ptr))
    {
        GVariant *head_var = value_ptr;
        OutputHead head;
        gchar *name = NULL, *description = NULL, *mirror_of = NULL;
        gboolean enabled = FALSE, adaptive_sync = FALSE, primary = FALSE, internal = FALSE;
        gint32 x = 0, y = 0, transform = 0, width = 0, height = 0, rate = 0;
        gdouble scale = 1.0;

        g_variant_get (head_var, "a{sv}",
                       "name", &name,
                       "description", &description,
                       "enabled", &enabled,
                       "x", &x,
                       "y", &y,
                       "transform", &transform,
                       "scale", &scale,
                       "adaptive_sync", &adaptive_sync,
                       "width", &width,
                       "height", &height,
                       "rate", &rate,
                       "primary", &primary,
                       "internal", &internal,
                       "mirror_of", &mirror_of,
                       NULL);

        memset (&head, 0, sizeof (head));
        head.name = name ? name : g_strdup ("");
        head.description = description ? description : g_strdup ("");
        head.enabled = enabled;
        head.x = x;
        head.y = y;
        head.transform = transform;
        head.scale = scale;
        head.adaptive_sync = adaptive_sync;
        head.width = width;
        head.height = height;
        head.rate = rate;
        head.primary = primary;
        head.internal = internal;
        head.mirror_of = mirror_of ? mirror_of : NULL;
        head.modes = g_array_new (FALSE, FALSE, sizeof (Mode));

        g_array_append_val (heads, head);

        g_free (name);
        g_free (description);
        g_free (mirror_of);
        g_variant_unref (head_var);
    }

    return heads;
}

DisplayProfiles *
display_profiles_new (void)
{
    DisplayProfiles *profiles = g_new0 (DisplayProfiles, 1);
    profiles->settings = g_settings_new ("org.nexaris.display-settings");
    return profiles;
}

void
display_profiles_free (DisplayProfiles *profiles)
{
    if (profiles)
    {
        g_object_unref (profiles->settings);
        g_free (profiles);
    }
}

void
display_profiles_save (DisplayProfiles *profiles, const char *name, GArray *heads)
{
    GVariantBuilder arr_builder;
    g_variant_builder_init (&arr_builder, G_VARIANT_TYPE ("aa{sa{sv}}"));
    heads_to_variant (heads, &arr_builder);

    g_settings_set_value (profiles->settings, name, g_variant_builder_end (&arr_builder));

    if (!strv_contains (profile_names_get (profiles), name))
    {
        char **names = profile_names_get (profiles);
        names = strv_add (names, name);
        profile_names_set (profiles, names);
        g_strfreev (names);
    }
}

gboolean
display_profiles_restore (DisplayProfiles *profiles, const char *name, GArray *heads)
{
    GVariant *value = g_settings_get_value (profiles->settings, name);
    GArray *restored;

    if (value == NULL || !g_variant_is_of_type (value, G_VARIANT_TYPE ("aa{sa{sv}}")))
    {
        g_clear_pointer (&value, g_variant_unref);
        return FALSE;
    }

    restored = variant_to_heads (value);
    g_clear_pointer (&value, g_variant_unref);

    display_heads_free (heads);
    g_array_append_vals (heads, restored->data, restored->len);
    g_array_free (restored, FALSE);

    return TRUE;
}

void
display_profiles_delete (DisplayProfiles *profiles, const char *name)
{
    g_autoptr (GError) error = NULL;

    g_settings_reset (profiles->settings, name);

    char **names = profile_names_get (profiles);
    names = strv_remove (names, name);
    profile_names_set (profiles, names);
    g_strfreev (names);
}

char **
display_profiles_list_names (DisplayProfiles *profiles)
{
    return profile_names_get (profiles);
}

gboolean
display_profiles_has (DisplayProfiles *profiles, const char *name)
{
    GVariant *value = g_settings_get_value (profiles->settings, name);
    gboolean result = value != NULL && g_variant_is_of_type (value, G_VARIANT_TYPE ("aa{sa{sv}}"));
    g_clear_pointer (&value, g_variant_unref);
    return result;
}

gboolean
display_profiles_restore_last (DisplayProfiles *profiles, GArray *heads)
{
    GVariant *value = g_settings_get_value (profiles->settings, "last-configuration");
    GArray *restored;

    if (value == NULL || !g_variant_is_of_type (value, G_VARIANT_TYPE ("a{sa{sv}}")))
    {
        g_clear_pointer (&value, g_variant_unref);
        return FALSE;
    }

    restored = variant_to_heads (value);
    g_clear_pointer (&value, g_variant_unref);

    display_heads_free (heads);
    g_array_append_vals (heads, restored->data, restored->len);
    g_array_free (restored, FALSE);

    return TRUE;
}

void
display_profiles_save_last (DisplayProfiles *profiles, GArray *heads)
{
    GVariantBuilder builder;
    g_variant_builder_init (&builder, G_VARIANT_TYPE ("a{sa{sv}}"));

    for (guint i = 0; i < heads->len; i++)
    {
        OutputHead *head = &g_array_index (heads, OutputHead, i);
        GVariantBuilder head_builder;
        g_variant_builder_init (&head_builder, G_VARIANT_TYPE ("a{sv}"));

        g_variant_builder_add (&head_builder, "{sv}", "name", g_variant_new_string (head->name ? head->name : ""));
        g_variant_builder_add (&head_builder, "{sv}", "description",
                               g_variant_new_string (head->description ? head->description : ""));
        g_variant_builder_add (&head_builder, "{sv}", "enabled", g_variant_new_boolean (head->enabled));
        g_variant_builder_add (&head_builder, "{sv}", "x", g_variant_new_int32 (head->x));
        g_variant_builder_add (&head_builder, "{sv}", "y", g_variant_new_int32 (head->y));
        g_variant_builder_add (&head_builder, "{sv}", "transform", g_variant_new_int32 (head->transform));
        g_variant_builder_add (&head_builder, "{sv}", "scale", g_variant_new_double (head->scale));
        g_variant_builder_add (&head_builder, "{sv}", "adaptive_sync", g_variant_new_boolean (head->adaptive_sync));
        g_variant_builder_add (&head_builder, "{sv}", "primary", g_variant_new_boolean (head->primary));
        g_variant_builder_add (&head_builder, "{sv}", "mirror_of",
                               g_variant_new_string (head->mirror_of ? head->mirror_of : ""));

        g_variant_builder_add (&builder, "{sv}", head->name ? head->name : "", &head_builder);
    }

    g_settings_set_value (profiles->settings, "last-configuration", g_variant_builder_end (&builder));
}
