#include <config.h>

#include <math.h>
#include <string.h>

#include <gtk/gtk.h>
#include <glib/gi18n.h>
#include <gio/gio.h>

#include "ui.h"
#include "display-head.h"
#include "display-layout.h"

#define CONFIRM_SECONDS 15

struct Ui
{
    GtkApplication *app;
    GtkWidget      *window;
    GtkWidget      *canvas;
    GtkWidget      *panel;
    GtkWidget      *apply_button;
    GtkWidget      *revert_button;
    GtkWidget      *status_label;

    DisplayBackend *backend;
    DisplayProfiles *profiles;

    GArray *heads;
    GArray *reported;
    GArray *previous;
    GArray *pending;

    OutputHead *selected_head;
    gboolean mirror;
    gboolean applying;
    gboolean updating;
    gboolean confirm_done;
    gboolean confirm_keep;

    GArray *commit_source;

    guint countdown_source;
    int     countdown_left;

    GtkWidget *confirm_window;
    GtkWidget *confirm_label;

    GtkWidget *on_radio;
    GtkWidget *off_radio;
    GtkWidget *resolution_dropdown;
    GtkWidget *rate_dropdown;
    GtkWidget *rotation_dropdown;
    GtkWidget *scale_dropdown;
    GtkWidget *primary_button;
    GtkWidget *position_x_spin;
    GtkWidget *position_y_spin;
    GtkWidget *mirror_checkbox;
};

static void ui_rebuild_gui (Ui *ui);
static void ui_fetch_configuration (Ui *ui);
static void ui_apply_configuration (Ui *ui);
static void ui_update_panel (Ui *ui);
static void ui_ask_to_keep (Ui *ui);

static gboolean
ui_has_primary (Ui *ui)
{
    return (display_backend_get_features (ui->backend) & DISPLAY_BACKEND_PRIMARY) != 0;
}

static gboolean
ui_has_mirror (Ui *ui)
{
    return (display_backend_get_features (ui->backend) & DISPLAY_BACKEND_MIRROR) != 0;
}

static gboolean
ui_has_temporary (Ui *ui)
{
    return (display_backend_get_features (ui->backend) & DISPLAY_BACKEND_TEMPORARY) != 0;
}

static char *
ui_mode_string (int width, int height)
{
    return g_strdup_printf ("%d x %d", width, height);
}

static char *
ui_rate_string (int rate)
{
    if (rate % 1000 == 0)
        return g_strdup_printf ("%d Hz", rate / 1000);
    return g_strdup_printf ("%.2f Hz", rate / 1000.0);
}

static const gchar *
string_list_get_string (GtkStringList *list, guint pos)
{
    GtkStringObject *item = GTK_STRING_OBJECT (g_list_model_get_item (G_LIST_MODEL (list), pos));
    const gchar *text = gtk_string_object_get_string (item);
    g_object_unref (item);
    return text;
}

static void
ui_canvas_draw (GtkDrawingArea *area, cairo_t *cr, int width, int height, gpointer data)
{
    Ui *ui = data;
    GtkWidget *parent = gtk_widget_get_parent (GTK_WIDGET (area));
    GtkWidget *scrolled = parent;

    while (scrolled != NULL && !GTK_IS_SCROLLED_WINDOW (scrolled))
        scrolled = gtk_widget_get_parent (scrolled);

    if (scrolled == NULL)
        return;

    GtkAdjustment *hadj = gtk_scrolled_window_get_hadjustment (GTK_SCROLLED_WINDOW (scrolled));
    GtkAdjustment *vadj = gtk_scrolled_window_get_vadjustment (GTK_SCROLLED_WINDOW (scrolled));

    int viewport_x = (int) gtk_adjustment_get_value (hadj);
    int viewport_y = (int) gtk_adjustment_get_value (vadj);

    int frame_x, frame_y, frame_w, frame_h;
    if (!display_heads_get_frame (ui->heads, &frame_x, &frame_y, &frame_w, &frame_h))
    {
        frame_x = frame_y = 0;
        frame_w = frame_h = 0;
    }

    double scale = 1.0;
    if (frame_w > 0 && frame_h > 0)
    {
        double sw = (double) (width - 40) / frame_w;
        double sh = (double) (height - 40) / frame_h;
        scale = fmin (sw, sh);
        if (scale > 1.0)
            scale = 1.0;
    }

    cairo_set_source_rgba (cr, 0.15, 0.17, 0.20, 1.0);
    cairo_paint (cr);

    for (guint i = 0; i < ui->heads->len; i++)
    {
        OutputHead *head = &g_array_index (ui->heads, OutputHead, i);
        int w, h;
        display_head_get_logical_size (head, &w, &h);

        double x = (head->x - frame_x) * scale + 20 - viewport_x;
        double y = (head->y - frame_y) * scale + 20 - viewport_y;
        double dw = w * scale;
        double dh = h * scale;

        cairo_save (cr);
        cairo_translate (cr, x + dw / 2, y + dh / 2);

        if (head == ui->selected_head)
        {
            cairo_rectangle (cr, -dw / 2 - 2, -dh / 2 - 2, dw + 4, dh + 4);
            cairo_set_source_rgba (cr, 0.6, 0.8, 1.0, 1.0);
            cairo_set_line_width (cr, 3);
            cairo_stroke (cr);
        }

        if (!head->enabled)
        {
            cairo_rectangle (cr, -dw / 2, -dh / 2, dw, dh);
            cairo_set_source_rgba (cr, 0.3, 0.3, 0.35, 1.0);
            cairo_fill (cr);
        }
        else
        {
            double r = 0.4, g = 0.65, b = 0.9;
            if (head->primary)
            {
                r = 0.9; g = 0.6; b = 0.2;
            }
            else if (ui->mirror)
            {
                r = 0.6; g = 0.9; b = 0.5;
            }
            cairo_rectangle (cr, -dw / 2, -dh / 2, dw, dh);
            cairo_set_source_rgba (cr, r, g, b, 0.85);
            cairo_fill (cr);
            cairo_set_source_rgba (cr, 0.1, 0.1, 0.1, 0.8);
            cairo_set_line_width (cr, 1);
            cairo_stroke (cr);
        }

        cairo_restore (cr);

        PangoLayout *layout = gtk_widget_create_pango_layout (GTK_WIDGET (area), NULL);
        const char *label = head->description ? head->description : head->name;
        char *markup;
        if (!head->enabled)
            markup = g_strdup_printf ("<i>%s (Off)</i>", label);
        else if (head->primary)
            markup = g_strdup_printf ("<b>%s</b>", label);
        else
            markup = g_strdup_printf ("%s", label);

        pango_layout_set_markup (layout, markup, -1);
        g_free (markup);

        int lw, lh;
        pango_layout_get_size (layout, &lw, &lh);
        lw /= PANGO_SCALE;
        lh /= PANGO_SCALE;

        double lx = x - lw / 2.0;
        double ly = y + dh / 2.0 + 4;

        cairo_move_to (cr, lx, ly);
        cairo_set_source_rgba (cr, 0.95, 0.95, 0.95, 1.0);
        pango_cairo_show_layout (cr, layout);

        g_object_unref (layout);
    }
}

