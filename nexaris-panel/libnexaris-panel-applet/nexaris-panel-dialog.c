/* nexaris-panel-dialog.c
 *
 * GTK4 replacement for the removed GtkDialog/GtkMessageDialog widgets,
 * for use by nexaris-panel applets.  See nexaris-panel-dialog.h.
 */

#include "nexaris-panel-dialog.h"

struct _NexarisPanelDialog {
	GtkWindow  parent;
	GtkWidget *content_box;
	GtkWidget *button_box;
	GtkWidget *default_button;
};

typedef struct {
	GtkWindowClass parent_class;
} NexarisPanelDialogClass;

enum {
	SIGNAL_RESPONSE,
	LAST_SIGNAL
};

static guint nexaris_panel_dialog_signals[LAST_SIGNAL] = { 0 };

G_DEFINE_TYPE (NexarisPanelDialog, nexaris_panel_dialog, GTK_TYPE_WINDOW)

static void
nexaris_panel_dialog_class_init (NexarisPanelDialogClass *klass)
{
	nexaris_panel_dialog_signals[SIGNAL_RESPONSE] =
		g_signal_new ("response",
			      G_TYPE_FROM_CLASS (klass),
			      G_SIGNAL_RUN_LAST,
			      0,
			      NULL, NULL,
			      g_cclosure_marshal_VOID__INT,
			      G_TYPE_NONE, 1, G_TYPE_INT);
}

static void
nexaris_panel_dialog_init (NexarisPanelDialog *self)
{
	GtkWidget *vbox;

	vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 12);
	gtk_widget_set_margin_top (vbox, 12);
	gtk_widget_set_margin_bottom (vbox, 12);
	gtk_widget_set_margin_start (vbox, 12);
	gtk_widget_set_margin_end (vbox, 12);
	gtk_window_set_child (GTK_WINDOW (self), vbox);

	self->content_box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 6);
	gtk_box_append (GTK_BOX (vbox), self->content_box);

	self->button_box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
	gtk_widget_set_halign (self->button_box, GTK_ALIGN_END);
	gtk_box_append (GTK_BOX (vbox), self->button_box);
}

static void
nexaris_panel_dialog_button_clicked (GtkButton      *button,
				  NexarisPanelDialog *dialog)
{
	gint response_id;

	response_id = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (button),
							"nexaris-panel-response-id"));
	g_signal_emit (dialog, nexaris_panel_dialog_signals[SIGNAL_RESPONSE], 0,
		       response_id);
}

GtkWidget *
nexaris_panel_dialog_new (GtkWindow   *parent,
		       const gchar *title)
{
	NexarisPanelDialog *dialog;

	dialog = g_object_new (Nexaris_PANEL_TYPE_DIALOG, NULL);

	if (title)
		gtk_window_set_title (GTK_WINDOW (dialog), title);

	gtk_window_set_modal (GTK_WINDOW (dialog), parent != NULL);
	if (parent)
		gtk_window_set_transient_for (GTK_WINDOW (dialog), parent);

	return GTK_WIDGET (dialog);
}

GtkWidget *
nexaris_panel_dialog_get_content (NexarisPanelDialog *dialog)
{
	return dialog->content_box;
}

GtkWidget *
nexaris_panel_dialog_add_button (NexarisPanelDialog *dialog,
			      const gchar     *button_text,
			      const gchar     *icon_name,
			      gint             response_id)
{
	GtkWidget *button;

	button = gtk_button_new_with_mnemonic (button_text);
	if (icon_name)
		gtk_button_set_icon_name (GTK_BUTTON (button), icon_name);

	g_object_set_data (G_OBJECT (button), "nexaris-panel-response-id",
			   GINT_TO_POINTER (response_id));
	g_signal_connect (button, "clicked",
			  G_CALLBACK (nexaris_panel_dialog_button_clicked), dialog);

	gtk_box_append (GTK_BOX (dialog->button_box), button);

	return button;
}

void
nexaris_panel_dialog_set_default_response (NexarisPanelDialog *dialog,
					gint             response_id)
{
	GtkWidget *child;

	dialog->default_button = NULL;
	for (child = gtk_widget_get_first_child (dialog->button_box);
	     child != NULL;
	     child = gtk_widget_get_next_sibling (child)) {
		gint id = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (child),
								    "nexaris-panel-response-id"));
		if (id == response_id) {
			dialog->default_button = child;
			gtk_widget_grab_focus (child);
			break;
		}
	}
}

GtkWidget *
nexaris_panel_message_dialog_new (GtkWindow     *parent,
			       GtkMessageType type,
			       const gchar   *message)
{
	GtkWidget *dialog;
	GtkWidget *label;
	GtkWidget *content;

	dialog = nexaris_panel_dialog_new (parent, NULL);
	content = nexaris_panel_dialog_get_content (Nexaris_PANEL_DIALOG (dialog));

	label = gtk_label_new (message);
	gtk_label_set_xalign (GTK_LABEL (label), 0.0);
	gtk_label_set_wrap (GTK_LABEL (label), TRUE);
	gtk_label_set_selectable (GTK_LABEL (label), TRUE);
	gtk_box_append (GTK_BOX (content), label);

	g_object_set_data (G_OBJECT (dialog), "nexaris-panel-message-type",
			   GINT_TO_POINTER (type));

	return dialog;
}

void
nexaris_panel_message_dialog_set_secondary_text (GtkWidget   *dialog,
					      const gchar *secondary_text)
{
	GtkWidget *label;
	GtkWidget *content;

	content = nexaris_panel_dialog_get_content (Nexaris_PANEL_DIALOG (dialog));

	label = gtk_label_new (secondary_text);
	gtk_label_set_xalign (GTK_LABEL (label), 0.0);
	gtk_label_set_wrap (GTK_LABEL (label), TRUE);
	gtk_label_set_selectable (GTK_LABEL (label), TRUE);
	gtk_box_append (GTK_BOX (content), label);
}
