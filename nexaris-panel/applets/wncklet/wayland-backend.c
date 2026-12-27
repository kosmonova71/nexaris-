/* Wncklet applet Wayland backend */

/*
 * Copyright (C) 2019 William Wold
 * Copyright (C) 2026 Aleksey Samoilov
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License as
 * published by the Free Software Foundation; either version 2 of the
 * License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA
 * 02110-1301, USA.
 */

#include <config.h>

#ifndef WNCKLET_HAVE_WAYLAND
#error file should only be compiled when wayland support is enabled
#endif

#include <glib/gi18n.h>
#include <gtk/gtk.h>
#include <nexaris-panel-compat.h>
#include <gdk/wayland/gdkwayland.h>
#include <libxfce4windowing/libxfce4windowing.h>

#include "wayland-backend.h"

/*shorter than wnck-tasklist due to common use of larger fonts*/
#define TASKLIST_TEXT_MAX_WIDTH 16

/* GTK3/GTK4 compatibility helpers: the widgets below are shown/hidden and
 * packed in ways that differ between the two toolkits. */
static void
widget_show (GtkWidget *widget)
{
	gtk_widget_set_visible (widget, TRUE);
}

static void
widget_hide (GtkWidget *widget)
{
	gtk_widget_set_visible (widget, FALSE);
}

static void
widget_show_all (GtkWidget *widget)
{
	GtkWidget *child;

	gtk_widget_set_visible (widget, TRUE);
	for (child = gtk_widget_get_first_child (widget);
	     child != NULL;
	     child = gtk_widget_get_next_sibling (child))
		widget_show_all (child);
}

static void
widget_destroy (GtkWidget *widget)
{
	gtk_widget_unparent (widget);
}

/* gtk_container_get_children() equivalent for GTK4 */
static GList *
container_get_children (GtkWidget *container)
{
	GList *children = NULL;
	GtkWidget *child;

	for (child = gtk_widget_get_first_child (container);
	     child != NULL;
	     child = gtk_widget_get_next_sibling (child))
		children = g_list_prepend (children, child);
	return g_list_reverse (children);
}

/* gtk_box_pack_start() equivalent; GTK4 has no expand/fill/padding args,
 * so map them onto hexpand and margins */
static void
box_pack_start (GtkBox *box, GtkWidget *child,
		gboolean expand, gboolean fill, gint padding)
{
	gtk_box_append (box, child);
	gtk_widget_set_hexpand (child, expand);
	if (padding > 0)
		gtk_widget_set_margin_start (child, padding);
}

static void
button_set_child (GtkButton *button, GtkWidget *child)
{
	gtk_button_set_child (button, child);
}

/* On Wayland there is no window XID, the XfwWindow pointer is used to
 * identify a window in the drag-and-drop payload */
#define wayland_task_window_get_wid(window) ((gulong) (window))

/*In the future this could be changable from the panel-prefs dialog*/
static const int max_button_width = 180;
static const int icon_size = 16;
int full_button_width;
static guint buttons, tasklist_width;

typedef struct
{
	GtkWidget *menu;
	GtkWidget *popover;
	GtkWidget *list;
	GtkWidget *submenu_popover;
	gpointer submenu_data;
} ContextMenu;

typedef struct _GroupTask GroupTask;

typedef struct
{
	GtkWidget *list;
	GtkWidget *outer_box;
	ContextMenu *context_menu;
	XfwScreen *screen;
	GList *tasks;
	gboolean scroll_enabled;
	gboolean middle_click_close;
	WaylandTasklistGroupingType grouping;
	gboolean auto_grouping;
	gboolean auto_grouping_applied;
	guint auto_grouping_idle;
	gboolean rebuilding;
	GHashTable *apps;
	GHashTable *window_to_group;
	gpointer drag_source;
	gint last_list_width;
} TasklistManager;

typedef struct
{
	GtkWidget *button;
	GtkWidget *icon;
	GtkWidget *label;
	XfwWindow *window;
	gulong state_changed_id;
	gulong name_changed_id;
	gulong icon_changed_id;
	gboolean active;
	gboolean maximized;
	gboolean minimized;
	gboolean fullscreen;
	gboolean urgent;
	TasklistManager *tasklist;
	GroupTask *group;
	gulong application_changed_id;
	gint natural_width;
	graphene_rect_t last_bounds;
	gboolean last_bounds_valid;
} ToplevelTask;

struct _GroupTask
{
	TasklistManager *tasklist;
	XfwApplication *app;
	GtkWidget *button;
	GtkWidget *box;
	GtkWidget *icon;
	GtkWidget *label;
	GtkWidget *counter_label;
	GList *members;
	guint n_windows;
	gboolean active;
	gboolean minimized;
	gboolean urgent;
	GtkWidget *menu_popover;
};

static const char *tasklist_manager_key = "tasklist_manager";
static const char *toplevel_task_key = "toplevel_task";
static const char *group_task_key = "group_task";


static ToplevelTask *toplevel_task_new (TasklistManager *tasklist, XfwWindow *window);
static gboolean tasklist_scroll_cb (GtkEventControllerScroll *controller,
                                    gdouble dx, gdouble dy,
                                    TasklistManager *tasklist);
static void group_task_update (GroupTask *group);
static void group_task_update_name (GroupTask *group);
static void group_task_update_name_for (GroupTask *group, ToplevelTask *task);
static void group_task_add_window (GroupTask *group, ToplevelTask *task);
static void group_task_remove_window (GroupTask *group, ToplevelTask *task);
static void tasklist_assign_to_group (TasklistManager *tasklist, ToplevelTask *task);
static void group_task_child_state_changed (GroupTask *group);
static void tasklist_rebuild (TasklistManager *tasklist);

static void
update_task_state (ToplevelTask *task)
{
	XfwWindowState state;

	if (!task || !task->window)
		return;

	state = xfw_window_get_state (task->window);
	task->active = (state & XFW_WINDOW_STATE_ACTIVE) != 0;
	task->maximized = (state & XFW_WINDOW_STATE_MAXIMIZED) != 0;
	task->minimized = (state & XFW_WINDOW_STATE_MINIMIZED) != 0;
	task->fullscreen = (state & XFW_WINDOW_STATE_FULLSCREEN) != 0;
	task->urgent = (state & XFW_WINDOW_STATE_URGENT) != 0;

	if (task->button)
	{
		if (task->urgent)
			gtk_widget_add_css_class (task->button, "urgent");
		else
			gtk_widget_remove_css_class (task->button, "urgent");

		gtk_widget_set_name (task->button,
				     task->active ? "tasklist-button active" : "tasklist-button");
	}

	if (task->group)
		group_task_child_state_changed (task->group);
}

static void
adjust_buttons (GtkWidget *tasklist_list, int button_space, int buttons, ToplevelTask *task)
{
	GtkWidget *widget, *button, *box;

	/*catch the case of an added button that can be missed
	 *Note that button space can come up zero on a first button
	 */
	if (buttons < 2)
	{
		if(task)
		{
			gtk_widget_set_size_request (task->button, full_button_width, -1);
		}
	}

	if ((task) && (button_space > 0) && (button_space < icon_size * 3))
	{
		widget_hide (task->icon);
	}
	else if (task)
	{
		widget_show (task->icon);
	}

	if ((task) && (button_space > 0) && (button_space < icon_size))
	{
		widget_hide (task->label);
	}
	else if (task)
	{
		widget_show (task->label);
	}

	GList* children = container_get_children (tasklist_list);

	while (children != NULL)
	{
		button = GTK_WIDGET (children->data);
		box = gtk_button_get_child (GTK_BUTTON (button));

		/* keep buttons that are hidden as group members hidden,
		 * even when there is enough space to show them at full width */
		{
			ToplevelTask *child_task =
				g_object_get_data (G_OBJECT (button), toplevel_task_key);
			if (child_task && child_task->group)
			{
				children = children->next;
				continue;
			}
		}

		/* group buttons are shown/hidden solely by the grouping code,
		 * never by adjust_buttons (otherwise a hidden group button for a
		 * single-window application would be force-shown again) */
		if (g_object_get_data (G_OBJECT (button), group_task_key) != NULL)
		{
			children = children->next;
			continue;
		}

		if ((buttons < 2) || (buttons * full_button_width < tasklist_width * 0.75))
		{
			gtk_widget_set_size_request (button, full_button_width, -1);
			widget_show_all (button);
			return;
		}
		else
		{
			gtk_widget_set_size_request (button, MIN(button_space, full_button_width), -1);
		}

		/* if the number of buttons forces width to less than 3x the icon size, hide the icons
		 * if the number of buttons forces width to less than the icon size, hide the labels too.
		 * This is roughy the same behavior as on x11
		 * To find the icon and label we must iterate through the children of the box we packed
		 * into the button, there are two of them
		 */

			GList* contents = container_get_children (GTK_WIDGET (box));
			while (contents != NULL)
			{
				widget = GTK_WIDGET (contents->data);
				/*Show or hide the icon*/
				if (GTK_IS_IMAGE (widget))
				{
					if ((button_space < icon_size * 3) && (button_space > 1))
						widget_hide (widget);

					else
						widget_show (widget);

				}

				/*Show or hide the label*/
				if (GTK_IS_LABEL (widget))
				{
					if ((button_space < icon_size) && (button_space > 1))
					{
						widget_hide (widget);
						/*We can go a little wider for empty buttons*/
						gtk_widget_set_size_request (button, tasklist_width / buttons * 0.9, -1);
						if (task)
							widget_hide (task->label);

					}
					else
					{
						widget_show (widget);
					}
				}
				contents = contents->next;
			}
		children = children->next;
	}
	return;
}

