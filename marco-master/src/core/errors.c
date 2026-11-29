/* -*- mode: C; c-file-style: "gnu"; indent-tabs-mode: nil; -*- */

/* Marco X error handling */

/*
 * Copyright (C) 2001 Havoc Pennington, error trapping inspired by GDK
 * code copyrighted by the GTK team.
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
#include "errors.h"
#include "display-private.h"
#include <errno.h>
#include <stdlib.h>

/* The WM core owns a private X connection (see meta_ui_get_display()),
 * so GDK's gdk_x11_display_error_trap_*() API cannot be used here:
 * those functions only work on connections that GDK itself opened.
 * This file reimplements the same serial-range trap semantics directly
 * on the WM connection.
 *
 * XSetErrorHandler() is process-global and receives errors for every
 * X connection, so a single permanent handler is installed that records
 * errors on the WM connection while a trap is open and forwards
 * everything else to the handler that was installed before us (which
 * may be GDK's own gdk_x_error while a GTK-side trap is pushed).
 */

typedef struct
{
  gulong start_sequence;
  gulong end_sequence; /* 0 while the trap is still open */
  int error_code;
} WmErrorTrap;

/* compare X sequence numbers handling wraparound (same as GDK) */
#define WM_SEQ_COMPARE(a, op, b) (((long) (a) - (long) (b)) op 0)

static Display       *wm_trap_display = NULL;
static GSList        *wm_traps = NULL; /* innermost first */
static XErrorHandler  wm_previous_error_handler = NULL;
static gboolean       wm_error_handler_installed = FALSE;

static int
wm_x_error (Display *dpy, XErrorEvent *error)
{
  if (dpy == wm_trap_display)
    {
      GSList *tmp_list;

      for (tmp_list = wm_traps; tmp_list != NULL; tmp_list = tmp_list->next)
        {
          WmErrorTrap *trap = tmp_list->data;

          if (WM_SEQ_COMPARE (trap->start_sequence, <=, error->serial) &&
              (trap->end_sequence == 0 ||
               WM_SEQ_COMPARE (trap->end_sequence, >, error->serial)))
            {
              /* only the innermost matching trap gets the error code */
              trap->error_code = error->error_code;
              return 0;
            }
        }

      /* Error on the WM display outside any trap: report it instead of
       * silently dropping it (the Xlib default handler is gone once we
       * install ours).
       */
      {
        char buf[64];

        XGetErrorText (dpy, error->error_code, buf, sizeof (buf) - 1);
        g_warning ("X error on WM display: %s (serial %ld, request %d, minor %d)",
                   buf, error->serial, error->request_code,
                   error->minor_code);
      }

      return 0;
    }

  if (wm_previous_error_handler != NULL)
    return wm_previous_error_handler (dpy, error);

  return 0;
}

static void
delete_outdated_error_traps (Display *xdisplay)
{
  GSList *tmp_list;
  gulong processed_sequence;

  processed_sequence = XLastKnownRequestProcessed (xdisplay);

  tmp_list = wm_traps;
  while (tmp_list != NULL)
    {
      WmErrorTrap *trap = tmp_list->data;

      if (trap->end_sequence != 0 &&
          WM_SEQ_COMPARE (trap->end_sequence, <=, processed_sequence))
        {
          GSList *free_me = tmp_list;

          tmp_list = tmp_list->next;
          wm_traps = g_slist_delete_link (wm_traps, free_me);
          g_free (trap);
        }
      else
        {
          tmp_list = tmp_list->next;
        }
    }
}

static int
wm_error_trap_pop_internal (MetaDisplay *display,
                            gboolean    need_code)
{
  Display *xdisplay = meta_display_get_xdisplay (display);
  GSList *tmp_list;
  WmErrorTrap *trap;
  gulong next_sequence;
  gulong processed_sequence;
  int result;

  /* Find the innermost trap that hasn't been popped already */
  for (tmp_list = wm_traps; tmp_list != NULL; tmp_list = tmp_list->next)
    {
      trap = tmp_list->data;

      if (trap->end_sequence == 0)
        break;
    }

  if (tmp_list == NULL)
    {
      g_critical ("meta_error_trap_pop() called without meta_error_trap_push()");
      return Success;
    }

  trap = tmp_list->data;
  g_assert (trap->end_sequence == 0);

  /* May need to sync to fill in trap->error_code if we care about
   * getting an error code.
   */
  if (need_code)
    {
      next_sequence = XNextRequest (xdisplay);
      processed_sequence = XLastKnownRequestProcessed (xdisplay);

      /* If our last request was already processed, there is no point
       * in syncing; i.e. if the last request was a round trip (or we
       * got an event with the serial of a non-round-trip request).
       */
      if ((next_sequence - 1) != processed_sequence)
        XSync (xdisplay, False);

      result = trap->error_code;
    }
  else
    {
      result = Success;
    }

  /* record end of trap, giving us a range of error serials we own */
  trap->end_sequence = XNextRequest (xdisplay);

  delete_outdated_error_traps (xdisplay);

  display->error_traps -= 1;

  return result;
}

void
meta_error_trap_push (MetaDisplay *display)
{
  Display *xdisplay = meta_display_get_xdisplay (display);
  WmErrorTrap *trap;

  if (!wm_error_handler_installed)
    {
      wm_trap_display = xdisplay;
      wm_previous_error_handler = XSetErrorHandler (wm_x_error);
      wm_error_handler_installed = TRUE;
    }

  trap = g_new0 (WmErrorTrap, 1);

  trap->start_sequence = XNextRequest (xdisplay);
  trap->error_code = Success;

  wm_traps = g_slist_prepend (wm_traps, trap);

  display->error_traps += 1;
}

void
meta_error_trap_pop (MetaDisplay *display,
                     gboolean     last_request_was_roundtrip)
{
  (void) last_request_was_roundtrip;
  wm_error_trap_pop_internal (display, FALSE);
}

/* returns X error code, or 0 for no error */
int
meta_error_trap_pop_with_return  (MetaDisplay *display,
                                  gboolean     last_request_was_roundtrip)
{
  (void) last_request_was_roundtrip;
  return wm_error_trap_pop_internal (display, TRUE);
}
