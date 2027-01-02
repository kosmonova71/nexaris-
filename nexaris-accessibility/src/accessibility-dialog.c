#include "accessibility-settings.h"

#include <gtk/gtk.h>

static GSettings *settings = NULL;

static GtkWidget *create_switch_row(const gchar *title,
                                    const gchar *subtitle,
                                    const gchar *key) {
  GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
  GtkWidget *label_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
  GtkWidget *title_label = gtk_label_new(title);
  GtkWidget *switch_ = gtk_switch_new();

  gtk_widget_set_hexpand(label_box, TRUE);
  gtk_widget_set_halign(label_box, GTK_ALIGN_START);
  gtk_label_set_xalign(GTK_LABEL(title_label), 0.0);
  gtk_label_set_ellipsize(GTK_LABEL(title_label), PANGO_ELLIPSIZE_NONE);

  if (subtitle != NULL && subtitle[0] != '\0') {
    GtkWidget *sub_label = gtk_label_new(subtitle);
    gtk_label_set_xalign(GTK_LABEL(sub_label), 0.0);
    gtk_label_set_ellipsize(GTK_LABEL(sub_label), PANGO_ELLIPSIZE_NONE);
    gtk_widget_add_css_class(sub_label, "dim-label");
    gtk_label_set_wrap(GTK_LABEL(sub_label), TRUE);
    gtk_label_set_max_width_chars(GTK_LABEL(sub_label), 44);
    gtk_box_append(GTK_BOX(label_box), sub_label);
  }

  gtk_box_append(GTK_BOX(label_box), title_label);
  gtk_label_set_mnemonic_widget(GTK_LABEL(title_label), switch_);
  gtk_box_append(GTK_BOX(row), label_box);
  gtk_box_append(GTK_BOX(row), switch_);

  g_settings_bind(settings, key, switch_, "active", G_SETTINGS_BIND_DEFAULT);
  return row;
}

static GtkWidget *create_section_header(const gchar *title) {
  GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
  GtkWidget *label = gtk_label_new(NULL);
  GtkWidget *sep = gtk_separator_new(GTK_ORIENTATION_HORIZONTAL);

  gtk_label_set_markup(GTK_LABEL(label), title);
  gtk_widget_add_css_class(label, "section-title");
  gtk_label_set_xalign(GTK_LABEL(label), 0.0);
  gtk_box_append(GTK_BOX(box), label);
  gtk_box_append(GTK_BOX(box), sep);
  return box;
}

static GtkWidget *create_spin_row(const gchar *title,
                                  const gchar *subtitle,
                                  const gchar *key,
                                  gdouble min,
                                  gdouble max,
                                  gdouble step) {
  GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
  GtkWidget *label_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
  GtkWidget *title_label = gtk_label_new(title);
  GtkWidget *spin = gtk_spin_button_new_with_range(min, max, step);
  GtkWidget *adj_label = gtk_label_new(NULL);

  gtk_widget_set_hexpand(label_box, TRUE);
  gtk_widget_set_halign(label_box, GTK_ALIGN_START);
  gtk_label_set_xalign(GTK_LABEL(title_label), 0.0);
  gtk_label_set_ellipsize(GTK_LABEL(title_label), PANGO_ELLIPSIZE_NONE);

  if (subtitle != NULL && subtitle[0] != '\0') {
    GtkWidget *sub_label = gtk_label_new(subtitle);
    gtk_label_set_xalign(GTK_LABEL(sub_label), 0.0);
    gtk_label_set_ellipsize(GTK_LABEL(sub_label), PANGO_ELLIPSIZE_NONE);
    gtk_widget_add_css_class(sub_label, "dim-label");
    gtk_label_set_wrap(GTK_LABEL(sub_label), TRUE);
    gtk_label_set_max_width_chars(GTK_LABEL(sub_label), 44);
    gtk_box_append(GTK_BOX(label_box), sub_label);
  }

  gtk_box_append(GTK_BOX(label_box), title_label);
  gtk_label_set_mnemonic_widget(GTK_LABEL(title_label), spin);
  gtk_box_append(GTK_BOX(row), label_box);
  gtk_box_append(GTK_BOX(row), spin);
  gtk_box_append(GTK_BOX(row), adj_label);

  g_settings_bind(settings, key, spin, "value", G_SETTINGS_BIND_DEFAULT);
  return row;
}

