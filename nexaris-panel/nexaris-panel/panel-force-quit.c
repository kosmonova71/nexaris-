/*
 * panel-force-quit.c: Force Quit dialog.
 *
 * GTK4 port: the X11 implementation relied on XInput2 raw events and
 * GdkWindow grabs, which no longer exist.  On Wayland the window list
 * and PIDs come from the Wayfire JSON IPC socket
 * (window-rules/list-views reports a "pid" field per toplevel view).
 * On other compositors the dialog reports that force quit is
 * unavailable.
 *
 * Unresponsive-window detection: Wayfire exposes no per-window
 * responsiveness signal (ping/pong based hang detection is a
 * Mutter/GNOME-Shell feature).  The dialog therefore lists every
 * toplevel but marks windows whose process is in an uninterruptible
 * (D) or dead/zombie (Z) state as "Not responding" and preselects the
 * first such window, so the common case is one click away while a
 * healthy app is never hidden.  This is a best-effort heuristic, not
 * a guarantee.
 *
 * Copyright (C) 2003 Sun Microsystems, Inc.
 * Copyright (C) 2026 Nexaris Developer Andrew Power
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License as
 * published by the Free Software Foundation; either version 2 of the
 * License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA
 * 02110-1301, USA.
 *
 * Authors:
 *	Mark McLoughlin <mark@skynet.ie>
 */

#include <config.h>

#include <glib/gi18n.h>

#include <gdk/gdk.h>
#include <gtk/gtk.h>

#ifdef HAVE_WAYLAND
#include <gdk/wayland/gdkwayland.h>
#else
#include <gdk/gdk.h>
#endif

#ifdef HAVE_JSON_GLIB
#include <json-glib/json-glib.h>
#endif

#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include "panel-force-quit.h"
#include "panel-globals.h"
#include "panel-widget.h"

#include <libpanel-util/panel-error.h>

/* ------------------------------------------------------------------ */
/* Wayfire JSON IPC client (subset of the protocol used by wncklet's   */
/* xfw-lite shim: 4-byte little-endian length + JSON payload).         */
/* ------------------------------------------------------------------ */

#define FORCE_QUIT_IPC_TIMEOUT_MS 3000

typedef struct {
	int     fd;
	char   *path;
} ForceQuitIpc;

static char *
force_quit_wayfire_socket_path (void)
{
	const char *path;
	const char *runtime;
	const char *display;
	GString   *candidate;

	path = getenv ("WAYFIRE_SOCKET");
	if (path && *path && g_file_test (path, G_FILE_TEST_EXISTS))
		return g_strdup (path);

	runtime = getenv ("XDG_RUNTIME_DIR");
	display = getenv ("WAYLAND_DISPLAY");
	if (runtime && display)
	{
		/* nexaris-compositor- first: that is the compositor shipped
		 * here; wayfire- covers upstream builds. */
		static const char *const prefixes[] = {
			"nexaris-compositor", "wayfire"
		};
		size_t i;

		for (i = 0; i < G_N_ELEMENTS (prefixes); i++)
		{
			candidate = g_string_new (NULL);
			g_string_printf (candidate, "%s/%s-%s-.socket",
					 runtime, prefixes[i], display);
			if (g_file_test (candidate->str, G_FILE_TEST_EXISTS))
				return g_string_free (candidate, FALSE);
			g_string_free (candidate, TRUE);
		}
	}

	/* last resort: first compositor IPC socket in the runtime dir */
	if (runtime)
	{
		g_autoptr (GDir) dir = g_dir_open (runtime, 0, NULL);
		const char *name;

		if (dir)
		{
			while ((name = g_dir_read_name (dir)) != NULL)
			{
				if ((g_str_has_prefix (name, "nexaris-compositor-") ||
				     g_str_has_prefix (name, "wayfire-")) &&
				    g_str_has_suffix (name, ".socket"))
				{
					g_autofree char *full =
						g_build_filename (runtime, name, NULL);
					return g_steal_pointer (&full);
				}
			}
		}
	}
	return NULL;
}

