#include <config.h>
#include <string.h>
#include <unistd.h>

#include <glib/gi18n.h>
#include <gdk/gdk.h>
#include <gdk/wayland/gdkwayland.h>
#include <gio/gio.h>

#include "display-backend.h"
#include "display-head.h"
#include "wlr-output-management-unstable-v1-client-protocol.h"

#define WLR_OUTPUT_MANAGER_VERSION 4

struct DisplayBackend
{
    char                       *name;
    DisplayBackendFeatures      features;
    DisplayBackendChangedFunc   changed;
    gpointer                    changed_data;
    void                      (*refresh)       (DisplayBackend *backend);
    void                      (*apply)         (DisplayBackend *backend,
                                                GArray         *heads,
                                                gboolean        temporary,
                                                DisplayBackendAppliedFunc done,
                                                gpointer        data);
    void                      (*save)          (DisplayBackend *backend,
                                                DisplayBackendAppliedFunc done,
                                                gpointer        data);
    void                      (*free)          (DisplayBackend *backend);
};

/* ------------------------------------------------------------------ *
 *  Protocol backend (zwlr_output_manager_v1)                         *
 * ------------------------------------------------------------------ */

typedef struct ProtocolMode ProtocolMode;
typedef struct ProtocolHead ProtocolHead;
typedef struct ProtocolBackend ProtocolBackend;

struct ProtocolMode
{
    ProtocolHead              *head;
    struct zwlr_output_mode_v1 *proxy;
    Mode                       mode;
};

struct ProtocolHead
{
    ProtocolBackend            *backend;
    struct zwlr_output_head_v1 *proxy;
    char                       *name;
    char                       *description;
    gboolean                    enabled;
    int                         x;
    int                         y;
    int                         transform;
    double                      scale;
    gboolean                    adaptive_sync;
    ProtocolMode               *current;
    GPtrArray                  *modes;
    gboolean                    internal;
    gboolean                    primary;
};

struct ProtocolBackend
{
    DisplayBackend               base;
    struct wl_display           *display;
    struct wl_registry          *registry;
    guint32                      wlr_name;
    guint32                      wlr_version;
    struct zwlr_output_manager_v1 *manager;
    GList                       *heads;
    guint32                      serial;
    gboolean                     done;
    guint                        emit_id;
};

typedef struct
{
    struct zwlr_output_configuration_v1 *configuration;
    DisplayBackendAppliedFunc            done;
    gpointer                             data;
} ProtocolApply;

static gboolean
protocol_emit_changed (gpointer data)
{
    ProtocolBackend *self = data;
    GArray *heads = g_array_new (FALSE, FALSE, sizeof (OutputHead));
    GList *l;

    self->emit_id = 0;

    for (l = self->heads; l != NULL; l = l->next)
    {
        ProtocolHead *ph = l->data;
        OutputHead head;

        memset (&head, 0, sizeof (head));
        head.name = g_strdup (ph->name);
        head.description = g_strdup (ph->description ? ph->description : ph->name);
        head.enabled = ph->enabled;
        head.x = ph->x;
        head.y = ph->y;
        head.transform = ph->transform & 0x3;
        head.scale = ph->scale > 0.0 ? ph->scale : 1.0;
        head.adaptive_sync_supported = ph->adaptive_sync ? 1 : -1;
        head.adaptive_sync = ph->adaptive_sync;
        head.modes = g_array_new (FALSE, FALSE, sizeof (Mode));
        head.internal = ph->internal;
        head.primary = ph->primary;

        if (ph->enabled && ph->current)
        {
            head.width = ph->current->mode.width;
            head.height = ph->current->mode.height;
            head.rate = ph->current->mode.rate;
            head.preferred = ph->current->mode.preferred;
            g_array_append_val (head.modes, ph->current->mode);
        }

        for (guint i = 0; i < ph->modes->len; i++)
        {
            ProtocolMode *pm = g_ptr_array_index (ph->modes, i);

            if (pm->mode.width <= 0 || pm->mode.height <= 0)
                continue;
            if (display_head_has_mode (&head, pm->mode.width, pm->mode.height, pm->mode.rate))
                continue;
            g_array_append_val (head.modes, pm->mode);
        }

        g_array_append_val (heads, head);
    }

    self->base.changed (heads, NULL, self->base.changed_data);
    return G_SOURCE_REMOVE;
}

