/*
 * Copyright © 2010 Christian Persch
 * Copyright (C) 2026 Nexaris Developer Andrew Power
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 3, or (at your option)
 *  any later version.
 *
 *  This program is distributed in the hope info_bar it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program; if not, write to the Free Software
 *  Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301, USA.
 */

#include <config.h>

#include "terminal-info-bar.h"

#include <gtk/gtk.h>

struct _TerminalInfoBarPrivate
{
	GtkWidget *content_box;
	GtkWidget *button_box;
	int default_response;
};

enum
{
	PROP_0,
	PROP_MESSAGE_TYPE
};

enum
{
	RESPONSE,
	LAST_SIGNAL
};

static guint signals[LAST_SIGNAL] = { 0 };

G_DEFINE_TYPE_WITH_PRIVATE (TerminalInfoBar, terminal_info_bar, GTK_TYPE_BOX)

/* helper functions */

static void
terminal_info_bar_response (TerminalInfoBar *bar,
                            int             response_id)
{
	g_signal_emit (bar, signals[RESPONSE], 0, response_id);
}

static void
button_clicked_cb (GtkButton       *button,
                   TerminalInfoBar *bar)
{
	terminal_info_bar_response (bar, GPOINTER_TO_INT (g_object_get_data (G_OBJECT (button), "response-id")));
}

static gboolean
key_pressed_cb (GtkEventControllerKey *controller,
                guint                  keyval,
                guint                  keycode,
                GdkModifierType        state,
                TerminalInfoBar        *bar)
{
	if (bar->priv->default_response == GTK_RESPONSE_NONE)
		return FALSE;

	if (keyval == GDK_KEY_Escape)
	{
		terminal_info_bar_response (bar, bar->priv->default_response);
		return TRUE;
	}

	return FALSE;
}

static void
terminal_info_bar_init (TerminalInfoBar *bar)
{
	TerminalInfoBarPrivate *priv;
	GtkEventController *key_controller;

	priv = bar->priv = terminal_info_bar_get_instance_private (bar);

	gtk_orientable_set_orientation (GTK_ORIENTABLE (bar), GTK_ORIENTATION_VERTICAL);
	gtk_box_set_spacing (GTK_BOX (bar), 6);
	gtk_widget_add_css_class (GTK_WIDGET (bar), "terminal-info-bar");

	priv->default_response = GTK_RESPONSE_NONE;

	priv->content_box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 6);
	gtk_widget_set_hexpand (priv->content_box, TRUE);
	gtk_widget_set_valign (priv->content_box, GTK_ALIGN_CENTER);
	gtk_box_append (GTK_BOX (bar), priv->content_box);

	priv->button_box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
	gtk_widget_set_halign (priv->button_box, GTK_ALIGN_END);
	gtk_box_append (GTK_BOX (bar), priv->button_box);

	key_controller = gtk_event_controller_key_new ();
	g_signal_connect (key_controller, "key-pressed",
	                  G_CALLBACK (key_pressed_cb), bar);
	gtk_widget_add_controller (GTK_WIDGET (bar), key_controller);
}

static void
terminal_info_bar_set_property (GObject      *object,
                                guint         prop_id,
                                const GValue *value,
                                GParamSpec   *pspec)
{
	switch (prop_id)
	{
	case PROP_MESSAGE_TYPE:
		/* message type is only kept for API compatibility */
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
		break;
	}
}

static void
terminal_info_bar_get_property (GObject    *object,
                                guint       prop_id,
                                GValue     *value,
                                GParamSpec *pspec)
{
	switch (prop_id)
	{
	case PROP_MESSAGE_TYPE:
		g_value_set_enum (value, GTK_MESSAGE_OTHER);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
		break;
	}
}

static void
terminal_info_bar_class_init (TerminalInfoBarClass *klass)
{
	GObjectClass *gobject_class = G_OBJECT_CLASS (klass);

	gobject_class->set_property = terminal_info_bar_set_property;
	gobject_class->get_property = terminal_info_bar_get_property;

	signals[RESPONSE] =
		g_signal_new ("response",
		              G_TYPE_FROM_CLASS (klass),
		              G_SIGNAL_RUN_LAST,
		              0,
		              NULL, NULL,
		              g_cclosure_marshal_VOID__INT,
		              G_TYPE_NONE,
		              1,
		              G_TYPE_INT);

	g_object_class_install_property
	(gobject_class,
	 PROP_MESSAGE_TYPE,
	 g_param_spec_enum ("message-type", NULL, NULL,
	                    GTK_TYPE_MESSAGE_TYPE,
	                    GTK_MESSAGE_OTHER,
	                    G_PARAM_READWRITE | G_PARAM_STATIC_NAME | G_PARAM_STATIC_NICK | G_PARAM_STATIC_BLURB));
}

/* public API */

/**
 * terminal_info_bar_new:
 * @type: a #GtkMessageType
 *
 * Returns: a new #TerminalInfoBar
 */
GtkWidget *
terminal_info_bar_new (GtkMessageType type,
                       const char *first_button_text,
                       ...)
{
	GtkWidget *info_bar;
	va_list args;

	info_bar = g_object_new (TERMINAL_TYPE_INFO_BAR,
	                         "message-type", type,
	                         NULL);

	va_start (args, first_button_text);
	while (first_button_text != NULL)
	{
		int response_id;
		GtkWidget *button;

		response_id = va_arg (args, int);

		button = gtk_button_new_with_label (first_button_text);
		g_object_set_data (G_OBJECT (button), "response-id", GINT_TO_POINTER (response_id));
		g_signal_connect (button, "clicked",
		                  G_CALLBACK (button_clicked_cb), info_bar);
		gtk_box_append (GTK_BOX (TERMINAL_INFO_BAR (info_bar)->priv->button_box), button);

		first_button_text = va_arg (args, const char *);
	}
	va_end (args);

	return info_bar;
}

void
terminal_info_bar_format_text (TerminalInfoBar *bar,
                               const char *format,
                               ...)
{
	TerminalInfoBarPrivate *priv;
	char *text;
	GtkWidget *label;
	va_list args;

	g_return_if_fail (TERMINAL_IS_INFO_BAR (bar));

	priv = bar->priv;

	va_start (args, format);
	text = g_strdup_vprintf (format, args);
	va_end (args);

	label = gtk_label_new (text);
	g_free (text);

	gtk_label_set_wrap (GTK_LABEL (label), TRUE);
	gtk_label_set_selectable (GTK_LABEL (label), TRUE);
	gtk_label_set_xalign (GTK_LABEL (label), 0.0);
	gtk_label_set_yalign (GTK_LABEL (label), 0.0);

	gtk_box_append (GTK_BOX (priv->content_box), label);
}

void
terminal_info_bar_set_default_response (TerminalInfoBar *bar,
                                        int           response_id)
{
	g_return_if_fail (TERMINAL_IS_INFO_BAR (bar));

	bar->priv->default_response = response_id;
}
