/* nexaris-rr.c
 *
 * Copyright 2007, 2008, Red Hat, Inc.
 *
 * This file is part of the Nexaris Library.
 *
 * The Nexaris Library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Library General Public License as
 * published by the Free Software Foundation; either version 2 of the
 * License, or (at your option) any later version.
 *
 * The Nexaris Library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Library General Public License for more details.
 *
 * You should have received a copy of the GNU Library General Public
 * License along with the Nexaris Library; see the file COPYING.LIB.  If not,
 * write to the Free Software Foundation, Inc., 51 Franklin St, Fifth Floor,
 * Boston, MA 02110-1301, USA.
 *
 * Author: Soren Sandmann <sandmann@redhat.com>
 */

#define Nexaris_DESKTOP_USE_UNSTABLE_API

#include <config.h>
#include <glib/gi18n-lib.h>
#include <string.h>
#include <X11/Xlib.h>

#ifdef HAVE_RANDR
#include <X11/extensions/Xrandr.h>
#endif

#include <gtk/gtk.h>
#include "nexaris-rr-gtk4-compat.h"
#include <X11/Xatom.h>

#undef Nexaris_DISABLE_DEPRECATED
#include "nexaris-rr.h"
#include "nexaris-rr-config.h"

#include "private.h"
#include "nexaris-rr-private.h"

#define DISPLAY(o) ((o)->info->screen->priv->xdisplay)

#ifndef HAVE_RANDR
/* This is to avoid a ton of ifdefs wherever we use a type from libXrandr */
typedef int RROutput;
typedef int RRCrtc;
typedef int RRMode;
typedef int Rotation;
#define RR_Rotate_0		1
#define RR_Rotate_90		2
#define RR_Rotate_180		4
#define RR_Rotate_270		8
#define RR_Reflect_X		16
#define RR_Reflect_Y		32
#endif

enum {
    SCREEN_PROP_0,
    SCREEN_PROP_GDK_SCREEN,
    SCREEN_PROP_LAST,
};

enum {
    SCREEN_CHANGED,
    SCREEN_SIGNAL_LAST,
};

gint screen_signals[SCREEN_SIGNAL_LAST];

struct NexarisRROutput
{
    ScreenInfo *	info;
    RROutput		id;

    char *		name;
    NexarisRRCrtc *	current_crtc;
    gboolean		connected;
    gulong		width_mm;
    gulong		height_mm;
    NexarisRRCrtc **	possible_crtcs;
    NexarisRROutput **	clones;
    NexarisRRMode **	modes;
    int			n_preferred;
    guint8 *		edid_data;
    int         edid_size;
    char *              connector_type;
    gboolean            hotplug_mode_update;
};

struct NexarisRROutputWrap
{
    RROutput		id;
};

struct NexarisRRCrtc
{
    ScreenInfo *	info;
    RRCrtc		id;

    NexarisRRMode *	current_mode;
    NexarisRROutput **	current_outputs;
    NexarisRROutput **	possible_outputs;
    int			x;
    int			y;

    NexarisRRRotation	current_rotation;
    NexarisRRRotation	rotations;
    int			gamma_size;
};

struct NexarisRRMode
{
    ScreenInfo *	info;
    RRMode		id;
    char *		name;
    int			width;
    int			height;
    int			freq;		/* in mHz */
};

/* NexarisRRCrtc */
static NexarisRRCrtc *  crtc_new          (ScreenInfo         *info,
					 RRCrtc              id);
static NexarisRRCrtc *  crtc_copy         (const NexarisRRCrtc  *from);
static void           crtc_free         (NexarisRRCrtc        *crtc);

#ifdef HAVE_RANDR
static gboolean       crtc_initialize   (NexarisRRCrtc        *crtc,
					 XRRScreenResources *res,
					 GError            **error);
#endif

/* NexarisRROutput */
static NexarisRROutput *output_new        (ScreenInfo         *info,
					 RROutput            id);

#ifdef HAVE_RANDR
static gboolean       output_initialize (NexarisRROutput      *output,
					 XRRScreenResources *res,
					 GError            **error);
#endif

static NexarisRROutput *output_copy       (const NexarisRROutput *from);
static void           output_free       (NexarisRROutput      *output);

/* NexarisRRMode */
static NexarisRRMode *  mode_new          (ScreenInfo         *info,
					 RRMode              id);

#ifdef HAVE_RANDR
static void           mode_initialize   (NexarisRRMode        *mode,
					 XRRModeInfo        *info);
#endif

static NexarisRRMode *  mode_copy         (const NexarisRRMode  *from);
static void           mode_free         (NexarisRRMode        *mode);

static void nexaris_rr_screen_finalize (GObject*);
static void nexaris_rr_screen_set_property (GObject*, guint, const GValue*, GParamSpec*);
static void nexaris_rr_screen_get_property (GObject*, guint, GValue*, GParamSpec*);
static gboolean nexaris_rr_screen_initable_init (GInitable*, GCancellable*, GError**);
static void nexaris_rr_screen_initable_iface_init (GInitableIface *iface);
G_DEFINE_TYPE_WITH_CODE (NexarisRRScreen, nexaris_rr_screen, G_TYPE_OBJECT,
                         G_ADD_PRIVATE(NexarisRRScreen)
                         G_IMPLEMENT_INTERFACE (G_TYPE_INITABLE, nexaris_rr_screen_initable_iface_init))

G_DEFINE_BOXED_TYPE (NexarisRRCrtc, nexaris_rr_crtc, crtc_copy, crtc_free)
G_DEFINE_BOXED_TYPE (NexarisRROutput, nexaris_rr_output, output_copy, output_free)
G_DEFINE_BOXED_TYPE (NexarisRRMode, nexaris_rr_mode, mode_copy, mode_free)

/* Errors */

/**
 * nexaris_rr_error_quark:
 *
 * Returns the #GQuark that will be used for #GError values returned by the
 * NexarisRR API.
 *
 * Return value: a #GQuark used to identify errors coming from the NexarisRR API.
 */
GQuark
nexaris_rr_error_quark (void)
{
    return g_quark_from_static_string ("nexaris-rr-error-quark");
}

/* Screen */
static NexarisRROutput *
nexaris_rr_output_by_id (ScreenInfo *info, RROutput id)
{
    NexarisRROutput **output;

    g_assert (info != NULL);

    for (output = info->outputs; *output; ++output)
    {
	if ((*output)->id == id)
	    return *output;
    }

    return NULL;
}

static NexarisRRCrtc *
crtc_by_id (ScreenInfo *info, RRCrtc id)
{
    NexarisRRCrtc **crtc;

    if (!info)
        return NULL;

    for (crtc = info->crtcs; *crtc; ++crtc)
    {
	if ((*crtc)->id == id)
	    return *crtc;
    }

    return NULL;
}

static NexarisRRMode *
mode_by_id (ScreenInfo *info, RRMode id)
{
    NexarisRRMode **mode;

    g_assert (info != NULL);

    for (mode = info->modes; *mode; ++mode)
    {
	if ((*mode)->id == id)
	    return *mode;
    }

    return NULL;
}

static void
screen_info_free (ScreenInfo *info)
{
    NexarisRROutput **output;
    NexarisRRCrtc **crtc;
    NexarisRRMode **mode;

    g_assert (info != NULL);

#ifdef HAVE_RANDR
    if (info->resources)
    {
	XRRFreeScreenResources (info->resources);

	info->resources = NULL;
    }
#endif

    if (info->outputs)
    {
	for (output = info->outputs; *output; ++output)
	    output_free (*output);
	g_free (info->outputs);
    }

    if (info->crtcs)
    {
	for (crtc = info->crtcs; *crtc; ++crtc)
	    crtc_free (*crtc);
	g_free (info->crtcs);
    }

    if (info->modes)
    {
	for (mode = info->modes; *mode; ++mode)
	    mode_free (*mode);
	g_free (info->modes);
    }

    if (info->clone_modes)
    {
	/* The modes themselves were freed above */
	g_free (info->clone_modes);
    }

    g_free (info);
}