static void
protocol_schedule_changed (ProtocolBackend *self)
{
    if (self->done && self->emit_id == 0)
        self->emit_id = g_idle_add (protocol_emit_changed, self);
}

static void
protocol_mode_destroy (ProtocolMode *pm)
{
    if (pm->head->current == pm)
        pm->head->current = NULL;
    if (zwlr_output_mode_v1_get_version (pm->proxy) >= ZWLR_OUTPUT_MODE_V1_RELEASE_SINCE_VERSION)
        zwlr_output_mode_v1_release (pm->proxy);
    else
        zwlr_output_mode_v1_destroy (pm->proxy);
    g_free (pm);
}

static void
protocol_mode_size (void *data, struct zwlr_output_mode_v1 *mode, int32_t width, int32_t height)
{
    ProtocolMode *pm = data;
    pm->mode.width = width;
    pm->mode.height = height;
}

static void
protocol_mode_refresh (void *data, struct zwlr_output_mode_v1 *mode, int32_t refresh)
{
    ProtocolMode *pm = data;
    pm->mode.rate = refresh;
}

static void
protocol_mode_preferred (void *data, struct zwlr_output_mode_v1 *mode)
{
    ProtocolMode *pm = data;
    pm->mode.preferred = TRUE;
}

static void
protocol_mode_finished (void *data, struct zwlr_output_mode_v1 *mode)
{
    ProtocolMode *pm = data;
    g_ptr_array_remove (pm->head->modes, pm);
}

static const struct zwlr_output_mode_v1_listener protocol_mode_listener = {
    .size = protocol_mode_size,
    .refresh = protocol_mode_refresh,
    .preferred = protocol_mode_preferred,
    .finished = protocol_mode_finished,
};

static void
protocol_head_free (ProtocolHead *ph)
{
    g_ptr_array_free (ph->modes, TRUE);
    if (zwlr_output_head_v1_get_version (ph->proxy) >= ZWLR_OUTPUT_HEAD_V1_RELEASE_SINCE_VERSION)
        zwlr_output_head_v1_release (ph->proxy);
    else
        zwlr_output_head_v1_destroy (ph->proxy);
    g_free (ph->name);
    g_free (ph->description);
    g_free (ph);
}

static void
protocol_head_name (void *data, struct zwlr_output_head_v1 *head, const char *name)
{
    ProtocolHead *ph = data;
    g_free (ph->name);
    ph->name = g_strdup (name);
}

static void
protocol_head_description (void *data, struct zwlr_output_head_v1 *head, const char *description)
{
    ProtocolHead *ph = data;
    g_free (ph->description);
    ph->description = g_strdup (description);
}

static void
protocol_head_mode (void *data, struct zwlr_output_head_v1 *head, struct zwlr_output_mode_v1 *mode)
{
    ProtocolHead *ph = data;
    ProtocolMode *pm = g_new0 (ProtocolMode, 1);
    pm->head = ph;
    pm->proxy = mode;
    zwlr_output_mode_v1_add_listener (mode, &protocol_mode_listener, pm);
    g_ptr_array_add (ph->modes, pm);
}

static void
protocol_head_enabled (void *data, struct zwlr_output_head_v1 *head, int32_t enabled)
{
    ProtocolHead *ph = data;
    ph->enabled = enabled != 0;
    if (!ph->enabled)
        ph->current = NULL;
}

static void
protocol_head_current_mode (void *data, struct zwlr_output_head_v1 *head, struct zwlr_output_mode_v1 *mode)
{
    ProtocolHead *ph = data;
    guint i;

    ph->current = NULL;
    for (i = 0; i < ph->modes->len; i++)
    {
        ProtocolMode *pm = g_ptr_array_index (ph->modes, i);
        if (pm->proxy == mode)
            ph->current = pm;
    }
}

static void
protocol_head_position (void *data, struct zwlr_output_head_v1 *head, int32_t x, int32_t y)
{
    ProtocolHead *ph = data;
    ph->x = x;
    ph->y = y;
}

static void
protocol_head_transform (void *data, struct zwlr_output_head_v1 *head, int32_t transform)
{
    ProtocolHead *ph = data;
    ph->transform = transform;
}

static void
protocol_head_scale (void *data, struct zwlr_output_head_v1 *head, wl_fixed_t scale)
{
    ProtocolHead *ph = data;
    ph->scale = wl_fixed_to_double (scale);
}

