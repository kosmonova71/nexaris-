#ifndef PANEL_H
#define PANEL_H

#include <gtk/gtk.h>
#include "panel-toplevel.h"
#include "panel-widget.h"
#include "applet.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct _PanelData PanelData;
struct _PanelData {
	GtkWidget *panel;
	GtkWidget *menu;
	int insertion_pos;
	guint deactivate_idle;
};

void orientation_change(AppletInfo *info, PanelWidget *panel);
void size_change(AppletInfo *info, PanelWidget *panel);
void back_change(AppletInfo *info, PanelWidget *panel);

PanelData *panel_setup (PanelToplevel *toplevel);

GdkDisplay *panel_screen_from_panel_widget  (PanelWidget *panel);

char *panel_dnd_pack_internal               (const char *type,
					     const char *data);



gboolean panel_dnd_formats_accepted (GdkDrop         *drop);

void panel_receive_dnd_data (PanelWidget      *panel,
			     guint             info,
			     int               pos,
			     const char       *data,
			     gsize             data_len,
			     GdkDrop          *drop,
			     guint             time_);

gboolean panel_check_drop_forbidden (PanelWidget    *panel,
				     GdkDrop         *drop,
				     guint           info,
				     guint           time_);

void panel_delete (PanelToplevel *toplevel);

GtkWidget  *panel_deletion_dialog  (PanelToplevel *toplevel);

#ifdef __cplusplus
}
#endif

#endif