static gboolean
has_similar_mode (NexarisRROutput *output, NexarisRRMode *mode)
{
    int i;
    NexarisRRMode **modes = nexaris_rr_output_list_modes (output);
    guint width = nexaris_rr_mode_get_width (mode);
    guint height = nexaris_rr_mode_get_height (mode);

    for (i = 0; modes[i] != NULL; ++i)
    {
	NexarisRRMode *m = modes[i];

	if (nexaris_rr_mode_get_width (m) == width	&&
	    nexaris_rr_mode_get_height (m) == height)
	{
	    return TRUE;
	}
    }

    return FALSE;
}

static void
gather_clone_modes (ScreenInfo *info)
{
    int i;
    GPtrArray *result = g_ptr_array_new ();

    for (i = 0; info->outputs[i] != NULL; ++i)
    {
	int j;
	NexarisRROutput *output1, *output2;

	output1 = info->outputs[i];

	if (!output1->connected)
	    continue;

	for (j = 0; output1->modes[j] != NULL; ++j)
	{
	    NexarisRRMode *mode = output1->modes[j];
	    gboolean valid;
	    int k;

	    valid = TRUE;
	    for (k = 0; info->outputs[k] != NULL; ++k)
	    {
		output2 = info->outputs[k];

		if (!output2->connected)
		    continue;

		if (!has_similar_mode (output2, mode))
		{
		    valid = FALSE;
		    break;
		}
	    }

	    if (valid)
		g_ptr_array_add (result, mode);
	}
    }

    g_ptr_array_add (result, NULL);

    info->clone_modes = (NexarisRRMode **)g_ptr_array_free (result, FALSE);
}

#ifdef HAVE_RANDR
static gboolean
fill_screen_info_from_resources (ScreenInfo *info,
				 XRRScreenResources *resources,
				 GError **error)
{
    int i;
    GPtrArray *a;
    NexarisRRCrtc **crtc;
    NexarisRROutput **output;

    info->resources = resources;

    /* We create all the structures before initializing them, so
     * that they can refer to each other.
     */
    a = g_ptr_array_new ();
    for (i = 0; i < resources->ncrtc; ++i)
    {
	g_ptr_array_add (a, crtc_new (info, resources->crtcs[i]));
    }
    g_ptr_array_add (a, NULL);
    info->crtcs = (NexarisRRCrtc **)g_ptr_array_free (a, FALSE);

    a = g_ptr_array_new ();
    for (i = 0; i < resources->noutput; ++i)
    {
	g_ptr_array_add (a, output_new (info, resources->outputs[i]));
    }
    g_ptr_array_add (a, NULL);
    info->outputs = (NexarisRROutput **)g_ptr_array_free (a, FALSE);

    a = g_ptr_array_new ();
    for (i = 0;  i < resources->nmode; ++i)
    {
	NexarisRRMode *mode = mode_new (info, resources->modes[i].id);

	g_ptr_array_add (a, mode);
    }
    g_ptr_array_add (a, NULL);
    info->modes = (NexarisRRMode **)g_ptr_array_free (a, FALSE);

    /* Initialize */
    for (crtc = info->crtcs; *crtc; ++crtc)
    {
	if (!crtc_initialize (*crtc, resources, error))
	    return FALSE;
    }

    for (output = info->outputs; *output; ++output)
    {
	if (!output_initialize (*output, resources, error))
	    return FALSE;
    }

    for (i = 0; i < resources->nmode; ++i)
    {
	NexarisRRMode *mode = mode_by_id (info, resources->modes[i].id);

	mode_initialize (mode, &(resources->modes[i]));
    }

    gather_clone_modes (info);

    return TRUE;
}
#endif /* HAVE_RANDR */

static gboolean
fill_out_screen_info (Display *xdisplay,
		      Window xroot,
		      ScreenInfo *info,
		      gboolean needs_reprobe,
		      GError **error)
{
#ifdef HAVE_RANDR
    XRRScreenResources *resources;
	GdkDisplay *display;

    g_assert (xdisplay != NULL);
    g_assert (info != NULL);

    /* First update the screen resources */

    if (needs_reprobe)
        resources = XRRGetScreenResources (xdisplay, xroot);
    else
        resources = XRRGetScreenResourcesCurrent (xdisplay, xroot);

    if (resources)
    {
	if (!fill_screen_info_from_resources (info, resources, error))
	    return FALSE;
    }
    else
    {
	g_set_error (error, Nexaris_RR_ERROR, Nexaris_RR_ERROR_RANDR_ERROR,
		     /* Translators: a CRTC is a CRT Controller (this is X terminology). */
		     _("could not get the screen resources (CRTCs, outputs, modes)"));
	return FALSE;
    }

    /* Then update the screen size range.  We do this after XRRGetScreenResources() so that
     * the X server will already have an updated view of the outputs.
     */

    if (needs_reprobe) {
	gboolean success;

	display = gdk_display_get_default ();
    gdk_display_get_default();
	success = XRRGetScreenSizeRange (xdisplay, xroot,
					 &(info->min_width),
					 &(info->min_height),
					 &(info->max_width),
					 &(info->max_height));
	gdk_display_flush (display);
	if (gdk_display_get_default()) {
	    g_set_error (error, Nexaris_RR_ERROR, Nexaris_RR_ERROR_UNKNOWN,
			 _("unhandled X error while getting the range of screen sizes"));
	    return FALSE;
	}

	if (!success) {
	    g_set_error (error, Nexaris_RR_ERROR, Nexaris_RR_ERROR_RANDR_ERROR,
			 _("could not get the range of screen sizes"));
            return FALSE;
        }
    }
    else
    {
        nexaris_rr_screen_get_ranges (info->screen,
					 &(info->min_width),
					 &(info->max_width),
					 &(info->min_height),
					 &(info->max_height));
    }

    info->primary = None;
	display = gdk_display_get_default ();
    gdk_display_get_default();
    info->primary = XRRGetOutputPrimary (xdisplay, xroot);
    gdk_display_get_default();

    return TRUE;
#else
    return FALSE;
#endif /* HAVE_RANDR */
}

static ScreenInfo *
screen_info_new (NexarisRRScreen *screen, gboolean needs_reprobe, GError **error)
{
    ScreenInfo *info = g_new0 (ScreenInfo, 1);
    NexarisRRScreenPrivate *priv;

    g_assert (screen != NULL);

    priv = screen->priv;

    info->outputs = NULL;
    info->crtcs = NULL;
    info->modes = NULL;
    info->screen = screen;

    if (fill_out_screen_info (priv->xdisplay, priv->xroot, info, needs_reprobe, error))
    {
	return info;
    }
    else
    {
	screen_info_free (info);
	return NULL;
    }
}

static gboolean
screen_update (NexarisRRScreen *screen, gboolean force_callback, gboolean needs_reprobe, GError **error)
{
    ScreenInfo *info;
    gboolean changed = FALSE;

    g_assert (screen != NULL);

    info = screen_info_new (screen, needs_reprobe, error);
    if (!info)
	    return FALSE;

#ifdef HAVE_RANDR
    if (info->resources->configTimestamp != screen->priv->info->resources->configTimestamp)
	    changed = TRUE;
#endif

    screen_info_free (screen->priv->info);

    screen->priv->info = info;

    if (changed || force_callback)
	g_signal_emit (G_OBJECT (screen), screen_signals[SCREEN_CHANGED], 0);

    return changed;
}