static void
protocol_head_finished (void *data, struct zwlr_output_head_v1 *head)
{
    ProtocolHead *ph = data;
    ProtocolBackend *self = ph->backend;
    self->heads = g_list_remove (self->heads, ph);
    protocol_head_free (ph);
    protocol_schedule_changed (self);
}

static void
protocol_head_adaptive_sync (void *data, struct zwlr_output_head_v1 *head, uint32_t state)
{
    ProtocolHead *ph = data;
    ph->adaptive_sync = state == ZWLR_OUTPUT_HEAD_V1_ADAPTIVE_SYNC_STATE_ENABLED;
}

static const struct zwlr_output_head_v1_listener protocol_head_listener = {
    .name = protocol_head_name,
    .description = protocol_head_description,
    .mode = protocol_head_mode,
    .enabled = protocol_head_enabled,
    .current_mode = protocol_head_current_mode,
    .position = protocol_head_position,
    .transform = protocol_head_transform,
    .scale = protocol_head_scale,
    .finished = protocol_head_finished,
    .adaptive_sync = protocol_head_adaptive_sync,
};

static void
protocol_manager_head (void *data, struct zwlr_output_manager_v1 *manager, struct zwlr_output_head_v1 *head)
{
    ProtocolBackend *self = data;
    ProtocolHead *ph = g_new0 (ProtocolHead, 1);

    ph->backend = self;
    ph->proxy = head;
    ph->scale = 1.0;
    ph->modes = g_ptr_array_new_with_free_func ((GDestroyNotify) protocol_mode_destroy);
    zwlr_output_head_v1_add_listener (head, &protocol_head_listener, ph);
    self->heads = g_list_append (self->heads, ph);
}

static void
protocol_manager_done (void *data, struct zwlr_output_manager_v1 *manager, uint32_t serial)
{
    ProtocolBackend *self = data;
    self->serial = serial;
    self->done = TRUE;
    protocol_schedule_changed (self);
}

static void
protocol_manager_finished (void *data, struct zwlr_output_manager_v1 *manager)
{
}

static const struct zwlr_output_manager_v1_listener protocol_manager_listener = {
    .head = protocol_manager_head,
    .done = protocol_manager_done,
    .finished = protocol_manager_finished,
};

static void
protocol_registry_global (void *data, struct wl_registry *registry, uint32_t name,
                          const char *interface, uint32_t version)
{
    ProtocolBackend *self = data;

    if (strcmp (interface, zwlr_output_manager_v1_interface.name) == 0)
    {
        self->wlr_name = name;
        self->wlr_version = version < WLR_OUTPUT_MANAGER_VERSION ? version : WLR_OUTPUT_MANAGER_VERSION;
    }
}

static const struct wl_registry_listener protocol_registry_listener = {
    .global = protocol_registry_global,
};

static void
protocol_apply_finish (ProtocolApply *call, const char *error)
{
    zwlr_output_configuration_v1_destroy (call->configuration);
    call->done (error, call->data);
    g_free (call);
}

static void
protocol_configuration_succeeded (void *data, struct zwlr_output_configuration_v1 *configuration)
{
    protocol_apply_finish (data, NULL);
}

static void
protocol_configuration_failed (void *data, struct zwlr_output_configuration_v1 *configuration)
{
    protocol_apply_finish (data, _("The compositor could not apply the configuration."));
}

static void
protocol_configuration_cancelled (void *data, struct zwlr_output_configuration_v1 *configuration)
{
    protocol_apply_finish (data, _("The monitors changed while the configuration was being applied."));
}

static const struct zwlr_output_configuration_v1_listener protocol_configuration_listener = {
    .succeeded = protocol_configuration_succeeded,
    .failed = protocol_configuration_failed,
    .cancelled = protocol_configuration_cancelled,
};

static void
protocol_refresh (DisplayBackend *backend)
{
    protocol_schedule_changed ((ProtocolBackend *) backend);
}

static ProtocolHead *
protocol_find_head (ProtocolBackend *self, const char *name)
{
    GList *l;

    for (l = self->heads; l != NULL; l = l->next)
    {
        ProtocolHead *ph = l->data;
        if (g_strcmp0 (ph->name, name) == 0)
            return ph;
    }
    return NULL;
}