void
ui_on_heads_changed (GArray *heads, const char *error, gpointer data)
{
    Ui *ui = data;

    if (heads == NULL)
    {
        gtk_label_set_text (GTK_LABEL (ui->status_label), error);
        return;
    }

    char *selected = NULL;
    if (ui->selected_head)
        selected = g_strdup (ui->selected_head->name);

    display_heads_free (ui->heads);
    ui->heads = heads;

    if (ui->previous == NULL)
    {
        display_heads_free (ui->reported);
        ui->reported = display_heads_copy (heads);
    }

    ui->selected_head = NULL;
    for (guint i = 0; i < ui->heads->len; i++)
    {
        OutputHead *head = &g_array_index (ui->heads, OutputHead, i);
        if (selected && g_strcmp0 (head->name, selected) == 0)
            ui->selected_head = head;
        if (!ui->selected_head && head->enabled)
            ui->selected_head = head;
    }
    g_free (selected);

    ui->mirror = ui_has_mirror (ui);
    gtk_label_set_text (GTK_LABEL (ui->status_label), NULL);
    ui_rebuild_gui (ui);
    gtk_widget_queue_draw (ui->canvas);
}

static void
ui_reenable_ui (Ui *ui)
{
    gtk_widget_set_sensitive (ui->apply_button, TRUE);
    gtk_widget_set_sensitive (ui->revert_button, TRUE);
    gtk_widget_set_sensitive (ui->window, TRUE);
}

static void
ui_on_committed (const char *error, gpointer data)
{
    Ui *ui = data;
    GArray *source = ui->commit_source;

    ui->commit_source = NULL;
    ui->applying = FALSE;
    ui_reenable_ui (ui);

    if (error)
    {
        gtk_label_set_text (GTK_LABEL (ui->status_label), error);
        return;
    }

    display_heads_free (ui->reported);
    ui->reported = display_heads_copy (source ? source : ui->heads);
    if (source != NULL && source != ui->heads)
        display_heads_free (source);
    display_profiles_save_last (ui->profiles, ui->reported);
    ui_update_panel (ui);
    gtk_widget_queue_draw (ui->canvas);
    gtk_label_set_text (GTK_LABEL (ui->status_label), _("Display settings applied"));
}

static void
ui_commit_configuration (Ui *ui, GArray *target)
{
    if (target == NULL)
    {
        ui->applying = FALSE;
        ui_reenable_ui (ui);
        gtk_label_set_text (GTK_LABEL (ui->status_label), _("No configuration to apply"));
        return;
    }

    ui->commit_source = target;
    ui->applying = TRUE;
    gtk_widget_set_sensitive (ui->apply_button, FALSE);
    gtk_widget_set_sensitive (ui->revert_button, FALSE);
    gtk_widget_set_sensitive (ui->window, FALSE);

    display_backend_apply (ui->backend, target, FALSE, ui_on_committed, ui);
}