static GdkFilterReturn
screen_on_event (GdkXEvent *xevent,
		 GdkEvent *event,
		 gpointer data)
{
#ifdef HAVE_RANDR
    NexarisRRScreen *screen = data;
    NexarisRRScreenPrivate *priv = screen->priv;
    XEvent *e = xevent;
    int event_num;

    if (!e)
	return GDK_FILTER_CONTINUE;

    event_num = e->type - priv->randr_event_base;

    if (event_num == RRScreenChangeNotify) {
	/* We don't reprobe the hardware; we just fetch the X server's latest
	 * state.  The server already knows the new state of the outputs; that's
	 * why it sent us an event!
	 */
        screen_update (screen, TRUE, FALSE, NULL); /* NULL-GError */
#if 0
	/* Enable this code to get a dialog showing the RANDR timestamps, for debugging purposes */
	{
	    GtkWidget *dialog;
	    XRRScreenChangeNotifyEvent *rr_event;
	    static int dialog_num;

	    rr_event = (XRRScreenChangeNotifyEvent *) e;

	    dialog = gtk_message_dialog_new (NULL,
					     0,
					     GTK_MESSAGE_INFO,
					     GTK_BUTTONS_CLOSE,
					     "RRScreenChangeNotify timestamps (%d):\n"
					     "event change: %u\n"
					     "event config: %u\n"
					     "event serial: %lu\n"
					     "----------------------"
					     "screen change: %u\n"
					     "screen config: %u\n",
					     dialog_num++,
					     (guint32) rr_event->timestamp,
					     (guint32) rr_event->config_timestamp,
					     rr_event->serial,
					     (guint32) priv->info->resources->timestamp,
					     (guint32) priv->info->resources->configTimestamp);
	    g_signal_connect (dialog, "response",
			      G_CALLBACK (gtk_widget_destroy), NULL);
	    gtk_widget_set_visible (dialog, TRUE);
	}
#endif
    }
#if 0
    /* WHY THIS CODE IS DISABLED:
     *
     * Note that in nexaris_rr_screen_new(), we only select for
     * RRScreenChangeNotifyMask.  We used to select for other values in
     * RR*NotifyMask, but we weren't really doing anything useful with those
     * events.  We only care about "the screens changed in some way or another"
     * for now.
     *
     * If we ever run into a situtation that could benefit from processing more
     * detailed events, we can enable this code again.
     *
     * Note that the X server sends RRScreenChangeNotify in conjunction with the
     * more detailed events from RANDR 1.2 - see xserver/randr/randr.c:TellChanged().
     */
    else if (event_num == RRNotify)
    {
	/* Other RandR events */

	XRRNotifyEvent *event = (XRRNotifyEvent *)e;

	/* Here we can distinguish between RRNotify events supported
	 * since RandR 1.2 such as RRNotify_OutputProperty.  For now, we
	 * don't have anything special to do for particular subevent types, so
	 * we leave this as an empty switch().
	 */
	switch (event->subtype)
	{
	default:
	    break;
	}

	/* No need to reprobe hardware here */
	screen_update (screen, TRUE, FALSE, NULL); /* NULL-GError */
    }
#endif

#endif /* HAVE_RANDR */

    /* Pass the event on to GTK+ */
    return GDK_FILTER_CONTINUE;
}

static gboolean
nexaris_rr_screen_initable_init (GInitable *initable, GCancellable *canc, GError **error)

{
    NexarisRRScreen *self = Nexaris_RR_SCREEN (initable);
    NexarisRRScreenPrivate *priv = self->priv;
    Display *dpy = GDK_DISPLAY_GET_XDISPLAY_REPLACEMENT ((GdkDisplay *) self->priv->gdk_screen);
    int event_base;
    int ignore;

    if (dpy == NULL)
    {
        g_set_error (error, Nexaris_RR_ERROR, Nexaris_RR_ERROR_NO_RANDR_EXTENSION,
            _("RANDR requires an X11 display"));
        return FALSE;
    }

    priv->connector_type_atom = XInternAtom (dpy, "ConnectorType", FALSE);
    priv->hotplug_mode_update_atom = XInternAtom (dpy, "hotplug_mode_update", FALSE);

#ifdef HAVE_RANDR
    if (XRRQueryExtension (dpy, &event_base, &ignore))
    {
        priv->randr_event_base = event_base;

        XRRQueryVersion (dpy, &priv->rr_major_version, &priv->rr_minor_version);
        if (priv->rr_major_version < 1 || (priv->rr_major_version == 1 && priv->rr_minor_version < 3)) {
            g_set_error (error, Nexaris_RR_ERROR, Nexaris_RR_ERROR_NO_RANDR_EXTENSION,
                "RANDR extension is too old (must be at least 1.3)");
            return FALSE;
        }

        priv->info = screen_info_new (self, TRUE, error);

        if (!priv->info) {
	    return FALSE;
	}

        XRRSelectInput (priv->xdisplay,
            priv->xroot,
            RRScreenChangeNotifyMask);
        gdk_x11_register_standard_event_type (gdk_screen_get_display (priv->gdk_screen),
                          event_base,
                          RRNotify + 1);
        gdk_window_add_filter (priv->gdk_root, (GdkFilterFunc) screen_on_event, self);

        return TRUE;
    }
    else
    {
#endif /* HAVE_RANDR */
    g_set_error (error, Nexaris_RR_ERROR, Nexaris_RR_ERROR_NO_RANDR_EXTENSION,
        _("RANDR extension is not present"));

    return FALSE;

#ifdef HAVE_RANDR
   }
#endif
}

void
nexaris_rr_screen_initable_iface_init (GInitableIface *iface)
{
    iface->init = nexaris_rr_screen_initable_init;
}

void
    nexaris_rr_screen_finalize (GObject *gobject)
{
    NexarisRRScreen *screen = Nexaris_RR_SCREEN (gobject);

    gdk_window_remove_filter (screen->priv->gdk_root, (GdkFilterFunc) screen_on_event, screen);

    if (screen->priv->info)
      screen_info_free (screen->priv->info);

    G_OBJECT_CLASS (nexaris_rr_screen_parent_class)->finalize (gobject);
}

void
nexaris_rr_screen_set_property (GObject *gobject, guint property_id, const GValue *value, GParamSpec *property)
{
    NexarisRRScreen *self = Nexaris_RR_SCREEN (gobject);
    NexarisRRScreenPrivate *priv = self->priv;

    switch (property_id)
    {
    case SCREEN_PROP_GDK_SCREEN:
        priv->gdk_screen = g_value_get_object (value);
        if (priv->gdk_screen != NULL) {
                priv->xdisplay = GDK_DISPLAY_GET_XDISPLAY_REPLACEMENT ((GdkDisplay *) priv->gdk_screen);
                if (priv->xdisplay != NULL)
                        priv->xroot = RootWindow (priv->xdisplay, 0);
        }
        return;
    default:
        G_OBJECT_WARN_INVALID_PROPERTY_ID (gobject, property_id, property);
        return;
    }
}

void
nexaris_rr_screen_get_property (GObject *gobject, guint property_id, GValue *value, GParamSpec *property)
{
    NexarisRRScreen *self = Nexaris_RR_SCREEN (gobject);
    NexarisRRScreenPrivate *priv = self->priv;

    switch (property_id)
    {
    case SCREEN_PROP_GDK_SCREEN:
        g_value_set_object (value, priv->gdk_screen);
        return;
     default:
        G_OBJECT_WARN_INVALID_PROPERTY_ID (gobject, property_id, property);
        return;
    }
}

void
nexaris_rr_screen_class_init (NexarisRRScreenClass *klass)
{
    GObjectClass *gobject_class = G_OBJECT_CLASS (klass);

    gobject_class->set_property = nexaris_rr_screen_set_property;
    gobject_class->get_property = nexaris_rr_screen_get_property;
    gobject_class->finalize = nexaris_rr_screen_finalize;

    g_object_class_install_property(
        gobject_class,
        SCREEN_PROP_GDK_SCREEN,
        g_param_spec_object (
            "gdk-screen",
            "GDK Screen",
            "The GDK Screen represented by this NexarisRRScreen",
            GDK_TYPE_DISPLAY,
	    G_PARAM_READWRITE | G_PARAM_CONSTRUCT_ONLY | G_PARAM_STATIC_STRINGS)
        );

    screen_signals[SCREEN_CHANGED] = g_signal_new("changed",
        G_TYPE_FROM_CLASS (gobject_class),
        G_SIGNAL_RUN_FIRST | G_SIGNAL_NO_RECURSE | G_SIGNAL_NO_HOOKS,
        G_STRUCT_OFFSET (NexarisRRScreenClass, changed),
        NULL,
        NULL,
        g_cclosure_marshal_VOID__VOID,
        G_TYPE_NONE,
        0);
}