static void
window_state_changed (XfwWindow *window, XfwWindowState changed_mask, XfwWindowState new_state, gpointer user_data)
{
	ToplevelTask *task = user_data;
	update_task_state (task);
}

static void
window_name_changed (XfwWindow *window, ToplevelTask *task)
{
	if (task->label)
		gtk_label_set_label (GTK_LABEL (task->label), xfw_window_get_name (window));

	/* keep the group button (showing the active window's title) in sync */
	if (task->group)
		group_task_update_name (task->group);
}

static void
update_task_icon (ToplevelTask *task)
{
	GIcon *icon = NULL;
	XfwApplication *app;

	if (!task || !task->window || !task->icon)
		return;

	app = xfw_window_get_application (task->window);
	if (app != NULL)
		icon = xfw_application_get_gicon (app);
	if (icon == NULL)
		icon = xfw_window_get_gicon (task->window);

	if (icon != NULL)
	{
		gtk_image_set_from_gicon (GTK_IMAGE (task->icon), icon);
		gtk_image_set_pixel_size (GTK_IMAGE (task->icon), icon_size);
	}
	else
	{
		gtk_image_set_from_icon_name (GTK_IMAGE (task->icon), "unknown");
		gtk_image_set_pixel_size (GTK_IMAGE (task->icon), icon_size);
	}
}

static void
window_icon_changed (XfwWindow *window, ToplevelTask *task)
{
	update_task_icon (task);
}

static GIcon *
window_gicon (XfwWindow *window)
{
	GIcon *icon = NULL;
	XfwApplication *app;

	if (!window)
		return NULL;

	app = xfw_window_get_application (window);
	if (app != NULL)
		icon = xfw_application_get_gicon (app);
	if (icon == NULL)
		icon = xfw_window_get_gicon (window);

	return icon;
}


static void
group_task_update_name (GroupTask *group)
{
	XfwWindow *active;
	GList *l;
	const gchar *name = NULL;

	if (!group || !group->label)
		return;

	active = NULL;
	if (group->tasklist && group->tasklist->screen)
		active = xfw_screen_get_active_window (group->tasklist->screen);

	for (l = group->members; l != NULL; l = l->next)
	{
		ToplevelTask *task = l->data;

		if (!task || !task->window)
			continue;

		if (name == NULL)
			name = xfw_window_get_name (task->window);
		if (active != NULL && task->window == active)
		{
			name = xfw_window_get_name (task->window);
			break;
		}
	}

	if (name == NULL)
		name = xfw_application_get_name (group->app);

	gtk_label_set_label (GTK_LABEL (group->label), name ? name : "");
}

static void
group_task_update_name_for (GroupTask *group, ToplevelTask *task)
{
	const gchar *name;

	if (!group || !group->label || !task || !task->window)
		return;

	name = xfw_window_get_name (task->window);
	gtk_label_set_label (GTK_LABEL (group->label), name ? name : "");
}

static void
group_task_update_icon (GroupTask *group)
{
	GIcon *icon;

	if (!group || !group->icon)
		return;

	icon = xfw_application_get_gicon (group->app);
	if (icon != NULL)
	{
		gtk_image_set_from_gicon (GTK_IMAGE (group->icon), icon);
		gtk_image_set_pixel_size (GTK_IMAGE (group->icon), icon_size);
	}
	else
	{
		gtk_image_set_from_icon_name (GTK_IMAGE (group->icon), "unknown");
		gtk_image_set_pixel_size (GTK_IMAGE (group->icon), icon_size);
	}
}

static gboolean
tasklist_should_group (TasklistManager *tasklist, guint n_windows)
{
	if (tasklist->grouping == WAYLAND_TASKLIST_NEVER_GROUP)
		return FALSE;
	if (tasklist->grouping == WAYLAND_TASKLIST_ALWAYS_GROUP)
		return n_windows >= 2;
	return tasklist->auto_grouping_applied && n_windows >= 2;
}

static gboolean
tasklist_buttons_crowded (TasklistManager *tasklist, gint available_width)
{
	GList *l;
	gint needed = 0;

	for (l = tasklist->tasks; l != NULL; l = l->next)
	{
		ToplevelTask *task = l->data;

		if (task == NULL || task->button == NULL)
			continue;

		if (gtk_widget_get_visible (task->button))
		{
			int min_width, natural_width, min_baseline, natural_baseline;
			gtk_widget_measure (task->button, GTK_ORIENTATION_HORIZONTAL, -1,
					    &min_width, &natural_width,
					    &min_baseline, &natural_baseline);
			task->natural_width = natural_width;
		}

		if (task->natural_width <= 0)
			task->natural_width = icon_size + 32;

		needed += task->natural_width;
	}

	return needed > available_width;
}

static gboolean
tasklist_apply_auto_grouping (gpointer data)
{
	TasklistManager *tasklist = data;

	tasklist->auto_grouping_idle = 0;

	if (tasklist->auto_grouping == tasklist->auto_grouping_applied)
		return G_SOURCE_REMOVE;

	tasklist->auto_grouping_applied = tasklist->auto_grouping;
	tasklist_rebuild (tasklist);

	return G_SOURCE_REMOVE;
}

static void
tasklist_list_size_check (TasklistManager *tasklist, int width)
{
	gboolean crowded;

	if (tasklist->grouping != WAYLAND_TASKLIST_AUTO_GROUP)
	{
		tasklist->auto_grouping = FALSE;
		return;
	}

	/* don't evaluate crowd state while we are rebuilding, the buttons are
	 * half-hidden and the measurement would suggest the wrong thing */
	if (tasklist->rebuilding)
		return;

	crowded = tasklist_buttons_crowded (tasklist, width);
	tasklist->auto_grouping = crowded;

	if (crowded != tasklist->auto_grouping_applied && tasklist->auto_grouping_idle == 0)
		tasklist->auto_grouping_idle = g_idle_add (tasklist_apply_auto_grouping, tasklist);
}

static gboolean
tasklist_list_tick (GtkWidget *widget, GdkFrameClock *clock, TasklistManager *tasklist)
{
	int width = gtk_widget_get_width (widget);

	if (width > 0 && width != tasklist->last_list_width)
	{
		tasklist->last_list_width = width;
		tasklist_list_size_check (tasklist, width);
	}
	return G_SOURCE_CONTINUE;
}

static void
group_task_update_member_buttons (GroupTask *group)
{
	GList *l;
	gboolean grouped;

	if (!group)
		return;

	grouped = tasklist_should_group (group->tasklist, group->n_windows);

	for (l = group->members; l != NULL; l = l->next)
	{
		ToplevelTask *task = l->data;

		if (task && task->button)
		{
			if (grouped)
				widget_hide (task->button);
			else if (!gtk_widget_get_visible (task->button))
				widget_show (task->button);
		}
	}
}

static void
group_task_update (GroupTask *group)
{
	gboolean grouped;

	if (!group)
		return;

	grouped = tasklist_should_group (group->tasklist, group->n_windows);

	group_task_update_name (group);
	group_task_update_icon (group);

	if (group->counter_label)
	{
		if (grouped)
		{
			gchar *text = g_strdup_printf ("%u", group->n_windows);
			gtk_label_set_label (GTK_LABEL (group->counter_label), text);
			g_free (text);
			widget_show (group->counter_label);
		}
		else
		{
			widget_hide (group->counter_label);
		}
	}

	if (grouped)
		widget_show (group->button);
	else
		widget_hide (group->button);
}

static void
group_task_child_state_changed (GroupTask *group)
{
	GList *l;
	gboolean active = FALSE;
	gboolean urgent = FALSE;
	gboolean minimized = TRUE;

	if (!group || !group->button)
		return;

	for (l = group->members; l != NULL; l = l->next)
	{
		ToplevelTask *task = l->data;

		if (!task)
			continue;
		if (task->active)
			active = TRUE;
		if (task->urgent)
			urgent = TRUE;
		if (!task->minimized)
			minimized = FALSE;
	}

	group->active = active;
	group->urgent = urgent;
	group->minimized = minimized;

	if (urgent)
		gtk_widget_add_css_class (group->button, "urgent");
	else
		gtk_widget_remove_css_class (group->button, "urgent");

	gtk_widget_set_name (group->button,
			     active ? "tasklist-button active" : "tasklist-button");

	/* the group button shows the active window's title */
	group_task_update_name (group);
}

static void
group_task_icon_changed (XfwApplication *app, GroupTask *group)
{
	group_task_update_icon (group);
}

static void
group_task_name_changed (XfwApplication *app, GParamSpec *pspec, GroupTask *group)
{
	group_task_update_name (group);
}


static void
group_menu_item_clicked (GtkButton *button, ToplevelTask *task)
{
	if (task && task->window)
		xfw_window_activate (task->window, NULL, 0, NULL);
}

static void
group_menu_close_all_clicked (GtkButton *button, GroupTask *group)
{
	GList *l;

	for (l = group->members; l != NULL; l = l->next)
	{
		ToplevelTask *task = l->data;

		if (task && task->window)
			xfw_window_close (task->window, 0, NULL);
	}
}