static ProtocolMode *
protocol_find_mode (ProtocolHead *ph, int width, int height, int rate)
{
    ProtocolMode *best = NULL;
    guint i;

    for (i = 0; i < ph->modes->len; i++)
    {
        ProtocolMode *pm = g_ptr_array_index (ph->modes, i);

        if (pm->mode.width != width || pm->mode.height != height)
            continue;
        if (pm->mode.rate == rate)
            return pm;
        if (rate <= 0 && (best == NULL || pm->mode.rate > best->mode.rate))
            best = pm;
    }

    return best;
}

static void
protocol_apply (DisplayBackend            *backend,
                GArray                    *heads,
                gboolean                   temporary,
                DisplayBackendAppliedFunc  done,
                gpointer                   data)
{
    ProtocolBackend *self = (ProtocolBackend *) backend;
    ProtocolApply *call = g_new0 (ProtocolApply, 1);
    guint i;

    call->done = done;
    call->data = data;
    call->configuration = zwlr_output_manager_v1_create_configuration (self->manager, self->serial);
    zwlr_output_configuration_v1_add_listener (call->configuration, &protocol_configuration_listener, call);

    for (i = 0; i < heads->len; i++)
    {
        OutputHead *head = &g_array_index (heads, OutputHead, i);
        ProtocolHead *ph = protocol_find_head (self, head->name);
        struct zwlr_output_configuration_head_v1 *ch;
        ProtocolMode *pm;
        int width = head->width, height = head->height;

        if (ph == NULL)
            continue;

        if (!head->enabled)
        {
            zwlr_output_configuration_v1_disable_head (call->configuration, ph->proxy);
            continue;
        }

        ch = zwlr_output_configuration_v1_enable_head (call->configuration, ph->proxy);

        if (width <= 0 || height <= 0)
            display_head_get_preferred_size (head, &width, &height);
        pm = protocol_find_mode (ph, width, height, head->rate);
        if (pm)
            zwlr_output_configuration_head_v1_set_mode (ch, pm->proxy);
        else if (width > 0 && height > 0)
            zwlr_output_configuration_head_v1_set_custom_mode (ch, width, height, head->rate);

        zwlr_output_configuration_head_v1_set_position (ch, head->x, head->y);
        zwlr_output_configuration_head_v1_set_transform (ch, head->transform & 0x3);
        zwlr_output_configuration_head_v1_set_scale (ch, wl_fixed_from_double (head->scale > 0.0 ? head->scale : 1.0));
    }

    zwlr_output_configuration_v1_apply (call->configuration);
    wl_display_flush (self->display);
}

static void
protocol_free (DisplayBackend *backend)
{
    ProtocolBackend *self = (ProtocolBackend *) backend;

    if (self->emit_id)
        g_source_remove (self->emit_id);
    g_list_free_full (self->heads, (GDestroyNotify) protocol_head_free);
    if (self->manager)
    {
        zwlr_output_manager_v1_stop (self->manager);
        zwlr_output_manager_v1_destroy (self->manager);
    }
    if (self->registry)
        wl_registry_destroy (self->registry);
    wl_display_flush (self->display);
    g_free (self);
}

DisplayBackend *
display_backend_protocol_new (DisplayBackendChangedFunc changed, gpointer data)
{
    GdkDisplay *gdk_display = gdk_display_get_default ();
    ProtocolBackend *self;

    if (gdk_display == NULL || !GDK_IS_WAYLAND_DISPLAY (gdk_display))
        return NULL;

    self = g_new0 (ProtocolBackend, 1);
    self->display = gdk_wayland_display_get_wl_display (GDK_WAYLAND_DISPLAY (gdk_display));
    self->registry = wl_display_get_registry (self->display);
    wl_registry_add_listener (self->registry, &protocol_registry_listener, self);
    wl_display_roundtrip (self->display);

    if (self->wlr_name == 0)
    {
        wl_registry_destroy (self->registry);
        g_free (self);
        return NULL;
    }

    self->base.name = "wlr-output-management";
    self->base.features = DISPLAY_BACKEND_PRIMARY | DISPLAY_BACKEND_IDENTITY |
                          DISPLAY_BACKEND_MIRROR | DISPLAY_BACKEND_TEMPORARY;
    self->base.changed = changed;
    self->base.changed_data = data;
    self->base.refresh = protocol_refresh;
    self->base.apply = protocol_apply;
    self->base.free = protocol_free;

    self->manager = wl_registry_bind (self->registry, self->wlr_name,
                                      &zwlr_output_manager_v1_interface, self->wlr_version);
    zwlr_output_manager_v1_add_listener (self->manager, &protocol_manager_listener, self);
    wl_display_roundtrip (self->display);
    wl_display_roundtrip (self->display);

    return &self->base;
}