void
nexaris_rr_screen_init (NexarisRRScreen *self)
{
    NexarisRRScreenPrivate *priv = nexaris_rr_screen_get_instance_private (self);
    self->priv = priv;

    priv->gdk_screen = NULL;
    priv->gdk_root = NULL;
    priv->xdisplay = NULL;
    priv->xroot = None;
    priv->xscreen = NULL;
    priv->info = NULL;
    priv->rr_major_version = 0;
    priv->rr_minor_version = 0;
}

/**
 * nexaris_rr_screen_new:
 * @screen: the #GdkScreen on which to operate
 * @error: will be set if XRandR is not supported
 *
 * Creates a new #NexarisRRScreen instance
 *
 * Returns: a new #NexarisRRScreen instance or NULL if screen could not be created,
 * for instance if the driver does not support Xrandr 1.2
 */
NexarisRRScreen *
nexaris_rr_screen_new (GdkScreen *screen,
                    GError **error)
{
    _nexaris_desktop_init_i18n ();
    return g_initable_new (Nexaris_TYPE_RR_SCREEN, NULL, error, "gdk-screen", screen, NULL);
}

void
nexaris_rr_screen_set_size (NexarisRRScreen *screen,
			  int	      width,
			  int       height,
			  int       mm_width,
			  int       mm_height)
{
    g_return_if_fail (Nexaris_IS_RR_SCREEN (screen));

#ifdef HAVE_RANDR
	GdkDisplay *display;

	display = gdk_display_get_default ();
    gdk_display_get_default();
    XRRSetScreenSize (screen->priv->xdisplay, screen->priv->xroot,
		      width, height, mm_width, mm_height);
    gdk_display_get_default();
#endif
}

/**
 * nexaris_rr_screen_get_ranges:
 * @screen: a #NexarisRRScreen
 * @min_width: (out): the minimum width
 * @max_width: (out): the maximum width
 * @min_height: (out): the minimum height
 * @max_height: (out): the maximum height
 *
 * Get the ranges of the screen
 */
void
nexaris_rr_screen_get_ranges (NexarisRRScreen *screen,
			    int	          *min_width,
			    int	          *max_width,
			    int           *min_height,
			    int	          *max_height)
{
    NexarisRRScreenPrivate *priv;

    g_return_if_fail (Nexaris_IS_RR_SCREEN (screen));

    priv = screen->priv;

    if (min_width)
	*min_width = priv->info->min_width;

    if (max_width)
	*max_width = priv->info->max_width;

    if (min_height)
	*min_height = priv->info->min_height;

    if (max_height)
	*max_height = priv->info->max_height;
}

/**
 * nexaris_rr_screen_get_timestamps:
 * @screen: a #NexarisRRScreen
 * @change_timestamp_ret: (out): Location in which to store the timestamp at which the RANDR configuration was last changed
 * @config_timestamp_ret: (out): Location in which to store the timestamp at which the RANDR configuration was last obtained
 *
 * Queries the two timestamps that the X RANDR extension maintains.  The X
 * server will prevent change requests for stale configurations, those whose
 * timestamp is not equal to that of the latest request for configuration.  The
 * X server will also prevent change requests that have an older timestamp to
 * the latest change request.
 */
void
nexaris_rr_screen_get_timestamps (NexarisRRScreen *screen,
				guint32       *change_timestamp_ret,
				guint32       *config_timestamp_ret)
{
    NexarisRRScreenPrivate *priv;

    g_return_if_fail (Nexaris_IS_RR_SCREEN (screen));

    priv = screen->priv;

#ifdef HAVE_RANDR
    if (change_timestamp_ret)
	*change_timestamp_ret = priv->info->resources->timestamp;

    if (config_timestamp_ret)
	*config_timestamp_ret = priv->info->resources->configTimestamp;
#endif
}

static gboolean
force_timestamp_update (NexarisRRScreen *screen)
{
#ifdef HAVE_RANDR
    NexarisRRScreenPrivate *priv = screen->priv;
    NexarisRRCrtc *crtc;
    XRRCrtcInfo *current_info;
	GdkDisplay *display;
    Status status;
    gboolean timestamp_updated;

    timestamp_updated = FALSE;

    crtc = priv->info->crtcs[0];

    if (crtc == NULL)
	goto out;

    current_info = XRRGetCrtcInfo (priv->xdisplay,
				   priv->info->resources,
				   crtc->id);

    if (current_info == NULL)
	  goto out;

	display = gdk_display_get_default ();
    gdk_display_get_default();
    status = XRRSetCrtcConfig (priv->xdisplay,
			       priv->info->resources,
			       crtc->id,
			       current_info->timestamp,
			       current_info->x,
			       current_info->y,
			       current_info->mode,
			       current_info->rotation,
			       current_info->outputs,
			       current_info->noutput);

    XRRFreeCrtcInfo (current_info);

    gdk_display_flush (display);
    if (gdk_display_get_default())
	goto out;

    if (status == RRSetConfigSuccess)
	timestamp_updated = TRUE;
out:
    return timestamp_updated;
#else
    return FALSE;
#endif
}

/**
 * nexaris_rr_screen_refresh:
 * @screen: a #NexarisRRScreen
 * @error: location to store error, or %NULL
 *
 * Refreshes the screen configuration, and calls the screen's callback if it
 * exists and if the screen's configuration changed.
 *
 * Return value: TRUE if the screen's configuration changed; otherwise, the
 * function returns FALSE and a NULL error if the configuration didn't change,
 * or FALSE and a non-NULL error if there was an error while refreshing the
 * configuration.
 */
gboolean
nexaris_rr_screen_refresh (NexarisRRScreen *screen,
			 GError       **error)
{
    gboolean refreshed;

    g_return_val_if_fail (error == NULL || *error == NULL, FALSE);

    gdk_display_get_default();

    refreshed = screen_update (screen, FALSE, TRUE, error);
    force_timestamp_update (screen); /* this is to keep other clients from thinking that the X server re-detected things by itself - bgo#621046 */

    gdk_display_get_default();

    return refreshed;
}

/**
 * nexaris_rr_screen_list_modes:
 *
 * List available XRandR modes
 *
 * Returns: (array zero-terminated=1) (transfer none):
 */
NexarisRRMode **
nexaris_rr_screen_list_modes (NexarisRRScreen *screen)
{
    g_return_val_if_fail (Nexaris_IS_RR_SCREEN (screen), NULL);
    g_return_val_if_fail (screen->priv->info != NULL, NULL);

    return screen->priv->info->modes;
}

/**
 * nexaris_rr_screen_list_clone_modes:
 *
 * List available XRandR clone modes
 *
 * Returns: (array zero-terminated=1) (transfer none):
 */
NexarisRRMode **
nexaris_rr_screen_list_clone_modes   (NexarisRRScreen *screen)
{
    g_return_val_if_fail (Nexaris_IS_RR_SCREEN (screen), NULL);
    g_return_val_if_fail (screen->priv->info != NULL, NULL);

    return screen->priv->info->clone_modes;
}

/**
 * nexaris_rr_screen_list_crtcs:
 *
 * List all CRTCs
 *
 * Returns: (array zero-terminated=1) (transfer none):
 */
NexarisRRCrtc **
nexaris_rr_screen_list_crtcs (NexarisRRScreen *screen)
{
    g_return_val_if_fail (Nexaris_IS_RR_SCREEN (screen), NULL);
    g_return_val_if_fail (screen->priv->info != NULL, NULL);

    return screen->priv->info->crtcs;
}

/**
 * nexaris_rr_screen_list_outputs:
 *
 * List all outputs
 *
 * Returns: (array zero-terminated=1) (transfer none):
 */
NexarisRROutput **
nexaris_rr_screen_list_outputs (NexarisRRScreen *screen)
{
    g_return_val_if_fail (Nexaris_IS_RR_SCREEN (screen), NULL);
    g_return_val_if_fail (screen->priv->info != NULL, NULL);

    return screen->priv->info->outputs;
}

/**
 * nexaris_rr_screen_get_crtc_by_id:
 *
 * Returns: (transfer none): the CRTC identified by @id
 */