static void
ui_on_temporary_applied (const char *error, gpointer data)
{
    Ui *ui = data;

    if (error)
    {
        display_heads_free (ui->pending);
        display_heads_free (ui->previous);
        ui->pending = NULL;
        ui->previous = NULL;
        ui->applying = FALSE;
        ui_reenable_ui (ui);
        gtk_label_set_text (GTK_LABEL (ui->status_label), error);
        return;
    }

    if (ui->pending)
        ui_ask_to_keep (ui);
    else
        ui_on_committed (NULL, ui);
}

static void
ui_fetch_configuration (Ui *ui)
{
    if (ui->backend)
        display_backend_refresh (ui->backend);
}

static void
ui_confirm_choice (Ui *ui, gboolean keep)
{
    if (ui->confirm_done)
        return;

    ui->confirm_done = TRUE;
    ui->confirm_keep = keep;

    if (ui->countdown_source)
    {
        g_source_remove (ui->countdown_source);
        ui->countdown_source = 0;
    }

    if (ui->confirm_window)
        gtk_window_destroy (GTK_WINDOW (ui->confirm_window));
}

static gboolean
ui_confirm_close (GtkWidget *window, gpointer data)
{
    Ui *ui = data;

    (void) window;
    ui_confirm_choice (ui, FALSE);
    return TRUE;
}

static void
ui_confirm_revert_clicked (GtkButton *button, gpointer data)
{
    Ui *ui = data;

    (void) button;
    ui_confirm_choice (ui, FALSE);
}

static void
ui_confirm_keep_clicked (GtkButton *button, gpointer data)
{
    Ui *ui = data;

    (void) button;
    ui_confirm_choice (ui, TRUE);
}

static gboolean
ui_countdown_tick (gpointer data)
{
    Ui *ui = data;

    if (--ui->countdown_left <= 0)
    {
        ui->countdown_source = 0;
        ui_confirm_choice (ui, FALSE);
        return G_SOURCE_REMOVE;
    }

    gtk_label_set_text (GTK_LABEL (ui->confirm_label),
                        g_strdup_printf (_("Display will revert in %d second(s)"), ui->countdown_left));
    return G_SOURCE_CONTINUE;
}

static void
ui_ask_to_keep (Ui *ui)
{
    GtkWidget *dialog;
    GtkWidget *box;
    GtkWidget *label;
    GtkWidget *buttons;
    GtkWidget *keep_button;
    GtkWidget *revert_button;

    ui->confirm_done = FALSE;
    ui->confirm_keep = FALSE;
    ui->countdown_left = CONFIRM_SECONDS;

    dialog = gtk_window_new ();
    gtk_window_set_title (GTK_WINDOW (dialog), _("Keep this display configuration?"));
    gtk_window_set_modal (GTK_WINDOW (dialog), TRUE);
    gtk_window_set_transient_for (GTK_WINDOW (dialog), GTK_WINDOW (ui->window));
    gtk_window_set_default_size (GTK_WINDOW (dialog), 420, 180);
    ui->confirm_window = dialog;

    box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 12);
    gtk_widget_set_margin_top (box, 16);
    gtk_widget_set_margin_bottom (box, 16);
    gtk_widget_set_margin_start (box, 16);
    gtk_widget_set_margin_end (box, 16);
    gtk_window_set_child (GTK_WINDOW (dialog), box);

    label = gtk_label_new (_("Does the display look OK?\nThe display will revert to its previous configuration automatically."));
    gtk_label_set_justify (GTK_LABEL (label), GTK_JUSTIFY_CENTER);
    gtk_widget_set_halign (label, GTK_ALIGN_CENTER);
    gtk_box_append (GTK_BOX (box), label);

    ui->confirm_label = gtk_label_new (_("Display will revert in 15 second(s)"));
    gtk_widget_set_halign (ui->confirm_label, GTK_ALIGN_CENTER);
    gtk_box_append (GTK_BOX (box), ui->confirm_label);

    buttons = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_widget_set_halign (buttons, GTK_ALIGN_CENTER);
    revert_button = gtk_button_new_with_label (_("Revert"));
    keep_button = gtk_button_new_with_label (_("Keep"));
    gtk_widget_set_css_classes (keep_button, (const gchar *[]) { "suggested-action", NULL });
    g_signal_connect (revert_button, "clicked", G_CALLBACK (ui_confirm_revert_clicked), ui);
    g_signal_connect (keep_button, "clicked", G_CALLBACK (ui_confirm_keep_clicked), ui);
    gtk_box_append (GTK_BOX (buttons), revert_button);
    gtk_box_append (GTK_BOX (buttons), keep_button);
    gtk_box_append (GTK_BOX (box), buttons);

    g_signal_connect (dialog, "close-request", G_CALLBACK (ui_confirm_close), ui);

    gtk_window_present (GTK_WINDOW (dialog));

    ui->countdown_source = g_timeout_add_seconds (1, ui_countdown_tick, ui);

    while (!ui->confirm_done)
        g_main_context_iteration (NULL, TRUE);

    if (ui->countdown_source)
    {
        g_source_remove (ui->countdown_source);
        ui->countdown_source = 0;
    }

    {
        GArray *target = ui->confirm_keep ? ui->pending : ui->previous;

        ui->pending = NULL;
        ui->previous = NULL;
        ui_commit_configuration (ui, target);
    }
}