static void
group_task_menu_show (GroupTask *group, gpointer event, gboolean right_click)
{
	GtkWidget *popover, *box, *sep;
	GList *l;

	if (!group || !group->button)
		return;

	(void) right_click;
	(void) event;

	if (group->menu_popover == NULL)
	{
		group->menu_popover = gtk_popover_new ();
		gtk_popover_set_has_arrow (GTK_POPOVER (group->menu_popover), FALSE);
		gtk_widget_set_parent (group->menu_popover, group->button);
	}
	popover = group->menu_popover;

	/* rebuild the row list on every open */
	box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);
	gtk_popover_set_child (GTK_POPOVER (popover), box);

	for (l = group->members; l != NULL; l = l->next)
	{
		ToplevelTask *task = l->data;
		GtkWidget *item, *row, *icon, *label;
		GIcon *gicon;

		if (!task || !task->window)
			continue;

		item = gtk_button_new ();
		gtk_widget_set_name (item, "wnck-group-menu-item");
		row = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
		icon = gtk_image_new ();
		gicon = window_gicon (task->window);
		if (gicon != NULL)
		{
			gtk_image_set_from_gicon (GTK_IMAGE (icon), gicon);
			gtk_image_set_pixel_size (GTK_IMAGE (icon), icon_size);
		}
		else
		{
			gtk_image_set_from_icon_name (GTK_IMAGE (icon), "unknown");
			gtk_image_set_pixel_size (GTK_IMAGE (icon), icon_size);
		}

		label = gtk_label_new (xfw_window_get_name (task->window));
		gtk_label_set_xalign (GTK_LABEL (label), 0.0);
		gtk_label_set_ellipsize (GTK_LABEL (label), PANGO_ELLIPSIZE_END);
		gtk_label_set_max_width_chars (GTK_LABEL (label), 24);

		gtk_box_append (GTK_BOX (row), icon);
		gtk_box_append (GTK_BOX (row), label);
		button_set_child (GTK_BUTTON (item), row);

		g_signal_connect (item, "clicked",
				  G_CALLBACK (group_menu_item_clicked), task);

		gtk_box_append (GTK_BOX (box), item);
	}

	/* a visible group button always represents two or more windows, so
	 * "Close All Windows" is offered whether the menu was opened by left
	 * click (picker) or right click (context menu) */
	sep = gtk_separator_new (GTK_ORIENTATION_HORIZONTAL);
	gtk_box_append (GTK_BOX (box), sep);
	{
		GtkWidget *item = gtk_button_new_with_label ("Close All Windows");
		g_signal_connect (item, "clicked",
				  G_CALLBACK (group_menu_close_all_clicked), group);
		gtk_box_append (GTK_BOX (box), item);
	}

	gtk_popover_popup (GTK_POPOVER (popover));
}

static void
group_task_clicked (GtkButton *button, GroupTask *group)
{
	group_task_menu_show (group, NULL, FALSE);
}

static gboolean
on_group_button_press (GtkGestureClick *gesture, int n_press, double x, double y,
		       GroupTask *group)
{
	guint button = gtk_gesture_single_get_current_button (GTK_GESTURE_SINGLE (gesture));

	if (button == GDK_BUTTON_MIDDLE && group->tasklist->middle_click_close)
	{
		GList *l;

		for (l = group->members; l != NULL; l = l->next)
		{
			ToplevelTask *task = l->data;

			if (task && task->window)
				xfw_window_close (task->window,
						  gtk_event_controller_get_current_event_time (
							  GTK_EVENT_CONTROLLER (gesture)), NULL);
		}
		return TRUE;
	}

	if (button == GDK_BUTTON_SECONDARY)
	{
		group_task_menu_show (group, NULL, TRUE);
		return TRUE;
	}

	return FALSE;
}

static GroupTask *
group_task_new (TasklistManager *tasklist, XfwApplication *app)
{
	GroupTask *group;

	group = g_new0 (GroupTask, 1);
	group->tasklist = tasklist;
	group->app = g_object_ref (app);

	group->button = gtk_button_new ();
	group->box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 0);
	group->icon = gtk_image_new ();
	gtk_image_set_from_icon_name (GTK_IMAGE (group->icon), "unknown");
	gtk_image_set_pixel_size (GTK_IMAGE (group->icon), icon_size);
	group->label = gtk_label_new ("");
	group->counter_label = gtk_label_new ("");

	gtk_label_set_max_width_chars (GTK_LABEL (group->label), TASKLIST_TEXT_MAX_WIDTH);
	gtk_label_set_ellipsize (GTK_LABEL (group->label), PANGO_ELLIPSIZE_END);
	gtk_label_set_xalign (GTK_LABEL (group->label), 0.0);

	box_pack_start (GTK_BOX (group->box), group->icon, FALSE, FALSE, 6);
	box_pack_start (GTK_BOX (group->box), group->label, TRUE, TRUE, 2);
	box_pack_start (GTK_BOX (group->box), group->counter_label, FALSE, FALSE, 4);

	button_set_child (GTK_BUTTON (group->button), group->box);
	gtk_widget_set_name (group->button, "tasklist-button");
	widget_show_all (group->button);

	g_object_set_data (G_OBJECT (group->button), group_task_key, group);

	g_signal_connect (group->button, "clicked",
			  G_CALLBACK (group_task_clicked), group);
	{
		GtkGesture *gesture = gtk_gesture_click_new ();
		GtkEventController *scroll = gtk_event_controller_scroll_new (GTK_EVENT_CONTROLLER_SCROLL_VERTICAL);
		gtk_widget_add_controller (group->button, GTK_EVENT_CONTROLLER (gesture));
		gtk_widget_add_controller (group->button, scroll);
		g_signal_connect (gesture, "pressed",
				  G_CALLBACK (on_group_button_press), group);
		g_signal_connect (scroll, "scroll",
				  G_CALLBACK (tasklist_scroll_cb), tasklist);
	}

	g_signal_connect (app, "icon-changed",
			  G_CALLBACK (group_task_icon_changed), group);
	g_signal_connect (app, "notify::name",
			  G_CALLBACK (group_task_name_changed), group);

	group_task_update_icon (group);
	group_task_update_name (group);

	box_pack_start (GTK_BOX (tasklist->list), group->button, TRUE, TRUE, 0);
	/* hidden until it has more than one window */
	widget_hide (group->button);

	return group;
}

static void
group_task_free (gpointer data)
{
	GroupTask *group = data;

	if (!group)
		return;

	if (group->app)
	{
		g_signal_handlers_disconnect_by_data (group->app, group);
		g_object_unref (group->app);
	}

	group->button = NULL;

	g_list_free (group->members);
	g_free (group);
}

static void
group_task_add_window (GroupTask *group, ToplevelTask *task)
{
	if (!group || !task || !task->window)
		return;

	if (g_list_find (group->members, task) != NULL)
		return;

	task->group = group;
	group->members = g_list_append (group->members, task);
	group->n_windows++;

	g_hash_table_insert (group->tasklist->window_to_group, task->window, group);

	group_task_update (group);
	group_task_update_member_buttons (group);
	group_task_child_state_changed (group);
	group_task_update_name_for (group, task);
}

static void
group_task_remove_window (GroupTask *group, ToplevelTask *task)
{
	if (!group || !task)
		return;

	group->members = g_list_remove (group->members, task);
	if (task->window &&
	    g_hash_table_lookup (group->tasklist->window_to_group, task->window) == group)
		g_hash_table_remove (group->tasklist->window_to_group, task->window);

	task->group = NULL;
	group->n_windows--;

	if (group->n_windows == 0)
	{
		if (group->button)
		{
			GtkWidget *parent = gtk_widget_get_parent (group->button);
			if (parent)
				gtk_widget_unparent (group->button);
			group->button = NULL;
		}

		g_hash_table_remove (group->tasklist->apps, group->app);
		return;
	}

	group_task_update (group);
	group_task_update_member_buttons (group);
	group_task_child_state_changed (group);
}

static void
tasklist_assign_to_group (TasklistManager *tasklist, ToplevelTask *task)
{
	XfwApplication *app;
	GroupTask *group;

	if (tasklist->grouping == WAYLAND_TASKLIST_NEVER_GROUP)
		return;

	app = xfw_window_get_application (task->window);
	if (app == NULL)
		return;

	group = g_hash_table_lookup (tasklist->apps, app);
	if (group == NULL)
	{
		group = group_task_new (tasklist, app);
		g_hash_table_insert (tasklist->apps, app, group);
	}

	group_task_add_window (group, task);
}

static void
window_application_changed (XfwWindow *window, GParamSpec *pspec, ToplevelTask *task)
{
	TasklistManager *tasklist;

	if (!task)
		return;

	tasklist = task->tasklist;

	if (task->group)
		group_task_remove_window (task->group, task);

	if (tasklist && tasklist->grouping != WAYLAND_TASKLIST_NEVER_GROUP)
		tasklist_assign_to_group (tasklist, task);
}

static XfwWorkspace *
context_menu_current_workspace (XfwScreen *screen, XfwWindow *window)
{
	XfwWorkspaceManager *manager;
	GList *l;
	XfwWorkspace *ws = xfw_window_get_workspace (window);

	if (ws)
		return ws;

	/* pinned windows have no workspace: use the active one */
	manager = screen ? xfw_screen_get_workspace_manager (screen) : NULL;
	if (!manager)
		return NULL;
	for (l = xfw_workspace_manager_list_workspaces (manager); l != NULL; l = l->next)
		if (xfw_workspace_get_state (l->data) & XFW_WORKSPACE_STATE_ACTIVE)
			return l->data;
	return NULL;
}




/* GTK4 context menu: a GtkPopover whose rows are rebuilt on every open.
 * The popover is parented to the tasklist widget; pointing_to is set to
 * the anchor button's bounds in the parent's coordinate space. */