NexarisRRCrtc *
nexaris_rr_screen_get_crtc_by_id (NexarisRRScreen *screen,
				guint32        id)
{
    NexarisRRCrtc **crtcs;
    int i;

    g_return_val_if_fail (Nexaris_IS_RR_SCREEN (screen), NULL);
    g_return_val_if_fail (screen->priv->info != NULL, NULL);

    crtcs = screen->priv->info->crtcs;

    for (i = 0; crtcs[i] != NULL; ++i)
    {
	if (crtcs[i]->id == id)
	    return crtcs[i];
    }

    return NULL;
}

/**
 * nexaris_rr_screen_get_output_by_id:
 *
 * Returns: (transfer none): the output identified by @id
 */
NexarisRROutput *
nexaris_rr_screen_get_output_by_id (NexarisRRScreen *screen,
				  guint32        id)
{
    NexarisRROutput **outputs;
    int i;

    g_return_val_if_fail (Nexaris_IS_RR_SCREEN (screen), NULL);
    g_return_val_if_fail (screen->priv->info != NULL, NULL);

    outputs = screen->priv->info->outputs;

    for (i = 0; outputs[i] != NULL; ++i)
    {
	if (outputs[i]->id == id)
	    return outputs[i];
    }

    return NULL;
}

/* NexarisRROutput */
static NexarisRROutput *
output_new (ScreenInfo *info, RROutput id)
{
    NexarisRROutput *output = g_slice_new0 (NexarisRROutput);

    output->id = id;
    output->info = info;

    return output;
}

static guint8 *
get_property (Display *dpy,
	      RROutput output,
	      Atom atom,
	      int *len)
{
#ifdef HAVE_RANDR
    unsigned char *prop;
    int actual_format;
    unsigned long nitems, bytes_after;
    Atom actual_type;
    guint8 *result;

    XRRGetOutputProperty (dpy, output, atom,
			  0, 100, False, False,
			  AnyPropertyType,
			  &actual_type, &actual_format,
			  &nitems, &bytes_after, &prop);

    if (actual_type == XA_INTEGER && actual_format == 8)
    {
#ifdef GLIB_VERSION_2_68
	result = g_memdup2 (prop, nitems);
#else
	result = g_memdup (prop, nitems);
#endif
	if (len)
	    *len = nitems;
    }
    else
    {
	result = NULL;
    }

    XFree (prop);

    return result;
#else
    return NULL;
#endif /* HAVE_RANDR */
}

static guint8 *
read_edid_data (NexarisRROutput *output, int *len)
{
    Atom edid_atom;
    guint8 *result;

    edid_atom = XInternAtom (DISPLAY (output), "EDID", FALSE);
    result = get_property (DISPLAY (output),
			   output->id, edid_atom, len);

    if (!result)
    {
	edid_atom = XInternAtom (DISPLAY (output), "EDID_DATA", FALSE);
	result = get_property (DISPLAY (output),
			       output->id, edid_atom, len);
    }

    if (result)
    {
	if (*len % 128 == 0)
	    return result;
	else
	    g_free (result);
    }

    return NULL;
}

static char *
get_connector_type_string (NexarisRROutput *output)
{
#ifdef HAVE_RANDR
    char *result;
    unsigned char *prop;
    int actual_format;
    unsigned long nitems, bytes_after;
    Atom actual_type;
    Atom connector_type;
    char *connector_type_str;

    result = NULL;

    if (XRRGetOutputProperty (DISPLAY (output), output->id, output->info->screen->priv->connector_type_atom,
			      0, 100, False, False,
			      AnyPropertyType,
			      &actual_type, &actual_format,
			      &nitems, &bytes_after, &prop) != Success)
	return NULL;

    if (!(actual_type == XA_ATOM && actual_format == 32 && nitems == 1))
	goto out;

    connector_type = *((Atom *) prop);

    connector_type_str = XGetAtomName (DISPLAY (output), connector_type);
    if (connector_type_str) {
	result = g_strdup (connector_type_str); /* so the caller can g_free() it */
	XFree (connector_type_str);
    }

out:

    XFree (prop);

    return result;
#else
    return NULL;
#endif
}

static gboolean
get_hotplug_mode_update (NexarisRROutput *output)
{
#ifdef HAVE_RANDR
    XRRPropertyInfo *info;
    GdkDisplay *display;

    /* The modesetting DDX does not forward the KMS hotplug_mode_update
     * connector property to RandR.  It names outputs of type
     * DRM_MODE_CONNECTOR_VIRTUAL (virtio-gpu, qxl, vmwgfx, ...) "Virtual-N",
     * and those are exactly the paravirtual displays whose preferred mode
     * follows the host window, so treat them the same way.  Check this
     * first: querying a property the output lacks raises BadName.
     */
    if (output->name && g_str_has_prefix (output->name, "Virtual-"))
        return TRUE;

    display = gdk_display_get_default ();
    gdk_display_get_default();
    info = XRRQueryOutputProperty (DISPLAY (output), output->id,
                                   output->info->screen->priv->hotplug_mode_update_atom);
    gdk_display_flush (display);
    if (gdk_display_get_default())
        return FALSE;

    if (info)
    {
        XFree (info);
        return TRUE;
    }
#endif

    return FALSE;
}

#ifdef HAVE_RANDR
static gboolean
output_initialize (NexarisRROutput *output, XRRScreenResources *res, GError **error)
{
    XRROutputInfo *info = XRRGetOutputInfo (
	DISPLAY (output), res, output->id);
    GPtrArray *a;
    int i;

#if 0
    g_print ("Output %lx Timestamp: %u\n", output->id, (guint32)info->timestamp);
#endif

    if (!info || !output->info)
    {
	/* FIXME: see the comment in crtc_initialize() */
	/* Translators: here, an "output" is a video output */
	g_set_error (error, Nexaris_RR_ERROR, Nexaris_RR_ERROR_RANDR_ERROR,
		     _("could not get information about output %d"),
		     (int) output->id);
	return FALSE;
    }

    output->name = g_strdup (info->name); /* FIXME: what is nameLen used for? */
    output->current_crtc = crtc_by_id (output->info, info->crtc);
    output->width_mm = info->mm_width;
    output->height_mm = info->mm_height;
    output->connected = (info->connection == RR_Connected);
    output->connector_type = get_connector_type_string (output);
    output->hotplug_mode_update = get_hotplug_mode_update (output);

    /* Possible crtcs */
    a = g_ptr_array_new ();

    for (i = 0; i < info->ncrtc; ++i)
    {
	NexarisRRCrtc *crtc = crtc_by_id (output->info, info->crtcs[i]);

	if (crtc)
	    g_ptr_array_add (a, crtc);
    }
    g_ptr_array_add (a, NULL);
    output->possible_crtcs = (NexarisRRCrtc **)g_ptr_array_free (a, FALSE);

    /* Clones */
    a = g_ptr_array_new ();
    for (i = 0; i < info->nclone; ++i)
    {
	NexarisRROutput *nexaris_rr_output = nexaris_rr_output_by_id (output->info, info->clones[i]);

	if (nexaris_rr_output)
	    g_ptr_array_add (a, nexaris_rr_output);
    }
    g_ptr_array_add (a, NULL);
    output->clones = (NexarisRROutput **)g_ptr_array_free (a, FALSE);

    /* Modes */
    a = g_ptr_array_new ();
    for (i = 0; i < info->nmode; ++i)
    {
	NexarisRRMode *mode = mode_by_id (output->info, info->modes[i]);

	if (mode)
	    g_ptr_array_add (a, mode);
    }
    g_ptr_array_add (a, NULL);
    output->modes = (NexarisRRMode **)g_ptr_array_free (a, FALSE);

    output->n_preferred = info->npreferred;

    /* Edid data */
    output->edid_data = read_edid_data (output, &output->edid_size);

    XRRFreeOutputInfo (info);

    return TRUE;
}
#endif /* HAVE_RANDR */