static void
ui_apply_configuration (Ui *ui)
{
    gboolean temporary = ui_has_temporary (ui);

    g_assert (ui->backend != NULL);
    g_assert (ui->applying == FALSE);

    ui->applying = TRUE;
    display_layout_normalize (ui->heads);
    gtk_widget_set_sensitive (ui->apply_button, FALSE);
    gtk_widget_set_sensitive (ui->revert_button, FALSE);

    if (temporary)
    {
        ui->pending = display_heads_copy (ui->heads);
        ui->previous = ui->reported ? display_heads_copy (ui->reported) : NULL;
        display_backend_apply (ui->backend, ui->heads, TRUE, ui_on_temporary_applied, ui);
    }
    else
    {
        ui_commit_configuration (ui, ui->heads);
    }
}

static void
ui_revert_configuration (Ui *ui)
{
    if (!ui->reported || ui->applying)
        return;

    display_heads_free (ui->heads);
    ui->heads = display_heads_copy (ui->reported);
    ui_commit_configuration (ui, ui->heads);
}

static void
ui_update_panel (Ui *ui)
{
    OutputHead *head = ui->selected_head;

    if (ui->updating)
        return;

    ui->updating = TRUE;

    gboolean sensitive = head != NULL && head->enabled && !ui->mirror;
    gboolean on_active = head ? head->enabled : FALSE;

    gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (ui->on_radio), on_active);
    gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (ui->off_radio), !on_active);
    gtk_widget_set_sensitive (ui->on_radio, sensitive);
    gtk_widget_set_sensitive (ui->off_radio, sensitive);

    gtk_widget_set_sensitive (ui->resolution_dropdown, sensitive);
    gtk_widget_set_sensitive (ui->rate_dropdown, sensitive);
    gtk_widget_set_sensitive (ui->rotation_dropdown, sensitive);
    gtk_widget_set_sensitive (ui->scale_dropdown, sensitive);
    gtk_widget_set_sensitive (ui->position_x_spin, sensitive);
    gtk_widget_set_sensitive (ui->position_y_spin, sensitive);
    gtk_widget_set_sensitive (ui->primary_button,
                              ui_has_primary (ui) && sensitive && head && head->enabled && !head->primary);
    gtk_widget_set_visible (ui->primary_button, ui_has_primary (ui));
    gtk_widget_set_visible (ui->mirror_checkbox, ui_has_mirror (ui));
    gtk_check_button_set_active (GTK_CHECK_BUTTON (ui->mirror_checkbox), ui->mirror);

    if (head && head->enabled)
    {
        int w, h;
        display_head_get_preferred_size (head, &w, &h);
        head->width = head->width > 0 ? head->width : w;
        head->height = head->height > 0 ? head->height : h;

        GtkStringList *res_list = GTK_STRING_LIST (gtk_drop_down_get_model (GTK_DROP_DOWN (ui->resolution_dropdown)));
        for (guint i = 0; i < g_list_model_get_n_items (G_LIST_MODEL (res_list)); i++)
        {
            const gchar *text = string_list_get_string (res_list, i);
            int dw, dh;
            if (text && sscanf (text, "%d x %d", &dw, &dh) == 2 && dw == head->width && dh == head->height)
            {
                gtk_drop_down_set_selected (GTK_DROP_DOWN (ui->resolution_dropdown), i);
                break;
            }
        }

        GtkStringList *rate_list = GTK_STRING_LIST (gtk_drop_down_get_model (GTK_DROP_DOWN (ui->rate_dropdown)));
        for (guint i = 0; i < g_list_model_get_n_items (G_LIST_MODEL (rate_list)); i++)
        {
            const gchar *text = string_list_get_string (rate_list, i);
            if (text && g_str_has_suffix (text, " Hz"))
            {
                int rate = (int) (g_ascii_strtod (text, NULL) * 1000);
                if (rate == head->rate)
                {
                    gtk_drop_down_set_selected (GTK_DROP_DOWN (ui->rate_dropdown), i);
                    break;
                }
            }
        }

        gtk_adjustment_set_value (gtk_spin_button_get_adjustment (GTK_SPIN_BUTTON (ui->position_x_spin)), (double) head->x);
        gtk_adjustment_set_value (gtk_spin_button_get_adjustment (GTK_SPIN_BUTTON (ui->position_y_spin)), (double) head->y);
    }

    ui->updating = FALSE;
}

