/*
 * xfw-lite — minimal libxfce4windowing-compatible backend for the
 * wncklet Wayland applets, implemented over
 * wlr-foreign-toplevel-management-unstable-v1 (provided by wayfire)
 * plus real workspace support via wayfire's JSON IPC socket
 * (window-rules/ and vswitch/ methods, ipc + ipc-rules plugins).
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */

#include <config.h>

#include <gtk/gtk.h>
#include <gdk/wayland/gdkwayland.h>
#include <gio/gdesktopappinfo.h>
#include <gio/gio.h>
#include <libxfce4windowing/libxfce4windowing.h>

#include "wlr-foreign-toplevel-management-unstable-v1-client-protocol.h"

#include <wayland-util.h>

#include <sys/socket.h>
#include <sys/un.h>
#include <sys/poll.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>

/* zwlr_foreign_toplevel state bits (see protocol XML) */
#define ZWLR_STATE_MAXIMIZED  1
#define ZWLR_STATE_MINIMIZED  2
#define ZWLR_STATE_ACTIVATED  4
#define ZWLR_STATE_FULLSCREEN 8

/* ------------------------------------------------------------------ */
/* signal ids                                                           */
/* ------------------------------------------------------------------ */

enum {
	SCREEN_WINDOW_OPENED,
	SCREEN_WINDOW_CLOSED,
	SCREEN_ACTIVE_WINDOW_CHANGED,
	SCREEN_KEYBOARD_LAYOUT_CHANGED,
	N_SCREEN_SIGNALS
};
static guint screen_signals[N_SCREEN_SIGNALS];

enum {
	WINDOW_STATE_CHANGED,
	WINDOW_NAME_CHANGED,
	WINDOW_ICON_CHANGED,
	N_WINDOW_SIGNALS
};
static guint window_signals[N_WINDOW_SIGNALS];

enum {
	APP_ICON_CHANGED,
	N_APP_SIGNALS
};
static guint app_signals[N_APP_SIGNALS];

enum {
	GROUP_ACTIVE_WORKSPACE_CHANGED,
	GROUP_WORKSPACE_ADDED,
	GROUP_WORKSPACE_REMOVED,
	N_GROUP_SIGNALS
};
static guint group_signals[N_GROUP_SIGNALS];

enum {
	MANAGER_GROUP_CREATED,
	MANAGER_GROUP_DESTROYED,
	MANAGER_WORKSPACE_CREATED,
	MANAGER_WORKSPACE_DESTROYED,
	N_MANAGER_SIGNALS
};
static guint manager_signals[N_MANAGER_SIGNALS];

/* ------------------------------------------------------------------ */
/* minimal JSON parser (wayfire IPC payloads)                           */
/* ------------------------------------------------------------------ */

typedef enum {
	JSON_NULL,
	JSON_BOOL,
	JSON_NUM,
	JSON_STR,
	JSON_ARR,
	JSON_OBJ,
} JsonType;

typedef struct Json Json;
typedef struct {
	char *key;
	Json *val;
} JsonMember;

struct Json {
	JsonType type;
	gboolean boolean;
	double num;
	char *str;
	GPtrArray *arr;  /* Json* */
	GList *members;  /* JsonMember* */
};

typedef struct {
	const char *p;
	const char *end;
	guint depth;
} JsonParser;

static void json_free (Json *j);

static void
json_skip_ws (JsonParser *parser)
{
	while (parser->p < parser->end &&
	       (*parser->p == ' ' || *parser->p == '\t' ||
	        *parser->p == '\n' || *parser->p == '\r'))
		parser->p++;
}

static Json *
json_new (JsonType type)
{
	Json *j = g_new0 (Json, 1);
	j->type = type;
	return j;
}

static void
json_free (Json *j)
{
	GList *l;

	if (!j)
		return;
	g_free (j->str);
	if (j->arr)
		g_ptr_array_unref (j->arr);
	for (l = j->members; l != NULL; l = l->next)
	{
		JsonMember *m = l->data;
		g_free (m->key);
		json_free (m->val);
		g_free (m);
	}
	g_list_free (j->members);
	g_free (j);
}

static void
json_append_utf8 (GString *out, guint32 cp)
{
	if (cp < 0x80)
		g_string_append_c (out, (char) cp);
	else if (cp < 0x800)
	{
		g_string_append_c (out, (char) (0xC0 | (cp >> 6)));
		g_string_append_c (out, (char) (0x80 | (cp & 0x3F)));
	}
	else if (cp < 0x10000)
	{
		g_string_append_c (out, (char) (0xE0 | (cp >> 12)));
		g_string_append_c (out, (char) (0x80 | ((cp >> 6) & 0x3F)));
		g_string_append_c (out, (char) (0x80 | (cp & 0x3F)));
	}
	else
	{
		g_string_append_c (out, (char) (0xF0 | (cp >> 18)));
		g_string_append_c (out, (char) (0x80 | ((cp >> 12) & 0x3F)));
		g_string_append_c (out, (char) (0x80 | ((cp >> 6) & 0x3F)));
		g_string_append_c (out, (char) (0x80 | (cp & 0x3F)));
	}
}

static Json *json_parse_value (JsonParser *parser);

/* Read exactly four hex digits into *out.  On failure the parser has
 * still advanced past whatever it consumed; callers that need to
 * backtrack must save parser->p first. */
static gboolean
json_parse_hex4 (JsonParser *parser, guint32 *out)
{
	guint32 cp = 0;
	int i;

	for (i = 0; i < 4; i++)
	{
		char h;

		if (parser->p >= parser->end)
			return FALSE;
		h = *parser->p++;
		cp <<= 4;
		if (h >= '0' && h <= '9')      cp |= (guint32) (h - '0');
		else if (h >= 'a' && h <= 'f') cp |= (guint32) (h - 'a' + 10);
		else if (h >= 'A' && h <= 'F') cp |= (guint32) (h - 'A' + 10);
		else return FALSE;
	}
	*out = cp;
	return TRUE;
}

static char *
json_parse_string_raw (JsonParser *parser)
{
	GString *out;

	if (parser->p >= parser->end || *parser->p != '"')
		return NULL;
	parser->p++;
	out = g_string_new (NULL);
	while (parser->p < parser->end)
	{
		char c = *parser->p++;

		if (c == '"')
			return g_string_free (out, FALSE);
		if (c == '\\')
		{
			char e;

			if (parser->p >= parser->end)
				break;
			e = *parser->p++;
			switch (e)
			{
			case '"':  g_string_append_c (out, '"');  break;
			case '\\': g_string_append_c (out, '\\'); break;
			case '/':  g_string_append_c (out, '/');  break;
			case 'b':  g_string_append_c (out, '\b'); break;
			case 'f':  g_string_append_c (out, '\f'); break;
			case 'n':  g_string_append_c (out, '\n'); break;
			case 'r':  g_string_append_c (out, '\r'); break;
			case 't':  g_string_append_c (out, '\t'); break;
			case 'u':
			{
				guint32 cp;

				if (!json_parse_hex4 (parser, &cp))
					break;
				/* Combine a high surrogate with a following \uXXXX
				 * low surrogate so non-BMP characters (emoji, rare
				 * CJK) in window titles survive the round trip. */
				if (cp >= 0xD800 && cp <= 0xDBFF &&
				    parser->end - parser->p > 1 &&
				    parser->p[0] == '\\' && parser->p[1] == 'u')
				{
					const char *save = parser->p;
					guint32 lo;

					parser->p += 2;
					if (json_parse_hex4 (parser, &lo) &&
					    lo >= 0xDC00 && lo <= 0xDFFF)
						cp = 0x10000 + ((cp - 0xD800) << 10) +
						     (lo - 0xDC00);
					else
						parser->p = save;
				}
				/* skip lone surrogates and out-of-range codepoints,
				 * which would produce invalid UTF-8 */
				if (cp <= 0x10FFFF &&
				    !(cp >= 0xD800 && cp <= 0xDFFF))
					json_append_utf8 (out, cp);
				break;
			}
			default:
				g_string_append_c (out, e);
				break;
			}
		}
		else
			g_string_append_c (out, c);
	}
	g_string_free (out, TRUE);
	return NULL;
}

static Json *
json_parse_array (JsonParser *parser)
{
	Json *arr = json_new (JSON_ARR);

	arr->arr = g_ptr_array_new_with_free_func ((GDestroyNotify) json_free);
	parser->p++; /* '[' */
	json_skip_ws (parser);
	if (parser->p < parser->end && *parser->p == ']')
	{
		parser->p++;
		return arr;
	}
	while (parser->p < parser->end)
	{
		Json *item = json_parse_value (parser);
		if (!item)
		{
			json_free (arr);
			return NULL;
		}
		g_ptr_array_add (arr->arr, item);
		json_skip_ws (parser);
		if (parser->p < parser->end && *parser->p == ',')
		{
			parser->p++;
			json_skip_ws (parser);
			continue;
		}
		if (parser->p < parser->end && *parser->p == ']')
		{
			parser->p++;
			return arr;
		}
		json_free (arr);
		return NULL;
	}
	json_free (arr);
	return NULL;
}

static Json *
json_parse_object (JsonParser *parser)
{
	Json *obj = json_new (JSON_OBJ);

	parser->p++; /* '{' */
	json_skip_ws (parser);
	if (parser->p < parser->end && *parser->p == '}')
	{
		parser->p++;
		return obj;
	}
	while (parser->p < parser->end)
	{
		char *key;
		Json *val;
		JsonMember *m;

		key = json_parse_string_raw (parser);
		if (!key)
		{
			json_free (obj);
			return NULL;
		}
		json_skip_ws (parser);
		if (parser->p >= parser->end || *parser->p != ':')
		{
			g_free (key);
			json_free (obj);
			return NULL;
		}
		parser->p++;
		json_skip_ws (parser);
		val = json_parse_value (parser);
		if (!val)
		{
			g_free (key);
			json_free (obj);
			return NULL;
		}
		m = g_new (JsonMember, 1);
		m->key = key;
		m->val = val;
		obj->members = g_list_append (obj->members, m);
		json_skip_ws (parser);
		if (parser->p < parser->end && *parser->p == ',')
		{
			parser->p++;
			json_skip_ws (parser);
			continue;
		}
		if (parser->p < parser->end && *parser->p == '}')
		{
			parser->p++;
			return obj;
		}
		json_free (obj);
		return NULL;
	}
	json_free (obj);
	return NULL;
}

/* Nesting cap: peer-controlled JSON could otherwise exhaust the stack
 * through unbounded recursion in json_parse_value(). */
#define XFW_JSON_MAX_DEPTH 128

static Json *
json_parse_value_inner (JsonParser *parser)
{
	char c;

	json_skip_ws (parser);
	if (parser->p >= parser->end)
		return NULL;
	c = *parser->p;
	switch (c)
	{
	case '{': return json_parse_object (parser);
	case '[': return json_parse_array (parser);
	case '"':
	{
		Json *j = json_new (JSON_STR);
		j->str = json_parse_string_raw (parser);
		if (!j->str)
		{
			json_free (j);
			return NULL;
		}
		return j;
	}
	case 't':
		if (parser->end - parser->p >= 4 &&
		    strncmp (parser->p, "true", 4) == 0)
		{
			Json *j = json_new (JSON_BOOL);
			j->boolean = TRUE;
			parser->p += 4;
			return j;
		}
		break;
	case 'f':
		if (parser->end - parser->p >= 5 &&
		    strncmp (parser->p, "false", 5) == 0)
		{
			Json *j = json_new (JSON_BOOL);
			j->boolean = FALSE;
			parser->p += 5;
			return j;
		}
		break;
	case 'n':
		if (parser->end - parser->p >= 4 &&
		    strncmp (parser->p, "null", 4) == 0)
		{
			parser->p += 4;
			return json_new (JSON_NULL);
		}
		break;
	default:
		if (c == '-' || (c >= '0' && c <= '9'))
		{
			char *end = NULL;
			Json *j = json_new (JSON_NUM);

			j->num = g_ascii_strtod (parser->p, &end);
			if (end == parser->p)
			{
				json_free (j);
				return NULL;
			}
			parser->p = end;
			return j;
		}
		break;
	}
	return NULL;
}

static Json *
json_parse_value (JsonParser *parser)
{
	Json *result;

	if (parser->depth >= XFW_JSON_MAX_DEPTH)
		return NULL;
	parser->depth++;
	result = json_parse_value_inner (parser);
	parser->depth--;
	return result;
}

static Json *
json_parse (const char *data, gsize len)
{
	JsonParser parser;
	Json *root;

	parser.p = data;
	parser.end = data + len;
	parser.depth = 0;
	root = json_parse_value (&parser);
	if (!root)
		return NULL;
	json_skip_ws (&parser);
	if (parser.p != parser.end)
	{
		json_free (root);
		return NULL;
	}
	return root;
}

static Json *
json_obj_get (Json *obj, const char *key)
{
	GList *l;

	if (!obj || obj->type != JSON_OBJ)
		return NULL;
	for (l = obj->members; l != NULL; l = l->next)
	{
		JsonMember *m = l->data;
		if (strcmp (m->key, key) == 0)
			return m->val;
	}
	return NULL;
}

static int64_t
json_get_int (Json *obj, const char *key, int64_t fallback)
{
	Json *v = json_obj_get (obj, key);
	return (v && v->type == JSON_NUM) ? (int64_t) v->num : fallback;
}

static gboolean
json_get_bool (Json *obj, const char *key, gboolean fallback)
{
	Json *v = json_obj_get (obj, key);
	return (v && v->type == JSON_BOOL) ? v->boolean : fallback;
}