static void
cm_clear (GtkWidget *list)
{
	GtkWidget *child = gtk_widget_get_first_child (list);

	while (child != NULL)
	{
		GtkWidget *next = gtk_widget_get_next_sibling (child);
		gtk_widget_unparent (child);
		child = next;
	}
}

static GtkWidget *
cm_add_button (ContextMenu *menu, const gchar *label, GCallback cb, gpointer data,
	       ToplevelTask *task)
{
	GtkWidget *item = gtk_button_new_with_label (label);
	gtk_widget_set_hexpand (item, TRUE);
	g_object_set_data (G_OBJECT (item), toplevel_task_key, task);
	g_signal_connect (item, "clicked", cb, data);
	gtk_box_append (GTK_BOX (menu->list), item);
	return item;
}

static GtkWidget *
cm_add_check (ContextMenu *menu, const gchar *label, gboolean active,
	      GCallback cb, gpointer data, ToplevelTask *task)
{
	GtkWidget *item = gtk_check_button_new_with_label (label);
	gtk_widget_set_hexpand (item, TRUE);
	gtk_check_button_set_active (GTK_CHECK_BUTTON (item), active);
	g_object_set_data (G_OBJECT (item), toplevel_task_key, task);
	g_signal_connect (item, "clicked", cb, data);
	gtk_box_append (GTK_BOX (menu->list), item);
	return item;
}

static void
cm_add_separator (ContextMenu *menu)
{
	GtkWidget *sep = gtk_separator_new (GTK_ORIENTATION_HORIZONTAL);
	gtk_box_append (GTK_BOX (menu->list), sep);
}

static void
cm_on_minimize (GtkButton *button, ToplevelTask *task)
{
	if (task)
		xfw_window_set_minimized (task->window, !task->minimized, NULL);
}

static void
cm_on_maximize (GtkButton *button, ToplevelTask *task)
{
	if (task)
		xfw_window_set_maximized (task->window, !task->maximized, NULL);
}

static void
cm_on_shade (GtkButton *button, ToplevelTask *task)
{
	if (task)
		xfw_window_set_shaded (task->window, !xfw_window_is_shaded (task->window), NULL);
}

static void
cm_on_move (GtkButton *button, ToplevelTask *task)
{
	if (task)
		xfw_window_start_move (task->window, NULL);
}

static void
cm_on_resize (GtkButton *button, ToplevelTask *task)
{
	if (task)
		xfw_window_start_resize (task->window, NULL);
}

static void
cm_on_above (GtkButton *button, ToplevelTask *task)
{
	if (task)
		xfw_window_set_above_async (task->window, !xfw_window_is_above (task->window), NULL, NULL, NULL);
}

static void
cm_on_stick (GtkButton *button, gpointer data)
{
	ToplevelTask *task = g_object_get_data (G_OBJECT (button), toplevel_task_key);
	gboolean pin = GPOINTER_TO_INT (data);

	if (task)
		xfw_window_set_pinned_async (task->window, pin, NULL, NULL, NULL);
}

static void
cm_on_move_to_workspace (GtkButton *button, gpointer data)
{
	ToplevelTask *task = g_object_get_data (G_OBJECT (button), toplevel_task_key);
	XfwWorkspace *ws = g_object_get_data (G_OBJECT (button), "target_workspace");

	if (task && ws)
		xfw_window_move_to_workspace_async (task->window, ws, NULL, NULL, NULL);
}

static void
cm_on_close (GtkButton *button, ToplevelTask *task)
{
	if (task && task->window)
		xfw_window_close (task->window, 0, NULL);
}

static void
cm_on_close_all (GtkButton *button, ToplevelTask *task)
{
	GroupTask *group;
	GList *l;

	if (!task)
		return;

	group = task->group;
	if (!group)
	{
		if (task->window)
			xfw_window_close (task->window, 0, NULL);
		return;
	}

	for (l = group->members; l != NULL; l = l->next)
	{
		ToplevelTask *member = l->data;

		if (member && member->window)
			xfw_window_close (member->window, 0, NULL);
	}
}

typedef struct {
	ToplevelTask *task;
	TasklistManager *tasklist;
	GtkWidget *popover;
} CmSubmenuData;

static void
cm_submenu_popover_map (GtkWidget *popover, CmSubmenuData *sd)
{
	GtkWidget *box = gtk_popover_get_child (GTK_POPOVER (popover));
	GList *l;
	XfwWorkspaceManager *manager;
	XfwWindowCapabilities caps;
	XfwWorkspace *current;
	gboolean can_change_ws;

	cm_clear (box);

	caps = xfw_window_get_capabilities (sd->task->window);
	can_change_ws = (caps & XFW_WINDOW_CAPABILITIES_CAN_CHANGE_WORKSPACE) != 0;
	manager = sd->tasklist->screen ?
		xfw_screen_get_workspace_manager (sd->tasklist->screen) : NULL;
	current = context_menu_current_workspace (sd->tasklist->screen, sd->task->window);

	for (l = manager ? xfw_workspace_manager_list_workspaces (manager) : NULL;
	     l != NULL; l = l->next)
	{
		XfwWorkspace *ws = l->data;
		const char *name;
		GtkWidget *item;

		if (xfw_workspace_get_state (ws) & XFW_WORKSPACE_STATE_HIDDEN)
			continue;

		name = xfw_workspace_get_name (ws);
		if (!name)
			name = xfw_workspace_get_id (ws);
		item = gtk_button_new_with_label (name ? name : "");
		gtk_widget_set_sensitive (item, can_change_ws && ws != current);
		g_object_set_data (G_OBJECT (item), toplevel_task_key, sd->task);
		g_object_set_data (G_OBJECT (item), "target_workspace", ws);
		g_signal_connect (item, "clicked",
				  G_CALLBACK (cm_on_move_to_workspace), NULL);
		gtk_box_append (GTK_BOX (box), item);
	}
}

static void
cm_submenu_button_clicked (GtkButton *button, CmSubmenuData *sd)
{
	gtk_popover_popup (GTK_POPOVER (sd->popover));
}

/* Wording follows Marco's window menu, so the same msgids apply */
static ContextMenu *
context_menu_new ()
{
	ContextMenu *menu = g_new0 (ContextMenu, 1);
	GtkWidget *box;

	menu->popover = gtk_popover_new ();
	gtk_popover_set_has_arrow (GTK_POPOVER (menu->popover), FALSE);
	box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);
	gtk_popover_set_child (GTK_POPOVER (menu->popover), box);
	menu->list = box;

	/* persistent submenu popover; its contents are rebuilt on "map" */
	menu->submenu_popover = gtk_popover_new ();
	gtk_popover_set_has_arrow (GTK_POPOVER (menu->submenu_popover), FALSE);
	box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);
	gtk_popover_set_child (GTK_POPOVER (menu->submenu_popover), box);

	menu->submenu_data = g_new0 (CmSubmenuData, 1);

	return menu;
}