static void
ui_on_toggled (GtkToggleButton *button, gpointer data)
{
    Ui *ui = data;
    OutputHead *head = ui->selected_head;

    if (!head || ui->applying || ui->updating)
        return;

    if (GTK_TOGGLE_BUTTON (ui->on_radio) == button)
        head->enabled = gtk_toggle_button_get_active (button);
    else if (GTK_TOGGLE_BUTTON (ui->off_radio) == button)
        head->enabled = !gtk_toggle_button_get_active (button);

    if (!head->enabled && head->primary)
    {
        for (guint i = 0; i < ui->heads->len; i++)
            g_array_index (ui->heads, OutputHead, i).primary = FALSE;
    }

    if (head->enabled)
    {
        int w, h;
        display_head_get_preferred_size (head, &w, &h);
        head->width = w;
        head->height = h;
        display_heads_place_turned_on (ui->heads, head);
    }
    else
    {
        display_heads_place_disabled (ui->heads);
    }

    display_layout_tidy (ui->heads, NULL);
    ui_update_panel (ui);
    gtk_widget_queue_draw (ui->canvas);
}

static void
ui_on_resolution_changed (GtkDropDown *dropdown, gpointer data)
{
    Ui *ui = data;
    OutputHead *head = ui->selected_head;

    if (!head || ui->applying || ui->updating)
        return;

    GtkStringList *list = GTK_STRING_LIST (gtk_drop_down_get_model (dropdown));
    guint pos = gtk_drop_down_get_selected (dropdown);
    const gchar *text = string_list_get_string (list, pos);
    if (!text)
        return;

    int w = 0, h = 0;
    sscanf (text, "%d x %d", &w, &h);

    int old_w, old_h;
    display_head_get_logical_size (head, &old_w, &old_h);

    head->width = w;
    head->height = h;
    head->enabled = (w > 0 && h > 0);

    if (ui->mirror)
    {
        for (guint i = 0; i < ui->heads->len; i++)
        {
            OutputHead *h2 = &g_array_index (ui->heads, OutputHead, i);
            if (h2->enabled)
            {
                h2->width = w;
                h2->height = h;
            }
        }
    }
    else if (head->enabled)
    {
        display_layout_resized (ui->heads, head, old_w, old_h);
    }
    else
    {
        display_layout_tidy (ui->heads, NULL);
    }

    ui_update_panel (ui);
    gtk_widget_queue_draw (ui->canvas);
}

static void
ui_on_rate_changed (GtkDropDown *dropdown, gpointer data)
{
    Ui *ui = data;
    OutputHead *head = ui->selected_head;

    if (!head || ui->applying || ui->updating)
        return;

    GtkStringList *list = GTK_STRING_LIST (gtk_drop_down_get_model (dropdown));
    guint pos = gtk_drop_down_get_selected (dropdown);
    const gchar *text = string_list_get_string (list, pos);
    if (!text)
        return;

    int rate = 0;
    if (g_str_has_suffix (text, " Hz"))
        rate = (int) (g_ascii_strtod (text, NULL) * 1000);

    head->rate = rate;
    gtk_widget_queue_draw (ui->canvas);
}

static void
ui_on_rotation_changed (GtkDropDown *dropdown, gpointer data)
{
    Ui *ui = data;
    OutputHead *head = ui->selected_head;

    if (!head || ui->applying || ui->updating)
        return;

    GtkStringList *list = GTK_STRING_LIST (gtk_drop_down_get_model (dropdown));
    guint pos = gtk_drop_down_get_selected (dropdown);
    const gchar *text = string_list_get_string (list, pos);
    if (!text)
        return;

    int transform = 0;
    if (g_strcmp0 (text, _("Left")) == 0)
        transform = 1;
    else if (g_strcmp0 (text, _("Right")) == 0)
        transform = 3;
    else if (g_strcmp0 (text, _("Upside Down")) == 0)
        transform = 2;

    int old_w, old_h;
    display_head_get_logical_size (head, &old_w, &old_h);
    head->transform = transform;

    if (ui->mirror)
    {
        for (guint i = 0; i < ui->heads->len; i++)
        {
            OutputHead *h2 = &g_array_index (ui->heads, OutputHead, i);
            if (h2->enabled)
                h2->transform = transform;
        }
    }
    else if (head->enabled)
    {
        display_layout_resized (ui->heads, head, old_w, old_h);
    }

    ui_update_panel (ui);
    gtk_widget_queue_draw (ui->canvas);
}

static void
ui_on_scale_changed (GtkDropDown *dropdown, gpointer data)
{
    Ui *ui = data;
    OutputHead *head = ui->selected_head;

    if (!head || ui->applying || ui->updating)
        return;

    GtkStringList *list = GTK_STRING_LIST (gtk_drop_down_get_model (dropdown));
    guint pos = gtk_drop_down_get_selected (dropdown);
    const gchar *text = string_list_get_string (list, pos);
    if (!text)
        return;

    double scale = g_ascii_strtod (text, NULL);
    int old_w, old_h;
    display_head_get_logical_size (head, &old_w, &old_h);

    head->scale = scale;

    if (ui->mirror)
    {
        for (guint i = 0; i < ui->heads->len; i++)
        {
            OutputHead *h2 = &g_array_index (ui->heads, OutputHead, i);
            if (h2->enabled)
                h2->scale = scale;
        }
    }
    else if (head->enabled)
    {
        display_layout_resized (ui->heads, head, old_w, old_h);
    }

    ui_update_panel (ui);
    gtk_widget_queue_draw (ui->canvas);
}