static NexarisRROutput*
output_copy (const NexarisRROutput *from)
{
    GPtrArray *array;
    NexarisRRCrtc **p_crtc;
    NexarisRROutput **p_output;
    NexarisRRMode **p_mode;
    NexarisRROutput *output = g_slice_new0 (NexarisRROutput);

    output->id = from->id;
    output->info = from->info;
    output->name = g_strdup (from->name);
    output->current_crtc = from->current_crtc;
    output->width_mm = from->width_mm;
    output->height_mm = from->height_mm;
    output->connected = from->connected;
    output->n_preferred = from->n_preferred;
    output->connector_type = g_strdup (from->connector_type);
    output->hotplug_mode_update = from->hotplug_mode_update;

    array = g_ptr_array_new ();
    for (p_crtc = from->possible_crtcs; *p_crtc != NULL; p_crtc++)
    {
        g_ptr_array_add (array, *p_crtc);
    }
    output->possible_crtcs = (NexarisRRCrtc**) g_ptr_array_free (array, FALSE);

    array = g_ptr_array_new ();
    for (p_output = from->clones; *p_output != NULL; p_output++)
    {
        g_ptr_array_add (array, *p_output);
    }
    output->clones = (NexarisRROutput**) g_ptr_array_free (array, FALSE);

    array = g_ptr_array_new ();
    for (p_mode = from->modes; *p_mode != NULL; p_mode++)
    {
        g_ptr_array_add (array, *p_mode);
    }
    output->modes = (NexarisRRMode**) g_ptr_array_free (array, FALSE);

    output->edid_size = from->edid_size;
#ifdef GLIB_VERSION_2_68
    output->edid_data = g_memdup2 (from->edid_data, from->edid_size);
#else
    output->edid_data = g_memdup (from->edid_data, from->edid_size);
#endif
    return output;
}

static void
output_free (NexarisRROutput *output)
{
    g_free (output->clones);
    g_free (output->modes);
    g_free (output->possible_crtcs);
    g_free (output->edid_data);
    g_free (output->name);
    g_free (output->connector_type);
    g_slice_free (NexarisRROutput, output);
}

guint32
nexaris_rr_output_get_id (NexarisRROutput *output)
{
    g_assert(output != NULL);

    return output->id;
}

const guint8 *
nexaris_rr_output_get_edid_data (NexarisRROutput *output)
{
    g_return_val_if_fail (output != NULL, NULL);

    return output->edid_data;
}

/**
 * nexaris_rr_screen_get_output_by_name:
 *
 * Returns: (transfer none): the output identified by @name
 */
NexarisRROutput *
nexaris_rr_screen_get_output_by_name (NexarisRRScreen *screen,
				    const char    *name)
{
    int i;

    g_return_val_if_fail (Nexaris_IS_RR_SCREEN (screen), NULL);
    g_return_val_if_fail (screen->priv->info != NULL, NULL);

    for (i = 0; screen->priv->info->outputs[i] != NULL; ++i)
    {
	NexarisRROutput *output = screen->priv->info->outputs[i];

	if (strcmp (output->name, name) == 0)
	    return output;
    }

    return NULL;
}

/**
 * nexaris_rr_output_get_crtc:
 * @output: a #NexarisRROutput
 * Returns: (transfer none):
 */
NexarisRRCrtc *
nexaris_rr_output_get_crtc (NexarisRROutput *output)
{
    g_return_val_if_fail (output != NULL, NULL);

    return output->current_crtc;
}

/**
 * nexaris_rr_output_get_possible_crtcs:
 * @output: a #NexarisRROutput
 * Returns: (array zero-terminated=1) (transfer none):
 */
NexarisRRCrtc **
nexaris_rr_output_get_possible_crtcs (NexarisRROutput *output)
{
    g_return_val_if_fail (output != NULL, NULL);

    return output->possible_crtcs;
}

/* Returns NULL if the ConnectorType property is not available */
const char *
nexaris_rr_output_get_connector_type (NexarisRROutput *output)
{
    g_return_val_if_fail (output != NULL, NULL);

    return output->connector_type;
}

/**
 * nexaris_rr_output_get_hotplug_mode_update:
 * @output: a #NexarisRROutput
 *
 * Returns whether the output has the hotplug_mode_update property,
 * which indicates that the display should apply a new preferred mode
 * on hotplug events to handle dynamic guest resizing in virtual machines.
 *
 * Returns: %TRUE if the output has hotplug_mode_update
 */
gboolean
nexaris_rr_output_get_hotplug_mode_update (NexarisRROutput *output)
{
    g_return_val_if_fail (output != NULL, FALSE);

    return output->hotplug_mode_update;
}

gboolean
_nexaris_rr_output_name_is_laptop (const char *name)
{
    if (!name)
        return FALSE;

    if (strstr (name, "lvds") || /* Most drivers use an "LVDS" prefix... */
        strstr (name, "LVDS") ||
        strstr (name, "Lvds") ||
        strstr (name, "LCD")  || /* ... but fglrx uses "LCD" in some versions.  Shoot me now, kthxbye. */
        strstr (name, "eDP"))    /* eDP is for internal laptop panel connections */
        return TRUE;

    return FALSE;
}

gboolean
nexaris_rr_output_is_laptop (NexarisRROutput *output)
{
    g_return_val_if_fail (output != NULL, FALSE);

    if (!output->connected)
        return FALSE;

    if (g_strcmp0 (output->connector_type, Nexaris_RR_CONNECTOR_TYPE_PANEL) == 0)
        return TRUE;

    /* Fallback (see https://bugs.freedesktop.org/show_bug.cgi?id=26736) */
    return _nexaris_rr_output_name_is_laptop (output->name);
}

/**
 * nexaris_rr_output_get_current_mode:
 * @output: a #NexarisRROutput
 * Returns: (transfer none): the current mode of this output
 */
NexarisRRMode *
nexaris_rr_output_get_current_mode (NexarisRROutput *output)
{
    NexarisRRCrtc *crtc;

    g_return_val_if_fail (output != NULL, NULL);

    if ((crtc = nexaris_rr_output_get_crtc (output)))
	return nexaris_rr_crtc_get_current_mode (crtc);

    return NULL;
}

/**
 * nexaris_rr_output_get_position:
 * @output: a #NexarisRROutput
 * @x: (out) (allow-none):
 * @y: (out) (allow-none):
 */
void
nexaris_rr_output_get_position (NexarisRROutput   *output,
			      int             *x,
			      int             *y)
{
    NexarisRRCrtc *crtc;

    g_return_if_fail (output != NULL);

    if ((crtc = nexaris_rr_output_get_crtc (output)))
	nexaris_rr_crtc_get_position (crtc, x, y);
}

const char *
nexaris_rr_output_get_name (NexarisRROutput *output)
{
    g_assert (output != NULL);
    return output->name;
}

int
nexaris_rr_output_get_width_mm (NexarisRROutput *output)
{
    g_assert (output != NULL);
    return output->width_mm;
}

int
nexaris_rr_output_get_height_mm (NexarisRROutput *output)
{
    g_assert (output != NULL);
    return output->height_mm;
}

/**
 * nexaris_rr_output_get_preferred_mode:
 * @output: a #NexarisRROutput
 * Returns: (transfer none):
 */
NexarisRRMode *
nexaris_rr_output_get_preferred_mode (NexarisRROutput *output)
{
    g_return_val_if_fail (output != NULL, NULL);
    if (output->n_preferred)
	return output->modes[0];

    return NULL;
}

/**
 * nexaris_rr_output_list_modes:
 * @output: a #NexarisRROutput
 * Returns: (array zero-terminated=1) (transfer none):
 */

NexarisRRMode **
nexaris_rr_output_list_modes (NexarisRROutput *output)
{
    g_return_val_if_fail (output != NULL, NULL);
    return output->modes;
}

gboolean
nexaris_rr_output_is_connected (NexarisRROutput *output)
{
    g_return_val_if_fail (output != NULL, FALSE);
    return output->connected;
}

gboolean
nexaris_rr_output_supports_mode (NexarisRROutput *output,
			       NexarisRRMode   *mode)
{
    int i;

    g_return_val_if_fail (output != NULL, FALSE);
    g_return_val_if_fail (mode != NULL, FALSE);

    for (i = 0; output->modes[i] != NULL; ++i)
    {
	if (output->modes[i] == mode)
	    return TRUE;
    }

    return FALSE;
}