static void
context_menu_update (ContextMenu *menu, TasklistManager *tasklist,
                     ToplevelTask *task, GtkWidget *anchor)
{
	XfwWindow *window = task->window;
	XfwWindowCapabilities caps = xfw_window_get_capabilities (window);
	XfwWorkspace *current = context_menu_current_workspace (tasklist->screen, window);
	gboolean pinned = xfw_window_is_pinned (window);
	gboolean shaded = xfw_window_is_shaded (window);
	gboolean above = xfw_window_is_above (window);
	gboolean can_change_ws = (caps & XFW_WINDOW_CAPABILITIES_CAN_CHANGE_WORKSPACE) != 0;
	GtkWidget *minimize_label, *maximize_label, *shade_label;
	CmSubmenuData *sd = menu->submenu_data;

	cm_clear (menu->list);

	minimize_label = cm_add_button (menu,
		task->minimized ? _("Unminimize") : _("Mi_nimize"),
		G_CALLBACK (cm_on_minimize), task, task);
	gtk_widget_set_sensitive (minimize_label,
		(caps & (task->minimized ?
			XFW_WINDOW_CAPABILITIES_CAN_UNMINIMIZE :
			XFW_WINDOW_CAPABILITIES_CAN_MINIMIZE)) != 0);

	maximize_label = cm_add_button (menu,
		task->maximized ? _("Unma_ximize") : _("Ma_ximize"),
		G_CALLBACK (cm_on_maximize), task, task);
	gtk_widget_set_sensitive (maximize_label,
		(caps & (task->maximized ?
			XFW_WINDOW_CAPABILITIES_CAN_UNMAXIMIZE :
			XFW_WINDOW_CAPABILITIES_CAN_MAXIMIZE)) != 0);

	shade_label = cm_add_button (menu,
		shaded ? _("_Unroll") : _("Roll _Up"),
		G_CALLBACK (cm_on_shade), task, task);
	gtk_widget_set_sensitive (shade_label,
		(caps & (shaded ?
			XFW_WINDOW_CAPABILITIES_CAN_UNSHADE :
			XFW_WINDOW_CAPABILITIES_CAN_SHADE)) != 0);

	{
		GtkWidget *item = cm_add_button (menu, _("_Move"),
						G_CALLBACK (cm_on_move), task, task);
		gtk_widget_set_sensitive (item,
			(caps & XFW_WINDOW_CAPABILITIES_CAN_MOVE) != 0);
	}
	{
		GtkWidget *item = cm_add_button (menu, _("_Resize"),
						G_CALLBACK (cm_on_resize), task, task);
		gtk_widget_set_sensitive (item,
			(caps & XFW_WINDOW_CAPABILITIES_CAN_RESIZE) != 0);
	}

	cm_add_separator (menu);

	{
		GtkWidget *item = cm_add_check (menu, _("Always on _Top"), above,
						G_CALLBACK (cm_on_above), task, task);
		gtk_widget_set_sensitive (item, (caps & (above ?
			XFW_WINDOW_CAPABILITIES_CAN_UNPLACE_ABOVE :
			XFW_WINDOW_CAPABILITIES_CAN_PLACE_ABOVE)) != 0);
	}

	/* stick / unstick as two check items, only one active */
	{
		GtkWidget *stick = cm_add_check (menu, _("_Always on Visible Workspace"),
						 pinned, G_CALLBACK (cm_on_stick),
						 GINT_TO_POINTER (TRUE), task);
		GtkWidget *unstick = cm_add_check (menu, _("_Only on This Workspace"),
						   !pinned, G_CALLBACK (cm_on_stick),
						   GINT_TO_POINTER (FALSE), task);
		gtk_widget_set_sensitive (stick, can_change_ws);
		gtk_widget_set_sensitive (unstick, can_change_ws);
	}

	/* "Move to Another Workspace" opens the persistent submenu popover */
	{
		GtkWidget *item;

		sd->task = task;
		sd->tasklist = tasklist;
		sd->popover = menu->submenu_popover;

		item = gtk_button_new_with_label (_("Move to Another _Workspace"));
		gtk_widget_set_hexpand (item, TRUE);
		g_signal_connect (item, "clicked",
				  G_CALLBACK (cm_submenu_button_clicked), sd);
		gtk_box_append (GTK_BOX (menu->list), item);
		g_object_set_data (G_OBJECT (item), toplevel_task_key, task);

		/* the submenu popover must be parented to a widget in the same
		 * window; parent it to the anchor button once per open */
		if (gtk_widget_get_parent (GTK_WIDGET (menu->submenu_popover)) != anchor)
		{
			if (gtk_widget_get_parent (GTK_WIDGET (menu->submenu_popover)))
				gtk_widget_unparent (GTK_WIDGET (menu->submenu_popover));
			gtk_widget_set_parent (GTK_WIDGET (menu->submenu_popover), anchor);
		}
		g_signal_handlers_disconnect_by_func (menu->submenu_popover,
						      cm_submenu_popover_map, NULL);
		g_signal_connect (menu->submenu_popover, "map",
				  G_CALLBACK (cm_submenu_popover_map), sd);
	}

	/* direct neighbor moves */
	{
		struct { const gchar *label; XfwDirection dir; } dirs[] = {
			{ _("Move to Workspace _Left"), XFW_DIRECTION_LEFT },
			{ _("Move to Workspace R_ight"), XFW_DIRECTION_RIGHT },
			{ _("Move to Workspace _Up"), XFW_DIRECTION_UP },
			{ _("Move to Workspace _Down"), XFW_DIRECTION_DOWN },
		};
		guint i;

		for (i = 0; i < G_N_ELEMENTS (dirs); i++)
		{
			XfwWorkspace *target = current ?
				xfw_workspace_get_neighbor (current, dirs[i].dir) : NULL;
			GtkWidget *item = cm_add_button (menu, dirs[i].label,
							G_CALLBACK (cm_on_move_to_workspace), NULL, task);
			gtk_widget_set_sensitive (item, can_change_ws && target != NULL);
			g_object_set_data (G_OBJECT (item), toplevel_task_key, task);
			g_object_set_data (G_OBJECT (item), "target_workspace", target);
		}
	}

	cm_add_separator (menu);

	cm_add_button (menu, _("_Close"), G_CALLBACK (cm_on_close), task, task);
	{
		GtkWidget *item = cm_add_button (menu, _("Close All Windows"),
						G_CALLBACK (cm_on_close_all), task, task);
		gtk_widget_set_visible (item,
			tasklist->grouping != WAYLAND_TASKLIST_NEVER_GROUP);
	}

	/* position the popover relative to the anchor button */
	if (gtk_widget_get_parent (GTK_WIDGET (menu->popover)) != tasklist->outer_box)
	{
		if (gtk_widget_get_parent (GTK_WIDGET (menu->popover)))
			gtk_widget_unparent (GTK_WIDGET (menu->popover));
		gtk_widget_set_parent (GTK_WIDGET (menu->popover), tasklist->outer_box);
	}
	{
		graphene_rect_t bounds;
		GdkRectangle rect;

		if (gtk_widget_compute_bounds (anchor, tasklist->outer_box, &bounds))
		{
			rect.x = (int) bounds.origin.x;
			rect.y = (int) bounds.origin.y;
			rect.width = (int) bounds.size.width;
			rect.height = (int) bounds.size.height;
			gtk_popover_set_pointing_to (GTK_POPOVER (menu->popover), &rect);
		}
	}
	gtk_popover_popup (GTK_POPOVER (menu->popover));
}


static gboolean
tasklist_has_window (TasklistManager *tasklist, XfwWindow *window)
{
	GList *l;

	for (l = tasklist->tasks; l != NULL; l = l->next)
	{
		ToplevelTask *task = l->data;
		if (task->window == window)
			return TRUE;
	}
	return FALSE;
}

static void
tasklist_add_window (TasklistManager *tasklist, XfwWindow *window)
{
	ToplevelTask *task;

	if (!window || tasklist_has_window (tasklist, window) || xfw_window_is_skip_tasklist (window))
		return;

	task = toplevel_task_new (tasklist, window);
	if (task != NULL)
		box_pack_start (GTK_BOX (tasklist->list), task->button, TRUE, TRUE, 0);
}

static void
tasklist_remove_window (TasklistManager *tasklist, XfwWindow *window)
{
	GList *l;

	for (l = tasklist->tasks; l != NULL; l = l->next)
	{
		ToplevelTask *task = l->data;
		if (task->window == window)
		{
			GtkOrientation orient;
			GtkWidget *outer_box, *parent_box;
			int button_space;

			buttons = buttons -1;

			/* remove the window from its group (if any) before destroying the button */
			if (task->group)
				group_task_remove_window (task->group, task);

			outer_box = tasklist->outer_box;
			/* removes the task from tasklist->tasks and destroys the button */
			tasklist->tasks = g_list_remove (tasklist->tasks, task);
			widget_destroy (task->button);

			if (buttons == 0)
				return;

		/* We don't need to modify button size on a vertical panel*/
			orient = gtk_orientable_get_orientation (GTK_ORIENTABLE (outer_box));
			if (orient == GTK_ORIENTATION_VERTICAL)
				return;

			/*Get the box the tasklist outer box sits in
			 *and leave a little space so the buttons don't push other applets off the panel
			 */
			parent_box = gtk_widget_get_ancestor ((outer_box), GTK_TYPE_BOX);
			tasklist_width = MAX(gtk_widget_get_width (parent_box), tasklist_width) ;
			button_space = (tasklist_width / buttons) * 0.75;
			button_space = MIN(button_space, full_button_width);
			adjust_buttons (GTK_WIDGET (tasklist->list), button_space, buttons, NULL);

			return;
		}
	}
}

static void
window_skip_tasklist_changed (XfwWindow *window, XfwWindowState changed_mask, XfwWindowState new_state, TasklistManager *tasklist)
{
	if (!(changed_mask & XFW_WINDOW_STATE_SKIP_TASKLIST))
		return;

	if (new_state & XFW_WINDOW_STATE_SKIP_TASKLIST)
		tasklist_remove_window (tasklist, window);
	else
		tasklist_add_window (tasklist, window);
}

static void
tasklist_watch_window (TasklistManager *tasklist, XfwWindow *window)
{
	if (g_signal_handler_find (window, G_SIGNAL_MATCH_FUNC | G_SIGNAL_MATCH_DATA, 0, 0, NULL,
				   window_skip_tasklist_changed, tasklist) == 0)
		g_signal_connect (window, "state-changed", G_CALLBACK (window_skip_tasklist_changed), tasklist);
}

static void
screen_window_opened (XfwScreen *screen, XfwWindow *window, TasklistManager *tasklist)
{
	if (!window)
		return;

	tasklist_watch_window (tasklist, window);
	tasklist_add_window (tasklist, window);
}

static void
screen_window_closed (XfwScreen *screen, XfwWindow *window, TasklistManager *tasklist)
{
	g_signal_handlers_disconnect_by_func (window, window_skip_tasklist_changed, tasklist);
	tasklist_remove_window (tasklist, window);
}

static void
screen_active_window_changed (XfwScreen *screen, XfwWindow *previous_window, gpointer user_data)
{
	TasklistManager *tasklist = user_data;
	GList *l;

	for (l = tasklist->tasks; l != NULL; l = l->next)
		update_task_state (l->data);
}