/* ------------------------------------------------------------------ *
 *  wl_output read-only fallback                                      *
 * ------------------------------------------------------------------ */

typedef struct
{
    struct wl_output *proxy;
    uint32_t          global_name;
    OutputHead        head;
    gboolean          initialized;
    char             *make;
    char             *model;
} WloutOutput;

typedef struct
{
    DisplayBackend base;
    struct wl_registry *registry;
    GArray     *outputs;
    guint       emit_source;
    gint64      first_bind_time;
} WloutBackend;

static gboolean wlout_emit (gpointer data);
static void wlout_output_free (WloutOutput *out);

static void
wlout_schedule_emit (WloutBackend *self)
{
    if (self->emit_source == 0)
        self->emit_source = g_timeout_add (150, (GSourceFunc) wlout_emit, self);
}

static void
wlout_geometry (void *data, struct wl_output *output,
               int32_t x, int32_t y, int32_t physical_width, int32_t physical_height,
               int32_t subpixel, const char *make, const char *model, int32_t transform)
{
    WloutOutput *out = data;

    (void) output;
    (void) physical_width;
    (void) physical_height;
    (void) subpixel;

    out->head.x = x;
    out->head.y = y;
    out->head.transform = transform;

    g_free (out->make);
    g_free (out->model);
    out->make = make ? g_strdup (make) : NULL;
    out->model = model ? g_strdup (model) : NULL;

    if (out->head.description[0] == '\0' && (out->make != NULL || out->model != NULL))
    {
        g_free (out->head.description);
        out->head.description = g_strdup_printf ("%s %s",
                                                 out->make ? out->make : "",
                                                 out->model ? out->model : "");
    }
}

static void
wlout_mode (void *data, struct wl_output *output, uint32_t flags,
            int32_t width, int32_t height, int32_t refresh)
{
    WloutOutput *out = data;
    guint i;
    gboolean is_current = (flags & WL_OUTPUT_MODE_CURRENT) != 0;
    gboolean is_preferred = (flags & WL_OUTPUT_MODE_PREFERRED) != 0;

    (void) output;

    for (i = 0; i < out->head.modes->len; i++)
    {
        Mode *existing = &g_array_index (out->head.modes, Mode, i);

        if (existing->width == width && existing->height == height && existing->rate == refresh)
        {
            existing->preferred = is_preferred;
            if (is_current)
            {
                out->head.width = width;
                out->head.height = height;
                out->head.rate = refresh;
                out->head.preferred = is_preferred;
            }
            return;
        }
    }

    Mode mode;
    memset (&mode, 0, sizeof (mode));
    mode.width = width;
    mode.height = height;
    mode.rate = refresh;
    mode.preferred = is_preferred;
    g_array_append_val (out->head.modes, mode);

    if (is_current)
    {
        out->head.width = width;
        out->head.height = height;
        out->head.rate = refresh;
        out->head.preferred = is_preferred;
    }
}

static void
wlout_done (void *data, struct wl_output *output)
{
    WloutOutput *out = data;

    (void) output;
    out->initialized = TRUE;
}

static void
wlout_scale (void *data, struct wl_output *output, int32_t factor)
{
    WloutOutput *out = data;

    (void) output;
    out->head.scale = factor > 0 ? factor : 1;
}

static void
wlout_name (void *data, struct wl_output *output, const char *name)
{
    WloutOutput *out = data;

    (void) output;
    g_clear_pointer (&out->head.name, g_free);
    out->head.name = g_strdup (name ? name : "");
}

static void
wlout_description (void *data, struct wl_output *output, const char *description)
{
    WloutOutput *out = data;

    (void) output;
    g_clear_pointer (&out->head.description, g_free);
    out->head.description = g_strdup (description ? description : "");
}

static const struct wl_output_listener wlout_output_listener = {
    .geometry = wlout_geometry,
    .mode = wlout_mode,
    .done = wlout_done,
    .scale = wlout_scale,
    .name = wlout_name,
    .description = wlout_description,
};