static void activate(GtkApplication *app, gpointer user_data) {
  settings = nexaris_accessibility_settings_ref();

  GtkWidget *win = gtk_application_window_new(app);
  gtk_window_set_title(GTK_WINDOW(win), "Accessibility");
  /* Use reasonable default size, but allow window to size to content */
  gtk_window_set_default_size(GTK_WINDOW(win), 600, 500);
  /* Set minimum size to prevent window from being too small */
  gtk_widget_set_size_request(win, 400, 300);

  GtkWidget *outer = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
  gtk_widget_set_margin_top(outer, 12);
  gtk_widget_set_margin_bottom(outer, 12);
  gtk_widget_set_margin_start(outer, 12);
  gtk_widget_set_margin_end(outer, 12);

  GtkWidget *scrolled = gtk_scrolled_window_new();
  gtk_widget_set_hexpand(scrolled, TRUE);
  gtk_widget_set_vexpand(scrolled, TRUE);
  gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scrolled),
                                 GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);

  GtkWidget *content = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
  gtk_widget_set_margin_top(content, 6);
  gtk_widget_set_margin_bottom(content, 6);
  gtk_widget_set_margin_start(content, 6);
  gtk_widget_set_margin_end(content, 6);

  gtk_box_append(GTK_BOX(outer), scrolled);
  gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scrolled), content);

  /* Vision */
  gtk_box_append(GTK_BOX(content), create_section_header("<b>Vision</b>"));
  gtk_box_append(GTK_BOX(content), create_switch_row("High contrast",
      "Use high contrast colours system-wide.", "high-contrast"));
  gtk_box_append(GTK_BOX(content), create_switch_row("Screen magnifier",
      "Enable compositor-level screen magnification.", "screen-magnifier"));
  gtk_box_append(GTK_BOX(content), create_spin_row("Magnifier factor",
      "Screen magnification factor applied by the compositor.",
      "magnifier-factor", 1.0, 8.0, 0.1));
  gtk_box_append(GTK_BOX(content), create_switch_row("Colour filters",
      "Apply colour filters to the display output.", "color-filters"));
  gtk_box_append(GTK_BOX(content), create_switch_row("Text scaling",
      "Enable system-wide text scaling.", "text-scaling"));

  /* Hearing */
  gtk_box_append(GTK_BOX(content), create_section_header("<b>Hearing</b>"));
  gtk_box_append(GTK_BOX(content), create_switch_row("Visual sound alerts",
      "Show visual alerts for system sounds.", "visual-alerts"));
  gtk_box_append(GTK_BOX(content), create_switch_row("Speech notifications",
      "Speak desktop notifications using the screen reader.", "speech-notifications"));

  /* Keyboard */
  gtk_box_append(GTK_BOX(content), create_section_header("<b>Keyboard</b>"));
  gtk_box_append(GTK_BOX(content), create_switch_row("On-screen keyboard",
      "Show the on-screen keyboard.", "on-screen-keyboard"));
  gtk_box_append(GTK_BOX(content), create_switch_row("Sticky keys",
      "Press modifier keys one at a time instead of simultaneously.", "sticky-keys"));
  gtk_box_append(GTK_BOX(content), create_switch_row("Slow keys",
      "Delay key acceptance until a key is held for a set period.", "slow-keys"));
  gtk_box_append(GTK_BOX(content), create_switch_row("Bounce keys",
      "Ignore rapid repeated presses of the same key.", "bounce-keys"));

  /* Screen reader */
  gtk_box_append(GTK_BOX(content), create_section_header("<b>Screen Reader</b>"));
  gtk_box_append(GTK_BOX(content), create_switch_row("Enable screen reader",
      "Enable the screen reader (Orca via AT-SPI2).", "screen-reader"));

  gtk_window_set_child(GTK_WINDOW(win), outer);
  gtk_window_present(GTK_WINDOW(win));
}

int main(int argc, char **argv) {
  GtkApplication *app = gtk_application_new("org.nexaris.AccessibilitySettings",
                                            G_APPLICATION_DEFAULT_FLAGS);
  g_signal_connect(app, "activate", G_CALLBACK(activate), NULL);
  int status = g_application_run(G_APPLICATION(app), argc, argv);
  g_object_unref(app);
  return status;
}