static void
ui_on_position_changed (GtkSpinButton *spin, gpointer data)
{
    Ui *ui = data;
    OutputHead *head = ui->selected_head;

    if (!head || ui->applying || ui->updating)
        return;

    if (GTK_SPIN_BUTTON (ui->position_x_spin) == spin)
        head->x = (int) gtk_spin_button_get_value (spin);
    else if (GTK_SPIN_BUTTON (ui->position_y_spin) == spin)
        head->y = (int) gtk_spin_button_get_value (spin);

    display_layout_tidy (ui->heads, NULL);
    gtk_widget_queue_draw (ui->canvas);
}

static void
ui_on_primary (GtkButton *button, gpointer data)
{
    Ui *ui = data;
    OutputHead *head = ui->selected_head;

    if (!ui_has_primary (ui) || !head || !head->enabled || ui->applying)
        return;

    for (guint i = 0; i < ui->heads->len; i++)
        g_array_index (ui->heads, OutputHead, i).primary = FALSE;
    head->primary = TRUE;

    ui_update_panel (ui);
    gtk_widget_queue_draw (ui->canvas);
}

static void
ui_on_mirror_changed (GtkCheckButton *button, gpointer data)
{
    Ui *ui = data;

    if (ui->applying || ui->updating)
        return;

    ui->mirror = gtk_check_button_get_active (button);

    if (ui->mirror)
    {
        int w, h;
        if (display_heads_get_clone_size (ui->heads, &w, &h))
            display_heads_mirror (ui->heads, w, h);
        ui->selected_head = NULL;
        for (guint i = 0; i < ui->heads->len; i++)
        {
            OutputHead *h = &g_array_index (ui->heads, OutputHead, i);
            if (h->enabled)
            {
                ui->selected_head = h;
                break;
            }
        }
    }
    else
    {
        display_heads_unmirror (ui->heads);
        display_layout_tidy (ui->heads, NULL);
    }

    ui_update_panel (ui);
    gtk_widget_queue_draw (ui->canvas);
}

static void
ui_on_detect (GtkButton *button, gpointer data)
{
    Ui *ui = data;
    ui_fetch_configuration (ui);
}