static const char *
json_get_str (Json *obj, const char *key, const char *fallback)
{
	Json *v = json_obj_get (obj, key);
	return (v && v->type == JSON_STR && v->str) ? v->str : fallback;
}

static Json *
json_get_obj (Json *obj, const char *key)
{
	Json *v = json_obj_get (obj, key);
	return (v && v->type == JSON_OBJ) ? v : NULL;
}

static Json *
json_arr_get (Json *arr, gsize index)
{
	if (!arr || arr->type != JSON_ARR || index >= arr->arr->len)
		return NULL;
	return g_ptr_array_index (arr->arr, index);
}

static gsize
json_arr_len (Json *arr)
{
	return (arr && arr->type == JSON_ARR) ? arr->arr->len : 0;
}

/* ------------------------------------------------------------------ */
/* wayfire JSON IPC client                                              */
/*                                                                     */
/* Socket path: $WAYFIRE_SOCKET, else $XDG_RUNTIME_DIR/<prefix>-<display>-.socket
 * where <prefix> is nexaris-compositor (this tree's compositor) or wayfire
 * (upstream builds). Protocol: 4-byte little-endian length + JSON
 * method/data payload. Two connections: a synchronous query channel and a
 * persistent event subscription channel. */
/* ------------------------------------------------------------------ */

/* Wayfire IPC messages are small JSON documents; cap frame sizes so a
 * malformed or hostile peer cannot make us allocate or buffer
 * unboundedly. */
#define XFW_IPC_MAX_FRAME (16 * 1024 * 1024)

typedef struct {
	int fd;
	GMutex io_mutex; /* serializes fd I/O so concurrent worker-thread
	                  * queries on the same connection keep request/
	                  * response framing intact */
	GIOChannel *channel;
	GString *rx;
	guint watch_id;
	gpointer owner; /* XfwScreen* for the event connection */
	char *path;    /* socket path, kept so a dead conn can reopen */
} XfwIpcConn;

static void xfw_screen_ipc_event (XfwScreen *screen, Json *event);

static void
ipc_conn_close (XfwIpcConn *conn)
{
	if (!conn)
		return;
	if (conn->watch_id)
	{
		g_source_remove (conn->watch_id);
		conn->watch_id = 0;
	}
	if (conn->channel)
	{
		g_io_channel_shutdown (conn->channel, TRUE, NULL);
		g_io_channel_unref (conn->channel);
		conn->channel = NULL;
	}
	if (conn->fd >= 0)
	{
		close (conn->fd);
		conn->fd = -1;
	}
	if (conn->rx) { g_string_free (conn->rx, TRUE); conn->rx = NULL; }
	/* conn->path is kept across close so ipc_conn_query() can reopen a
	 * dead connection; it is released in xfw_screen_finalize(). */
}

static gboolean
ipc_conn_open (XfwIpcConn *conn, const char *path)
{
	struct sockaddr_un addr;
	int fd;

	if (conn->fd >= 0)
		ipc_conn_close (conn);
	/* strdup before freeing: callers may pass conn->path itself */
	{
		char *path_copy = g_strdup (path);
		g_free (conn->path);
		conn->path = path_copy;
	}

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

	conn->fd = fd;
	conn->rx = g_string_new (NULL);
	conn->channel = g_io_channel_unix_new (fd);
	g_io_channel_set_encoding (conn->channel, NULL, NULL);
	g_io_channel_set_buffered (conn->channel, FALSE);
	return TRUE;
}