static void
tasklist_manager_disconnected_from_widget (TasklistManager *tasklist)
{
	if (tasklist->auto_grouping_idle != 0)
	{
		g_source_remove (tasklist->auto_grouping_idle);
		tasklist->auto_grouping_idle = 0;
	}

	if (tasklist->list)
	{
		GList *children = container_get_children (GTK_WIDGET (tasklist->list));
		for (GList *iter = children; iter != NULL; iter = g_list_next (iter))
			widget_destroy (GTK_WIDGET (iter->data));
		g_list_free (children);
		tasklist->list = NULL;
	}

	/* free any remaining tasks not removed by window-closed;
	 * toplevel_task_disconnected_from_widget (GDestroyNotify) handles freeing
	 * as buttons finalize, so just disconnect signal handlers here for safety.
	 * A button may still be referenced elsewhere and finalize later; NULL
	 * out window/tasklist so that deferred notify doesn't double-unref the
	 * window or dereference the freed tasklist. */
	{
		GList *t;
		for (t = tasklist->tasks; t != NULL; t = t->next)
		{
			ToplevelTask *task = t->data;
			if (task->window)
			{
				g_signal_handlers_disconnect_by_data (task->window, task);
				g_object_unref (task->window);
				task->window = NULL;
			}
			task->tasklist = NULL;
		}
	}

	if (tasklist->apps)
	{
		GHashTableIter iter;
		gpointer key, value;

		g_hash_table_iter_init (&iter, tasklist->apps);
		while (g_hash_table_iter_next (&iter, &key, &value))
		{
			GroupTask *g = value;
			if (g && g->app)
				g_signal_handlers_disconnect_by_data (g->app, g);
		}

		g_hash_table_destroy (tasklist->apps);
		tasklist->apps = NULL;
	}

	if (tasklist->window_to_group)
	{
		g_hash_table_destroy (tasklist->window_to_group);
		tasklist->window_to_group = NULL;
	}

	if (tasklist->outer_box)
		tasklist->outer_box = NULL;

	if (tasklist->screen)
	{
		GList *w;

		for (w = xfw_screen_get_windows (tasklist->screen); w != NULL; w = w->next)
			g_signal_handlers_disconnect_by_data (w->data, tasklist);
		g_signal_handlers_disconnect_by_data (tasklist->screen, tasklist);
		g_object_unref (tasklist->screen);
		tasklist->screen = NULL;
	}

	if (tasklist->context_menu)
	{
		widget_destroy (tasklist->context_menu->menu);
		g_free (tasklist->context_menu);
		tasklist->context_menu = NULL;
	}

	/* Remaining nodes may point at tasks freed later by their button's
	 * destroy notify; only the list links need releasing here. */
	g_list_free (tasklist->tasks);
	tasklist->tasks = NULL;

	g_free (tasklist);
}

static TasklistManager *
tasklist_manager_new (void)
{
	TasklistManager *tasklist;
	GList *windows, *l;
	XfwScreen *screen = xfw_screen_get_default ();

	if (screen == NULL)
		return NULL;

	tasklist = g_new0 (TasklistManager, 1);
	tasklist->screen = screen;
	tasklist->list = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 0);
	gtk_box_set_homogeneous (GTK_BOX (tasklist->list), TRUE);
	tasklist->outer_box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 0);
	box_pack_start (GTK_BOX (tasklist->outer_box), tasklist->list, FALSE, FALSE, 0);
	widget_show (tasklist->list);
	g_object_set_data_full (G_OBJECT (tasklist->outer_box),
				tasklist_manager_key,
				tasklist,
				(GDestroyNotify)tasklist_manager_disconnected_from_widget);
	tasklist->context_menu = context_menu_new ();

	tasklist->apps = g_hash_table_new_full (g_direct_hash, g_direct_equal, NULL,
						(GDestroyNotify) group_task_free);
	tasklist->window_to_group = g_hash_table_new (g_direct_hash, g_direct_equal);

	/* mouse scroll to switch windows */
	{
		GtkEventController *scroll = gtk_event_controller_scroll_new (GTK_EVENT_CONTROLLER_SCROLL_VERTICAL);
		gtk_widget_add_controller (tasklist->list, scroll);
		g_signal_connect (scroll, "scroll",
				  G_CALLBACK (tasklist_scroll_cb), tasklist);
	}
	gtk_widget_add_tick_callback (tasklist->list, (GtkTickCallback) tasklist_list_tick, tasklist, NULL);

	/* add all existing windows on this screen */
	windows = xfw_screen_get_windows (screen);
	for (l = windows; l != NULL; l = l->next)
	{
		XfwWindow *window = l->data;
		tasklist_watch_window (tasklist, window);
		tasklist_add_window (tasklist, window);
	}

	/* monitor window changes */
	g_signal_connect (screen, "window-opened",
			  G_CALLBACK (screen_window_opened), tasklist);
	g_signal_connect (screen, "window-closed",
			  G_CALLBACK (screen_window_closed), tasklist);
	g_signal_connect (screen, "active-window-changed",
			  G_CALLBACK (screen_active_window_changed), tasklist);

	return tasklist;
}

static void
toplevel_task_disconnected_from_widget (ToplevelTask *task)
{
	if (task->window)
	{
		if (task->state_changed_id)
			g_signal_handler_disconnect (task->window, task->state_changed_id);
		if (task->name_changed_id)
			g_signal_handler_disconnect (task->window, task->name_changed_id);
		if (task->icon_changed_id)
			g_signal_handler_disconnect (task->window, task->icon_changed_id);
		if (task->application_changed_id)
			g_signal_handler_disconnect (task->window, task->application_changed_id);
		g_object_unref (task->window);
	}

	if (task->tasklist)
		task->tasklist->tasks = g_list_remove (task->tasklist->tasks, task);

	task->button = NULL;
	task->icon = NULL;
	task->label = NULL;
	task->window = NULL;

	g_free (task);
}

static gboolean
tasklist_horizontal (TasklistManager *tasklist)
{
	return gtk_orientable_get_orientation (GTK_ORIENTABLE (tasklist->list)) == GTK_ORIENTATION_HORIZONTAL;
}


static gboolean tasklist_drop_motion (GtkDropTarget *target, gdouble x,
				       gdouble y, TasklistManager *tasklist);
static gboolean tasklist_drop (GtkDropTarget *target, gdouble x, gdouble y,
			       GdkDrop *drop, TasklistManager *tasklist);

/* GTK4 drag & drop: GtkDragSource provides the wid as bytes,
 * GtkDropTarget on each button performs the live reorder. The
 * identity of the dragged button is tracked in tasklist->drag_source. */

static void
tasklist_drag_begin (GtkDragSource *source, gpointer start,
		     ToplevelTask *task)
{
	TasklistManager *tasklist = task->tasklist;
	GdkPixbuf *icon;
	GdkTexture *texture;

	tasklist->drag_source = task;

	if (task->window)
	{
		icon = xfw_window_get_icon (task->window, icon_size,
					    gtk_widget_get_scale_factor (GTK_WIDGET (source)));
		if (icon != NULL)
		{
			texture = panel_gdk_texture_new_for_pixbuf (icon);
			gtk_drag_source_set_icon (source, GDK_PAINTABLE (texture), 0, 0);
			g_object_unref (texture);
		}
	}
}

static void
tasklist_drag_end (GtkDragSource *source, GdkDrop *drop, ToplevelTask *task)
{
	if (task->tasklist)
		task->tasklist->drag_source = NULL;
}

static void
tasklist_drag_setup (GtkWidget *button, ToplevelTask *task)
{
	GtkDragSource *source;
	GtkDropTarget *target;
	GdkContentProvider *provider;
	gulong wid;
	GBytes *bytes;

	wid = wayland_task_window_get_wid (task->window);
	bytes = g_bytes_new (&wid, sizeof (wid));
	provider = gdk_content_provider_new_for_bytes ("application/x-wnck-window-id", bytes);
	g_bytes_unref (bytes);

	source = gtk_drag_source_new ();
	gtk_drag_source_set_actions (source, GDK_ACTION_MOVE);
	gtk_drag_source_set_content (source, provider);
	g_object_unref (provider);
	gtk_widget_add_controller (button, GTK_EVENT_CONTROLLER (source));
	g_signal_connect (source, "drag-begin",
			  G_CALLBACK (tasklist_drag_begin), task);
	g_signal_connect (source, "drag-end",
			  G_CALLBACK (tasklist_drag_end), task);

	target = gtk_drop_target_new (G_TYPE_BYTES, GDK_ACTION_MOVE);
	gtk_widget_add_controller (button, GTK_EVENT_CONTROLLER (target));
	g_signal_connect (target, "motion",
			  G_CALLBACK (tasklist_drop_motion), task->tasklist);
	g_signal_connect (target, "drop",
			  G_CALLBACK (tasklist_drop), task->tasklist);
}

static gboolean
tasklist_drop_motion (GtkDropTarget *target, gdouble x, gdouble y,
		      TasklistManager *tasklist)
{
	GtkWidget *widget = gtk_event_controller_get_widget (GTK_EVENT_CONTROLLER (target));
	ToplevelTask *source = (ToplevelTask *) tasklist->drag_source;
	ToplevelTask *dest;
	GList *source_node, *target_node;
	gboolean second_half;
	int width, height;

	if (source == NULL)
		return GDK_ACTION_MOVE;

	dest = g_object_get_data (G_OBJECT (widget), toplevel_task_key);
	if (dest == NULL || dest == source || source->tasklist != tasklist)
		return GDK_ACTION_MOVE;

	width = gtk_widget_get_width (widget);
	height = gtk_widget_get_height (widget);
	second_half = tasklist_horizontal (tasklist)
		? x >= width / 2.0
		: y >= height / 2.0;

	source_node = g_list_find (tasklist->tasks, source);
	target_node = g_list_find (tasklist->tasks, dest);
	if (source_node == NULL || target_node == NULL)
		return GDK_ACTION_MOVE;
	if (second_half)
		target_node = g_list_next (target_node);

	if (source_node == target_node || g_list_next (source_node) == target_node)
		return GDK_ACTION_MOVE;

	tasklist->tasks = g_list_remove (tasklist->tasks, source);
	tasklist->tasks = g_list_insert_before (tasklist->tasks, target_node, source);
	{
		ToplevelTask *after = target_node ? target_node->data : NULL;
		GtkWidget *sibling = after ? after->button : NULL;
		gtk_box_reorder_child_after (GTK_BOX (tasklist->list), source->button, sibling);
	}
	gtk_widget_queue_resize (tasklist->list);

	return GDK_ACTION_MOVE;
}