static void
ui_build_panel (Ui *ui)
{
    GtkWidget *box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 12);
    gtk_widget_set_hexpand (box, FALSE);
    gtk_widget_set_halign (box, GTK_ALIGN_START);
    gtk_widget_set_size_request (box, 320, -1);

    GtkWidget *scrolled = gtk_scrolled_window_new ();
    gtk_scrolled_window_set_policy (GTK_SCROLLED_WINDOW (scrolled), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_box_append (GTK_BOX (box), scrolled);

    GtkWidget *inner = gtk_box_new (GTK_ORIENTATION_VERTICAL, 12);
    gtk_widget_set_margin_top (inner, 12);
    gtk_widget_set_margin_bottom (inner, 12);
    gtk_widget_set_margin_start (inner, 12);
    gtk_widget_set_margin_end (inner, 12);
    gtk_widget_set_hexpand (inner, TRUE);
    gtk_scrolled_window_set_child (GTK_SCROLLED_WINDOW (scrolled), inner);

    GtkWidget *detect = gtk_button_new_with_label (_("Detect Displays"));
    gtk_widget_set_halign (detect, GTK_ALIGN_START);
    g_signal_connect (detect, "clicked", G_CALLBACK (ui_on_detect), ui);
    gtk_box_append (GTK_BOX (inner), detect);

    ui->mirror_checkbox = gtk_check_button_new_with_label (_("Mirror displays"));
    g_signal_connect (ui->mirror_checkbox, "toggled", G_CALLBACK (ui_on_mirror_changed), ui);
    gtk_box_append (GTK_BOX (inner), ui->mirror_checkbox);

    GtkWidget *sep = gtk_separator_new (GTK_ORIENTATION_HORIZONTAL);
    gtk_box_append (GTK_BOX (inner), sep);

    GtkWidget *on_off_row = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
    ui->on_radio = gtk_toggle_button_new_with_label (_("On"));
    ui->off_radio = gtk_toggle_button_new_with_label (_("Off"));
    gtk_toggle_button_set_group (GTK_TOGGLE_BUTTON (ui->off_radio), GTK_TOGGLE_BUTTON (ui->on_radio));
    gtk_box_append (GTK_BOX (on_off_row), ui->on_radio);
    gtk_box_append (GTK_BOX (on_off_row), ui->off_radio);
    g_signal_connect (ui->on_radio, "toggled", G_CALLBACK (ui_on_toggled), ui);
    g_signal_connect (ui->off_radio, "toggled", G_CALLBACK (ui_on_toggled), ui);
    gtk_box_append (GTK_BOX (inner), on_off_row);

    GtkWidget *res_row = gtk_box_new (GTK_ORIENTATION_VERTICAL, 4);
    GtkWidget *res_label = gtk_label_new_with_mnemonic (_("_Resolution"));
    gtk_widget_set_halign (res_label, GTK_ALIGN_START);
    gtk_box_append (GTK_BOX (res_row), res_label);
    ui->resolution_dropdown = gtk_drop_down_new (G_LIST_MODEL (gtk_string_list_new (NULL)), NULL);
    gtk_label_set_mnemonic_widget (GTK_LABEL (res_label), ui->resolution_dropdown);
    gtk_box_append (GTK_BOX (res_row), ui->resolution_dropdown);
    g_signal_connect (ui->resolution_dropdown, "notify::selected", G_CALLBACK (ui_on_resolution_changed), ui);
    gtk_box_append (GTK_BOX (inner), res_row);

    GtkWidget *rate_row = gtk_box_new (GTK_ORIENTATION_VERTICAL, 4);
    GtkWidget *rate_label = gtk_label_new_with_mnemonic (_("_Refresh rate"));
    gtk_widget_set_halign (rate_label, GTK_ALIGN_START);
    gtk_box_append (GTK_BOX (rate_row), rate_label);
    ui->rate_dropdown = gtk_drop_down_new (G_LIST_MODEL (gtk_string_list_new (NULL)), NULL);
    gtk_label_set_mnemonic_widget (GTK_LABEL (rate_label), ui->rate_dropdown);
    gtk_box_append (GTK_BOX (rate_row), ui->rate_dropdown);
    g_signal_connect (ui->rate_dropdown, "notify::selected", G_CALLBACK (ui_on_rate_changed), ui);
    gtk_box_append (GTK_BOX (inner), rate_row);

    GtkWidget *rot_row = gtk_box_new (GTK_ORIENTATION_VERTICAL, 4);
    GtkWidget *rot_label = gtk_label_new_with_mnemonic (_("_Rotation"));
    gtk_widget_set_halign (rot_label, GTK_ALIGN_START);
    gtk_box_append (GTK_BOX (rot_row), rot_label);
    ui->rotation_dropdown = gtk_drop_down_new (G_LIST_MODEL (gtk_string_list_new ((const gchar * const []) {
        _("Normal"), _("Left"), _("Right"), _("Upside Down"), NULL
    })), NULL);
    gtk_label_set_mnemonic_widget (GTK_LABEL (rot_label), ui->rotation_dropdown);
    gtk_box_append (GTK_BOX (rot_row), ui->rotation_dropdown);
    g_signal_connect (ui->rotation_dropdown, "notify::selected", G_CALLBACK (ui_on_rotation_changed), ui);
    gtk_box_append (GTK_BOX (inner), rot_row);

    GtkWidget *scale_row = gtk_box_new (GTK_ORIENTATION_VERTICAL, 4);
    GtkWidget *scale_label = gtk_label_new_with_mnemonic (_("_Scale"));
    gtk_widget_set_halign (scale_label, GTK_ALIGN_START);
    gtk_box_append (GTK_BOX (scale_row), scale_label);
    ui->scale_dropdown = gtk_drop_down_new (G_LIST_MODEL (gtk_string_list_new ((const gchar * const []) {
        "1.00", "1.25", "1.50", "1.75", "2.00", NULL
    })), NULL);
    gtk_label_set_mnemonic_widget (GTK_LABEL (scale_label), ui->scale_dropdown);
    gtk_box_append (GTK_BOX (scale_row), ui->scale_dropdown);
    g_signal_connect (ui->scale_dropdown, "notify::selected", G_CALLBACK (ui_on_scale_changed), ui);
    gtk_box_append (GTK_BOX (inner), scale_row);

    GtkWidget *pos_row = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
    GtkWidget *pos_label = gtk_label_new (_("Position"));
    gtk_widget_set_halign (pos_label, GTK_ALIGN_START);
    gtk_box_append (GTK_BOX (pos_row), pos_label);
    GtkWidget *x_label = gtk_label_new_with_mnemonic (_("_X:"));
    gtk_box_append (GTK_BOX (pos_row), x_label);
    ui->position_x_spin = gtk_spin_button_new_with_range (0, 10000, 1);
    gtk_label_set_mnemonic_widget (GTK_LABEL (x_label), ui->position_x_spin);
    GtkWidget *y_label = gtk_label_new_with_mnemonic (_("_Y:"));
    gtk_box_append (GTK_BOX (pos_row), y_label);
    ui->position_y_spin = gtk_spin_button_new_with_range (0, 10000, 1);
    gtk_label_set_mnemonic_widget (GTK_LABEL (y_label), ui->position_y_spin);
    gtk_box_append (GTK_BOX (pos_row), ui->position_x_spin);
    gtk_box_append (GTK_BOX (pos_row), ui->position_y_spin);
    g_signal_connect (ui->position_x_spin, "value-changed", G_CALLBACK (ui_on_position_changed), ui);
    g_signal_connect (ui->position_y_spin, "value-changed", G_CALLBACK (ui_on_position_changed), ui);
    gtk_box_append (GTK_BOX (inner), pos_row);

    ui->primary_button = gtk_button_new_with_label (_("Set as Primary"));
    g_signal_connect (ui->primary_button, "clicked", G_CALLBACK (ui_on_primary), ui);
    gtk_box_append (GTK_BOX (inner), ui->primary_button);

    ui->panel = box;
}