static char *
xfw_ipc_socket_path (void)
{
	const char *path;
	const char *runtime;
	const char *display;
	GString *candidate;

	path = getenv ("WAYFIRE_SOCKET");
	if (path && *path && g_file_test (path, G_FILE_TEST_EXISTS))
		return g_strdup (path);

	runtime = getenv ("XDG_RUNTIME_DIR");
	display = getenv ("WAYLAND_DISPLAY");
	if (runtime && display)
	{
		/* nexaris-compositor- first: that is the compositor shipped here;
		 * wayfire- covers upstream builds. */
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

/* send() on a stream socket may write fewer bytes than requested;
 * loop until the whole buffer is out or the connection fails. */
static gboolean
ipc_send_all (int fd, const void *buf, gsize len)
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
ipc_conn_send (XfwIpcConn *conn, const char *payload, gsize len)
{
	guint32 n = GUINT32_TO_LE ((guint32) len);

	if (!ipc_send_all (conn->fd, &n, 4))
		return FALSE;
	if (len > 0 && !ipc_send_all (conn->fd, payload, len))
		return FALSE;
	return TRUE;
}

/* synchronous request/response; returns parsed Json or NULL.
 * The response is a single JSON value; errors arrive as
 * {"error": ..., "method": ...}. */
static Json *
ipc_conn_query (XfwIpcConn *conn, const char *method, const char *params)
{
	g_autofree char *req = NULL;
	guint32 len;
	Json *resp = NULL;
	gsize want, have;
	guint8 *buf;

	if (!conn || !conn->path)
		return NULL;
	g_mutex_lock (&conn->io_mutex);
	/* lazily reopen a connection that died (e.g. wayfire restarted);
	 * callers only see NULL until the socket is back */
	if (conn->fd < 0 && !ipc_conn_open (conn, conn->path))
	{
		g_mutex_unlock (&conn->io_mutex);
		return NULL;
	}

	req = g_strdup_printf ("{\"method\":\"%s\",\"data\":%s}",
	                       method, params ? params : "{}");
	len = (guint32) strlen (req);
	if (!ipc_conn_send (conn, req, len))
	{
		ipc_conn_close (conn);
		g_mutex_unlock (&conn->io_mutex);
		return NULL;
	}

	buf = g_malloc (4);
	have = 0;
	while (have < 4)
	{
		struct pollfd pfd = { conn->fd, POLLIN, 0 };
		ssize_t r;

		if (poll (&pfd, 1, 1000) <= 0)
		{
			/* the request was already sent; a late reply would
			 * desync the next query, so drop the connection */
			ipc_conn_close (conn);
			g_free (buf);
			g_mutex_unlock (&conn->io_mutex);
			return NULL;
		}
		r = recv (conn->fd, buf + have, 4 - have, 0);
		if (r <= 0)
		{
			ipc_conn_close (conn);
			g_free (buf);
			g_mutex_unlock (&conn->io_mutex);
			return NULL;
		}
		have += (gsize) r;
	}
	{
		guint32 payload_len;

		memcpy (&payload_len, buf, 4);
		payload_len = GUINT32_FROM_LE (payload_len);
		if (payload_len > XFW_IPC_MAX_FRAME)
		{
			/* protocol violation: the peer is desynced or hostile;
			 * drop the connection so the next query starts clean */
			ipc_conn_close (conn);
			g_free (buf);
			g_mutex_unlock (&conn->io_mutex);
			return NULL;
		}
		want = payload_len;
	}
	g_free (buf);

	have = 0;
	buf = g_malloc (want ? want : 1);
	while (have < want)
	{
		struct pollfd pfd = { conn->fd, POLLIN, 0 };
		ssize_t r;

		if (poll (&pfd, 1, 1000) <= 0)
		{
			ipc_conn_close (conn);
			g_free (buf);
			g_mutex_unlock (&conn->io_mutex);
			return NULL;
		}
		r = recv (conn->fd, buf + have, want - have, 0);
		if (r <= 0)
		{
			ipc_conn_close (conn);
			g_free (buf);
			g_mutex_unlock (&conn->io_mutex);
			return NULL;
		}
		have += (gsize) r;
	}

	resp = json_parse ((const char *) buf, want);
	g_free (buf);
	g_mutex_unlock (&conn->io_mutex);
	return resp;
}

/* ------------------------------------------------------------------ */
/* asynchronous wayfire IPC                                            */
/*                                                                     */
/* Blocking poll()/recv() runs in a GLib worker thread so the GTK main
 * loop is never stalled.  The result (a parsed Json or an error) is
 * delivered back to the main loop through a GAsyncReadyCallback.       */
/* ------------------------------------------------------------------ */

/* asynchronous wayfire IPC (worker thread, result on main loop) */
typedef struct {
	XfwIpcConn *conn;
	gchar *method;
	gchar *params;
	Json *result;   /* owned, transferred to the finish caller */
	GError *error;

	/* Carried by xfw_screen_set_show_desktop_async so its finish can
	 * update screen->show_desktop on success (toggle is stateless). */
	gboolean set_show_desktop;
	gboolean show_desktop;
} XfwIpcQueryData;

static void
xfw_ipc_query_data_free (XfwIpcQueryData *data)
{
	g_free (data->method);
	g_free (data->params);
	if (data->result)
		json_free (data->result);
	g_clear_error (&data->error);
	g_free (data);
}

static void
xfw_ipc_query_run_in_thread (GTask *task, gpointer source_object,
                             gpointer task_data, GCancellable *cancellable)
{
	XfwIpcQueryData *data = task_data;

	(void) source_object;
	(void) cancellable;
	data->result = ipc_conn_query (data->conn, data->method, data->params);
	if (!data->result)
		g_set_error_literal (&data->error, G_IO_ERROR, G_IO_ERROR_FAILED,
		                     "wayfire IPC request failed");
	g_task_return_boolean (task, data->result != NULL);
}

static void
xfw_ipc_query_async (XfwIpcConn *conn, const char *method, const char *params,
                     XfwIpcQueryData *data, GObject *source_object,
                     GCancellable *cancellable, GAsyncReadyCallback callback,
                     gpointer user_data)
{
	GTask *task;

	if (!data)
	{
		data = g_new0 (XfwIpcQueryData, 1);
		data->conn = conn;
		data->method = g_strdup (method);
		data->params = params ? g_strdup (params) : NULL;
	}
	else
	{
		g_free (data->method);
		data->method = g_strdup (method);
		g_free (data->params);
		data->params = params ? g_strdup (params) : NULL;
		data->conn = conn;
		data->result = NULL;
		g_clear_error (&data->error);
	}

	task = g_task_new (source_object, cancellable, callback, user_data);
	g_task_set_task_data (task, data, (GDestroyNotify) xfw_ipc_query_data_free);
	g_task_run_in_thread (task, xfw_ipc_query_run_in_thread);
	g_object_unref (task);
}

static Json *
xfw_ipc_query_async_finish (GAsyncResult *res, GError **error)
{
	GTask *task = G_TASK (res);
	XfwIpcQueryData *data = g_task_get_task_data (task);
	Json *result = NULL;

	if (!g_task_propagate_boolean (task, error))
		return NULL;
	if (data)
	{
		result = data->result;
		data->result = NULL; /* ownership transferred to the caller */
	}
	return result;
}

/* Finish helper for calls whose only meaningful result is success/failure
 * plus an optional {"error": ...} payload from wayfire. */
static gboolean
xfw_ipc_call_async_finish (GAsyncResult *res, GError **error)
{
	GTask *task = G_TASK (res);
	XfwIpcQueryData *data = g_task_get_task_data (task);
	Json *result;

	if (!g_task_propagate_boolean (task, error))
		return FALSE;
	if (!data || !data->result)
		return TRUE;
	result = data->result;
	data->result = NULL;
	if (json_obj_get (result, "error"))
	{
		const char *msg = json_get_str (json_obj_get (result, "error"), "message",
			json_get_str (result, "error", "unknown error"));
		g_set_error_literal (error, G_IO_ERROR, G_IO_ERROR_FAILED, msg);
		json_free (result);
		return FALSE;
	}
	json_free (result);
	return TRUE;
}

static void
complete_success_idle (GObject *source, GAsyncReadyCallback callback,
                       gpointer user_data)
{
	GTask *task = g_task_new (source, NULL, callback, user_data);
	g_task_return_boolean (task, TRUE);
	g_object_unref (task);
}

static void
complete_error_idle (GObject *source, GAsyncReadyCallback callback,
                     gpointer user_data, GError *error)
{
	GTask *task = g_task_new (source, NULL, callback, user_data);
	g_task_return_error (task, error);
	g_object_unref (task);
}

static gboolean
ipc_conn_send_watch (XfwIpcConn *conn)
{
	/* no "events" list: subscribe to every auto-registered event;
	 * naming an unknown event rejects the whole request */
	static const char *watch =
		"{\"method\":\"window-rules/events/watch\",\"data\":{}}";

	return ipc_conn_send (conn, watch, strlen (watch));
}

static void xfw_screen_ipc_event (XfwScreen *screen, Json *event);

/* process all complete frames currently buffered; keeps conn->rx
 * for partial frames */
static void
ipc_conn_drain (XfwIpcConn *conn, XfwScreen *screen)
{
	while (conn->rx->len >= 4)
	{
		guint32 flen;
		Json *msg;

		memcpy (&flen, conn->rx->str, 4);
		flen = GUINT32_FROM_LE (flen);
		if (flen > XFW_IPC_MAX_FRAME)
		{
			/* oversized frame: the stream is desynced and there is
			 * no way to resync, so drop everything buffered */
			g_string_erase (conn->rx, 0, conn->rx->len);
			return;
		}
		if (conn->rx->len < 4 + flen)
			break;
		msg = json_parse (conn->rx->str + 4, flen);
		g_string_erase (conn->rx, 0, 4 + flen);
		if (!msg)
			continue;
		if (json_obj_get (msg, "event"))
			xfw_screen_ipc_event (screen, msg);
		else
			json_free (msg); /* e.g. the watch acknowledgement */
	}
}

static gboolean
ipc_events_readable (GIOChannel *channel, GIOCondition cond, gpointer data)
{
	XfwIpcConn *conn = data;
	XfwScreen *screen = conn->owner;
	guint8 tmp[8192];
	GError *error = NULL;
	gsize bytes = 0;
	GIOStatus st;

	(void) cond;
	while (TRUE)
	{
		st = g_io_channel_read_chars (channel, (gchar *) tmp,
		                              sizeof (tmp), &bytes, &error);
		if (st == G_IO_STATUS_NORMAL && bytes > 0)
		{
			g_string_append_len (conn->rx, (const gchar *) tmp, bytes);
			/* ipc_conn_drain() enforces the frame cap per frame;
			 * rx can only ever hold one partial frame (bounded by
			 * its declared length), so no buffer-level check is
			 * needed here. */
			ipc_conn_drain (conn, screen);
			continue;
		}
		if (st == G_IO_STATUS_EOF)
		{
			g_clear_error (&error);
			return G_SOURCE_REMOVE;
		}
		/* WOULD_BLOCK / other error: wait for the next watch */
		g_clear_error (&error);
		break;
	}
	return G_SOURCE_CONTINUE;
}

/* ------------------------------------------------------------------ */
/* forward declarations                                                */
/* ------------------------------------------------------------------ */
static void xfw_screen_add_window (XfwScreen *screen, XfwWindow *window);
static void xfw_screen_remove_window (XfwScreen *screen, XfwWindow *window);
static void xfw_screen_set_window_app_id (XfwScreen *screen, XfwWindow *window, const char *app_id);
static void xfw_screen_update_active (XfwScreen *screen);
static void xfw_screen_ipc_schedule_refresh (XfwScreen *screen);
static void xfw_screen_ipc_schedule_sync (XfwScreen *screen);
static int xfw_ws_grid_x (XfwWorkspace *ws);
static int xfw_ws_grid_y (XfwWorkspace *ws);
static int xfw_ws_group_index (XfwWorkspaceGroup *group);
static GdkPixbuf *xfw_gicon_to_pixbuf (GIcon *icon, int size);

static void xfw_ipc_query_async (XfwIpcConn *conn, const char *method,
                                 const char *params, XfwIpcQueryData *data,
                                 GObject *source_object,
                                 GCancellable *cancellable,
                                 GAsyncReadyCallback callback,
                                 gpointer user_data);
static Json *xfw_ipc_query_async_finish (GAsyncResult *res, GError **error);
static gboolean xfw_ipc_call_async_finish (GAsyncResult *res, GError **error);

static void xfw_window_ipc_call_async (XfwWindow *window, const char *method,
                                       const char *params,
                                       GCancellable *cancellable,
                                       GAsyncReadyCallback callback,
                                       gpointer user_data);

void xfw_workspace_activate_async (XfwWorkspace *ws,
                                   GCancellable *cancellable,
                                   GAsyncReadyCallback callback,
                                   gpointer user_data);
gboolean xfw_workspace_activate_async_finish (GAsyncResult *res,
                                              GError **error);

void xfw_screen_set_show_desktop_async (XfwScreen *screen,
                                        gboolean show,
                                        GCancellable *cancellable,
                                        GAsyncReadyCallback callback,
                                        gpointer user_data);
gboolean xfw_screen_set_show_desktop_async_finish (GAsyncResult *res,
                                                   GError **error);

void xfw_window_move_to_workspace_async (XfwWindow *window,
                                         XfwWorkspace *workspace,
                                         GCancellable *cancellable,
                                         GAsyncReadyCallback callback,
                                         gpointer user_data);
gboolean xfw_window_move_to_workspace_async_finish (GAsyncResult *res,
                                                    GError **error);

void xfw_window_set_pinned_async (XfwWindow *window, gboolean is_pinned,
                                  GCancellable *cancellable,
                                  GAsyncReadyCallback callback,
                                  gpointer user_data);
gboolean xfw_window_set_pinned_async_finish (GAsyncResult *res,
                                             GError **error);

static void xfw_screen_sync_views_async_finish (GObject *source,
                                                GAsyncResult *res,
                                                gpointer user_data);
static void xfw_screen_ipc_refresh_async_finish (GObject *source,
                                                 GAsyncResult *res,
                                                 gpointer user_data);
static void xfw_screen_sync_views_async (XfwScreen *screen);
static void xfw_screen_ipc_refresh_async (XfwScreen *screen);

static void xfw_window_finalize (GObject *object);
static void xfw_application_remove_window (XfwApplication *app, XfwWindow *window);
static void xfw_application_finalize (GObject *object);
static void xfw_workspace_finalize (GObject *object);
static void xfw_workspace_group_finalize (GObject *object);
static void xfw_workspace_manager_finalize (GObject *object);
static void xfw_screen_finalize (GObject *object);

/* XfwScreen properties */
enum {
	PROP_SCREEN_SHOW_DESKTOP = 1,
	N_SCREEN_PROPERTIES
};

#define XFW_TYPE_WINDOW (xfw_window_get_type ())
#define XFW_WINDOW(o) (G_TYPE_CHECK_INSTANCE_CAST ((o), XFW_TYPE_WINDOW, XfwWindow))
#define XFW_TYPE_APPLICATION (xfw_application_get_type ())
#define XFW_APPLICATION(o) (G_TYPE_CHECK_INSTANCE_CAST ((o), XFW_TYPE_APPLICATION, XfwApplication))
#define XFW_TYPE_WORKSPACE (xfw_workspace_get_type ())
#define XFW_WORKSPACE(o) (G_TYPE_CHECK_INSTANCE_CAST ((o), XFW_TYPE_WORKSPACE, XfwWorkspace))
#define XFW_TYPE_WORKSPACE_GROUP (xfw_workspace_group_get_type ())
#define XFW_WORKSPACE_GROUP(o) (G_TYPE_CHECK_INSTANCE_CAST ((o), XFW_TYPE_WORKSPACE_GROUP, XfwWorkspaceGroup))
#define XFW_TYPE_WORKSPACE_MANAGER (xfw_workspace_manager_get_type ())
#define XFW_WORKSPACE_MANAGER(o) (G_TYPE_CHECK_INSTANCE_CAST ((o), XFW_TYPE_WORKSPACE_MANAGER, XfwWorkspaceManager))
#define XFW_TYPE_SCREEN (xfw_screen_get_type ())
#define XFW_SCREEN(o) (G_TYPE_CHECK_INSTANCE_CAST ((o), XFW_TYPE_SCREEN, XfwScreen))

/* ------------------------------------------------------------------ */
/* XfwWindow                                                            */
/* ------------------------------------------------------------------ */

struct _XfwWindow {
	GObject parent;

	struct zwlr_foreign_toplevel_handle_v1 *handle;
	XfwScreen *screen;
	XfwApplication *app;

	char *title;
	char *app_id;
	guint states; /* zwlr state bitmask */

	/* wayfire IPC view tracking (window-rules/list-views) */
	gint64 view_id;   /* wayfire view id, -1 = unmatched */
	gint ws_x, ws_y;  /* workspace grid coords, -1 = unknown */
	gint ws_wset;     /* workspace-set index, -1 = unknown */
	gboolean sticky;
	gboolean above;
	gboolean below;
};

typedef struct {
	GObjectClass parent_class;
} XfwWindowClass;

G_DEFINE_TYPE (XfwWindow, xfw_window, G_TYPE_OBJECT)

enum {
	PROP_WINDOW_APPLICATION = 1,
	N_WINDOW_PROPERTIES
};

static guint
xfw_window_state_from_zwlr (guint states)
{
	guint ret = XFW_WINDOW_STATE_NONE;

	if (states & ZWLR_STATE_ACTIVATED)  ret |= XFW_WINDOW_STATE_ACTIVE;
	if (states & ZWLR_STATE_MINIMIZED)  ret |= XFW_WINDOW_STATE_MINIMIZED;
	if (states & ZWLR_STATE_MAXIMIZED)  ret |= XFW_WINDOW_STATE_MAXIMIZED;
	if (states & ZWLR_STATE_FULLSCREEN) ret |= XFW_WINDOW_STATE_FULLSCREEN;
	return ret;
}

static void
xfw_window_set_states (XfwWindow *window, guint new_states)
{
	guint old_xfw = xfw_window_state_from_zwlr (window->states);
	guint new_xfw;
	guint changed;

	window->states = new_states;
	new_xfw = xfw_window_state_from_zwlr (new_states);
	changed = old_xfw ^ new_xfw;
	if (changed)
		g_signal_emit (window, window_signals[WINDOW_STATE_CHANGED], 0,
		               changed, new_xfw);
}

static void
handle_title (void *data, struct zwlr_foreign_toplevel_handle_v1 *handle,
              const char *title)
{
	XfwWindow *window = data;

	g_free (window->title);
	window->title = g_strdup (title);
	g_signal_emit (window, window_signals[WINDOW_NAME_CHANGED], 0);
}

static void
handle_app_id (void *data, struct zwlr_foreign_toplevel_handle_v1 *handle,
               const char *app_id)
{
	XfwWindow *window = data;

	g_free (window->app_id);
	window->app_id = g_strdup (app_id);
	xfw_screen_set_window_app_id (window->screen, window, app_id);
	g_object_notify (G_OBJECT (window), "application");
	g_signal_emit (window, window_signals[WINDOW_ICON_CHANGED], 0);
}

static void
handle_output_enter (void *data, struct zwlr_foreign_toplevel_handle_v1 *handle,
                     struct wl_output *output)
{
}

static void
handle_output_leave (void *data, struct zwlr_foreign_toplevel_handle_v1 *handle,
                     struct wl_output *output)
{
}

static void
handle_state (void *data, struct zwlr_foreign_toplevel_handle_v1 *handle,
              struct wl_array *states)
{
	XfwWindow *window = data;
	uint32_t *s;
	guint new_states = 0;

	wl_array_for_each (s, states)
	{
		switch (*s)
		{
		case ZWLR_FOREIGN_TOPLEVEL_HANDLE_V1_STATE_MAXIMIZED:
			new_states |= ZWLR_STATE_MAXIMIZED;
			break;
		case ZWLR_FOREIGN_TOPLEVEL_HANDLE_V1_STATE_MINIMIZED:
			new_states |= ZWLR_STATE_MINIMIZED;
			break;
		case ZWLR_FOREIGN_TOPLEVEL_HANDLE_V1_STATE_ACTIVATED:
			new_states |= ZWLR_STATE_ACTIVATED;
			break;
		case ZWLR_FOREIGN_TOPLEVEL_HANDLE_V1_STATE_FULLSCREEN:
			new_states |= ZWLR_STATE_FULLSCREEN;
			break;
		}
	}

	xfw_window_set_states (window, new_states);
}

static void
handle_done (void *data, struct zwlr_foreign_toplevel_handle_v1 *handle)
{
}

static void
handle_closed (void *data, struct zwlr_foreign_toplevel_handle_v1 *handle)
{
	XfwWindow *window = data;

	xfw_screen_remove_window (window->screen, window);
}

static void
handle_parent (void *data, struct zwlr_foreign_toplevel_handle_v1 *handle,
               struct zwlr_foreign_toplevel_handle_v1 *parent)
{
}

static const struct zwlr_foreign_toplevel_handle_v1_listener handle_listener = {
	.title         = handle_title,
	.app_id        = handle_app_id,
	.output_enter  = handle_output_enter,
	.output_leave  = handle_output_leave,
	.state         = handle_state,
	.done          = handle_done,
	.closed        = handle_closed,
	.parent        = handle_parent,
};

static void
xfw_window_get_property (GObject *object, guint prop_id,
                         GValue *value, GParamSpec *pspec)
{
	XfwWindow *window = XFW_WINDOW (object);

	switch (prop_id)
	{
	case PROP_WINDOW_APPLICATION:
		g_value_set_object (value, window->app);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
		break;
	}
}

static void
xfw_window_class_init (XfwWindowClass *klass)
{
	GObjectClass *gobject_class = G_OBJECT_CLASS (klass);

	window_signals[WINDOW_STATE_CHANGED] =
		g_signal_new ("state-changed", XFW_TYPE_WINDOW, G_SIGNAL_RUN_LAST,
		              0, NULL, NULL, g_cclosure_marshal_generic,
		              G_TYPE_NONE, 2, G_TYPE_UINT, G_TYPE_UINT);
	window_signals[WINDOW_NAME_CHANGED] =
		g_signal_new ("name-changed", XFW_TYPE_WINDOW, G_SIGNAL_RUN_LAST,
		              0, NULL, NULL, g_cclosure_marshal_VOID__VOID,
		              G_TYPE_NONE, 0);
	window_signals[WINDOW_ICON_CHANGED] =
		g_signal_new ("icon-changed", XFW_TYPE_WINDOW, G_SIGNAL_RUN_LAST,
		              0, NULL, NULL, g_cclosure_marshal_VOID__VOID,
		              G_TYPE_NONE, 0);

	gobject_class->get_property = xfw_window_get_property;
	g_object_class_install_property (gobject_class, PROP_WINDOW_APPLICATION,
		g_param_spec_object ("application", NULL, NULL,
		                     XFW_TYPE_APPLICATION,
		                     G_PARAM_READABLE | G_PARAM_STATIC_STRINGS));

	gobject_class->finalize = xfw_window_finalize;
}

static void
xfw_window_init (XfwWindow *window)
{
	window->view_id = -1;
	window->ws_x = -1;
	window->ws_y = -1;
	window->ws_wset = -1;
}

static void
xfw_window_finalize (GObject *object)
{
	XfwWindow *window = XFW_WINDOW (object);

	if (window->handle)
		zwlr_foreign_toplevel_handle_v1_destroy (window->handle);
	/* app->windows holds borrowed pointers; detach before dropping
	 * the app ref or the application keeps a dangling XfwWindow. */
	if (window->app)
		xfw_application_remove_window (window->app, window);
	g_clear_object (&window->app);
	g_free (window->title);
	g_free (window->app_id);

	G_OBJECT_CLASS (xfw_window_parent_class)->finalize (object);
}

GdkPixbuf *
xfw_window_get_icon (XfwWindow *window, gint size, gint scale)
{
	GIcon *icon = window->app ? xfw_application_get_gicon (window->app)
	                          : g_themed_icon_new ("unknown");

	return xfw_gicon_to_pixbuf (icon, size * scale);
}

gboolean
xfw_window_icon_is_fallback (XfwWindow *window)
{
	return TRUE;
}

const gchar *
xfw_window_get_name (XfwWindow *window)
{
	return window->title ? window->title : "";
}

XfwWindowType
xfw_window_get_window_type (XfwWindow *window)
{
	return XFW_WINDOW_TYPE_NORMAL;
}

XfwWindowState
xfw_window_get_state (XfwWindow *window)
{
	return xfw_window_state_from_zwlr (window->states);
}

XfwWindowCapabilities
xfw_window_get_capabilities (XfwWindow *window)
{
	/* wlr-foreign-toplevel does not report capabilities; normal
	 * toplevels can do everything the pager UI exposes. */
	return XFW_WINDOW_CAPABILITIES_CAN_MINIMIZE |
	       XFW_WINDOW_CAPABILITIES_CAN_UNMINIMIZE |
	       XFW_WINDOW_CAPABILITIES_CAN_MAXIMIZE |
	       XFW_WINDOW_CAPABILITIES_CAN_UNMAXIMIZE |
	       XFW_WINDOW_CAPABILITIES_CAN_FULLSCREEN |
	       XFW_WINDOW_CAPABILITIES_CAN_UNFULLSCREEN |
	       XFW_WINDOW_CAPABILITIES_CAN_MOVE |
	       XFW_WINDOW_CAPABILITIES_CAN_RESIZE |
	       XFW_WINDOW_CAPABILITIES_CAN_PLACE_ABOVE |
	       XFW_WINDOW_CAPABILITIES_CAN_UNPLACE_ABOVE |
	       XFW_WINDOW_CAPABILITIES_CAN_CHANGE_WORKSPACE;
}

XfwScreen *
xfw_window_get_screen (XfwWindow *window)
{
	return window->screen;
}

XfwApplication *
xfw_window_get_application (XfwWindow *window)
{
	return window->app;
}

static gboolean
xfw_window_set_minmax (XfwWindow *window, gboolean set, gboolean maximized)
{
	if (!window->handle)
		return FALSE;

	if (maximized)
	{
		if (set)
			zwlr_foreign_toplevel_handle_v1_set_maximized (window->handle);
		else
			zwlr_foreign_toplevel_handle_v1_unset_maximized (window->handle);
	}
	else
	{
		if (set)
			zwlr_foreign_toplevel_handle_v1_set_minimized (window->handle);
		else
			zwlr_foreign_toplevel_handle_v1_unset_minimized (window->handle);
	}
	return TRUE;
}

gboolean
xfw_window_close (XfwWindow *window, guint64 event_timestamp, GError **error)
{
	if (!window->handle)
		return FALSE;
	zwlr_foreign_toplevel_handle_v1_close (window->handle);
	return TRUE;
}

gboolean
xfw_window_start_move (XfwWindow *window, GError **error)
{
	if (error)
		g_set_error (error, G_IO_ERROR, G_IO_ERROR_NOT_SUPPORTED,
		             "Window moving is not supported by this compositor");
	return FALSE;
}

gboolean
xfw_window_start_resize (XfwWindow *window, GError **error)
{
	if (error)
		g_set_error (error, G_IO_ERROR, G_IO_ERROR_NOT_SUPPORTED,
		             "Window resizing is not supported by this compositor");
	return FALSE;
}

gboolean
xfw_window_set_geometry (XfwWindow *window, const GdkRectangle *rect, GError **error)
{
	/* no wl_surface available to anchor the rectangle to */
	if (error)
		g_set_error (error, G_IO_ERROR, G_IO_ERROR_NOT_SUPPORTED,
		             "set_geometry is not supported on this compositor");
	return FALSE;
}

gboolean
xfw_window_set_button_geometry (XfwWindow *window, GdkSurface *relative_to,
                                const GdkRectangle *rect, GError **error)
{
	struct wl_surface *wl_surface = NULL;

	if (!window->handle || !rect)
		return FALSE;

	if (relative_to && GDK_IS_WAYLAND_SURFACE (relative_to))
		wl_surface = gdk_wayland_surface_get_wl_surface (relative_to);
	if (wl_surface == NULL)
		return TRUE; /* rectangle is only a hint; nothing to anchor it to */

	zwlr_foreign_toplevel_handle_v1_set_rectangle (window->handle, wl_surface,
	                                               rect->x, rect->y,
	                                               rect->width, rect->height);
	return TRUE;
}

gboolean
xfw_window_set_minimized (XfwWindow *window, gboolean is_minimized, GError **error)
{
	return xfw_window_set_minmax (window, is_minimized, FALSE);
}

gboolean
xfw_window_set_maximized (XfwWindow *window, gboolean is_maximized, GError **error)
{
	return xfw_window_set_minmax (window, is_maximized, TRUE);
}

gboolean
xfw_window_set_fullscreen (XfwWindow *window, gboolean is_fullscreen, GError **error)
{
	if (!window->handle)
		return FALSE;
	if (is_fullscreen)
		zwlr_foreign_toplevel_handle_v1_set_fullscreen (window->handle, NULL);
	else
		zwlr_foreign_toplevel_handle_v1_unset_fullscreen (window->handle);
	return TRUE;
}

gboolean xfw_window_set_skip_pager    (XfwWindow *w, gboolean v, GError **e) { return TRUE; }
gboolean xfw_window_set_skip_tasklist (XfwWindow *w, gboolean v, GError **e) { return TRUE; }
gboolean xfw_window_set_shaded        (XfwWindow *w, gboolean v, GError **e) { return TRUE; }

#define WINDOW_IS_STATE(w, bit) (((w)->states & (bit)) != 0)

gboolean xfw_window_is_active     (XfwWindow *w) { return WINDOW_IS_STATE (w, ZWLR_STATE_ACTIVATED); }
gboolean xfw_window_is_minimized  (XfwWindow *w) { return WINDOW_IS_STATE (w, ZWLR_STATE_MINIMIZED); }
gboolean xfw_window_is_maximized  (XfwWindow *w) { return WINDOW_IS_STATE (w, ZWLR_STATE_MAXIMIZED); }
gboolean xfw_window_is_fullscreen (XfwWindow *w) { return WINDOW_IS_STATE (w, ZWLR_STATE_FULLSCREEN); }
gboolean xfw_window_is_skip_pager     (XfwWindow *w) { return FALSE; }
gboolean xfw_window_is_skip_tasklist  (XfwWindow *w) { return FALSE; }
gboolean xfw_window_is_pinned         (XfwWindow *w) { return w->sticky; }
gboolean xfw_window_is_shaded         (XfwWindow *w) { return FALSE; }
gboolean xfw_window_is_above          (XfwWindow *w) { return w->above; }
gboolean xfw_window_is_below          (XfwWindow *w) { return w->below; }
gboolean xfw_window_is_urgent         (XfwWindow *w) { return FALSE; }

gboolean
xfw_window_is_on_workspace (XfwWindow *window, XfwWorkspace *workspace)
{
	XfwWorkspace *win_ws;

	if (!window || !workspace)
		return FALSE;
	if (window->sticky)
		return TRUE;
	win_ws = xfw_window_get_workspace (window);
	return win_ws == workspace;
}

gboolean
xfw_window_is_in_viewport (XfwWindow *window, XfwWorkspace *workspace)
{
	return xfw_window_is_on_workspace (window, workspace);
}

/* ------------------------------------------------------------------ */
/* XfwApplication                                                       */
/* ------------------------------------------------------------------ */

struct _XfwApplication {
	GObject parent;

	char *class_id;
	char *name;
	GIcon *gicon;
	GList *windows; /* XfwWindow* (not owned) */
};

typedef struct {
	GObjectClass parent_class;
} XfwApplicationClass;

G_DEFINE_TYPE (XfwApplication, xfw_application, G_TYPE_OBJECT)

enum {
	PROP_APP_NAME = 1,
	N_APP_PROPERTIES
};

static void
xfw_application_get_property (GObject *object, guint prop_id,
                              GValue *value, GParamSpec *pspec)
{
	XfwApplication *app = XFW_APPLICATION (object);

	switch (prop_id)
	{
	case PROP_APP_NAME:
		g_value_set_string (value, app->name);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
		break;
	}
}

static void
xfw_application_class_init (XfwApplicationClass *klass)
{
	GObjectClass *gobject_class = G_OBJECT_CLASS (klass);

	app_signals[APP_ICON_CHANGED] =
		g_signal_new ("icon-changed", XFW_TYPE_APPLICATION, G_SIGNAL_RUN_LAST,
		              0, NULL, NULL, g_cclosure_marshal_VOID__VOID,
		              G_TYPE_NONE, 0);

	gobject_class->get_property = xfw_application_get_property;
	g_object_class_install_property (gobject_class, PROP_APP_NAME,
		g_param_spec_string ("name", NULL, NULL, NULL,
		                     G_PARAM_READABLE | G_PARAM_STATIC_STRINGS));

	gobject_class->finalize = xfw_application_finalize;
}

static void
xfw_application_init (XfwApplication *app)
{
}

static void
xfw_application_finalize (GObject *object)
{
	XfwApplication *app = XFW_APPLICATION (object);

	g_free (app->class_id);
	g_free (app->name);
	g_clear_object (&app->gicon);

	G_OBJECT_CLASS (xfw_application_parent_class)->finalize (object);
}

const gchar *
xfw_application_get_class_id (XfwApplication *app)
{
	return app->class_id;
}

const gchar *
xfw_application_get_name (XfwApplication *app)
{
	return app->name ? app->name : "";
}

GIcon *
xfw_application_get_gicon (XfwApplication *app)
{
	return app->gicon;
}

GdkPixbuf *
xfw_application_get_icon (XfwApplication *app, gint size, gint scale)
{
	return xfw_gicon_to_pixbuf (app->gicon, size * scale);
}

gboolean
xfw_application_icon_is_fallback (XfwApplication *app)
{
	return TRUE;
}

static void
xfw_application_remove_window (XfwApplication *app, XfwWindow *window)
{
	if (app == NULL)
		return;
	app->windows = g_list_remove (app->windows, window);
}

GList *
xfw_application_get_windows (XfwApplication *app)
{
	return app->windows;
}

GList *
xfw_application_get_instances (XfwApplication *app)
{
	return NULL;
}

XfwApplicationInstance *
xfw_application_get_instance (XfwApplication *app, XfwWindow *window)
{
	return NULL;
}

gint
xfw_application_instance_get_pid (XfwApplicationInstance *instance)
{
	return 0;
}

const gchar *
xfw_application_instance_get_name (XfwApplicationInstance *instance)
{
	return "";
}

GList *
xfw_application_instance_get_windows (XfwApplicationInstance *instance)
{
	return NULL;
}

/* ------------------------------------------------------------------ */
/* XfwWorkspace / Group / Manager                                       */
/* ------------------------------------------------------------------ */

struct _XfwWorkspace {
	GObject parent;
	XfwWorkspaceGroup *group;
	int x, y;          /* position in the wset workspace grid */
	char *id;
	guint number;
};

typedef struct {
	GObjectClass parent_class;
} XfwWorkspaceClass;

G_DEFINE_TYPE (XfwWorkspace, xfw_workspace, G_TYPE_OBJECT)

static void
xfw_workspace_class_init (XfwWorkspaceClass *klass)
{
	GObjectClass *gobject_class = G_OBJECT_CLASS (klass);
	gobject_class->finalize = xfw_workspace_finalize;
}

static void
xfw_workspace_init (XfwWorkspace *ws)
{
}

static void
xfw_workspace_finalize (GObject *object)
{
	XfwWorkspace *ws = XFW_WORKSPACE (object);
	g_clear_object (&ws->group);
	g_free (ws->id);
	G_OBJECT_CLASS (xfw_workspace_parent_class)->finalize (object);
}

const gchar *
xfw_workspace_get_id (XfwWorkspace *ws)
{
	return ws->id;
}

const gchar *
xfw_workspace_get_name (XfwWorkspace *ws)
{
	return NULL;
}

XfwWorkspaceCapabilities
xfw_workspace_get_capabilities (XfwWorkspace *ws)
{
	return XFW_WORKSPACE_CAPABILITIES_ACTIVATE;
}

guint
xfw_workspace_get_number (XfwWorkspace *ws)
{
	return ws->number;
}

XfwWorkspaceGroup *
xfw_workspace_get_workspace_group (XfwWorkspace *ws)
{
	return ws->group;
}

struct _XfwWorkspaceGroup {
	GObject parent;
	XfwWorkspaceManager *manager;
	GList *workspaces;
	XfwWorkspace *active;

	/* wayfire workspace-set (wset) info */
	int index;      /* wset index */
	int output_id;  /* attached output id, -1 = detached */
	char *name;
	int cur_x, cur_y; /* current workspace grid coords */
	int gw, gh;       /* workspace grid size */
};

typedef struct {
	GObjectClass parent_class;
} XfwWorkspaceGroupClass;

G_DEFINE_TYPE (XfwWorkspaceGroup, xfw_workspace_group, G_TYPE_OBJECT)

static void
xfw_workspace_group_class_init (XfwWorkspaceGroupClass *klass)
{
	GObjectClass *gobject_class = G_OBJECT_CLASS (klass);

	group_signals[GROUP_ACTIVE_WORKSPACE_CHANGED] =
		g_signal_new ("active-workspace-changed", XFW_TYPE_WORKSPACE_GROUP,
		              G_SIGNAL_RUN_LAST, 0, NULL, NULL,
		              g_cclosure_marshal_VOID__OBJECT,
		              G_TYPE_NONE, 1, XFW_TYPE_WORKSPACE);
	group_signals[GROUP_WORKSPACE_ADDED] =
		g_signal_new ("workspace-added", XFW_TYPE_WORKSPACE_GROUP,
		              G_SIGNAL_RUN_LAST, 0, NULL, NULL,
		              g_cclosure_marshal_VOID__OBJECT,
		              G_TYPE_NONE, 1, XFW_TYPE_WORKSPACE);
	group_signals[GROUP_WORKSPACE_REMOVED] =
		g_signal_new ("workspace-removed", XFW_TYPE_WORKSPACE_GROUP,
		              G_SIGNAL_RUN_LAST, 0, NULL, NULL,
		              g_cclosure_marshal_VOID__OBJECT,
		              G_TYPE_NONE, 1, XFW_TYPE_WORKSPACE);

	gobject_class->finalize = xfw_workspace_group_finalize;
}

static void
xfw_workspace_group_init (XfwWorkspaceGroup *group)
{
	group->output_id = -1;
	group->cur_x = -1;
	group->cur_y = -1;
}

static void
xfw_workspace_group_finalize (GObject *object)
{
	XfwWorkspaceGroup *group = XFW_WORKSPACE_GROUP (object);

	g_list_free (group->workspaces);
	g_clear_pointer (&group->active, g_object_unref);
	g_clear_object (&group->manager);
	g_free (group->name);

	G_OBJECT_CLASS (xfw_workspace_group_parent_class)->finalize (object);
}

XfwWorkspaceGroupCapabilities
xfw_workspace_group_get_capabilities (XfwWorkspaceGroup *group)
{
	return XFW_WORKSPACE_GROUP_CAPABILITIES_NONE;
}

guint
xfw_workspace_group_get_workspace_count (XfwWorkspaceGroup *group)
{
	return g_list_length (group->workspaces);
}

GList *
xfw_workspace_group_list_workspaces (XfwWorkspaceGroup *group)
{
	return group->workspaces;
}

XfwWorkspace *
xfw_workspace_group_get_active_workspace (XfwWorkspaceGroup *group)
{
	return group->active;
}

XfwWorkspaceManager *
xfw_workspace_group_get_workspace_manager (XfwWorkspaceGroup *group)
{
	return group->manager;
}

XfwWorkspaceState
xfw_workspace_get_state (XfwWorkspace *ws)
{
	if (ws->group && ws->group->active == ws)
		return XFW_WORKSPACE_STATE_ACTIVE;
	return XFW_WORKSPACE_STATE_NONE;
}

/* find the workspace cell at grid coords (x, y) inside a group */
static XfwWorkspace *
xfw_group_find_workspace (XfwWorkspaceGroup *group, int x, int y)
{
	GList *l;

	for (l = group->workspaces; l != NULL; l = l->next)
	{
		XfwWorkspace *ws = l->data;
		if (ws->x == x && ws->y == y)
			return ws;
	}
	return NULL;
}

XfwWorkspace *
xfw_workspace_get_neighbor (XfwWorkspace *ws, XfwDirection direction)
{
	int dx = 0, dy = 0;

	if (!ws->group)
		return NULL;
	switch (direction)
	{
	case XFW_DIRECTION_LEFT:  dx = -1; break;
	case XFW_DIRECTION_RIGHT: dx =  1; break;
	case XFW_DIRECTION_UP:    dy = -1; break;
	case XFW_DIRECTION_DOWN:  dy =  1; break;
	}
	return xfw_group_find_workspace (ws->group, ws->x + dx, ws->y + dy);
}

struct _XfwWorkspaceManager {
	GObject parent;
	GList *groups;
	GList *workspaces;
	guint next_number;
	XfwIpcConn *ipc; /* wayfire IPC query channel (borrowed) */
};

typedef struct {
	GObjectClass parent_class;
} XfwWorkspaceManagerClass;

G_DEFINE_TYPE (XfwWorkspaceManager, xfw_workspace_manager, G_TYPE_OBJECT)

static void
xfw_workspace_manager_class_init (XfwWorkspaceManagerClass *klass)
{
	GObjectClass *gobject_class = G_OBJECT_CLASS (klass);

	manager_signals[MANAGER_GROUP_CREATED] =
		g_signal_new ("workspace-group-created", XFW_TYPE_WORKSPACE_MANAGER,
		              G_SIGNAL_RUN_LAST, 0, NULL, NULL,
		              g_cclosure_marshal_VOID__OBJECT,
		              G_TYPE_NONE, 1, XFW_TYPE_WORKSPACE_GROUP);
	manager_signals[MANAGER_GROUP_DESTROYED] =
		g_signal_new ("workspace-group-destroyed", XFW_TYPE_WORKSPACE_MANAGER,
		              G_SIGNAL_RUN_LAST, 0, NULL, NULL,
		              g_cclosure_marshal_VOID__OBJECT,
		              G_TYPE_NONE, 1, XFW_TYPE_WORKSPACE_GROUP);
	manager_signals[MANAGER_WORKSPACE_CREATED] =
		g_signal_new ("workspace-created", XFW_TYPE_WORKSPACE_MANAGER,
		              G_SIGNAL_RUN_LAST, 0, NULL, NULL,
		              g_cclosure_marshal_VOID__OBJECT,
		              G_TYPE_NONE, 1, XFW_TYPE_WORKSPACE);
	manager_signals[MANAGER_WORKSPACE_DESTROYED] =
		g_signal_new ("workspace-destroyed", XFW_TYPE_WORKSPACE_MANAGER,
		              G_SIGNAL_RUN_LAST, 0, NULL, NULL,
		              g_cclosure_marshal_VOID__OBJECT,
		              G_TYPE_NONE, 1, XFW_TYPE_WORKSPACE);

	gobject_class->finalize = xfw_workspace_manager_finalize;
}

static void
xfw_workspace_manager_init (XfwWorkspaceManager *manager)
{
}

static void
xfw_workspace_manager_finalize (GObject *object)
{
	XfwWorkspaceManager *manager = XFW_WORKSPACE_MANAGER (object);

	g_list_free (manager->groups);
	g_list_free (manager->workspaces);

	G_OBJECT_CLASS (xfw_workspace_manager_parent_class)->finalize (object);
}

GList *
xfw_workspace_manager_list_workspace_groups (XfwWorkspaceManager *manager)
{
	return manager->groups;
}

GList *
xfw_workspace_manager_list_workspaces (XfwWorkspaceManager *manager)
{
	return manager->workspaces;
}

static XfwWorkspaceGroup *
xfw_manager_find_group (XfwWorkspaceManager *manager, int index)
{
	GList *l;

	for (l = manager->groups; l != NULL; l = l->next)
	{
		XfwWorkspaceGroup *group = l->data;
		if (group->index == index)
			return group;
	}
	return NULL;
}

static void
xfw_manager_remove_workspace (XfwWorkspaceManager *manager,
                              XfwWorkspaceGroup *group, XfwWorkspace *ws)
{
	manager->workspaces = g_list_remove (manager->workspaces, ws);
	group->workspaces = g_list_remove (group->workspaces, ws);
	if (group->active == ws)
		group->active = NULL;
	g_signal_emit (manager, manager_signals[MANAGER_WORKSPACE_DESTROYED], 0, ws);
	g_signal_emit (group, group_signals[GROUP_WORKSPACE_REMOVED], 0, ws);
	g_object_unref (ws);
}

static void
xfw_manager_destroy_group (XfwWorkspaceManager *manager,
                           XfwWorkspaceGroup *group)
{
	while (group->workspaces)
		xfw_manager_remove_workspace (manager, group,
	                               group->workspaces->data);
	manager->groups = g_list_remove (manager->groups, group);
	g_signal_emit (manager, manager_signals[MANAGER_GROUP_DESTROYED], 0, group);
	g_object_unref (group);
}

static XfwWorkspace *
xfw_group_add_workspace (XfwWorkspaceGroup *group, int x, int y)
{
	XfwWorkspaceManager *manager = group->manager;
	XfwWorkspace *ws = g_object_new (XFW_TYPE_WORKSPACE, NULL);

	ws->x = x;
	ws->y = y;
	ws->number = ++manager->next_number;
	ws->id = g_strdup_printf ("%u", ws->number);
	g_set_object (&ws->group, group);

	group->workspaces = g_list_append (group->workspaces, ws);
	manager->workspaces = g_list_append (manager->workspaces, ws);
	g_signal_emit (manager, manager_signals[MANAGER_WORKSPACE_CREATED], 0, ws);
	g_signal_emit (group, group_signals[GROUP_WORKSPACE_ADDED], 0, ws);
	return ws;
}

static void
xfw_group_populate (XfwWorkspaceGroup *group)
{
	int x, y;

	for (y = 0; y < group->gh; y++)
		for (x = 0; x < group->gw; x++)
			xfw_group_add_workspace (group, x, y);
}

static gint
xfw_group_index_compare (gconstpointer a, gconstpointer b)
{
	const XfwWorkspaceGroup *ga = *(XfwWorkspaceGroup * const *) a;
	const XfwWorkspaceGroup *gb = *(XfwWorkspaceGroup * const *) b;
	return ga->index - gb->index;
}

/* desired wset info parsed from window-rules/list-wsets */
typedef struct {
	int index;
	int output_id;
	char *name;
	int cx, cy, gw, gh;
} WsetInfo;

static void
wset_info_free (WsetInfo *info)
{
	g_free (info->name);
	g_free (info);
}

static WsetInfo *
wset_info_from_json (Json *obj)
{
	WsetInfo *info;
	Json *ws;

	info = g_new0 (WsetInfo, 1);
	info->index = (int) json_get_int (obj, "index", -1);
	info->output_id = (int) json_get_int (obj, "output-id", -1);
	info->name = g_strdup (json_get_str (obj, "name", NULL));
	ws = json_get_obj (obj, "workspace");
	if (ws)
	{
		info->cx = (int) json_get_int (ws, "x", 0);
		info->cy = (int) json_get_int (ws, "y", 0);
		info->gw = (int) json_get_int (ws, "grid_width", 1);
		info->gh = (int) json_get_int (ws, "grid_height", 1);
	}
	else
	{
		info->gw = 1;
		info->gh = 1;
	}
	if (info->gw < 1) info->gw = 1;
	if (info->gh < 1) info->gh = 1;
	return info;
}

static void
xfw_manager_set_active (XfwWorkspaceManager *manager,
                        XfwWorkspaceGroup *group, int x, int y)
{
	XfwWorkspace *ws;

	if (x < 0 || y < 0 || x >= group->gw || y >= group->gh)
		return;
	ws = xfw_group_find_workspace (group, x, y);
	if (!ws || group->active == ws)
		return;
	group->active = ws;
	g_signal_emit (group, group_signals[GROUP_ACTIVE_WORKSPACE_CHANGED],
	               0, ws);
	(void) manager;
}

/* Reconcile the workspace group/workspace objects with the wsets
 * reported by wayfire IPC. Called on IPC events (debounced). */
static void
xfw_manager_sync (XfwWorkspaceManager *manager, Json *wsets)
{
	GPtrArray *desired;
	GList *l;
	gsize i;

	if (!wsets || wsets->type != JSON_ARR)
		return;

	desired = g_ptr_array_new_with_free_func ((GDestroyNotify) wset_info_free);
	for (i = 0; i < json_arr_len (wsets); i++)
	{
		Json *item = json_arr_get (wsets, i);
		if (item && item->type == JSON_OBJ)
			g_ptr_array_add (desired, wset_info_from_json (item));
	}

	/* destroy groups that disappeared */
	for (l = manager->groups; l != NULL;)
	{
		XfwWorkspaceGroup *group = l->data;
		GList *next = l->next;
		gboolean found = FALSE;

		for (i = 0; i < desired->len; i++)
		{
			WsetInfo *info = g_ptr_array_index (desired, i);
			if (info->index == group->index)
			{
				found = TRUE;
				break;
			}
		}
		if (!found)
			xfw_manager_destroy_group (manager, group);
		l = next;
	}

	/* create or update groups */
	for (i = 0; i < desired->len; i++)
	{
		WsetInfo *info = g_ptr_array_index (desired, i);
		XfwWorkspaceGroup *group = xfw_manager_find_group (manager,
		                                                info->index);
		gboolean dims_changed = FALSE;

		if (!group)
		{
			group = g_object_new (XFW_TYPE_WORKSPACE_GROUP, NULL);
			g_set_object (&group->manager, manager);
			group->index = info->index;
			manager->groups = g_list_append (manager->groups, group);
			g_signal_emit (manager,
			               manager_signals[MANAGER_GROUP_CREATED], 0, group);
		}
		else if (group->gw != info->gw || group->gh != info->gh)
		{
			dims_changed = TRUE;
		}

		g_free (group->name);
		group->name = g_strdup (info->name);
		group->output_id = info->output_id;
		group->cur_x = info->cx;
		group->cur_y = info->cy;

		if (!group->workspaces || dims_changed)
		{
			while (group->workspaces)
				xfw_manager_remove_workspace (manager, group,
				                           group->workspaces->data);
			group->gw = info->gw;
			group->gh = info->gh;
			xfw_group_populate (group);
		}

		/* update current workspace (active cell) */
		xfw_manager_set_active (manager, group, info->cx, info->cy);
	}

	/* keep groups sorted by wset index and workspaces in grid order */
	manager->groups = g_list_sort (manager->groups,
	                               xfw_group_index_compare);
	g_list_free (manager->workspaces);
	manager->workspaces = NULL;
	for (l = manager->groups; l != NULL; l = l->next)
	{
		XfwWorkspaceGroup *group = l->data;
		GList *wl;
		for (wl = group->workspaces; wl != NULL; wl = wl->next)
			manager->workspaces = g_list_append (manager->workspaces,
			                                     wl->data);
	}

	g_ptr_array_unref (desired);
}

void
xfw_workspace_activate_async (XfwWorkspace *ws,
                              GCancellable *cancellable,
                              GAsyncReadyCallback callback,
                              gpointer user_data)
{
	XfwWorkspaceGroup *group = ws->group;
	XfwWorkspaceManager *manager = group ? group->manager : NULL;
	XfwIpcConn *conn = manager ? manager->ipc : NULL;
	g_autofree char *params = NULL;

	if (!group || !manager || !conn)
	{
		complete_error_idle (ws ? G_OBJECT (ws) : NULL, callback, user_data,
			g_error_new (G_IO_ERROR, G_IO_ERROR_NOT_SUPPORTED,
			             "No workspace IPC available"));
		return;
	}
	if (group->output_id < 0)
	{
		complete_error_idle (G_OBJECT (ws), callback, user_data,
			g_error_new (G_IO_ERROR, G_IO_ERROR_FAILED,
			             "Workspace is not attached to an output"));
		return;
	}

	params = g_strdup_printf ("{\"x\":%d,\"y\":%d,\"output-id\":%d}",
	                          ws->x, ws->y, group->output_id);
	xfw_ipc_query_async (conn, "vswitch/set-workspace", params, NULL,
	                     G_OBJECT (ws), cancellable, callback, user_data);
}

gboolean
xfw_workspace_activate_async_finish (GAsyncResult *res, GError **error)
{
	return xfw_ipc_call_async_finish (res, error);
}

/* ------------------------------------------------------------------ */
/* XfwScreen                                                            */
/* ------------------------------------------------------------------ */

struct _XfwScreen {
	GObject parent;

	struct wl_display *wl_display; /* borrowed from GDK */
	struct wl_registry *registry;
	struct zwlr_foreign_toplevel_manager_v1 *toplevel_manager;
	struct wl_seat *wl_seat;

	GList *windows; /* XfwWindow* (owned) */
	XfwWindow *active_window; /* not owned */
	XfwWorkspaceManager *workspace_manager;
	GHashTable *apps; /* app_id -> XfwApplication* */

	/* wayfire JSON IPC (workspaces, view tracking, show-desktop) */
	XfwIpcConn ipc_query;
	XfwIpcConn ipc_events;
	gboolean ipc_up;
	gboolean show_desktop;
	char *keyboard_layout;
	char **keyboard_layouts;
	guint keyboard_layout_index;
	guint ipc_refresh_idle;
	guint ipc_sync_idle;
};

typedef struct {
	GObjectClass parent_class;
} XfwScreenClass;

G_DEFINE_TYPE (XfwScreen, xfw_screen, G_TYPE_OBJECT)

static XfwScreen *default_screen = NULL;

static void
registry_global (void *data, struct wl_registry *registry, uint32_t name,
                 const char *interface, uint32_t version)
{
	XfwScreen *screen = data;

	if (strcmp (interface, zwlr_foreign_toplevel_manager_v1_interface.name) == 0)
	{
		screen->toplevel_manager = wl_registry_bind (
			registry, name, &zwlr_foreign_toplevel_manager_v1_interface,
			MIN (version, 3));
	}
	else if (strcmp (interface, wl_seat_interface.name) == 0 &&
	         screen->wl_seat == NULL)
	{
		screen->wl_seat = wl_registry_bind (registry, name,
		                                     &wl_seat_interface, 1);
	}
}

static void
registry_global_remove (void *data, struct wl_registry *registry, uint32_t name)
{
}

static const struct wl_registry_listener registry_listener = {
	.global = registry_global,
	.global_remove = registry_global_remove,
};

static void
screen_state_changed_cb (XfwWindow *window, guint changed, guint new_state,
                         XfwScreen *screen)
{
	if (changed & XFW_WINDOW_STATE_ACTIVE)
		xfw_screen_update_active (screen);
}

static void
toplevel_manager_toplevel (void *data,
                            struct zwlr_foreign_toplevel_manager_v1 *manager,
                            struct zwlr_foreign_toplevel_handle_v1 *handle)
{
	XfwScreen *screen = data;
	XfwWindow *window;

	window = g_object_new (XFW_TYPE_WINDOW, NULL);
	window->handle = handle;
	window->screen = screen;
	zwlr_foreign_toplevel_handle_v1_add_listener (handle, &handle_listener,
	                                              window);
	g_signal_connect (window, "state-changed",
	                  G_CALLBACK (screen_state_changed_cb), screen);

	xfw_screen_add_window (screen, window);
}

static void
toplevel_manager_finished (void *data,
                           struct zwlr_foreign_toplevel_manager_v1 *manager)
{
}

static const struct zwlr_foreign_toplevel_manager_v1_listener
	toplevel_manager_listener = {
		.toplevel = toplevel_manager_toplevel,
		.finished = toplevel_manager_finished,
	};

static void
xfw_screen_add_window (XfwScreen *screen, XfwWindow *window)
{
	screen->windows = g_list_append (screen->windows, window);
	g_signal_emit (screen, screen_signals[SCREEN_WINDOW_OPENED], 0, window);
	/* let the IPC view sync pick up the new toplevel */
	xfw_screen_ipc_schedule_sync (screen);
}

static void
xfw_screen_remove_window (XfwScreen *screen, XfwWindow *window)
{
	if (g_list_find (screen->windows, window) == NULL)
		return;

	screen->windows = g_list_remove (screen->windows, window);
	xfw_screen_update_active (screen);
	g_signal_emit (screen, screen_signals[SCREEN_WINDOW_CLOSED], 0, window);
	g_object_unref (window);
}

static void
xfw_screen_update_active (XfwScreen *screen)
{
	XfwWindow *new_active = NULL;
	XfwWindow *previous;
	GList *l;

	for (l = screen->windows; l != NULL; l = l->next)
	{
		XfwWindow *w = l->data;
		if (xfw_window_is_active (w))
		{
			new_active = w;
			break;
		}
	}

	if (new_active == screen->active_window)
		return;

	previous = screen->active_window;
	screen->active_window = new_active;
	g_signal_emit (screen, screen_signals[SCREEN_ACTIVE_WINDOW_CHANGED], 0,
	               previous);
}

static XfwApplication *
screen_get_app_for_id (XfwScreen *screen, const char *app_id)
{
	XfwApplication *app;
	g_autoptr (GAppInfo) info = NULL;
	g_autofree char *desktop_id = NULL;

	if (!app_id || !*app_id)
		return NULL;

	app = g_hash_table_lookup (screen->apps, app_id);
	if (app)
		return app;

	app = g_object_new (XFW_TYPE_APPLICATION, NULL);
	app->class_id = g_strdup (app_id);

	info = (GAppInfo *) g_desktop_app_info_new (app_id);
	if (!info)
	{
		desktop_id = g_strconcat (app_id, ".desktop", NULL);
		info = (GAppInfo *) g_desktop_app_info_new (desktop_id);
	}
	if (info)
	{
		const char *name = g_app_info_get_name (info);
		GIcon *icon;

		if (name)
			app->name = g_strdup (name);
		icon = g_app_info_get_icon (info);
		if (icon)
			g_set_object (&app->gicon, icon);
	}
	if (!app->name)
		app->name = g_strdup (app_id);
	if (!app->gicon)
		app->gicon = g_themed_icon_new ("application-x-executable");

	g_hash_table_insert (screen->apps, app->class_id, app);
	g_object_notify (G_OBJECT (app), "name");
	return app;
}

static void
xfw_screen_set_window_app_id (XfwScreen *screen, XfwWindow *window,
                              const char *app_id)
{
	XfwApplication *app = screen_get_app_for_id (screen, app_id);

	if (window->app == app)
		return;

	if (window->app)
		window->app->windows = g_list_remove (window->app->windows, window);

	g_set_object (&window->app, app);
	if (app)
	{
		app->windows = g_list_append (app->windows, window);
		g_signal_emit (app, app_signals[APP_ICON_CHANGED], 0);
	}
}

static void
xfw_screen_get_property (GObject *object, guint prop_id,
                         GValue *value, GParamSpec *pspec)
{
	XfwScreen *screen = XFW_SCREEN (object);

	switch (prop_id)
	{
	case PROP_SCREEN_SHOW_DESKTOP:
		g_value_set_boolean (value, screen->show_desktop);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
		break;
	}
}

static void
xfw_screen_class_init (XfwScreenClass *klass)
{
	GObjectClass *gobject_class = G_OBJECT_CLASS (klass);

	screen_signals[SCREEN_WINDOW_OPENED] =
		g_signal_new ("window-opened", XFW_TYPE_SCREEN, G_SIGNAL_RUN_LAST,
		              0, NULL, NULL, g_cclosure_marshal_VOID__OBJECT,
		              G_TYPE_NONE, 1, XFW_TYPE_WINDOW);
	screen_signals[SCREEN_WINDOW_CLOSED] =
		g_signal_new ("window-closed", XFW_TYPE_SCREEN, G_SIGNAL_RUN_LAST,
		              0, NULL, NULL, g_cclosure_marshal_VOID__OBJECT,
		              G_TYPE_NONE, 1, XFW_TYPE_WINDOW);
	screen_signals[SCREEN_ACTIVE_WINDOW_CHANGED] =
		g_signal_new ("active-window-changed", XFW_TYPE_SCREEN,
		              G_SIGNAL_RUN_LAST, 0, NULL, NULL,
		              g_cclosure_marshal_VOID__OBJECT,
		              G_TYPE_NONE, 1, XFW_TYPE_WINDOW);
	screen_signals[SCREEN_KEYBOARD_LAYOUT_CHANGED] =
		g_signal_new ("keyboard-layout-changed", XFW_TYPE_SCREEN,
		              G_SIGNAL_RUN_LAST, 0, NULL, NULL,
		              g_cclosure_marshal_VOID__VOID, G_TYPE_NONE, 0);

	gobject_class->get_property = xfw_screen_get_property;
	g_object_class_install_property (gobject_class, PROP_SCREEN_SHOW_DESKTOP,
		g_param_spec_boolean ("show-desktop", NULL, NULL, FALSE,
		                      G_PARAM_READABLE | G_PARAM_STATIC_STRINGS));

	gobject_class->finalize = xfw_screen_finalize;
}

static void
xfw_screen_init (XfwScreen *screen)
{
	screen->apps = g_hash_table_new_full (g_str_hash, g_str_equal,
	                                      NULL, g_object_unref);
	screen->ipc_query.fd = -1;
	screen->ipc_events.fd = -1;
	g_mutex_init (&screen->ipc_query.io_mutex);
	g_mutex_init (&screen->ipc_events.io_mutex);
}

static void
xfw_screen_finalize (GObject *object)
{
	XfwScreen *screen = XFW_SCREEN (object);

	if (screen->ipc_refresh_idle)
		g_source_remove (screen->ipc_refresh_idle);
	if (screen->ipc_sync_idle)
		g_source_remove (screen->ipc_sync_idle);
	ipc_conn_close (&screen->ipc_events);
	ipc_conn_close (&screen->ipc_query);
	g_free (screen->ipc_events.path);
	g_free (screen->ipc_query.path);
	g_mutex_clear (&screen->ipc_events.io_mutex);
	g_mutex_clear (&screen->ipc_query.io_mutex);

	g_list_free_full (screen->windows, g_object_unref);
	g_hash_table_destroy (screen->apps);
	g_clear_object (&screen->workspace_manager);
	g_free (screen->keyboard_layout);
	g_strfreev (screen->keyboard_layouts);

	if (screen->toplevel_manager)
		zwlr_foreign_toplevel_manager_v1_destroy (screen->toplevel_manager);
	if (screen->wl_seat)
		wl_seat_destroy (screen->wl_seat);
	if (screen->registry)
		wl_registry_destroy (screen->registry);
	/* wl_display is owned by GDK: do not disconnect it */

	G_OBJECT_CLASS (xfw_screen_parent_class)->finalize (object);
}

/* ------------------------------------------------------------------ */
/* wayfire IPC integration                                              */
/* ------------------------------------------------------------------ */

static gboolean
xfw_screen_ipc_refresh_idle (gpointer data)
{
	XfwScreen *screen = data;

	screen->ipc_refresh_idle = 0;
	xfw_screen_ipc_refresh_async (screen);
	return G_SOURCE_REMOVE;
}

static gboolean
xfw_screen_ipc_sync_idle (gpointer data)
{
	XfwScreen *screen = data;

	screen->ipc_sync_idle = 0;
	xfw_screen_sync_views_async (screen);
	return G_SOURCE_REMOVE;
}

static void
xfw_screen_ipc_schedule_refresh (XfwScreen *screen)
{
	if (!screen->ipc_up || screen->ipc_refresh_idle)
		return;
	screen->ipc_refresh_idle =
		g_idle_add (xfw_screen_ipc_refresh_idle, screen);
}

static void
xfw_screen_ipc_schedule_sync (XfwScreen *screen)
{
	if (!screen->ipc_up || screen->ipc_sync_idle)
		return;
	screen->ipc_sync_idle =
		g_idle_add (xfw_screen_ipc_sync_idle, screen);
}

/* refresh workspace groups from window-rules/list-wsets, then
 * re-sync window->view mapping.  The IPC round-trip runs in a worker
 * thread; the main loop is not blocked. */
static void
xfw_screen_ipc_refresh_async (XfwScreen *screen)
{
	if (!screen->ipc_up || !screen->workspace_manager)
		return;
	xfw_ipc_query_async (&screen->ipc_query, "window-rules/list-wsets",
	                     NULL, NULL, G_OBJECT (screen), NULL,
	                     xfw_screen_ipc_refresh_async_finish, screen);
}

static void
xfw_screen_ipc_refresh_async_finish (GObject *source, GAsyncResult *res,
                                     gpointer user_data)
{
	XfwScreen *screen = XFW_SCREEN (user_data);
	GError *error = NULL;
	Json *resp = xfw_ipc_query_async_finish (res, &error);

	(void) source;
	if (error)
		g_clear_error (&error);
	if (resp)
	{
		xfw_manager_sync (screen->workspace_manager, resp);
		json_free (resp);
	}
	xfw_screen_sync_views_async (screen);
}

/* wayfire reports "nil" for missing app-ids; normalize to NULL */
static const char *
xfw_ipc_norm_app_id (const char *app_id)
{
	if (!app_id || !*app_id || strcmp (app_id, "nil") == 0)
		return NULL;
	return app_id;
}

static gboolean
xfw_window_matches_view (XfwWindow *window, const char *app_id,
                         const char *title)
{
	const char *w_app = window->app_id;

	if (w_app && (!app_id || strcmp (w_app, app_id) != 0))
		return FALSE;
	if (!w_app && app_id)
		return FALSE;
	return g_strcmp0 (window->title, title) == 0;
}

/* find the XfwWindow for a wayfire view: by view id first, then by
 * app-id+title among windows not yet matched */
static XfwWindow *
xfw_screen_find_window_for_view (XfwScreen *screen, gint64 view_id,
                                 const char *app_id, const char *title)
{
	GList *l;
	XfwWindow *fallback = NULL;

	for (l = screen->windows; l != NULL; l = l->next)
	{
		XfwWindow *w = l->data;

		if (view_id >= 0 && w->view_id == view_id)
			return w;
		if (w->view_id < 0 && fallback == NULL &&
		    xfw_window_matches_view (w, app_id, title))
			fallback = w;
	}
	return fallback;
}

/* match XfwWindows to wayfire views from window-rules/list-views so
 * that per-window workspace coords, sticky and stacking flags are
 * known for IPC calls (vswitch/send-view, wm-actions/) */
static void
xfw_screen_sync_views_async (XfwScreen *screen)
{
	if (!screen->ipc_up)
		return;
	xfw_ipc_query_async (&screen->ipc_query, "window-rules/list-views",
	                     NULL, NULL, G_OBJECT (screen), NULL,
	                     xfw_screen_sync_views_async_finish, screen);
}

static void
xfw_screen_sync_views_async_finish (GObject *source, GAsyncResult *res,
                                    gpointer user_data)
{
	XfwScreen *screen = XFW_SCREEN (user_data);
	GError *error = NULL;
	Json *views = xfw_ipc_query_async_finish (res, &error);
	GHashTable *seen; /* gint64 view ids present in the list */
	GList *l;
	gsize i;

	(void) source;
	if (error)
	{
		g_clear_error (&error);
		return;
	}
	if (!views || views->type != JSON_ARR)
	{
		json_free (views);
		return;
	}

	seen = g_hash_table_new (g_direct_hash, g_direct_equal);
	for (i = 0; i < json_arr_len (views); i++)
	{
		Json *v = json_arr_get (views, i);
		const char *role;
		const char *app_id;
		const char *title;
		gint64 vid;
		gint wset;
		XfwWindow *w;
		XfwWorkspaceGroup *group;

		if (!v || v->type != JSON_OBJ)
			continue;
		role = json_get_str (v, "role", "");
		if (strcmp (role, "toplevel") != 0)
			continue;
		vid = (gint64) json_get_int (v, "id", -1);
		if (vid < 0)
			continue;
		g_hash_table_add (seen, GINT_TO_POINTER ((gint) vid));

		app_id = xfw_ipc_norm_app_id (json_get_str (v, "app-id", NULL));
		title = json_get_str (v, "title", NULL);
		wset = (gint) json_get_int (v, "wset-index", -1);
		w = xfw_screen_find_window_for_view (screen, vid, app_id, title);
		if (!w)
			continue;

		w->view_id = vid;
		w->ws_wset = wset;
		w->sticky = json_get_bool (v, "sticky", w->sticky);
		w->above = json_get_bool (v, "always-on-top", w->above);
		w->below = json_get_bool (v, "always-on-bottom", w->below);

		/* first match: assume the view sits on the current
		 * workspace of its wset until a view-workspace-changed
		 * event tells us otherwise */
		if (w->ws_x < 0 && screen->workspace_manager)
		{
			group = xfw_manager_find_group (screen->workspace_manager,
			                                wset);
			if (!group && screen->workspace_manager->groups)
				group = screen->workspace_manager->groups->data;
			if (group && group->active)
			{
				w->ws_x = group->active->x;
				w->ws_y = group->active->y;
			}
		}
	}

	/* drop view ids that no longer exist */
	for (l = screen->windows; l != NULL; l = l->next)
	{
		XfwWindow *w = l->data;
		if (w->view_id >= 0 &&
		    !g_hash_table_contains (seen,
		            GINT_TO_POINTER ((gint) w->view_id)))
			w->view_id = -1;
	}

	g_hash_table_destroy (seen);
	json_free (views);
}

static void
xfw_screen_on_view_workspace_changed (XfwScreen *screen, Json *event)
{
	Json *view = json_get_obj (event, "view");
	Json *to = json_get_obj (event, "to");
	gint64 vid;
	int x, y;
	gint wset;
	const char *app_id;
	const char *title;
	XfwWindow *w;

	if (!view)
		return;
	vid = (gint64) json_get_int (view, "id", -1);
	x = to ? (int) json_get_int (to, "x", -1) : -1;
	y = to ? (int) json_get_int (to, "y", -1) : -1;
	wset = (gint) json_get_int (view, "wset-index", -1);
	app_id = xfw_ipc_norm_app_id (json_get_str (view, "app-id", NULL));
	title = json_get_str (view, "title", NULL);

	w = xfw_screen_find_window_for_view (screen, vid, app_id, title);
	if (!w)
		return;
	if (vid >= 0)
		w->view_id = vid;
	w->ws_wset = wset;
	if (x >= 0 && y >= 0)
	{
		w->ws_x = x;
		w->ws_y = y;
	}
}

static void
xfw_screen_update_keyboard_layout (XfwScreen *screen, Json *state)
{
	Json *possible_layouts;
	gsize n_layouts;
	gchar **layouts;
	const gchar *layout;
	gint64 layout_index;
	gboolean changed;
	gsize i;

	if (!state || state->type != JSON_OBJ)
		return;

	possible_layouts = json_obj_get (state, "possible-layouts");
	if (!possible_layouts || possible_layouts->type != JSON_ARR)
		return;

	n_layouts = json_arr_len (possible_layouts);
	layout_index = json_get_int (state, "layout-index", 0);
	if (layout_index < 0 || (n_layouts > 0 && (guint64) layout_index >= n_layouts))
		return;

	layouts = g_new0 (gchar *, n_layouts + 1);
	for (i = 0; i < n_layouts; i++)
	{
		Json *item = json_arr_get (possible_layouts, i);
		if (!item || item->type != JSON_STR || !item->str)
		{
			g_strfreev (layouts);
			return;
		}
		layouts[i] = g_strdup (item->str);
	}

	layout = json_get_str (state, "layout", "unknown");
	changed = g_strcmp0 (screen->keyboard_layout, layout) != 0 ||
	          screen->keyboard_layout_index != (guint) layout_index;
	if (!changed && screen->keyboard_layouts)
	{
		for (i = 0; i < n_layouts; i++)
			if (g_strcmp0 (screen->keyboard_layouts[i], layouts[i]) != 0)
				changed = TRUE;
		changed |= g_strv_length (screen->keyboard_layouts) != n_layouts;
	}
	else if (!screen->keyboard_layouts)
	{
		changed = TRUE;
	}

	g_free (screen->keyboard_layout);
	g_strfreev (screen->keyboard_layouts);
	screen->keyboard_layout = g_strdup (layout);
	screen->keyboard_layouts = layouts;
	screen->keyboard_layout_index = (guint) layout_index;

	if (changed)
		g_signal_emit (screen, screen_signals[SCREEN_KEYBOARD_LAYOUT_CHANGED], 0);
}

static void
xfw_screen_keyboard_state_async_finish (GObject *source, GAsyncResult *res,
                                        gpointer user_data)
{
	XfwScreen *screen = XFW_SCREEN (user_data);
	GError *error = NULL;
	Json *state = xfw_ipc_query_async_finish (res, &error);

	(void) source;
	if (error)
	{
		g_clear_error (&error);
		return;
	}
	if (state && state->type == JSON_OBJ)
		xfw_screen_update_keyboard_layout (screen, state);
	json_free (state);
}

static void
xfw_screen_query_keyboard_state (XfwScreen *screen)
{
	xfw_ipc_query_async (&screen->ipc_query, "wayfire/get-keyboard-state",
	                     NULL, NULL, G_OBJECT (screen), NULL,
	                     xfw_screen_keyboard_state_async_finish, screen);
}

static void
xfw_screen_ipc_event (XfwScreen *screen, Json *event)
{
	const char *name = json_get_str (event, "event", "");

	if (strcmp (name, "view-workspace-changed") == 0)
		xfw_screen_on_view_workspace_changed (screen, event);
	else if (strcmp (name, "keyboard-modifier-state-changed") == 0)
		xfw_screen_update_keyboard_layout (screen, json_get_obj (event, "state"));
	else if (strcmp (name, "wset-workspace-changed") == 0 ||
	         strcmp (name, "output-wset-changed") == 0 ||
	         strcmp (name, "output-added") == 0 ||
	         strcmp (name, "output-removed") == 0 ||
	         strcmp (name, "output-layout-changed") == 0)
		xfw_screen_ipc_schedule_refresh (screen);
	/* view-mapped/unmapped/set-output/wset-changed: window lifecycle
	 * is already driven by the foreign-toplevel protocol */

	json_free (event);
}

/* connect to the wayfire IPC socket and populate the workspace
 * manager; returns without a manager when IPC is unavailable */
static void
xfw_screen_ipc_init (XfwScreen *screen)
{
	g_autofree char *path = NULL;

	path = xfw_ipc_socket_path ();
	if (!path)
		return;

	if (!ipc_conn_open (&screen->ipc_query, path))
		return;
	if (!ipc_conn_open (&screen->ipc_events, path))
	{
		ipc_conn_close (&screen->ipc_query);
		return;
	}
	screen->ipc_events.owner = screen;
	/* the event channel is drained from a GIO watch; it must be
	 * non-blocking or read_chars stalls the main loop */
	fcntl (screen->ipc_events.fd, F_SETFL,
	       fcntl (screen->ipc_events.fd, F_GETFL) | O_NONBLOCK);
	if (!ipc_conn_send_watch (&screen->ipc_events))
	{
		ipc_conn_close (&screen->ipc_events);
		ipc_conn_close (&screen->ipc_query);
		return;
	}
	screen->ipc_events.watch_id =
		g_io_add_watch (screen->ipc_events.channel, G_IO_IN,
		                ipc_events_readable, &screen->ipc_events);

	screen->workspace_manager =
		g_object_new (XFW_TYPE_WORKSPACE_MANAGER, NULL);
	screen->workspace_manager->ipc = &screen->ipc_query;
	screen->ipc_up = TRUE;

	xfw_screen_ipc_refresh_async (screen);
	xfw_screen_query_keyboard_state (screen);
}

/* fallback for compositors without wayfire IPC: a single
 * always-active workspace so the applets still work */
static void
xfw_screen_create_dummy_workspace (XfwScreen *screen)
{
	XfwWorkspaceGroup *group;
	XfwWorkspace *ws;
	XfwWorkspaceManager *manager;

	manager = g_object_new (XFW_TYPE_WORKSPACE_MANAGER, NULL);
	screen->workspace_manager = manager;

	group = g_object_new (XFW_TYPE_WORKSPACE_GROUP, NULL);
	g_set_object (&group->manager, manager);
	manager->groups = g_list_append (manager->groups, group);

	ws = g_object_new (XFW_TYPE_WORKSPACE, NULL);
	ws->x = 0;
	ws->y = 0;
	ws->number = 1;
	ws->id = g_strdup ("1");
	g_set_object (&ws->group, group);
	group->workspaces = g_list_append (group->workspaces, ws);
	manager->workspaces = g_list_append (manager->workspaces, ws);
	group->active = ws;
}

XfwScreen *
xfw_screen_get_default (void)
{
	GdkDisplay *display;
	struct wl_display *wl_display;

	if (default_screen)
		return g_object_ref (default_screen);

	display = gdk_display_get_default ();
	if (!display || !GDK_IS_WAYLAND_DISPLAY (display))
		return NULL;

	wl_display = gdk_wayland_display_get_wl_display (display);
	if (!wl_display)
		return NULL;

	default_screen = g_object_new (XFW_TYPE_SCREEN, NULL);
	default_screen->wl_display = wl_display;
	default_screen->registry = wl_display_get_registry (wl_display);
	wl_registry_add_listener (default_screen->registry, &registry_listener,
	                          default_screen);
	wl_display_roundtrip (wl_display);

	if (default_screen->toplevel_manager == NULL)
	{
		/* compositor lacks wlr-foreign-toplevel-management:
		 * report as unsupported */
		g_object_unref (default_screen);
		default_screen = NULL;
		return NULL;
	}

	zwlr_foreign_toplevel_manager_v1_add_listener (
		default_screen->toplevel_manager, &toplevel_manager_listener,
		default_screen);
	wl_display_roundtrip (wl_display);

	/* wayfire workspace state lives behind its JSON IPC socket
	 * (ipc + ipc-rules plugins); fall back to a single dummy
	 * workspace when unavailable */
	xfw_screen_ipc_init (default_screen);
	if (default_screen->workspace_manager == NULL)
		xfw_screen_create_dummy_workspace (default_screen);

	return g_object_ref (default_screen);
}

GList *
xfw_screen_get_windows (XfwScreen *screen)
{
	return screen->windows;
}

GList *
xfw_screen_get_windows_stacked (XfwScreen *screen)
{
	return screen->windows;
}

XfwWindow *
xfw_screen_get_active_window (XfwScreen *screen)
{
	return screen->active_window;
}

XfwWorkspaceManager *
xfw_screen_get_workspace_manager (XfwScreen *screen)
{
	return screen->workspace_manager;
}

GList *
xfw_screen_get_seats (XfwScreen *screen)
{
	return NULL;
}

GList *
xfw_screen_get_monitors (XfwScreen *screen)
{
	return NULL;
}

gboolean
xfw_screen_get_show_desktop (XfwScreen *screen)
{
	return screen->show_desktop;
}

const gchar *
xfw_screen_get_keyboard_layout (XfwScreen *screen)
{
	return screen->keyboard_layout;
}

guint
xfw_screen_get_keyboard_layout_count (XfwScreen *screen)
{
	return screen->keyboard_layouts ? g_strv_length (screen->keyboard_layouts) : 0;
}

const gchar *
xfw_screen_get_keyboard_layout_at (XfwScreen *screen, guint index)
{
	if (!screen->keyboard_layouts || index >= g_strv_length (screen->keyboard_layouts))
		return NULL;

	return screen->keyboard_layouts[index];
}

void
xfw_screen_set_keyboard_layout_async (XfwScreen *screen, guint index,
                                      GCancellable *cancellable,
                                      GAsyncReadyCallback callback,
                                      gpointer user_data)
{
	g_autofree gchar *params = NULL;

	if (!screen->ipc_up)
	{
		complete_error_idle (G_OBJECT (screen), callback, user_data,
			g_error_new (G_IO_ERROR, G_IO_ERROR_NOT_SUPPORTED,
			             "No wayfire IPC available"));
		return;
	}
	if (index >= xfw_screen_get_keyboard_layout_count (screen))
	{
		complete_error_idle (G_OBJECT (screen), callback, user_data,
			g_error_new (G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
			             "Keyboard layout index is out of range"));
		return;
	}

	params = g_strdup_printf ("{\"layout-index\":%u}", index);
	xfw_ipc_query_async (&screen->ipc_query, "wayfire/set-keyboard-state",
	                     params, NULL, G_OBJECT (screen), cancellable,
	                     callback, user_data);
}

gboolean
xfw_screen_set_keyboard_layout_async_finish (GAsyncResult *res, GError **error)
{
	return xfw_ipc_call_async_finish (res, error);
}

void
xfw_screen_set_show_desktop_async (XfwScreen *screen, gboolean show,
                                   GCancellable *cancellable,
                                   GAsyncReadyCallback callback,
                                   gpointer user_data)
{
	if (!screen->ipc_up)
	{
		complete_error_idle (G_OBJECT (screen), callback, user_data,
			g_error_new (G_IO_ERROR, G_IO_ERROR_NOT_SUPPORTED,
			             "No wayfire IPC available"));
		return;
	}
	if (show == screen->show_desktop)
	{
		complete_success_idle (G_OBJECT (screen), callback, user_data);
		return;
	}

	screen->show_desktop = show;
	g_object_notify (G_OBJECT (screen), "show-desktop");
	xfw_ipc_query_async (&screen->ipc_query,
	                     "wm-actions/toggle_showdesktop", NULL,
	                     NULL, G_OBJECT (screen),
	                     cancellable, callback, user_data);
}

gboolean
	xfw_screen_set_show_desktop_async_finish (GAsyncResult *res, GError **error)
{
	return xfw_ipc_call_async_finish (res, error);
}

gboolean
xfw_window_activate (XfwWindow *window, XfwSeat *seat, guint64 event_timestamp, GError **error)
{
	struct wl_seat *wl_seat = window->screen ? window->screen->wl_seat : NULL;

	if (!window->handle || !wl_seat)
		return FALSE;

	zwlr_foreign_toplevel_handle_v1_activate (window->handle, wl_seat);
	return TRUE;
}

/* defined after all types are complete */
GIcon *
xfw_window_get_gicon (XfwWindow *window)
{
	if (window->app && window->app->gicon)
		return window->app->gicon;
	return g_themed_icon_new ("unknown");
}

static int
xfw_ws_grid_x (XfwWorkspace *ws)
{
	return ws->x;
}

static int
xfw_ws_grid_y (XfwWorkspace *ws)
{
	return ws->y;
}

static int
xfw_ws_group_index (XfwWorkspaceGroup *group)
{
	return group ? group->index : -1;
}

/* run an IPC call on a window's wayfire connection; the round-trip
 * happens in a worker thread, never on the GTK main loop */
static void
xfw_window_ipc_call_async (XfwWindow *window, const char *method,
                           const char *params, GCancellable *cancellable,
                           GAsyncReadyCallback callback, gpointer user_data)
{
	XfwIpcConn *conn = NULL;

	if (window->screen && window->screen->workspace_manager)
		conn = window->screen->workspace_manager->ipc;
	xfw_ipc_query_async (conn, method, params, NULL,
	                     window ? G_OBJECT (window) : NULL,
	                     cancellable, callback, user_data);
}

void
xfw_window_move_to_workspace_async (XfwWindow *window,
                                    XfwWorkspace *workspace,
                                    GCancellable *cancellable,
                                    GAsyncReadyCallback callback,
                                    gpointer user_data)
{
	XfwWorkspaceGroup *group;
	g_autofree char *params = NULL;

	if (!window || !workspace ||
	    !(group = xfw_workspace_get_workspace_group (workspace)))
	{
		complete_error_idle (window ? G_OBJECT (window) : NULL,
		                     callback, user_data,
		                     g_error_new (G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
		                                  "Invalid window or workspace"));
		return;
	}

	/* Optimistic update (mirrors the old synchronous behaviour); the
	 * view-workspace-changed event confirms or corrects it.  The IPC
	 * round-trip itself runs in a worker thread. */
	window->ws_x = xfw_ws_grid_x (workspace);
	window->ws_y = xfw_ws_grid_y (workspace);
	window->ws_wset = xfw_ws_group_index (group);

	params = g_strdup_printf ("{\"x\":%d,\"y\":%d,\"view-id\":%lld}",
	                          xfw_ws_grid_x (workspace),
	                          xfw_ws_grid_y (workspace),
	                          (long long) window->view_id);
	/* view_id may still be -1 if the view hasn't been matched yet;
	 * wayfire rejects unknown view-ids gracefully and the idle view
	 * sync populates it shortly, so the action self-heals. */
	xfw_window_ipc_call_async (window, "vswitch/send-view", params,
	                           cancellable, callback, user_data);
}

gboolean
xfw_window_move_to_workspace_async_finish (GAsyncResult *res, GError **error)
{
	return xfw_ipc_call_async_finish (res, error);
}

void
xfw_window_set_pinned_async (XfwWindow *window, gboolean is_pinned,
                             GCancellable *cancellable,
                             GAsyncReadyCallback callback,
                             gpointer user_data)
{
	g_autofree char *params = NULL;

	if (!window)
	{
		complete_error_idle (NULL, callback, user_data,
		                     g_error_new (G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
		                                  "Invalid window"));
		return;
	}
	window->sticky = is_pinned;
	params = g_strdup_printf ("{\"view-id\":%lld,\"state\":%s}",
	                          (long long) window->view_id,
	                          is_pinned ? "true" : "false");
	xfw_window_ipc_call_async (window, "wm-actions/set-sticky", params,
	                           cancellable, callback, user_data);
}

gboolean
xfw_window_set_pinned_async_finish (GAsyncResult *res, GError **error)
{
	return xfw_ipc_call_async_finish (res, error);
}

void
xfw_window_set_above_async (XfwWindow *window, gboolean is_above,
                            GCancellable *cancellable,
                            GAsyncReadyCallback callback,
                            gpointer user_data)
{
	g_autofree char *params = NULL;

	if (!window)
	{
		complete_error_idle (NULL, callback, user_data,
		                     g_error_new (G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
		                                  "Invalid window"));
		return;
	}
	window->above = is_above;
	params = g_strdup_printf ("{\"view-id\":%lld,\"state\":%s}",
	                          (long long) window->view_id,
	                          is_above ? "true" : "false");
	xfw_window_ipc_call_async (window, "wm-actions/set-always-on-top",
	                           params, cancellable, callback, user_data);
}

gboolean
xfw_window_set_above_async_finish (GAsyncResult *res, GError **error)
{
	return xfw_ipc_call_async_finish (res, error);
}

void
xfw_window_set_below_async (XfwWindow *window, gboolean is_below,
                            GCancellable *cancellable,
                            GAsyncReadyCallback callback,
                            gpointer user_data)
{
	g_autofree char *params = NULL;

	if (!window)
	{
		complete_error_idle (NULL, callback, user_data,
		                     g_error_new (G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
		                                  "Invalid window"));
		return;
	}
	window->below = is_below;
	params = g_strdup_printf ("{\"view-id\":%lld,\"state\":%s}",
	                          (long long) window->view_id,
	                          is_below ? "true" : "false");
	xfw_window_ipc_call_async (window, "wm-actions/set-always-on-bottom",
	                           params, cancellable, callback, user_data);
}

gboolean
xfw_window_set_below_async_finish (GAsyncResult *res, GError **error)
{
	return xfw_ipc_call_async_finish (res, error);
}

XfwWorkspace *
xfw_window_get_workspace (XfwWindow *window)
{
	XfwWorkspaceManager *manager;
	XfwWorkspaceGroup *group = NULL;
	XfwWorkspace *ws;

	if (!window->screen || !window->screen->workspace_manager)
		return NULL;
	manager = window->screen->workspace_manager;

	if (window->ws_wset >= 0)
		group = xfw_manager_find_group (manager, window->ws_wset);
	if (!group && manager->groups)
		group = manager->groups->data;
	if (!group)
		return NULL;

	if (window->ws_x >= 0 && window->ws_y >= 0)
	{
		ws = xfw_group_find_workspace (group, window->ws_x, window->ws_y);
		if (ws)
			return ws;
	}
	return group->active;
}

/* ------------------------------------------------------------------ */
/* misc                                                                 */
/* ------------------------------------------------------------------ */

static XfwClientType client_type = XFW_CLIENT_TYPE_APPLICATION;

void
xfw_set_client_type (XfwClientType type)
{
	client_type = type;
}

XfwWindowing
xfw_windowing_get (void)
{
	return XFW_WINDOWING_WAYLAND;
}

static GdkPixbuf *
xfw_gicon_to_pixbuf (GIcon *icon, int size)
{
	GtkWidget *window;
	GtkWidget *image;
	GtkSnapshot *snapshot;
	GskRenderNode *node;
	GskRenderer *renderer;
	GdkTexture *texture;
	GdkPixbuf *pixbuf;
	graphene_rect_t viewport;

	if (icon == NULL || size <= 0)
		return NULL;

	/* Render the icon through a GtkImage inside a realized but
	 * unmapped window, then snapshot it into a texture. */
	window = gtk_window_new ();
	gtk_window_set_decorated (GTK_WINDOW (window), FALSE);
	gtk_window_set_resizable (GTK_WINDOW (window), FALSE);
	image = gtk_image_new ();
	gtk_image_set_from_gicon (GTK_IMAGE (image), icon);
	gtk_image_set_pixel_size (GTK_IMAGE (image), size);
	gtk_window_set_child (GTK_WINDOW (window), image);

	gtk_widget_realize (window);
	gtk_widget_allocate (window, size, size, -1, NULL);

	snapshot = gtk_snapshot_new ();
	gtk_widget_snapshot_child (window, image, snapshot);
	node = gtk_snapshot_free_to_node (snapshot);

	renderer = gsk_cairo_renderer_new ();
	viewport = GRAPHENE_RECT_INIT (0, 0, size, size);
	texture = gsk_renderer_render_texture (renderer, node, &viewport);

	G_GNUC_BEGIN_IGNORE_DEPRECATIONS
	pixbuf = texture ? gdk_pixbuf_get_from_texture (texture) : NULL;
	G_GNUC_END_IGNORE_DEPRECATIONS

	g_clear_object (&texture);
	g_clear_object (&node);
	g_clear_object (&renderer);
	gtk_widget_unrealize (window);
	g_object_unref (window);

	return pixbuf;
}
