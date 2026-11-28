/* mate-panel-dialog.h
 *
 * Internal GTK4 dialog helpers for mate-panel applets.  Mirrors the
 * PanelDialog/panel_message_dialog helpers in libpanel-util (which is
 * only linked into the mate-panel binary itself); applets cannot use
 * libpanel-util, so they get these equivalents from libmate-panel-applet.
 *
 * This header is not installed.
 */

#pragma once

#include <gtk/gtk.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct _MatePanelDialog MatePanelDialog;

#define MATE_PANEL_TYPE_DIALOG (mate_panel_dialog_get_type ())
GType mate_panel_dialog_get_type (void);
#define MATE_PANEL_DIALOG(obj) \
  (G_TYPE_CHECK_INSTANCE_CAST ((obj), mate_panel_dialog_get_type (), MatePanelDialog))
#define MATE_PANEL_IS_DIALOG(obj) \
  (G_TYPE_CHECK_INSTANCE_TYPE ((obj), mate_panel_dialog_get_type ()))

GtkWidget *mate_panel_dialog_new               (GtkWindow   *parent,
                                                const gchar *title);
GtkWidget *mate_panel_dialog_get_content        (MatePanelDialog *dialog);
GtkWidget *mate_panel_dialog_add_button         (MatePanelDialog *dialog,
                                                const gchar     *button_text,
                                                const gchar     *icon_name,
                                                gint             response_id);
void       mate_panel_dialog_set_default_response (MatePanelDialog *dialog,
                                                gint             response_id);

GtkWidget *mate_panel_message_dialog_new       (GtkWindow     *parent,
                                                GtkMessageType type,
                                                const gchar   *message);
void       mate_panel_message_dialog_set_secondary_text (GtkWidget    *dialog,
                                                const gchar   *secondary_text);

#ifdef __cplusplus
}
#endif