gboolean
nexaris_rr_output_can_clone (NexarisRROutput *output,
			   NexarisRROutput *clone)
{
    int i;

    g_return_val_if_fail (output != NULL, FALSE);
    g_return_val_if_fail (clone != NULL, FALSE);

    for (i = 0; output->clones[i] != NULL; ++i)
    {
	if (output->clones[i] == clone)
	    return TRUE;
    }

    return FALSE;
}

gboolean
nexaris_rr_output_get_is_primary (NexarisRROutput *output)
{
#ifdef HAVE_RANDR
    return output->info->primary == output->id;
#else
    return FALSE;
#endif
}

void
nexaris_rr_screen_set_primary_output (NexarisRRScreen *screen,
                                    NexarisRROutput *output)
{
#ifdef HAVE_RANDR
    NexarisRRScreenPrivate *priv;

    g_return_if_fail (Nexaris_IS_RR_SCREEN (screen));

    priv = screen->priv;

    RROutput id;

    if (output)
        id = output->id;
    else
        id = None;

    XRRSetOutputPrimary (priv->xdisplay, priv->xroot, id);
#endif
}

/* NexarisRRCrtc */
typedef struct
{
    Rotation xrot;
    NexarisRRRotation rot;
} RotationMap;

static const RotationMap rotation_map[] =
{
    { RR_Rotate_0, Nexaris_RR_ROTATION_0 },
    { RR_Rotate_90, Nexaris_RR_ROTATION_90 },
    { RR_Rotate_180, Nexaris_RR_ROTATION_180 },
    { RR_Rotate_270, Nexaris_RR_ROTATION_270 },
    { RR_Reflect_X, Nexaris_RR_REFLECT_X },
    { RR_Reflect_Y, Nexaris_RR_REFLECT_Y },
};

static NexarisRRRotation
nexaris_rr_rotation_from_xrotation (Rotation r)
{
    gsize i;
    NexarisRRRotation result = 0;

    for (i = 0; i < G_N_ELEMENTS (rotation_map); ++i)
    {
	if (r & rotation_map[i].xrot)
	    result |= rotation_map[i].rot;
    }

    return result;
}

static Rotation
xrotation_from_rotation (NexarisRRRotation r)
{
    gsize i;
    Rotation result = 0;

    for (i = 0; i < G_N_ELEMENTS (rotation_map); ++i)
    {
	if (r & rotation_map[i].rot)
	    result |= rotation_map[i].xrot;
    }

    return result;
}

#ifndef Nexaris_DISABLE_DEPRECATED_SOURCE
gboolean
nexaris_rr_crtc_set_config (NexarisRRCrtc      *crtc,
			  int               x,
			  int               y,
			  NexarisRRMode      *mode,
			  NexarisRRRotation   rotation,
			  NexarisRROutput   **outputs,
			  int               n_outputs,
			  GError          **error)
{
    return nexaris_rr_crtc_set_config_with_time (crtc, GDK_CURRENT_TIME, x, y, mode, rotation, outputs, n_outputs, error);
}
#endif

gboolean
nexaris_rr_crtc_set_config_with_time (NexarisRRCrtc      *crtc,
				    guint32           timestamp,
				    int               x,
				    int               y,
				    NexarisRRMode      *mode,
				    NexarisRRRotation   rotation,
				    NexarisRROutput   **outputs,
				    int               n_outputs,
				    GError          **error)
{
#ifdef HAVE_RANDR
    ScreenInfo *info;
    GArray *output_ids;
	GdkDisplay *display;
    Status status;
    gboolean result;
    int i;

    g_return_val_if_fail (crtc != NULL, FALSE);
    g_return_val_if_fail (mode != NULL || outputs == NULL || n_outputs == 0, FALSE);
    g_return_val_if_fail (error == NULL || *error == NULL, FALSE);

    info = crtc->info;

    if (mode)
    {
	if (x + mode->width > info->max_width
	    || y + mode->height > info->max_height)
	{
	    g_set_error (error, Nexaris_RR_ERROR, Nexaris_RR_ERROR_BOUNDS_ERROR,
			 /* Translators: the "position", "size", and "maximum"
			  * words here are not keywords; please translate them
			  * as usual.  A CRTC is a CRT Controller (this is X terminology) */
			 _("requested position/size for CRTC %d is outside the allowed limit: "
			   "position=(%d, %d), size=(%d, %d), maximum=(%d, %d)"),
			 (int) crtc->id,
			 x, y,
			 mode->width, mode->height,
			 info->max_width, info->max_height);
	    return FALSE;
	}
    }

    output_ids = g_array_new (FALSE, FALSE, sizeof (RROutput));

    if (outputs)
    {
	for (i = 0; i < n_outputs; ++i)
	    g_array_append_val (output_ids, outputs[i]->id);
    }

	display = gdk_display_get_default ();
    gdk_display_get_default();
    status = XRRSetCrtcConfig (DISPLAY (crtc), info->resources, crtc->id,
			       timestamp,
			       x, y,
			       mode ? mode->id : None,
			       xrotation_from_rotation (rotation),
			       (RROutput *)output_ids->data,
			       output_ids->len);

    g_array_free (output_ids, TRUE);

    if (gdk_display_get_default() || status != RRSetConfigSuccess) {
        /* Translators: CRTC is a CRT Controller (this is X terminology).
         * It is *very* unlikely that you'll ever get this error, so it is
         * only listed for completeness. */
        g_set_error (error, Nexaris_RR_ERROR, Nexaris_RR_ERROR_RANDR_ERROR,
                     _("could not set the configuration for CRTC %d"),
                     (int) crtc->id);
        return FALSE;
    } else {
        result = TRUE;
    }

    return result;
#else
    return FALSE;
#endif /* HAVE_RANDR */
}

/**
 * nexaris_rr_crtc_get_current_mode:
 * @crtc: a #NexarisRRCrtc
 * Returns: (transfer none): the current mode of this crtc
 */
NexarisRRMode *
nexaris_rr_crtc_get_current_mode (NexarisRRCrtc *crtc)
{
    g_return_val_if_fail (crtc != NULL, NULL);

    return crtc->current_mode;
}

guint32
nexaris_rr_crtc_get_id (NexarisRRCrtc *crtc)
{
    g_return_val_if_fail (crtc != NULL, 0);

    return crtc->id;
}

gboolean
nexaris_rr_crtc_can_drive_output (NexarisRRCrtc   *crtc,
				NexarisRROutput *output)
{
    int i;

    g_return_val_if_fail (crtc != NULL, FALSE);
    g_return_val_if_fail (output != NULL, FALSE);

    for (i = 0; crtc->possible_outputs[i] != NULL; ++i)
    {
	if (crtc->possible_outputs[i] == output)
	    return TRUE;
    }

    return FALSE;
}

/* FIXME: merge with get_mode()? */

/**
 * nexaris_rr_crtc_get_position:
 * @crtc: a #NexarisRRCrtc
 * @x: (out) (allow-none):
 * @y: (out) (allow-none):
 */
void
nexaris_rr_crtc_get_position (NexarisRRCrtc *crtc,
			    int         *x,
			    int         *y)
{
    g_return_if_fail (crtc != NULL);

    if (x)
	*x = crtc->x;

    if (y)
	*y = crtc->y;
}

/* FIXME: merge with get_mode()? */
NexarisRRRotation
nexaris_rr_crtc_get_current_rotation (NexarisRRCrtc *crtc)
{
    g_assert(crtc != NULL);
    return crtc->current_rotation;
}

NexarisRRRotation
nexaris_rr_crtc_get_rotations (NexarisRRCrtc *crtc)
{
    g_assert(crtc != NULL);
    return crtc->rotations;
}

gboolean
nexaris_rr_crtc_supports_rotation (NexarisRRCrtc *   crtc,
				 NexarisRRRotation rotation)
{
    g_return_val_if_fail (crtc != NULL, FALSE);
    return (crtc->rotations & rotation);
}

static NexarisRRCrtc *
crtc_new (ScreenInfo *info, RROutput id)
{
    NexarisRRCrtc *crtc = g_slice_new0 (NexarisRRCrtc);

    crtc->id = id;
    crtc->info = info;

    return crtc;
}