static gboolean
tasklist_drop (GtkDropTarget *target, gdouble x, gdouble y,
	       GdkDrop *drop, TasklistManager *tasklist)
{
	/* the list has already been reordered live by drag-motion */
	return TRUE;
}

static gboolean
on_toplevel_button_press (GtkGestureClick *gesture, int n_press, double x, double y,
			   TasklistManager *tasklist)
{
	GtkWidget *button = gtk_event_controller_get_widget (GTK_EVENT_CONTROLLER (gesture));
	guint button_num = gtk_gesture_single_get_current_button (GTK_GESTURE_SINGLE (gesture));
	ToplevelTask *task = g_object_get_data (G_OBJECT (button), toplevel_task_key);

	if (button_num == GDK_BUTTON_MIDDLE && tasklist->middle_click_close)
	{
		if (task && task->window)
			xfw_window_close (task->window,
					  gtk_event_controller_get_current_event_time (
						  GTK_EVENT_CONTROLLER (gesture)), NULL);
		return TRUE;
	}

	if (button_num == GDK_BUTTON_SECONDARY)
	{
		ContextMenu *menu = tasklist->context_menu;

		if (!task)
			return TRUE;

		context_menu_update (menu, tasklist, task, button);
		return TRUE;
	}

	return FALSE;
}

static gboolean
toplevel_task_send_rectangle_tick (GtkWidget *widget, GdkFrameClock *clock,
				    ToplevelTask *task)
{
	GtkWidget *toplevel_widget;
	graphene_rect_t bounds;
	GdkRectangle rect;
	GdkSurface *surface = NULL;

	if (!task->window || !gtk_widget_get_realized (widget))
		return G_SOURCE_CONTINUE;

	toplevel_widget = gtk_widget_get_ancestor (widget, GTK_TYPE_WINDOW);
	if (toplevel_widget != NULL)
		surface = gtk_native_get_surface (GTK_NATIVE (toplevel_widget));
	if (surface == NULL)
		return G_SOURCE_CONTINUE;

	if (!gtk_widget_compute_bounds (widget, toplevel_widget, &bounds))
		return G_SOURCE_CONTINUE;

	if (task->last_bounds_valid &&
	    bounds.origin.x == task->last_bounds.origin.x &&
	    bounds.origin.y == task->last_bounds.origin.y &&
	    bounds.size.width == task->last_bounds.size.width &&
	    bounds.size.height == task->last_bounds.size.height)
		return G_SOURCE_CONTINUE;

	task->last_bounds = bounds;
	task->last_bounds_valid = TRUE;

	rect.x = (int) bounds.origin.x;
	rect.y = (int) bounds.origin.y;
	rect.width = (int) bounds.size.width;
	rect.height = (int) bounds.size.height;
	xfw_window_set_button_geometry (task->window, surface, &rect, NULL);

	return G_SOURCE_CONTINUE;
}


static void
toplevel_task_handle_clicked (GtkButton *button, ToplevelTask *task)
{
	if (task->window)
	{
		if (task->active)
		{
			xfw_window_set_minimized (task->window, TRUE, NULL);
		}
		else
		{
			xfw_window_activate (task->window, NULL, 0, NULL);
		}
	}
}


static gboolean
tasklist_scroll_do (TasklistManager *tasklist, GdkScrollDirection direction,
                    guint32 time)
{
	ToplevelTask *child;
	GList *li, *lnew = NULL;
	gboolean wrap_windows = TRUE;

	if (!tasklist->scroll_enabled)
		return TRUE;

	/* get the current active window button */
	for (li = tasklist->tasks; li != NULL; li = li->next)
	{
		child = li->data;
		if (child->window && !child->group && xfw_window_is_active (child->window))
			break;
	}

	if (li == NULL)
		return TRUE;

	switch (direction)
	{
		case GDK_SCROLL_UP:
			/* find the previous button on the tasklist */
			for (lnew = g_list_previous (li);; lnew = lnew->prev)
			{
				if (lnew == NULL)
				{
					if (wrap_windows)
					{
						lnew = g_list_last (li);
						wrap_windows = FALSE;
						if (lnew == NULL)
							break;
					}
					else
						break;
				}

				child = lnew->data;
				if (child->window != NULL && !child->group)
					break;
			}
			break;

		case GDK_SCROLL_DOWN:
			/* find the next button on the tasklist */
			for (lnew = g_list_next (li);; lnew = lnew->next)
			{
				if (lnew == NULL)
				{
					if (wrap_windows)
					{
						lnew = g_list_first (li);
						wrap_windows = FALSE;
						if (lnew == NULL)
							break;
					}
					else
						break;
				}

				child = lnew->data;
				if (child->window != NULL && !child->group)
					break;
			}
			break;

		case GDK_SCROLL_LEFT:
		case GDK_SCROLL_RIGHT:
		default:
			return TRUE;
	}

	if (lnew != NULL)
	{
		child = lnew->data;
		xfw_window_activate (child->window, NULL, time, NULL);
	}

	return TRUE;
}


static gboolean
tasklist_scroll_cb (GtkEventControllerScroll *controller,
                    gdouble                    dx,
                    gdouble                    dy,
                    TasklistManager           *tasklist)
{
	GdkScrollDirection direction;

	if (dy < 0)
		direction = GDK_SCROLL_UP;
	else if (dy > 0)
		direction = GDK_SCROLL_DOWN;
	else
		return TRUE;

	return tasklist_scroll_do (tasklist, direction,
	                           gtk_event_controller_get_current_event_time (
					     GTK_EVENT_CONTROLLER (controller)));
}


static ToplevelTask *
toplevel_task_new (TasklistManager *tasklist, XfwWindow *window)
{
	ToplevelTask *task = g_new0 (ToplevelTask, 1);
	GtkOrientation orient;
	GtkWidget *whole_panel_box, *parent_box;
	int button_space, panel_width;

	if (window == NULL)
	{
		g_free (task);
		return NULL;
	}

	buttons = buttons + 1;
	orient = gtk_orientable_get_orientation (GTK_ORIENTABLE (tasklist->outer_box));
	task->window = g_object_ref (window);
	task->tasklist = tasklist;
	task->button = gtk_button_new ();
	g_signal_connect (task->button, "clicked", G_CALLBACK (toplevel_task_handle_clicked), task);
	gtk_widget_add_tick_callback (task->button, (GtkTickCallback) toplevel_task_send_rectangle_tick, task, NULL);

	task->icon = gtk_image_new ();
	gtk_image_set_from_icon_name (GTK_IMAGE (task->icon), "unknown");
	gtk_image_set_pixel_size (GTK_IMAGE (task->icon), icon_size);

	task->label = gtk_label_new ("");
	gtk_label_set_max_width_chars (GTK_LABEL (task->label), TASKLIST_TEXT_MAX_WIDTH);
	gtk_label_set_ellipsize (GTK_LABEL (task->label), PANGO_ELLIPSIZE_END);
	gtk_label_set_xalign (GTK_LABEL (task->label), 0.0);

	GtkWidget *box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 0);
	box_pack_start (GTK_BOX (box), task->icon, FALSE, FALSE, 6);
	box_pack_start (GTK_BOX (box), task->label, TRUE, TRUE, 2);

	button_set_child (GTK_BUTTON (task->button), box);
	gtk_widget_set_name (task->button , "tasklist-button");
	widget_show_all (task->button);

	g_object_set_data_full (G_OBJECT (task->button),
				toplevel_task_key,
				task,
				(GDestroyNotify)toplevel_task_disconnected_from_widget);

	{
		GtkGesture *gesture = gtk_gesture_click_new ();
		GtkEventController *scroll = gtk_event_controller_scroll_new (GTK_EVENT_CONTROLLER_SCROLL_VERTICAL);
		gtk_widget_add_controller (task->button, GTK_EVENT_CONTROLLER (gesture));
		gtk_widget_add_controller (task->button, scroll);
		g_signal_connect (gesture, "pressed",
				  G_CALLBACK (on_toplevel_button_press), tasklist);
		g_signal_connect (scroll, "scroll",
				  G_CALLBACK (tasklist_scroll_cb), tasklist);
	}
	tasklist_drag_setup (task->button, task);

	/* monitor window changes */
	task->state_changed_id = g_signal_connect (window, "state-changed",
						   G_CALLBACK (window_state_changed), task);
	task->name_changed_id = g_signal_connect (window, "name-changed",
						  G_CALLBACK (window_name_changed), task);
	task->icon_changed_id = g_signal_connect (window, "icon-changed",
						  G_CALLBACK (window_icon_changed), task);
	task->application_changed_id = g_signal_connect (window, "notify::application",
							 G_CALLBACK (window_application_changed), task);

	/* set initial contents */
	gtk_label_set_label (GTK_LABEL (task->label), xfw_window_get_name (window));
	update_task_icon (task);
	update_task_state (task);

	tasklist->tasks = g_list_append (tasklist->tasks, task);

	/* assign to an application group if grouping is enabled */
	tasklist_assign_to_group (tasklist, task);

	/* Buttons on a vertical panel are not affected by how many are needed
	 * GTK handles compressing contents as needed as the window width tells
	 * GTK how much space to allocate the label and icon. Buttons will use
	 * the full width of a vertical panel without any special attention
	 * so break out here instead of breaking the vertical panel case
	 */

	if (orient == GTK_ORIENTATION_VERTICAL)
		return task;

	/* On horizontal panels, GTK does not by default limit the width of the tasklist
	 * as it does not run out of space in the window until the entire panel is used,
	 * leaving buttons at full width until then and overflowing all other applets
	 *
	 * Thus we must get the tasklist's allocated width when extra space remains,
	 * which will be most of the distance between the handle and the next applet
	 * From there, we can expand buttons and/or hide elements as needed
	 * For some reason this function always gets called twice, so use half the value of buttons
	 * but do not attempt to adjust the global value as it would get adjusted twice
	 * Since we are adding a button here the true value cannot be zero
	 */
	whole_panel_box = GTK_WIDGET (gtk_widget_get_root (GTK_WIDGET (tasklist->outer_box)));
	parent_box = gtk_widget_get_ancestor(GTK_WIDGET (tasklist->outer_box), GTK_TYPE_BOX);
	if (gtk_widget_get_width (parent_box) > 1)
	{
		tasklist_width = gtk_widget_get_width (parent_box);
	}
	else
	{
		tasklist_width = MAX(gtk_widget_get_width (parent_box), tasklist_width);
	}

	panel_width = gtk_widget_get_width (whole_panel_box);

	/*on startup we get an allocated with of zero, so start with 1/3 the panel width
	 *as a sane default
	 *This may overflow on very crowded panels where the tasklist is less than 1/3ed the
	 *panel witth but will self-correct on opening or closing a few windows
	 */

	if (tasklist_width <= 2)
		tasklist_width = panel_width / 3;

	/*Do not allow buttons to equal zero or the division below is a crasher*/
	buttons = MAX ((buttons), 1);

	/*always allow at least three buttons to fit without adjustment
	 *so short window lists don't overflow
	 */
	if (tasklist_width > 0)
	{
		full_button_width = MIN(max_button_width, tasklist_width / 3);
	}

	/*Leave a little space so the buttons don't push other applets off the panel*/
	button_space = (tasklist_width / buttons) * 0.75;
	button_space = MIN(button_space, full_button_width);

	/* iterate over all the buttons*/
	adjust_buttons (GTK_WIDGET (tasklist->list), button_space, buttons, task);

	/*Reset the tasklist width after button adjustments*/
	if (gtk_widget_get_width (parent_box) > 1)
	{
		tasklist_width = gtk_widget_get_width (parent_box);
	}
	else
	{
		tasklist_width = MAX(gtk_widget_get_width (parent_box), tasklist_width);
	}
	return task;
}