static void
ui_rebuild_gui (Ui *ui)
{
    if (!ui->panel)
        return;

    ui_update_panel (ui);

    GtkStringList *res_list = gtk_string_list_new (NULL);
    if (ui->selected_head && ui->selected_head->enabled)
    {
        for (guint i = 0; i < ui->selected_head->modes->len; i++)
        {
            Mode *mode = &g_array_index (ui->selected_head->modes, Mode, i);
            char *str = ui_mode_string (mode->width, mode->height);
            gtk_string_list_append (res_list, str);
            g_free (str);
        }
    }
    gtk_drop_down_set_model (GTK_DROP_DOWN (ui->resolution_dropdown), G_LIST_MODEL (res_list));
    g_object_unref (res_list);

    GtkStringList *rate_list = gtk_string_list_new (NULL);
    if (ui->selected_head && ui->selected_head->enabled)
    {
        int w, h;
        display_head_get_size (ui->selected_head, &w, &h);
        for (guint i = 0; i < ui->selected_head->modes->len; i++)
        {
            Mode *mode = &g_array_index (ui->selected_head->modes, Mode, i);
            if (mode->width != w || mode->height != h)
                continue;
            char *str = ui_rate_string (mode->rate);
            gtk_string_list_append (rate_list, str);
            g_free (str);
        }
    }
    gtk_drop_down_set_model (GTK_DROP_DOWN (ui->rate_dropdown), G_LIST_MODEL (rate_list));
    g_object_unref (rate_list);
}

static void
ui_build_header (Ui *ui)
{
    GtkWidget *header = gtk_header_bar_new ();
    gtk_window_set_titlebar (GTK_WINDOW (ui->window), header);

    ui->apply_button = gtk_button_new_with_label (_("Apply"));
    gtk_widget_set_css_classes (ui->apply_button, (const gchar *[]) { "suggested-action", NULL });
    g_signal_connect (ui->apply_button, "clicked", G_CALLBACK (ui_apply_configuration), ui);
    gtk_header_bar_pack_end (GTK_HEADER_BAR (header), ui->apply_button);

    ui->revert_button = gtk_button_new_with_label (_("Revert"));
    g_signal_connect (ui->revert_button, "clicked", G_CALLBACK (ui_revert_configuration), ui);
    gtk_header_bar_pack_end (GTK_HEADER_BAR (header), ui->revert_button);

    ui->status_label = gtk_label_new (NULL);
    gtk_label_set_ellipsize (GTK_LABEL (ui->status_label), PANGO_ELLIPSIZE_END);
    gtk_widget_set_hexpand (ui->status_label, TRUE);
    gtk_header_bar_set_title_widget (GTK_HEADER_BAR (header), ui->status_label);
}

void
ui_activate (GtkApplication *app, gpointer data)
{
    Ui *ui = data;

    ui->window = gtk_application_window_new (app);
    gtk_window_set_title (GTK_WINDOW (ui->window), _("Display Settings"));
    gtk_window_set_default_size (GTK_WINDOW (ui->window), 900, 600);

    ui_build_header (ui);

    GtkWidget *main_box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_window_set_child (GTK_WINDOW (ui->window), main_box);

    GtkWidget *canvas_scrolled = gtk_scrolled_window_new ();
    gtk_scrolled_window_set_policy (GTK_SCROLLED_WINDOW (canvas_scrolled), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    gtk_widget_set_hexpand (canvas_scrolled, TRUE);
    gtk_widget_set_vexpand (canvas_scrolled, TRUE);
    gtk_box_append (GTK_BOX (main_box), canvas_scrolled);

    ui->canvas = gtk_drawing_area_new ();
    gtk_widget_set_size_request (ui->canvas, 600, 400);
    gtk_drawing_area_set_draw_func (GTK_DRAWING_AREA (ui->canvas), ui_canvas_draw, ui, NULL);
    gtk_scrolled_window_set_child (GTK_SCROLLED_WINDOW (canvas_scrolled), ui->canvas);

    ui_build_panel (ui);
    gtk_box_append (GTK_BOX (main_box), ui->panel);

    gtk_window_present (GTK_WINDOW (ui->window));

    ui_fetch_configuration (ui);
}

Ui *
ui_new (DisplayProfiles *profiles)
{
    Ui *ui = g_new0 (Ui, 1);
    ui->profiles = profiles;
    ui->heads = g_array_new (FALSE, FALSE, sizeof (OutputHead));
    return ui;
}

void
ui_set_backend (Ui *ui, DisplayBackend *backend)
{
    ui->backend = backend;
}

void
ui_show (Ui *ui)
{
    if (ui->window)
        gtk_window_present (GTK_WINDOW (ui->window));
}

void
ui_free (Ui *ui)
{
    if (!ui)
        return;

    display_backend_free (ui->backend);
    display_profiles_free (ui->profiles);
    display_heads_free (ui->heads);
    display_heads_free (ui->reported);
    display_heads_free (ui->previous);
    display_heads_free (ui->pending);
    g_free (ui);
}