static void
wlout_registry_global (void *data, struct wl_registry *registry, uint32_t name,
                       const char *interface, uint32_t version)
{
    WloutBackend *self = data;
    WloutOutput *out;

    if (strcmp (interface, wl_output_interface.name) != 0)
        return;

    out = g_new0 (WloutOutput, 1);
    out->global_name = name;
    out->proxy = wl_registry_bind (registry, name, &wl_output_interface,
                                  version < 4 ? version : 4);
    if (out->proxy == NULL)
    {
        g_free (out);
        return;
    }

    g_clear_pointer (&out->head.name, g_free);
    out->head.name = g_strdup ("");
    g_clear_pointer (&out->head.description, g_free);
    out->head.description = g_strdup ("");
    out->head.modes = g_array_new (FALSE, FALSE, sizeof (Mode));
    out->head.enabled = TRUE;
    out->head.scale = 1;
    wl_output_add_listener (out->proxy, &wlout_output_listener, out);

    if (self->outputs->len == 0)
        self->first_bind_time = g_get_monotonic_time ();

    g_array_append_val (self->outputs, out);
    wlout_schedule_emit (self);
}

static void
wlout_registry_global_remove (void *data, struct wl_registry *registry, uint32_t name)
{
    WloutBackend *self = data;
    GArray *remaining = g_array_new (FALSE, FALSE, sizeof (WloutOutput *));
    guint i;

    (void) registry;

    for (i = 0; i < self->outputs->len; i++)
    {
        WloutOutput *out = g_array_index (self->outputs, WloutOutput *, i);

        if (out->global_name == name)
        {
            wlout_output_free (out);
            g_free (out);
            continue;
        }
        g_array_append_val (remaining, out);
    }

    g_array_free (self->outputs, FALSE);
    self->outputs = remaining;
    wlout_schedule_emit (self);
}

static void
wlout_output_free (WloutOutput *out)
{
    g_clear_pointer (&out->head.name, g_free);
    g_clear_pointer (&out->head.description, g_free);
    g_clear_pointer (&out->head.mirror_of, g_free);
    g_clear_pointer (&out->make, g_free);
    g_clear_pointer (&out->model, g_free);
    g_array_free (out->head.modes, TRUE);
    if (out->proxy != NULL)
        wl_output_destroy (out->proxy);
}

static const struct wl_registry_listener wlout_registry_listener = {
    .global = wlout_registry_global,
    .global_remove = wlout_registry_global_remove,
};

static OutputHead *
wlout_copy_head (OutputHead *src)
{
    OutputHead *dest = g_new0 (OutputHead, 1);
    guint i;

    dest->name = g_strdup (src->name ? src->name : "");
    dest->description = g_strdup (src->description ? src->description : "");
    dest->enabled = src->enabled;
    dest->x = src->x;
    dest->y = src->y;
    dest->transform = src->transform;
    dest->scale = src->scale;
    dest->adaptive_sync_supported = src->adaptive_sync_supported;
    dest->adaptive_sync = src->adaptive_sync;
    dest->width = src->width;
    dest->height = src->height;
    dest->rate = src->rate;
    dest->preferred = src->preferred;
    dest->modes = g_array_new (FALSE, FALSE, sizeof (Mode));

    for (i = 0; i < src->modes->len; i++)
        g_array_append_val (dest->modes, g_array_index (src->modes, Mode, i));

    return dest;
}

static gboolean
wlout_all_initialized (WloutBackend *self)
{
    guint i;

    if (self->outputs->len == 0)
        return TRUE;

    for (i = 0; i < self->outputs->len; i++)
    {
        WloutOutput *out = g_array_index (self->outputs, WloutOutput *, i);

        if (!out->initialized)
            return FALSE;
    }
    return TRUE;
}

static gboolean
wlout_emit (gpointer data)
{
    WloutBackend *self = data;
    GArray *heads;
    guint i;

    self->emit_source = 0;

    if (!wlout_all_initialized (self) &&
        g_get_monotonic_time () - self->first_bind_time < 1000000)
    {
        wlout_schedule_emit (self);
        return G_SOURCE_REMOVE;
    }

    heads = g_array_new (FALSE, FALSE, sizeof (OutputHead));
    for (i = 0; i < self->outputs->len; i++)
    {
        WloutOutput *out = g_array_index (self->outputs, WloutOutput *, i);
        OutputHead *copy = wlout_copy_head (&out->head);
        g_array_append_val (heads, *copy);
        g_free (copy);
    }

    self->base.changed (heads, NULL, self->base.changed_data);
    return G_SOURCE_REMOVE;
}