static gboolean
force_quit_ipc_open (ForceQuitIpc *ipc, const char *path)
{
	struct sockaddr_un addr;
	int fd;

	memset (&addr, 0, sizeof (addr));
	addr.sun_family = AF_UNIX;
	if (g_strlcpy (addr.sun_path, path, sizeof (addr.sun_path)) >=
	    sizeof (addr.sun_path))
		return FALSE;

	fd = socket (AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
	if (fd < 0)
		return FALSE;
	if (connect (fd, (struct sockaddr *) &addr, sizeof (addr)) < 0)
	{
		close (fd);
		return FALSE;
	}

	ipc->fd = fd;
	return TRUE;
}

static gboolean
force_quit_ipc_send_all (int fd, const void *buf, gsize len)
{
	const guint8 *p = buf;

	while (len > 0)
	{
		ssize_t w = send (fd, p, len, MSG_NOSIGNAL);

		if (w < 0)
		{
			if (errno == EINTR)
				continue;
			return FALSE;
		}
		if (w == 0)
			return FALSE;
		p += w;
		len -= (gsize) w;
	}
	return TRUE;
}

static gboolean
force_quit_ipc_read_all (int fd, void *buf, gsize len)
{
	guint8 *p = buf;
	gsize   have = 0;

	while (have < len)
	{
		struct pollfd pfd = { fd, POLLIN, 0 };
		ssize_t      r;

		if (poll (&pfd, 1, FORCE_QUIT_IPC_TIMEOUT_MS) <= 0)
			return FALSE;
		r = recv (fd, p + have, len - have, 0);
		if (r <= 0)
			return FALSE;
		have += (gsize) r;
	}
	return TRUE;
}

/* Perform a synchronous window-rules/list-views query and return the
 * parsed JSON array node (caller unrefs), or NULL on failure. */
static JsonNode *
force_quit_list_views (void)
{
#ifdef HAVE_JSON_GLIB
	ForceQuitIpc ipc = { -1, NULL };
	g_autofree char *req = NULL;
	g_autofree char *payload = NULL;
	JsonParser    *parser;
	JsonNode      *root = NULL;
	guint8        *buf;
	guint32        len;

	ipc.path = force_quit_wayfire_socket_path ();
	if (ipc.path == NULL)
		return NULL;
	if (!force_quit_ipc_open (&ipc, ipc.path))
		goto out;

	/* built at runtime: GCC 16 miscompiles the long literal into
	 * movdqa constants at -O3 (extra byte inserted) */
	req = g_strdup_printf ("{\"method\":\"%s\",\"data\":{}}",
			       "window-rules/list-views");
	len = GUINT32_TO_LE ((guint32) strlen (req));
	if (!force_quit_ipc_send_all (ipc.fd, &len, 4) ||
	    !force_quit_ipc_send_all (ipc.fd, req, strlen (req)))
		goto out;

	buf = g_malloc (4);
	if (!force_quit_ipc_read_all (ipc.fd, buf, 4))
	{
		g_free (buf);
		goto out;
	}
	{
		guint32 n;
		memcpy (&n, buf, 4);
		n = GUINT32_FROM_LE (n);
		g_free (buf);
		if (n == 0 || n > (1u << 24))
			goto out;
		payload = g_malloc (n + 1);
		if (!force_quit_ipc_read_all (ipc.fd, payload, n))
			goto out;
		payload[n] = '\0';
	}

	parser = json_parser_new ();
	if (!json_parser_load_from_data (parser, payload, -1, NULL))
	{
		g_object_unref (parser);
		goto out;
	}
	root = json_parser_steal_root (parser);
	g_object_unref (parser);
	if (root && JSON_NODE_HOLDS_ARRAY (root))
		return g_steal_pointer (&root);
	json_node_unref (root);
	root = NULL;
out:
	if (ipc.fd >= 0)
		close (ipc.fd);
	g_free (ipc.path);
	return root;
#else
	return NULL;
#endif
}

/* ------------------------------------------------------------------ */
/* Dialog                                                              */
/* ------------------------------------------------------------------ */

/* Best-effort "is this process wedged?" probe.  Reads the state field
 * from /proc/<pid>/stat and reports the states that cannot service a
 * window: D (uninterruptible sleep, e.g. blocked on I/O) and Z
 * (zombie).  Wayfire has no responsiveness API, so a userspace
 * deadlock (state S) cannot be detected; this only catches the subset
 * that is provably not runnable.  Returns FALSE when the state cannot
 * be read, to stay conservative (no false positives). */
static gboolean
force_quit_pid_looks_stuck (GPid pid)
{
	g_autofree char *path = NULL;
	g_autofree char *contents = NULL;
	const char      *p;
	char             state;

	path = g_strdup_printf ("/proc/%d/stat", (int) pid);
	if (!g_file_get_contents (path, &contents, NULL, NULL))
		return FALSE;

	/* The comm field is parenthesised and may itself contain spaces
	 * or parentheses, so the state is the first field after the last
	 * ')'. */
	p = strrchr (contents, ')');
	if (p == NULL || p[1] != ' ')
		return FALSE;

	state = p[2];
	return state == 'D' || state == 'Z';
}

typedef struct {
	GPid     pid;
	gchar   *title;
	gchar   *subtitle;
	gboolean stuck;
} ForceQuitWindow;

static void
force_quit_window_free (gpointer data)
{
	ForceQuitWindow *win = data;

	g_free (win->title);
	g_free (win->subtitle);
	g_free (win);
}

static gboolean
force_quit_kill_escalated (gpointer data)
{
	GPid pid = GPOINTER_TO_INT (data);

	if (kill (pid, 0) == 0)
		kill (pid, SIGKILL);
	return G_SOURCE_REMOVE;
}

static void
force_quit_row_activated (GtkListBox    *box,
			  GtkListBoxRow *row,
			  gpointer       user_data)
{
	GtkWidget *dialog = user_data;

	G_GNUC_BEGIN_IGNORE_DEPRECATIONS
	gtk_dialog_response (GTK_DIALOG (dialog), GTK_RESPONSE_ACCEPT);
	G_GNUC_END_IGNORE_DEPRECATIONS
}

static void
force_quit_dialog_response (GtkDialog *dialog,
			    gint       response_id,
			    gpointer   user_data)
{
	GtkWidget *list;
	GtkListBoxRow *row;

	if (response_id != GTK_RESPONSE_ACCEPT)
	{
		gtk_window_destroy (GTK_WINDOW (dialog));
		return;
	}

	list = g_object_get_data (G_OBJECT (dialog), "window-list");
	row = gtk_list_box_get_selected_row (GTK_LIST_BOX (list));
	if (row != NULL)
	{
		ForceQuitWindow *win = g_object_get_data (G_OBJECT (row), "window");

		if (win != NULL)
		{
			if (kill (win->pid, SIGTERM) == 0)
				g_timeout_add (4000, force_quit_kill_escalated,
					      GINT_TO_POINTER (win->pid));
		}
	}
	gtk_window_destroy (GTK_WINDOW (dialog));
}

static GtkWidget *
force_quit_make_row (ForceQuitWindow *win)
{
	GtkWidget *row;
	GtkWidget *box;
	GtkWidget *title;
	GtkWidget *subtitle;

	row = gtk_list_box_row_new ();
	box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 2);
	gtk_widget_set_margin_top (box, 6);
	gtk_widget_set_margin_bottom (box, 6);
	gtk_widget_set_margin_start (box, 12);
	gtk_widget_set_margin_end (box, 12);

	title = gtk_label_new (win->title && *win->title ? win->title
							   : win->subtitle);
	gtk_label_set_xalign (GTK_LABEL (title), 0.0);
	gtk_label_set_ellipsize (GTK_LABEL (title), PANGO_ELLIPSIZE_END);
	gtk_widget_set_hexpand (title, TRUE);

	subtitle = gtk_label_new (win->subtitle);
	gtk_label_set_xalign (GTK_LABEL (subtitle), 0.0);
	gtk_widget_add_css_class (subtitle, "dim-label");
	gtk_widget_add_css_class (subtitle, "caption");

	gtk_box_append (GTK_BOX (box), title);
	gtk_box_append (GTK_BOX (box), subtitle);

	if (win->stuck)
	{
		GtkWidget *status = gtk_label_new (_("Not responding"));

		gtk_label_set_xalign (GTK_LABEL (status), 0.0);
		gtk_widget_add_css_class (status, "error");
		gtk_widget_add_css_class (status, "caption");
		gtk_box_append (GTK_BOX (box), status);
	}

	gtk_list_box_row_set_child (GTK_LIST_BOX_ROW (row), box);

	g_object_set_data_full (G_OBJECT (row), "window",
				win, force_quit_window_free);
	return row;
}

