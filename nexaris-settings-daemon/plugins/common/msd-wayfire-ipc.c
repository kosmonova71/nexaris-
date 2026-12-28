/* -*- Mode: C; tab-width: 8; indent-tabs-mode: nil; c-basic-offset: 8 -*-
 *
 * Copyright (C) 2026 Nexaris Developers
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
 */

#include "msd-wayfire-ipc.h"

#include <errno.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/un.h>
#include <unistd.h>

/* Same framing as nexaris-panel/panel-force-quit.c and the xfw-lite
 * shim: a 4-byte little-endian payload length followed by the JSON
 * payload.  16 MiB covers wayfire's XFW_IPC_MAX_FRAME with margin. */
#define MSD_IPC_MAX_FRAME (16 * 1024 * 1024)

gchar *
msd_wayfire_json_escape (const gchar *str)
{
    GString *out = g_string_new ("\"");
    const gchar *p;

    for (p = str; *p != '\0'; p++)
    {
        switch (*p)
        {
        case '"':
            g_string_append (out, "\\\"");
            break;
        case '\\':
            g_string_append (out, "\\\\");
            break;
        case '\b':
            g_string_append (out, "\\b");
            break;
        case '\f':
            g_string_append (out, "\\f");
            break;
        case '\n':
            g_string_append (out, "\\n");
            break;
        case '\r':
            g_string_append (out, "\\r");
            break;
        case '\t':
            g_string_append (out, "\\t");
            break;
        default:
            if ((guchar) *p < 0x20)
                g_string_append_printf (out, "\\u%04x", (guchar) *p);
            else
                g_string_append_c (out, *p);
            break;
        }
    }

    g_string_append_c (out, '"');
    return g_string_free (out, FALSE);
}

/* Bound every IPC round trip: a wedged compositor must not be able to
 * block the settings daemon's main loop indefinitely. */
#define MSD_IPC_TIMEOUT_SEC 2

/* Collect candidate Wayfire IPC socket paths: $WAYFIRE_SOCKET first
 * (exported by wayfire for its clients), then every wayfire-*.socket
 * in $XDG_RUNTIME_DIR.  Multiple matches are possible when a stale
 * socket from a previous session is still on disk, so callers must
 * try each candidate until one connects. */
static GPtrArray *
wayfire_socket_candidates (void)
{
    GPtrArray *candidates;
    const gchar *env;
    const gchar *runtime_dir;
    GDir        *dir;
    const gchar *name;

    candidates = g_ptr_array_new_with_free_func (g_free);

    env = g_getenv ("WAYFIRE_SOCKET");
    if (env != NULL && env[0] != '\0')
        g_ptr_array_add (candidates, g_strdup (env));

    runtime_dir = g_getenv ("XDG_RUNTIME_DIR");
    if (runtime_dir == NULL || runtime_dir[0] == '\0')
        return candidates;

    dir = g_dir_open (runtime_dir, 0, NULL);
    if (dir != NULL)
    {
        while ((name = g_dir_read_name (dir)) != NULL)
        {
            if ((g_str_has_prefix (name, "nexaris-compositor-") || g_str_has_prefix (name, "wayfire-")) &&
                g_str_has_suffix (name, ".socket"))
            {
                gchar *path = g_build_filename (runtime_dir, name, NULL);
                guint  i;

                for (i = 0; i < candidates->len; i++)
                    if (strcmp (candidates->pdata[i], path) == 0)
                        break;
                if (i == candidates->len)
                    g_ptr_array_add (candidates, path);
                else
                    g_free (path);
            }
        }
        g_dir_close (dir);
    }

    return candidates;
}

static int
ipc_connect (const gchar *path)
{
    struct sockaddr_un addr;
    struct timeval     tv;
    gint               fd;

    memset (&addr, 0, sizeof (addr));
    addr.sun_family = AF_UNIX;
    if (strlen (path) >= sizeof (addr.sun_path))
        return -1;
    strcpy (addr.sun_path, path);

    fd = socket (AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0)
        return -1;

    if (connect (fd, (struct sockaddr *) &addr, sizeof (addr)) < 0)
    {
        close (fd);
        return -1;
    }

    tv.tv_sec = MSD_IPC_TIMEOUT_SEC;
    tv.tv_usec = 0;
    setsockopt (fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof (tv));
    setsockopt (fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof (tv));

    return fd;
}