static NexarisRRCrtc *
crtc_copy (const NexarisRRCrtc *from)
{
    NexarisRROutput **p_output;
    GPtrArray *array;
    NexarisRRCrtc *to = g_slice_new0 (NexarisRRCrtc);

    to->info = from->info;
    to->id = from->id;
    to->current_mode = from->current_mode;
    to->x = from->x;
    to->y = from->y;
    to->current_rotation = from->current_rotation;
    to->rotations = from->rotations;
    to->gamma_size = from->gamma_size;

    array = g_ptr_array_new ();
    for (p_output = from->current_outputs; *p_output != NULL; p_output++)
    {
        g_ptr_array_add (array, *p_output);
    }
    to->current_outputs = (NexarisRROutput**) g_ptr_array_free (array, FALSE);

    array = g_ptr_array_new ();
    for (p_output = from->possible_outputs; *p_output != NULL; p_output++)
    {
        g_ptr_array_add (array, *p_output);
    }
    to->possible_outputs = (NexarisRROutput**) g_ptr_array_free (array, FALSE);

    return to;
}

#ifdef HAVE_RANDR
static gboolean
crtc_initialize (NexarisRRCrtc        *crtc,
		 XRRScreenResources *res,
		 GError            **error)
{
    XRRCrtcInfo *info = XRRGetCrtcInfo (DISPLAY (crtc), res, crtc->id);
    GPtrArray *a;
    int i;

#if 0
    g_print ("CRTC %lx Timestamp: %u\n", crtc->id, (guint32)info->timestamp);
#endif

    if (!info)
    {
	/* FIXME: We need to reaquire the screen resources */
	/* FIXME: can we actually catch BadRRCrtc, and does it make sense to emit that? */

	/* Translators: CRTC is a CRT Controller (this is X terminology).
	 * It is *very* unlikely that you'll ever get this error, so it is
	 * only listed for completeness. */
	g_set_error (error, Nexaris_RR_ERROR, Nexaris_RR_ERROR_RANDR_ERROR,
		     _("could not get information about CRTC %d"),
		     (int) crtc->id);
	return FALSE;
    }

    /* NexarisRRMode */
    crtc->current_mode = mode_by_id (crtc->info, info->mode);

    crtc->x = info->x;
    crtc->y = info->y;

    /* Current outputs */
    a = g_ptr_array_new ();
    for (i = 0; i < info->noutput; ++i)
    {
	NexarisRROutput *output = nexaris_rr_output_by_id (crtc->info, info->outputs[i]);

	if (output)
	    g_ptr_array_add (a, output);
    }
    g_ptr_array_add (a, NULL);
    crtc->current_outputs = (NexarisRROutput **)g_ptr_array_free (a, FALSE);

    /* Possible outputs */
    a = g_ptr_array_new ();
    for (i = 0; i < info->npossible; ++i)
    {
	NexarisRROutput *output = nexaris_rr_output_by_id (crtc->info, info->possible[i]);

	if (output)
	    g_ptr_array_add (a, output);
    }
    g_ptr_array_add (a, NULL);
    crtc->possible_outputs = (NexarisRROutput **)g_ptr_array_free (a, FALSE);

    /* Rotations */
    crtc->current_rotation = nexaris_rr_rotation_from_xrotation (info->rotation);
    crtc->rotations = nexaris_rr_rotation_from_xrotation (info->rotations);

    XRRFreeCrtcInfo (info);

    /* get an store gamma size */
    crtc->gamma_size = XRRGetCrtcGammaSize (DISPLAY (crtc), crtc->id);

    return TRUE;
}
#endif

static void
crtc_free (NexarisRRCrtc *crtc)
{
    g_free (crtc->current_outputs);
    g_free (crtc->possible_outputs);
    g_slice_free (NexarisRRCrtc, crtc);
}

/* NexarisRRMode */
static NexarisRRMode *
mode_new (ScreenInfo *info, RRMode id)
{
    NexarisRRMode *mode = g_slice_new0 (NexarisRRMode);

    mode->id = id;
    mode->info = info;

    return mode;
}

guint32
nexaris_rr_mode_get_id (NexarisRRMode *mode)
{
    g_return_val_if_fail (mode != NULL, 0);
    return mode->id;
}

guint
nexaris_rr_mode_get_width (NexarisRRMode *mode)
{
    g_return_val_if_fail (mode != NULL, 0);
    return mode->width;
}

int
nexaris_rr_mode_get_freq (NexarisRRMode *mode)
{
    g_return_val_if_fail (mode != NULL, 0);
    return (mode->freq) / 1000;
}

guint
nexaris_rr_mode_get_height (NexarisRRMode *mode)
{
    g_return_val_if_fail (mode != NULL, 0);
    return mode->height;
}

#ifdef HAVE_RANDR
static void
mode_initialize (NexarisRRMode *mode, XRRModeInfo *info)
{
    g_assert (mode != NULL);
    g_assert (info != NULL);

    mode->name = g_strdup (info->name);
    mode->width = info->width;
    mode->height = info->height;
    mode->freq = ((info->dotClock / (double)info->hTotal) / info->vTotal + 0.5) * 1000;
}
#endif /* HAVE_RANDR */

static NexarisRRMode *
mode_copy (const NexarisRRMode *from)
{
    NexarisRRMode *to = g_slice_new0 (NexarisRRMode);

    to->id = from->id;
    to->info = from->info;
    to->name = g_strdup (from->name);
    to->width = from->width;
    to->height = from->height;
    to->freq = from->freq;

    return to;
}

static void
mode_free (NexarisRRMode *mode)
{
    g_free (mode->name);
    g_slice_free (NexarisRRMode, mode);
}

void
nexaris_rr_crtc_set_gamma (NexarisRRCrtc *crtc, int size,
			 unsigned short *red,
			 unsigned short *green,
			 unsigned short *blue)
{
#ifdef HAVE_RANDR
    int copy_size;
    XRRCrtcGamma *gamma;

    g_return_if_fail (crtc != NULL);
    g_return_if_fail (red != NULL);
    g_return_if_fail (green != NULL);
    g_return_if_fail (blue != NULL);

    if (size != crtc->gamma_size)
	return;

    gamma = XRRAllocGamma (crtc->gamma_size);

    copy_size = crtc->gamma_size * sizeof (unsigned short);
    memcpy (gamma->red, red, copy_size);
    memcpy (gamma->green, green, copy_size);
    memcpy (gamma->blue, blue, copy_size);

    XRRSetCrtcGamma (DISPLAY (crtc), crtc->id, gamma);
    XRRFreeGamma (gamma);
#endif /* HAVE_RANDR */
}

/**
 * nexaris_rr_crtc_get_gamma:
 * @crtc: a #NexarisRRCrtc
 * @size:
 * @red: (out): the minimum width
 * @green: (out): the maximum width
 * @blue: (out): the minimum height
 *
 * Returns: %TRUE for success
 */
gboolean
nexaris_rr_crtc_get_gamma (NexarisRRCrtc *crtc, int *size,
			 unsigned short **red, unsigned short **green,
			 unsigned short **blue)
{
#ifdef HAVE_RANDR
    int copy_size;
    unsigned short *r, *g, *b;
    XRRCrtcGamma *gamma;

    g_return_val_if_fail (crtc != NULL, FALSE);

    gamma = XRRGetCrtcGamma (DISPLAY (crtc), crtc->id);
    if (!gamma)
	return FALSE;

    copy_size = crtc->gamma_size * sizeof (unsigned short);

    if (red) {
	r = g_new0 (unsigned short, crtc->gamma_size);
	memcpy (r, gamma->red, copy_size);
	*red = r;
    }

    if (green) {
	g = g_new0 (unsigned short, crtc->gamma_size);
	memcpy (g, gamma->green, copy_size);
	*green = g;
    }

    if (blue) {
	b = g_new0 (unsigned short, crtc->gamma_size);
	memcpy (b, gamma->blue, copy_size);
	*blue = b;
    }

    XRRFreeGamma (gamma);

    if (size)
	*size = crtc->gamma_size;

    return TRUE;
#else
    return FALSE;
#endif /* HAVE_RANDR */
}