static void
panel_force_quit_wayland (GdkDisplay *display)
{
	JsonNode *views;
	JsonArray *array;
	gsize      i, n;
	GtkWidget *parent = NULL;
	GtkWidget *dialog;
	GtkWidget *content;
	GtkWidget *scrolled;
	GtkWidget *list;
	gboolean   any = FALSE;
	GtkWidget *first_stuck_row = NULL;

#ifdef HAVE_JSON_GLIB
	views = force_quit_list_views ();
#else
	views = NULL;
#endif

	if (views != NULL)
	{
		array = json_node_get_array (views);
		n = json_array_get_length (array);
	}
	else
	{
		array = NULL;
		n = 0;
	}

	if (panels != NULL)
	{
		PanelWidget *panel_widget = panels->data;

		if (panel_widget != NULL)
			parent = GTK_WIDGET (panel_widget->toplevel);
	}

	G_GNUC_BEGIN_IGNORE_DEPRECATIONS
	dialog = gtk_dialog_new_with_buttons (
		_("Force Quit"),
		parent ? GTK_WINDOW (parent) : NULL,
		GTK_DIALOG_MODAL,
		_("_Cancel"), GTK_RESPONSE_CANCEL,
		_("_Force Quit"), GTK_RESPONSE_ACCEPT,
		NULL);
	gtk_dialog_set_default_response (GTK_DIALOG (dialog),
					 GTK_RESPONSE_CANCEL);
	content = gtk_dialog_get_content_area (GTK_DIALOG (dialog));
	G_GNUC_END_IGNORE_DEPRECATIONS
	gtk_window_set_default_size (GTK_WINDOW (dialog), 420, 300);
	scrolled = gtk_scrolled_window_new ();
	gtk_scrolled_window_set_policy (GTK_SCROLLED_WINDOW (scrolled),
					GTK_POLICY_NEVER,
					GTK_POLICY_AUTOMATIC);
	gtk_widget_set_vexpand (scrolled, TRUE);

	list = gtk_list_box_new ();
	gtk_list_box_set_selection_mode (GTK_LIST_BOX (list),
					  GTK_SELECTION_SINGLE);
	g_object_set_data (G_OBJECT (dialog), "window-list", list);

	if (array != NULL)
	{
		for (i = 0; i < n; i++)
		{
			JsonObject *view;
			JsonNode   *node;
			const char *role;
			const char *title;
			const char *app_id;
			gint64      pid;
			gboolean    minimized;
			ForceQuitWindow *win;
			g_autofree char *subtitle = NULL;

			node = json_array_get_element (array, i);
			if (!JSON_NODE_HOLDS_OBJECT (node))
				continue;
			view = json_node_get_object (node);

			role = json_object_get_string_member_with_default (
				view, "role", "");
			if (strcmp (role, "toplevel") != 0)
				continue;

			pid = json_object_get_int_member_with_default (
				view, "pid", 0);
			if (pid <= 0)
				continue;

			title = json_object_get_string_member_with_default (
				view, "title", NULL);
			app_id = json_object_get_string_member_with_default (
				view, "app-id", NULL);
			minimized = json_object_get_boolean_member_with_default (
				view, "minimized", FALSE);

			subtitle = g_strdup_printf ("%s%s%s%d",
						    app_id ? app_id : "?",
						    minimized ? " — " : " ",
						    minimized ? _("(minimized) ") : "",
						    (int) pid);

			win = g_new0 (ForceQuitWindow, 1);
			win->pid = (GPid) pid;
			win->title = g_strdup (title);
			win->subtitle = g_steal_pointer (&subtitle);
			win->stuck = force_quit_pid_looks_stuck (win->pid);

			GtkWidget *row = force_quit_make_row (win);

			if (win->stuck && first_stuck_row == NULL)
				first_stuck_row = row;

			gtk_list_box_append (GTK_LIST_BOX (list), row);
			any = TRUE;
		}
	}

	if (!any)
	{
		GtkWidget *label = gtk_label_new (
			views == NULL
				? _("Could not get the window list from the compositor.")
				: _("No windows to force quit."));
		gtk_widget_set_margin_top (label, 12);
		gtk_widget_set_margin_bottom (label, 12);
		gtk_widget_set_margin_start (label, 12);
		gtk_widget_set_margin_end (label, 12);
		gtk_box_append (GTK_BOX (content), label);
	}
	else
	{
		gtk_box_append (GTK_BOX (content), scrolled);
		gtk_scrolled_window_set_child (
			GTK_SCROLLED_WINDOW (scrolled), list);

		/* Preselect the first window flagged as not responding so
		 * the default action is "Force Quit" on the hung app. */
		if (first_stuck_row != NULL)
			gtk_list_box_select_row (
				GTK_LIST_BOX (list),
				GTK_LIST_BOX_ROW (first_stuck_row));
	}

	g_signal_connect (dialog, "response",
			  G_CALLBACK (force_quit_dialog_response), NULL);
	g_signal_connect (list, "row-activated",
			  G_CALLBACK (force_quit_row_activated), dialog);

	gtk_window_present (GTK_WINDOW (dialog));

	if (views != NULL)
		json_node_unref (views);
}

void
panel_force_quit (GdkDisplay *display,
		  guint       time)
{
#ifdef HAVE_WAYLAND
	if (G_TYPE_CHECK_INSTANCE_TYPE (display, GDK_TYPE_WAYLAND_DISPLAY))
	{
		panel_force_quit_wayland (display);
		return;
	}
#endif

	panel_error_dialog (NULL, display, "force_quit",
			    TRUE, _("Force quit"),
			    _("Force quit is only supported on Wayland"));
}
