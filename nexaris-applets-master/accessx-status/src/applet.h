/* Keyboard Accessibility Status Applet
 * Copyright 2003 Sun Microsystems Inc.
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Library General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Library General Public License for more details.
 *
 * You should have received a copy of the GNU Library General Public
 * License along with this library; if not, write to the
 * Free Software Foundation, Inc., 51 Franklin St, Fifth Floor,
 * Boston, MA 02110-1301, USA.
 */

#ifndef __ACCESSX_APPLET_H__
#define __ACCESSX_APPLET_H__

#include <gtk/gtk.h>

#include <nexaris-panel-applet.h>

#define ACCESSX_APPLET            "preferences-desktop-accessibility"

#define ACCESSX_BASE_ICON         "nexaris-ax-key-none"
#define ACCESSX_BASE_ICON_BASE    "nexaris-ax-key-base"
#define ACCESSX_BASE_ICON_INVERSE "nexaris-ax-key-inverse"
#define ACCESSX_ACCEPT_BASE       "nexaris-ax-key-yes"
#define ACCESSX_REJECT_BASE       "nexaris-ax-key-no"

#define MOUSEKEYS_BASE_ICON       "nexaris-mousekeys-base"
#define MOUSEKEYS_BUTTON_LEFT     "nexaris-mousekeys-pressed-left"
#define MOUSEKEYS_BUTTON_MIDDLE   "nexaris-mousekeys-pressed-middle"
#define MOUSEKEYS_BUTTON_RIGHT    "nexaris-mousekeys-pressed-right"
#define MOUSEKEYS_DOT_LEFT        "nexaris-mousekeys-default-left"
#define MOUSEKEYS_DOT_MIDDLE      "nexaris-mousekeys-default-middle"
#define MOUSEKEYS_DOT_RIGHT       "nexaris-mousekeys-default-right"

#define SHIFT_KEY_ICON            "nexaris-sticky-shift-none"
#define SHIFT_KEY_ICON_LATCHED    "nexaris-sticky-shift-latched"
#define SHIFT_KEY_ICON_LOCKED     "nexaris-sticky-shift-locked"

#define CONTROL_KEY_ICON          "nexaris-sticky-ctrl-none"
#define CONTROL_KEY_ICON_LATCHED  "nexaris-sticky-ctrl-latched"
#define CONTROL_KEY_ICON_LOCKED   "nexaris-sticky-ctrl-locked"

#define ALT_KEY_ICON              "nexaris-sticky-alt-none"
#define ALT_KEY_ICON_LATCHED      "nexaris-sticky-alt-latched"
#define ALT_KEY_ICON_LOCKED       "nexaris-sticky-alt-locked"

#define META_KEY_ICON             "nexaris-sticky-meta-none"
#define META_KEY_ICON_LATCHED     "nexaris-sticky-meta-latched"
#define META_KEY_ICON_LOCKED      "nexaris-sticky-meta-locked"

#define HYPER_KEY_ICON            "nexaris-sticky-hyper-none"
#define HYPER_KEY_ICON_LATCHED    "nexaris-sticky-hyper-latched"
#define HYPER_KEY_ICON_LOCKED     "nexaris-sticky-hyper-locked"

#define SUPER_KEY_ICON            "nexaris-sticky-super-none"
#define SUPER_KEY_ICON_LATCHED    "nexaris-sticky-super-latched"
#define SUPER_KEY_ICON_LOCKED     "nexaris-sticky-super-locked"

#define ALTGRAPH_KEY_ICON         "nexaris-sticky-alt-none"
#define ALTGRAPH_KEY_ICON_LATCHED "nexaris-sticky-alt-latched"
#define ALTGRAPH_KEY_ICON_LOCKED  "nexaris-sticky-alt-locked"

#define SLOWKEYS_IDLE_ICON        "nexaris-ax-slowkeys"
#define SLOWKEYS_PENDING_ICON     "nexaris-ax-slowkeys-pending"
#define SLOWKEYS_ACCEPT_ICON      "nexaris-ax-slowkeys-yes"
#define SLOWKEYS_REJECT_ICON      "nexaris-ax-slowkeys-no"

#define BOUNCEKEYS_ICON           "nexaris-ax-bouncekeys"

typedef enum {
    ACCESSX_STATUS_ERROR_NONE = 0,
    ACCESSX_STATUS_ERROR_XKB_DISABLED,
    ACCESSX_STATUS_ERROR_UNKNOWN
}AccessxStatusErrorType;

typedef struct {
    NexarisPanelApplet* applet;
    GtkWidget* box;
    GtkWidget* idlefoo;
    GtkWidget* mousefoo;
    GtkWidget* stickyfoo;
    GtkWidget* slowfoo;
    GtkWidget* bouncefoo;
    GtkWidget* shift_indicator;
    GtkWidget* ctrl_indicator;
    GtkWidget* alt_indicator;
    GtkWidget* meta_indicator;
    GtkWidget* hyper_indicator;
    GtkWidget* super_indicator;
    GtkWidget* alt_graph_indicator;
    NexarisPanelAppletOrient orient;
    struct _GtkIconFactory *icon_factory;
    gboolean initialized;
    XkbDescRec* xkb;
    Display* xkb_display;
    AccessxStatusErrorType error_type;
} AccessxStatusApplet;

typedef enum {
    ACCESSX_STATUS_MODIFIERS = 1 << 0,
    ACCESSX_STATUS_SLOWKEYS = 1 << 1,
    ACCESSX_STATUS_BOUNCEKEYS = 1 << 2,
    ACCESSX_STATUS_MOUSEKEYS = 1 << 3,
    ACCESSX_STATUS_ENABLED = 1 << 4,
    ACCESSX_STATUS_ALL = 0xFFFF
} AccessxStatusNotifyType;

#endif
