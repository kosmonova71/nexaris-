/* -*- Mode: C; tab-width: 8; indent-tabs-mode: nil; c-basic-offset: 8 -*-
 *
 * Copyright (C) 2005 William Jon McCann <mccann@jhu.edu>
 * Copyright (C) 2026 Nexaris Developer Andrew Power
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301, USA.
 *
 * Authors: William Jon McCann <mccann@jhu.edu>
 *
 */

#include "config.h"

#include <glib/gi18n-lib.h>
#include <gtk/gtk.h>

#include "caja-share-bar.h"

struct CajaShareBarPrivate
{
	GtkWidget   *label;
	GtkWidget   *button;
};

enum {
	PROP_0,
	PROP_LABEL
};

enum {
	RESPONSE,
	LAST_SIGNAL
};

static guint caja_share_bar_signals[LAST_SIGNAL] = { 0 };

G_DEFINE_TYPE_WITH_PRIVATE (CajaShareBar, caja_share_bar, GTK_TYPE_BOX)

static void
caja_share_bar_set_property (GObject            *object,
                                guint               prop_id,
                                const GValue       *value,
                                GParamSpec         *pspec)
{
        CajaShareBar *self;

        self = CAJA_SHARE_BAR (object);

        switch (prop_id) {
	case PROP_LABEL: {
		gtk_label_set_text (GTK_LABEL (self->priv->label),
				    g_value_get_string (value));
		break;
	}
        default:
                G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
                break;
        }
}

static void
caja_share_bar_button_clicked (GtkButton *button,
                               gpointer   user_data)
{
        CajaShareBar *bar = CAJA_SHARE_BAR (user_data);
        CajaShareBarClass *klass = CAJA_SHARE_BAR_GET_CLASS (bar);

        if (klass->activate != NULL)
                klass->activate (bar);

        g_signal_emit (bar, caja_share_bar_signals[RESPONSE], 0,
                       CAJA_SHARE_BAR_RESPONSE_PREFERENCES);
}

static void
caja_share_bar_class_init (CajaShareBarClass *klass)
{
        GObjectClass   *object_class = G_OBJECT_CLASS (klass);

        object_class->set_property = caja_share_bar_set_property;

        g_object_class_install_property (G_OBJECT_CLASS(klass), PROP_LABEL,
					 g_param_spec_string ("label", "label",
							      "The widget's main label",
							      NULL,
							      G_PARAM_WRITABLE));

        caja_share_bar_signals[RESPONSE] =
                g_signal_new ("response",
                              G_TYPE_FROM_CLASS (klass),
                              G_SIGNAL_RUN_LAST,
                              G_STRUCT_OFFSET (CajaShareBarClass, activate),
                              NULL, NULL,
                              g_cclosure_marshal_VOID__INT,
                              G_TYPE_NONE, 1,
                              G_TYPE_INT);
}

static void
caja_share_bar_init (CajaShareBar *bar)
{
	GtkWidget *vbox;
	GtkWidget *label;
	GtkWidget *hbox;
	PangoAttrList *attrs;

	bar->priv = caja_share_bar_get_instance_private (bar);

	gtk_orientable_set_orientation (GTK_ORIENTABLE (bar),
					GTK_ORIENTATION_VERTICAL);
	gtk_box_set_spacing (GTK_BOX (bar), 6);
	gtk_widget_set_margin_top (GTK_WIDGET (bar), 6);
	gtk_widget_set_margin_bottom (GTK_WIDGET (bar), 6);
	gtk_widget_set_margin_start (GTK_WIDGET (bar), 6);
	gtk_widget_set_margin_end (GTK_WIDGET (bar), 6);

	vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 3);
	gtk_box_append (GTK_BOX (bar), vbox);

	attrs = pango_attr_list_new ();
	pango_attr_list_insert (attrs, pango_attr_weight_new (PANGO_WEIGHT_BOLD));
	label = gtk_label_new (_("Personal File Sharing"));
	gtk_label_set_attributes (GTK_LABEL (label), attrs);
	pango_attr_list_unref (attrs);

	gtk_label_set_xalign (GTK_LABEL (label), 0.0);
	gtk_label_set_yalign (GTK_LABEL (label), 0.5);
	gtk_box_append (GTK_BOX (vbox), label);

	bar->priv->label = gtk_label_new (NULL);
	gtk_label_set_xalign (GTK_LABEL (bar->priv->label), 0.0);
	gtk_label_set_yalign (GTK_LABEL (bar->priv->label), 0.5);
	gtk_box_append (GTK_BOX (vbox), bar->priv->label);

	hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
	gtk_widget_set_halign (hbox, GTK_ALIGN_END);
	gtk_box_append (GTK_BOX (bar), hbox);

	bar->priv->button = gtk_button_new_with_mnemonic (_("_Preferences"));
	gtk_widget_set_tooltip_text (bar->priv->button,
				     _("Launch Personal File Sharing Preferences"));
	g_signal_connect (bar->priv->button, "clicked",
			  G_CALLBACK (caja_share_bar_button_clicked), bar);
	gtk_box_append (GTK_BOX (hbox), bar->priv->button);

	gtk_widget_show (vbox);
	gtk_widget_show (hbox);
}

GtkWidget *
caja_share_bar_new (const char *label)
{
        return g_object_new (CAJA_TYPE_SHARE_BAR,
                             "label", label,
                             NULL);
}

GtkWidget *
caja_share_bar_get_button (CajaShareBar *bar)
{
        return bar->priv->button;
}
