/* nexaris-panel-dialog.h
 *
 * Internal GTK4 dialog helpers for nexaris-panel applets.  Mirrors the
 * PanelDialog/panel_message_dialog helpers in libpanel-util (which is
 * only linked into the nexaris-panel binary itself); applets cannot use
 * libpanel-util, so they get these equivalents from libnexaris-panel-applet.
 *
 * This header is not installed.
 */

#pragma once

#include <gtk/gtk.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct _NexarisPanelDialog NexarisPanelDialog;

#define Nexaris_PANEL_TYPE_DIALOG (nexaris_panel_dialog_get_type ())
GType nexaris_panel_dialog_get_type (void);
#define Nexaris_PANEL_DIALOG(obj) \
  (G_TYPE_CHECK_INSTANCE_CAST ((obj), nexaris_panel_dialog_get_type (), NexarisPanelDialog))
#define Nexaris_PANEL_IS_DIALOG(obj) \
  (G_TYPE_CHECK_INSTANCE_TYPE ((obj), nexaris_panel_dialog_get_type ()))

GtkWidget *nexaris_panel_dialog_new               (GtkWindow   *parent,
                                                const gchar *title);
GtkWidget *nexaris_panel_dialog_get_content        (NexarisPanelDialog *dialog);
GtkWidget *nexaris_panel_dialog_add_button         (NexarisPanelDialog *dialog,
                                                const gchar     *button_text,
                                                const gchar     *icon_name,
                                                gint             response_id);
void       nexaris_panel_dialog_set_default_response (NexarisPanelDialog *dialog,
                                                gint             response_id);

GtkWidget *nexaris_panel_message_dialog_new       (GtkWindow     *parent,
                                                GtkMessageType type,
                                                const gchar   *message);
void       nexaris_panel_message_dialog_set_secondary_text (GtkWidget    *dialog,
                                                const gchar   *secondary_text);

#ifdef __cplusplus
}
#endif
