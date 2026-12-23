/* -*- Mode: C; tab-width: 8; indent-tabs-mode: t; c-basic-offset: 8 -*- */
/*
 *  Copyright © 2003  David Bordoley
 *  Copyright © 2003-2004 Christian Persch
 * Copyright (C) 2026 Nexaris Developer Andrew Power
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 3, or (at your option)
 *  any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program; if not, write to the Free Software
 *  Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301, USA.
 */

#include <config.h>

#include <string.h>
#include <stdlib.h>

#include <gtk/gtk.h>

#include "terminal-tabs-menu.h"
#include "terminal-screen.h"
#include "terminal-screen-container.h"
#include "terminal-intl.h"

struct _TerminalTabsMenuPrivate
{
	TerminalWindow *window;
	GMenu *menu;
};

enum
{
    PROP_0,
    PROP_WINDOW
};

static void	terminal_tabs_menu_update		(TerminalTabsMenu *menu);

G_DEFINE_TYPE_WITH_PRIVATE (TerminalTabsMenu, terminal_tabs_menu, G_TYPE_OBJECT)

static void
terminal_tabs_menu_set_window (TerminalTabsMenu *menu,
                               TerminalWindow *window)
{
	TerminalTabsMenuPrivate *priv = menu->priv;
	GtkWidget *notebook;

	priv->window = window;

	notebook = terminal_window_get_notebook (window);
	g_signal_connect_object (notebook, "page-added",
	                         G_CALLBACK (terminal_tabs_menu_update), menu,
	                         G_CONNECT_SWAPPED);
	g_signal_connect_object (notebook, "page-removed",
	                         G_CALLBACK (terminal_tabs_menu_update), menu,
	                         G_CONNECT_SWAPPED);
	g_signal_connect_object (notebook, "page-reordered",
	                         G_CALLBACK (terminal_tabs_menu_update), menu,
	                         G_CONNECT_SWAPPED);
	g_signal_connect_object (notebook, "switch-page",
	                         G_CALLBACK (terminal_tabs_menu_update), menu,
	                         G_CONNECT_SWAPPED);

	terminal_tabs_menu_update (menu);
}

static void
terminal_tabs_menu_set_property (GObject *object,
                                 guint prop_id,
                                 const GValue *value,
                                 GParamSpec *pspec)
{
	TerminalTabsMenu *menu = TERMINAL_TABS_MENU (object);

	switch (prop_id)
	{
	case PROP_WINDOW:
		terminal_tabs_menu_set_window (menu, g_value_get_object (value));
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
		break;
	}
}

static void
terminal_tabs_menu_get_property (GObject *object,
                                 guint prop_id,
                                 GValue *value,
                                 GParamSpec *pspec)
{
	/* no readable properties */
	g_return_if_reached ();
}

static void
terminal_tabs_menu_class_init (TerminalTabsMenuClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS (klass);

	object_class->set_property = terminal_tabs_menu_set_property;
	object_class->get_property = terminal_tabs_menu_get_property;

	g_object_class_install_property (object_class,
	                                 PROP_WINDOW,
	                                 g_param_spec_object ("window", NULL, NULL,
	                                         TERMINAL_TYPE_WINDOW,
	                                         G_PARAM_WRITABLE | G_PARAM_STATIC_NAME | G_PARAM_STATIC_NICK | G_PARAM_STATIC_BLURB |
	                                         G_PARAM_CONSTRUCT_ONLY));
}

static void
terminal_tabs_menu_init (TerminalTabsMenu *menu)
{
	menu->priv = terminal_tabs_menu_get_instance_private (menu);
	menu->priv->menu = g_menu_new ();
}

TerminalTabsMenu *
terminal_tabs_menu_new (TerminalWindow *window)
{
	return TERMINAL_TABS_MENU (g_object_new (TERMINAL_TYPE_TABS_MENU,
	                           "window", window,
	                           NULL));
}

GMenuModel *
terminal_tabs_menu_get_model (TerminalTabsMenu *menu)
{
	return G_MENU_MODEL (menu->priv->menu);
}

static void
terminal_tabs_menu_update (TerminalTabsMenu *menu)
{
	TerminalTabsMenuPrivate *p = menu->priv;
	GList *tabs;
	GList *l;
	guint pos = 0;

	if (p->window == NULL)
		return;

	tabs = terminal_window_list_screen_containers (p->window);

	g_menu_remove_all (p->menu);

	for (l = tabs; l != NULL; l = l->next, pos++)
	{
		TerminalScreenContainer *container = TERMINAL_SCREEN_CONTAINER (l->data);
		TerminalScreen *screen = terminal_screen_container_get_screen (container);
		const char *title = terminal_screen_get_title (screen);
		GMenuItem *item;
		char label[256];

		g_snprintf (label, sizeof (label), _("_%u: %s"), pos + 1, title);

		item = g_menu_item_new (label, NULL);
		g_menu_item_set_action_and_target_value (item, "win.goto-tab",
		                                         g_variant_new_uint32 (pos));
		g_menu_append_item (p->menu, item);
	}

	g_list_free (tabs);
}