static gboolean
wayland_tasklist_init_if_needed (void)
{
	GdkDisplay *gdk_display;

	gdk_display = gdk_display_get_default ();
	g_return_val_if_fail (gdk_display, FALSE);
	g_return_val_if_fail (GDK_IS_WAYLAND_DISPLAY (gdk_display), FALSE);

	xfw_set_client_type (XFW_CLIENT_TYPE_PAGER);

	return TRUE;
}

GtkWidget*
wayland_tasklist_new ()
{
	if (!wayland_tasklist_init_if_needed ())
		return gtk_label_new ("Shell does not support WLR Foreign Toplevel Control");

	TasklistManager *tasklist = tasklist_manager_new ();

	if (!tasklist)
		return gtk_label_new ("Shell does not support WLR Foreign Toplevel Control");
	return tasklist->outer_box;
}

static TasklistManager *
tasklist_widget_get_tasklist (GtkWidget* tasklist_widget)
{
	return g_object_get_data (G_OBJECT (tasklist_widget), tasklist_manager_key);
}

void
wayland_tasklist_set_orientation (GtkWidget* tasklist_widget, GtkOrientation orient)
{
	TasklistManager *tasklist = tasklist_widget_get_tasklist (tasklist_widget);
	g_return_if_fail(tasklist);
	gtk_orientable_set_orientation (GTK_ORIENTABLE (tasklist->list), orient);
	gtk_orientable_set_orientation (GTK_ORIENTABLE (tasklist->outer_box), orient);
}

void
wayland_tasklist_set_middle_click_close (GtkWidget *tasklist_widget, gboolean enabled)
{
	TasklistManager *tasklist = tasklist_widget_get_tasklist (tasklist_widget);
	g_return_if_fail (tasklist);
	tasklist->middle_click_close = enabled;
}

void
wayland_tasklist_set_scroll_enabled (GtkWidget *tasklist_widget, gboolean enabled)
{
	TasklistManager *tasklist = tasklist_widget_get_tasklist (tasklist_widget);
	g_return_if_fail (tasklist);
	tasklist->scroll_enabled = enabled;
}

static void
tasklist_rebuild (TasklistManager *tasklist)
{
	GHashTableIter iter;
	gpointer key, value;
	GList *t, *l;
	GList *to_destroy = NULL;

	/* stop tracking window changes while rebuilding */
	if (tasklist->screen)
		g_signal_handlers_disconnect_by_data (tasklist->screen, tasklist);

	/* guard against re-entrant rebuilds: the show/hide of buttons during
	 * the rebuild triggers size-allocate, which would otherwise schedule
	 * another rebuild based on a half-updated grouping state */
	tasklist->rebuilding = TRUE;

	/* 1. Disconnect groups from their applications and collect every group
	 *    button so we can destroy them in one pass below. The individual
	 *    task buttons are kept alive to avoid freeing XfwWindow objects
	 *    that libxfce4windowing may not hold a strong reference to. */
	if (tasklist->apps)
	{
		g_hash_table_iter_init (&iter, tasklist->apps);
		while (g_hash_table_iter_next (&iter, &key, &value))
		{
			GroupTask *group = value;

			if (group == NULL)
				continue;

			if (group->app)
				g_signal_handlers_disconnect_by_data (group->app, group);

			if (group->button)
				to_destroy = g_list_prepend (to_destroy, group->button);

			group->members = NULL;
		}

		for (l = to_destroy; l != NULL; l = l->next)
		{
			GtkWidget *btn = GTK_WIDGET (l->data);
			if (gtk_widget_get_parent (btn))
				widget_destroy (btn);
		}
		g_list_free (to_destroy);

		g_hash_table_remove_all (tasklist->apps);
	}

	if (tasklist->window_to_group)
		g_hash_table_remove_all (tasklist->window_to_group);

	/* 2. Clear each task's grouping state. */
	for (t = tasklist->tasks; t != NULL; t = t->next)
	{
		ToplevelTask *task = t->data;

		if (task)
			task->group = NULL;
	}

	/* 3. Show every individual task button again and assign it according to
	 *    the current grouping mode. */
	for (t = tasklist->tasks; t != NULL; t = t->next)
	{
		ToplevelTask *task = t->data;

		if (task == NULL || task->button == NULL)
			continue;

		widget_show (task->button);

		if (gtk_widget_get_parent (task->button) == NULL)
			box_pack_start (GTK_BOX (tasklist->list), task->button, TRUE, TRUE, 0);

		tasklist_assign_to_group (tasklist, task);
	}

	/* 4. Re-enable screen event tracking */
	g_signal_connect (tasklist->screen, "window-opened",
			  G_CALLBACK (screen_window_opened), tasklist);
	g_signal_connect (tasklist->screen, "window-closed",
			  G_CALLBACK (screen_window_closed), tasklist);
	g_signal_connect (tasklist->screen, "active-window-changed",
			  G_CALLBACK (screen_active_window_changed), tasklist);

	tasklist->rebuilding = FALSE;

	if (gtk_orientable_get_orientation (GTK_ORIENTABLE (tasklist->outer_box)) != GTK_ORIENTATION_VERTICAL)
	{
		GList *children = container_get_children (GTK_WIDGET (tasklist->list));
		guint visible = g_list_length (children);
		g_list_free (children);

		if (visible > 0)
		{
			GtkWidget *parent_box;
			int button_space;

			parent_box = gtk_widget_get_ancestor (tasklist->outer_box, GTK_TYPE_BOX);
			tasklist_width = MAX (gtk_widget_get_width (parent_box),
					      tasklist_width);
			button_space = (tasklist_width / visible) * 0.75;
			button_space = MIN (button_space, full_button_width);
			adjust_buttons (GTK_WIDGET (tasklist->list), button_space, visible, NULL);
		}
	}

	gtk_widget_queue_resize (tasklist->list);
}

void
wayland_tasklist_set_grouping (GtkWidget *tasklist_widget, WaylandTasklistGroupingType grouping)
{
	TasklistManager *tasklist = tasklist_widget_get_tasklist (tasklist_widget);
	g_return_if_fail (tasklist);

	if (tasklist->grouping == grouping)
		return;

	tasklist->grouping = grouping;

	/* when switching away from auto-grouping, stop the space-based
	 * regrouping so it doesn't fight with the new mode */
	if (grouping != WAYLAND_TASKLIST_AUTO_GROUP)
	{
		if (tasklist->auto_grouping_idle != 0)
		{
			g_source_remove (tasklist->auto_grouping_idle);
			tasklist->auto_grouping_idle = 0;
		}
		tasklist->auto_grouping = FALSE;
		tasklist->auto_grouping_applied = FALSE;
	}

	tasklist_rebuild (tasklist);
}
