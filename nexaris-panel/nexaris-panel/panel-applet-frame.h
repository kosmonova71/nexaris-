/*
 * panel-applet-frame.h: panel side container for applets
 *
 * Copyright (C) 2001 - 2003 Sun Microsystems, Inc.
 * Copyright (C) 2026 Nexaris Developer Andrew Power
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
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston,
 * MA  02110-1301, USA.
 * Authors:
 *	Mark McLoughlin <mark@skynet.ie>
 */

#ifndef __PANEL_APPLET_FRAME_H__
#define __PANEL_APPLET_FRAME_H__

#include <gtk/gtk.h>

#include "panel-widget.h"
#include "applet.h"

#ifdef __cplusplus
extern "C" {
#endif

#define PANEL_TYPE_APPLET_FRAME         (nexaris_panel_applet_frame_get_type ())
#define Nexaris_PANEL_APPLET_FRAME(o)           (G_TYPE_CHECK_INSTANCE_CAST ((o), PANEL_TYPE_APPLET_FRAME, NexarisPanelAppletFrame))
#define Nexaris_PANEL_APPLET_FRAME_CLASS(k)     (G_TYPE_CHECK_CLASS_CAST((k), PANEL_TYPE_APPLET_FRAME, NexarisPanelAppletFrameClass))
#define PANEL_IS_APPLET_FRAME(o)        (G_TYPE_CHECK_INSTANCE_TYPE ((o), PANEL_TYPE_APPLET_FRAME))
#define PANEL_IS_APPLET_FRAME_CLASS(k)  (G_TYPE_CHECK_CLASS_TYPE ((k), PANEL_TYPE_APPLET_FRAME))
#define Nexaris_PANEL_APPLET_FRAME_GET_CLASS(o) (G_TYPE_INSTANCE_GET_CLASS ((o), PANEL_TYPE_APPLET_FRAME, NexarisPanelAppletFrameClass))

typedef struct _NexarisPanelAppletFrame        NexarisPanelAppletFrame;
typedef struct _NexarisPanelAppletFrameClass   NexarisPanelAppletFrameClass;
typedef struct _NexarisPanelAppletFramePrivate NexarisPanelAppletFramePrivate;

struct _NexarisPanelAppletFrameClass {
        GtkBoxClass parent_class;

	void     (*init_properties)       (NexarisPanelAppletFrame    *frame);

	void     (*sync_menu_state)       (NexarisPanelAppletFrame    *frame,
					   gboolean             movable,
					   gboolean             removable,
					   gboolean             lockable,
					   gboolean             locked,
					   gboolean             locked_down);

	void     (*popup_menu)            (NexarisPanelAppletFrame    *frame,
					   guint                button,
					   guint32              timestamp);

	void     (*change_orientation)    (NexarisPanelAppletFrame    *frame,
					   PanelOrientation     orientation);

	void     (*change_size)           (NexarisPanelAppletFrame    *frame,
					   guint                size);

	void     (*change_background)     (NexarisPanelAppletFrame    *frame,
					   PanelBackgroundType  type);
};

struct _NexarisPanelAppletFrame {
	GtkBox parent;

        NexarisPanelAppletFramePrivate  *priv;
};

GType nexaris_panel_applet_frame_get_type           (void) G_GNUC_CONST;

void  nexaris_panel_applet_frame_create             (PanelToplevel       *toplevel,
					     int                  position,
					     const char          *iid);

void  nexaris_panel_applet_frame_load_from_gsettings    (PanelWidget         *panel_widget,
					     gboolean             locked,
					     int                  position,
					     PanelObjectPackType  pack_type,
					     int                  pack_index,
					     const char          *id);

void  nexaris_panel_applet_frame_sync_menu_state    (NexarisPanelAppletFrame    *frame);

void  nexaris_panel_applet_frame_change_orientation (NexarisPanelAppletFrame    *frame,
					     PanelOrientation     orientation);

void  nexaris_panel_applet_frame_change_size        (NexarisPanelAppletFrame    *frame,
					     guint                size);

void  nexaris_panel_applet_frame_change_background  (NexarisPanelAppletFrame    *frame,
					     PanelBackgroundType  type);

void  nexaris_panel_applet_frame_set_panel          (NexarisPanelAppletFrame    *frame,
					     PanelWidget         *panel);

/* For module implementations only */

typedef struct _NexarisPanelAppletFrameActivating        NexarisPanelAppletFrameActivating;

GdkDisplay        *panel_applet_frame_activating_get_display      (NexarisPanelAppletFrameActivating *frame_act);
PanelOrientation  nexaris_panel_applet_frame_activating_get_orientation (NexarisPanelAppletFrameActivating *frame_act);
guint32           nexaris_panel_applet_frame_activating_get_size        (NexarisPanelAppletFrameActivating *frame_act);
gboolean          nexaris_panel_applet_frame_activating_get_locked      (NexarisPanelAppletFrameActivating *frame_act);
gboolean          nexaris_panel_applet_frame_activating_get_locked_down (NexarisPanelAppletFrameActivating *frame_act);
gchar            *nexaris_panel_applet_frame_activating_get_conf_path   (NexarisPanelAppletFrameActivating *frame_act);

void  _nexaris_panel_applet_frame_set_iid               (NexarisPanelAppletFrame           *frame,
						 const gchar                *iid);

void  _nexaris_panel_applet_frame_activated             (NexarisPanelAppletFrame           *frame,
						 NexarisPanelAppletFrameActivating *frame_act,
						 GError                     *error);

void  _nexaris_panel_applet_frame_update_flags          (NexarisPanelAppletFrame *frame,
						 gboolean          major,
						 gboolean          minor,
						 gboolean          has_handle);

void  _nexaris_panel_applet_frame_update_size_hints     (NexarisPanelAppletFrame *frame,
                                                      gint                 *size_hints,
                                                      gsize                 n_elements);

char *_nexaris_panel_applet_frame_get_background_string (NexarisPanelAppletFrame    *frame,
						 PanelWidget         *panel,
						 PanelBackgroundType  type);

void  _nexaris_panel_applet_frame_applet_broken         (NexarisPanelAppletFrame *frame);

void  _nexaris_panel_applet_frame_applet_remove         (NexarisPanelAppletFrame *frame);
void  _nexaris_panel_applet_frame_applet_move           (NexarisPanelAppletFrame *frame);
void  _nexaris_panel_applet_frame_applet_lock           (NexarisPanelAppletFrame *frame,
						 gboolean          locked);
#ifdef __cplusplus
}
#endif

#endif /* __PANEL_APPLET_FRAME_H__ */