static gboolean
ipc_send_all (gint fd, const gchar *buf, gsize len)
{
    gsize sent = 0;

    while (sent < len)
    {
        gssize n = send (fd, buf + sent, len - sent, 0);

        if (n > 0)
        {
            sent += (gsize) n;
            continue;
        }
        if (n < 0 && errno == EINTR)
            continue;
        return FALSE;
    }

    return TRUE;
}

static gboolean
ipc_round_trip (const gchar *path, const gchar *request, gchar **response)
{
    guint32             len;
    gchar              *buf;
    gssize              n;
    guint32             rlen;
    guint32             off;
    gint                fd;

    len = (guint32) strlen (request);
    if (len == 0 || len > MSD_IPC_MAX_FRAME)
        return FALSE;

    fd = ipc_connect (path);
    if (fd < 0)
        return FALSE;

    /* Request: 4-byte LE length + payload.  Send header and payload. */
    {
        gchar header[4];
        header[0] = (gchar) (len & 0xff);
        header[1] = (gchar) ((len >> 8) & 0xff);
        header[2] = (gchar) ((len >> 16) & 0xff);
        header[3] = (gchar) ((len >> 24) & 0xff);
        if (!ipc_send_all (fd, header, 4) ||
            !ipc_send_all (fd, request, len))
        {
            close (fd);
            return FALSE;
        }
    }

    /* Response: 4-byte LE length + payload. */
    n = recv (fd, &rlen, 4, MSG_WAITALL);
    if (n != 4)
    {
        close (fd);
        return FALSE;
    }
    if (rlen == 0 || rlen > MSD_IPC_MAX_FRAME)
    {
        close (fd);
        return FALSE;
    }

    buf = g_malloc (rlen + 1);
    off = 0;
    while (off < rlen)
    {
        n = recv (fd, buf + off, rlen - off, 0);
        if (n <= 0)
        {
            g_free (buf);
            close (fd);
            return FALSE;
        }
        off += (guint32) n;
    }
    buf[rlen] = '\0';
    close (fd);

    if (response != NULL)
        *response = buf;
    else
        g_free (buf);

    return TRUE;
}

gboolean
msd_wayfire_ipc_available (void)
{
    GPtrArray *candidates;
    guint      i;
    gboolean   available = FALSE;

    candidates = wayfire_socket_candidates ();
    for (i = 0; i < candidates->len && !available; i++)
    {
        gint fd = ipc_connect (candidates->pdata[i]);
        if (fd >= 0)
        {
            close (fd);
            available = TRUE;
        }
    }

    g_ptr_array_free (candidates, TRUE);
    return available;
}

gchar *
msd_wayfire_ipc_call (const gchar *method,
                      const gchar *data_json)
{
    GPtrArray *candidates;
    GString   *req;
    gchar     *resp = NULL;
    guint      i;

    candidates = wayfire_socket_candidates ();
    if (candidates->len == 0)
    {
        g_ptr_array_free (candidates, TRUE);
        return NULL;
    }

    req = g_string_new ("{\"method\":\"");
    g_string_append (req, method);
    g_string_append (req, "\",\"data\":");
    g_string_append (req, data_json != NULL ? data_json : "{}");
    g_string_append_c (req, '}');

    for (i = 0; i < candidates->len && resp == NULL; i++)
        ipc_round_trip (candidates->pdata[i], req->str, &resp);

    g_ptr_array_free (candidates, TRUE);
    g_string_free (req, TRUE);
    return resp;
}

gboolean
msd_wayfire_set_config_options (const gchar *options_json)
{
    gchar *resp;
    gboolean ok;

    if (options_json == NULL)
        return FALSE;

    /* wayfire/set-config-options takes the option map flat, e.g.
     *   {"input/kb_repeat_rate":"30","input/left_handed_mode":"true"} */
    resp = msd_wayfire_ipc_call ("wayfire/set-config-options", options_json);

    if (resp == NULL)
        return FALSE;

    ok = g_strstr_len (resp, -1, "\"error\"") == NULL;
    g_free (resp);
    return ok;
}