static void
wlout_refresh (DisplayBackend *backend)
{
    WloutBackend *self = (WloutBackend *) backend;

    if (self->registry == NULL)
        return;

    wlout_schedule_emit (self);
}

static void
wlout_apply (DisplayBackend *backend, GArray *heads, gboolean temporary,
             DisplayBackendAppliedFunc done, gpointer data)
{
    (void) backend;
    (void) heads;
    (void) temporary;

    done (_("This compositor does not support changing display settings"), data);
}

static void
wlout_save (DisplayBackend *backend, DisplayBackendAppliedFunc done, gpointer data)
{
    (void) backend;

    done (_("This compositor does not support saving display settings"), data);
}

static void
wlout_free (DisplayBackend *backend)
{
    WloutBackend *self = (WloutBackend *) backend;
    guint i;

    if (self->emit_source != 0)
    {
        g_source_remove (self->emit_source);
        self->emit_source = 0;
    }

    if (self->registry != NULL)
    {
        wl_registry_destroy (self->registry);
        self->registry = NULL;
    }

    for (i = 0; i < self->outputs->len; i++)
        wlout_output_free (g_array_index (self->outputs, WloutOutput *, i));
    g_array_free (self->outputs, TRUE);

    g_free (self);
}

DisplayBackend *
display_backend_wlout_new (DisplayBackendChangedFunc changed, gpointer data)
{
    WloutBackend *self;
    GdkDisplay *gdk_display;
    struct wl_display *wl_display;

    gdk_display = gdk_display_get_default ();
    if (gdk_display == NULL || !GDK_IS_WAYLAND_DISPLAY (gdk_display))
        return NULL;

    wl_display = gdk_wayland_display_get_wl_display (GDK_WAYLAND_DISPLAY (gdk_display));
    if (wl_display == NULL)
        return NULL;

    self = g_new0 (WloutBackend, 1);
    self->base.name = "wl_output (read-only)";
    self->base.features = DISPLAY_BACKEND_READONLY;
    self->base.changed = changed;
    self->base.changed_data = data;
    self->base.refresh = wlout_refresh;
    self->base.apply = wlout_apply;
    self->base.save = wlout_save;
    self->base.free = wlout_free;
    self->outputs = g_array_new (FALSE, FALSE, sizeof (WloutOutput *));

    self->registry = wl_display_get_registry (wl_display);
    wl_registry_add_listener (self->registry, &wlout_registry_listener, self);
    wl_display_flush (wl_display);

    return &self->base;
}

/* ------------------------------------------------------------------ *
 *  Backend selection                                                 *
 * ------------------------------------------------------------------ */

DisplayBackend *
display_backend_new (DisplayBackendChangedFunc changed, gpointer data, GError **error)
{
    DisplayBackend *backend = NULL;

#ifdef HAVE_WAYLAND_PROTOCOLS
    backend = display_backend_protocol_new (changed, data);
#endif

    if (backend == NULL)
        backend = display_backend_wlout_new (changed, data);

    if (backend == NULL)
    {
        g_set_error (error, 1, 0, "No Wayland display backend available");
        return NULL;
    }

    return backend;
}

guint
display_backend_get_features (DisplayBackend *backend)
{
    return backend->features;
}

const char *
display_backend_get_name (DisplayBackend *backend)
{
    return backend->name;
}

void
display_backend_refresh (DisplayBackend *backend)
{
    backend->refresh (backend);
}

void
display_backend_apply (DisplayBackend            *backend,
                       GArray                    *heads,
                       gboolean                   temporary,
                       DisplayBackendAppliedFunc  done,
                       gpointer                   data)
{
    backend->apply (backend, heads,
                    temporary && (backend->features & DISPLAY_BACKEND_TEMPORARY),
                    done, data);
}

void
display_backend_save (DisplayBackend            *backend,
                      DisplayBackendAppliedFunc  done,
                      gpointer                   data)
{
    if (backend->save == NULL)
        done (_("The display backend cannot save the configuration"), data);
    else
        backend->save (backend, done, data);
}

void
display_backend_free (DisplayBackend *backend)
{
    if (backend)
        backend->free (backend);
}
