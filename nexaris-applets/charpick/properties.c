/* properties.c -- properties dialog box and session management for character
 * picker applet. Much of this is adapted from modemlights/properties.c
 */

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include "charpick.h"

#include <string.h>

#include <atk/atkrelation.h>
#include <gtk/gtk.h>

void
register_stock_for_edit (void)
{
    /* GTK4 removed GtkStockItem/GtkIconFactory; the Edit button now
     * uses a plain label + icon name directly. */
}

/* sets accessible name and description */

static void
set_access_namedesc (GtkWidget   *widget,
                     const gchar *name,
                     const gchar *desc)
{
    AtkObject *obj;

    obj = gtk_widget_get_accessible (widget);
    if (! GTK_IS_ACCESSIBLE (obj))
        return;

    if (desc)
        atk_object_set_description (obj, desc);
    if (name)
        atk_object_set_name (obj, name);
}

void
add_edit_dialog_create (charpick_data *curr_data, gchar *string, gchar *title)
{
    GtkWidget *dialog;
    GtkWidget *entry;
    GtkWidget *dbox;
    GtkWidget *vbox;
    GtkWidget *hbox;
    GtkWidget *label;

    dialog = nexarisapplets_dialog_new_with_buttons (_(title),
                                          GTK_WINDOW (curr_data->propwindow),
                                          GTK_DIALOG_DESTROY_WITH_PARENT,
                                          "gtk-cancel", GTK_RESPONSE_CANCEL,
                                          "gtk-ok", GTK_RESPONSE_OK,
                                          NULL);

    gtk_window_set_transient_for (GTK_WINDOW (dialog),
                                  GTK_WINDOW (curr_data->propwindow));
    gtk_widget_set_sensitive (curr_data->propwindow, FALSE);

    nexarisapplets_dialog_set_default_response (GTK_DIALOG (dialog), GTK_RESPONSE_OK);
    gtk_container_set_border_width (GTK_CONTAINER (dialog), 5);
    gtk_box_set_spacing (GTK_BOX (gtk_dialog_get_content_area (GTK_DIALOG (dialog))), 2);

    dbox = gtk_dialog_get_content_area (GTK_DIALOG (dialog));

    vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 12);
    gtk_box_pack_start (GTK_BOX (dbox), vbox, TRUE, TRUE, 0);
    gtk_container_set_border_width (GTK_CONTAINER (vbox), 5);

    hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 12);
    gtk_box_pack_start (GTK_BOX (vbox), hbox, TRUE, TRUE, 0);

    label = gtk_label_new_with_mnemonic (_("_Palette:"));
    gtk_box_pack_start (GTK_BOX (hbox), label, FALSE, FALSE, 0);

    entry = gtk_entry_new ();
    gtk_label_set_mnemonic_widget (GTK_LABEL (label), entry);
    gtk_entry_set_activates_default (GTK_ENTRY (entry), TRUE);
    gtk_box_pack_start (GTK_BOX (hbox), entry, TRUE, TRUE, 0);

    set_access_namedesc (entry, _("Palette entry"),
                         _("Modify a palette by adding or removing characters"));
    if (string)
        gtk_entry_set_text (GTK_ENTRY (entry), string);

    curr_data->add_edit_dialog = dialog;
    curr_data->add_edit_entry = entry;
}

static gboolean
charlist_equal (gpointer data, gpointer user_data)
{
    return g_ascii_strcasecmp (data, (const char *) user_data) == 0;
}

static void
palette_factory_setup (GtkListItemFactory *factory, GtkListItem *list_item)
{
    GtkWidget *label = gtk_label_new (NULL);

    (void) factory;
    gtk_label_set_xalign (GTK_LABEL (label), 0.0);
    gtk_list_item_set_child (GTK_LIST_ITEM (list_item), label);
}

static void
palette_factory_bind (GtkListItemFactory *factory, GtkListItem *list_item)
{
    GtkStringObject *item = GTK_STRING_OBJECT (gtk_list_item_get_item (list_item));
    GtkWidget *label = gtk_list_item_get_child (GTK_LIST_ITEM (list_item));

    (void) factory;
    gtk_label_set_text (GTK_LABEL (label), gtk_string_object_get_string (item));
}

static gboolean
selected_palette (charpick_data *curr_data, guint *position, char **charlist)
{
    GtkSingleSelection *selection = curr_data->pref_selection;

    *position = gtk_single_selection_get_selected (selection);
    if (*position == GTK_INVALID_LIST_POSITION)
        return FALSE;

    *charlist = (char *) gtk_string_list_get_string (curr_data->pref_list, *position);
    return TRUE;
}

static void
add_palette_cb (GtkDialog     *dialog,
                int            response_id,
                charpick_data *curr_data)
{
    GList *list;
    char *new;
    guint position;
    gboolean first;

    (void) dialog;
    gtk_widget_set_sensitive (curr_data->propwindow, TRUE);

    if (response_id != GTK_RESPONSE_OK) {
        gtk_widget_destroy (curr_data->add_edit_dialog);
        return;
    }

    new = gtk_editable_get_chars (GTK_EDITABLE (curr_data->add_edit_entry), 0, -1);

    gtk_widget_destroy (curr_data->add_edit_dialog);

    if (!new || strlen (new) == 0) {
        g_free (new);
        return;
    }

    first = (curr_data->chartable == NULL);
    list = g_list_append (curr_data->chartable, new);
    curr_data->chartable = list;

    if (first) {
        g_free (curr_data->charlist);
        curr_data->charlist = g_strdup (curr_data->chartable->data);
        build_table (curr_data);

        if (g_settings_is_writable (curr_data->settings, "current-list"))
            g_settings_set_string (curr_data->settings,
                                   "current-list",
                                   curr_data->charlist);
    }

    save_chartable (curr_data);
    populate_menu (curr_data);

    gtk_string_list_append (curr_data->pref_list, new);
    position = g_list_model_get_n_items (G_LIST_MODEL (curr_data->pref_list)) - 1;
    gtk_single_selection_set_selected (curr_data->pref_selection, position);
    gtk_list_view_scroll_to (GTK_LIST_VIEW (curr_data->pref_tree), position,
                            GTK_LIST_SCROLL_NONE, NULL);
}

static void
edit_palette_cb (GtkDialog     *dialog,
                 int            response_id,
                 charpick_data *curr_data)
{
    GList *node;
    char  *new;
    char  *old;
    char  *glist_str;
    guint  position;
    gboolean was_current;

    gtk_widget_set_sensitive (curr_data->propwindow, TRUE);

    if (response_id != GTK_RESPONSE_OK) {
        gtk_widget_destroy (curr_data->add_edit_dialog);
        return;
    }

    new = gtk_editable_get_chars (GTK_EDITABLE (curr_data->add_edit_entry), 0, -1);

    gtk_widget_destroy (curr_data->add_edit_dialog);

    if (!new || strlen (new) == 0) {
        g_free (new);
        return;
    }

    if (!selected_palette (curr_data, &position, &old)) {
        g_free (new);
        return;
    }

    if (g_ascii_strcasecmp (new, old) == 0) {
        g_free (new);
        return;
    }

    node = g_list_find_custom (curr_data->chartable, old, (GCompareFunc) charlist_equal);
    if (node == NULL) {
        g_free (new);
        return;
    }

    was_current = g_ascii_strcasecmp (curr_data->charlist, old) == 0;
    glist_str = node->data;
    node->data = new;
    g_free (glist_str);

    {
        const char *replacements[] = { new, NULL };
        gtk_string_list_splice (curr_data->pref_list, position, 1, replacements);
    }

    if (was_current) {
        g_free (curr_data->charlist);
        curr_data->charlist = g_strdup (new);
        build_table (curr_data);

        if (g_settings_is_writable (curr_data->settings, "current-list"))
            g_settings_set_string (curr_data->settings,
                                   "current-list",
                                   curr_data->charlist);
    }

    save_chartable (curr_data);
    populate_menu (curr_data);
    g_free (new);
}

static void
add_palette (GtkButton     *buttonk,
             charpick_data *curr_data)
{
    if (curr_data->add_edit_dialog == NULL) {
        add_edit_dialog_create (curr_data, NULL, _("Add Palette"));

        g_signal_connect (curr_data->add_edit_dialog, "response",
                          G_CALLBACK (add_palette_cb),
                          curr_data);

        g_signal_connect (curr_data->add_edit_dialog, "response",
                          G_CALLBACK (gtk_widget_destroyed),
                          &curr_data->add_edit_dialog);

        gtk_widget_set_visible (curr_data->add_edit_dialog, TRUE);
     } else {
        gtk_window_present (GTK_WINDOW (curr_data->add_edit_dialog));
    }
}

static void
edit_palette (GtkButton     *button,
              charpick_data *curr_data)
{
    char *charlist;
    guint position;

    if (curr_data->add_edit_dialog == NULL) {
        if (!selected_palette (curr_data, &position, &charlist))
            return;

        add_edit_dialog_create (curr_data, charlist, _("Edit Palette"));

        g_signal_connect (curr_data->add_edit_dialog, "response",
                          G_CALLBACK (edit_palette_cb),
                          curr_data);

        g_signal_connect (curr_data->add_edit_dialog, "response",
                          G_CALLBACK (gtk_widget_destroyed),
                          &curr_data->add_edit_dialog);

        gtk_widget_set_visible (curr_data->add_edit_dialog, TRUE);
     } else {
        gtk_window_present (GTK_WINDOW (curr_data->add_edit_dialog));
    }
}

static void
delete_palette (GtkButton     *button,
                charpick_data *curr_data)
{
    GList *node;
    char  *charlist;
    guint  position;
    gboolean was_current;

    if (!selected_palette (curr_data, &position, &charlist))
        return;

    node = g_list_find_custom (curr_data->chartable, charlist,
                              (GCompareFunc) charlist_equal);
    if (node == NULL)
        return;

    was_current = g_ascii_strcasecmp (curr_data->charlist, charlist) == 0;

    if (was_current) {
        GList *remaining = node->next != NULL ? node->next :
                           (node->prev != NULL ? node->prev : NULL);

        g_free (curr_data->charlist);
        curr_data->charlist = remaining != NULL ? g_strdup (remaining->data) : g_strdup ("");
    }

    gtk_string_list_remove (curr_data->pref_list, position);
    curr_data->chartable = g_list_delete_link (curr_data->chartable, node);

    if (was_current) {
        build_table (curr_data);
        if (g_settings_is_writable (curr_data->settings, "current-list"))
            g_settings_set_string (curr_data->settings,
                                   "current-list",
                                   curr_data->charlist);
    }

    save_chartable (curr_data);
    populate_menu (curr_data);

    gtk_widget_grab_focus (curr_data->pref_tree);
}

static void
selection_changed (GObject     *object,
                   GParamSpec  *pspec,
                   gpointer     data)
{
    GtkWidget *scrolled = data;
    GtkWidget *edit_button, *delete_button;
    gboolean selected;

    (void) pspec;
    selected = gtk_single_selection_get_selected_item (GTK_SINGLE_SELECTION (object)) != NULL;

    edit_button = g_object_get_data (G_OBJECT (scrolled), "edit_button");
    if (edit_button)
        gtk_widget_set_sensitive (edit_button, selected);
    delete_button = g_object_get_data (G_OBJECT (scrolled), "delete_button");
    if (delete_button)
        gtk_widget_set_sensitive (delete_button, selected);
}

static GtkWidget *
create_palettes_tree (charpick_data *curr_data,
                      GtkWidget     *label)
{
    GtkWidget *scrolled;
    GtkWidget *tree;
    GtkStringList *list;
    GtkListItemFactory *factory;
    const char *empty_strings[] = { NULL };
    const char **strings;
    GList *gl;
    guint n, i;

    scrolled = gtk_scrolled_window_new (NULL, NULL);
    gtk_scrolled_window_set_shadow_type (GTK_SCROLLED_WINDOW (scrolled),
                                         GTK_SHADOW_IN);
    gtk_scrolled_window_set_policy (GTK_SCROLLED_WINDOW (scrolled),
                                    GTK_POLICY_AUTOMATIC,
                                    GTK_POLICY_AUTOMATIC);

    n = g_list_length (curr_data->chartable);
    if (n == 0) {
        strings = empty_strings;
    } else {
        strings = g_new0 (const char *, n + 1);
        i = 0;
        for (gl = curr_data->chartable; gl != NULL; gl = g_list_next (gl))
            strings[i++] = gl->data;
    }

    list = gtk_string_list_new (strings);
    if (n != 0)
        g_free (strings);

    curr_data->pref_list = list;
    curr_data->pref_selection = gtk_single_selection_new (G_LIST_MODEL (list));

    factory = gtk_signal_list_item_factory_new ();
    g_signal_connect (factory, "setup",
                      G_CALLBACK (palette_factory_setup), NULL);
    g_signal_connect (factory, "bind",
                      G_CALLBACK (palette_factory_bind), NULL);

    tree = gtk_list_view_new (GTK_SELECTION_MODEL (curr_data->pref_selection), factory);
    curr_data->pref_tree = tree;
    gtk_label_set_mnemonic_widget (GTK_LABEL (label), tree);
    gtk_container_add (GTK_CONTAINER (scrolled), tree);
    set_access_namedesc (tree,
                         _("Palettes list"),
                         _("List of available palettes"));

    g_object_unref (G_OBJECT (factory));
    g_object_unref (G_OBJECT (list));

    return scrolled;
}

static GtkWidget *
create_hig_catagory (GtkWidget *main_box,
                     gchar *title)
{
    GtkWidget *vbox, *vbox2, *hbox;
    GtkWidget *label;
    gchar *tmp;

    vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 6);
    gtk_box_pack_start (GTK_BOX (main_box), vbox, TRUE, TRUE, 0);

    tmp = g_markup_printf_escaped ("<b>%s</b>", title);
    label = gtk_label_new (NULL);
    gtk_label_set_xalign (GTK_LABEL (label), 0.0);
    gtk_label_set_markup (GTK_LABEL (label), tmp);
    g_free (tmp);
    gtk_box_pack_start (GTK_BOX (vbox), label, FALSE, FALSE, 0);

    hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_box_pack_start (GTK_BOX (vbox), hbox, TRUE, TRUE, 0);
    
    label = gtk_label_new ("    ");
    gtk_box_pack_start (GTK_BOX (hbox), label, FALSE, FALSE, 0);
    
    vbox2 = gtk_box_new (GTK_ORIENTATION_VERTICAL, 6);
    gtk_box_pack_start (GTK_BOX (hbox), vbox2, TRUE, TRUE, 0);

    return vbox2;
}

static void
default_chars_frame_create (charpick_data *curr_data)
{
    GtkWidget *dialog = curr_data->propwindow;
    GtkWidget *dbox;
    GtkWidget *vbox;
    GtkWidget *vbox1;
    GtkWidget *vbox2;
    GtkWidget *vbox3;
    GtkWidget *hbox;
    GtkWidget *label;
    GtkWidget *scrolled;
    GtkWidget *button;

    dbox = gtk_dialog_get_content_area (GTK_DIALOG (dialog));

    vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 18);
    gtk_container_set_border_width (GTK_CONTAINER (vbox), 5);
    gtk_box_pack_start (GTK_BOX (dbox), vbox, TRUE, TRUE, 0);

    vbox1 = create_hig_catagory (vbox, _("Character Palette")); 

    vbox3 = gtk_box_new (GTK_ORIENTATION_VERTICAL, 6);
    gtk_box_pack_start (GTK_BOX (vbox1), vbox3, TRUE, TRUE, 0);

    label = gtk_label_new_with_mnemonic (_("_Palettes:"));
    gtk_box_pack_start (GTK_BOX (vbox3), label, FALSE, FALSE, 0);
    gtk_label_set_xalign (GTK_LABEL (label), 0.0);
    gtk_widget_set_visible (label, TRUE);

    hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 12);
    gtk_box_pack_start (GTK_BOX (vbox3), hbox, TRUE, TRUE, 0); 
    scrolled = create_palettes_tree (curr_data, label);
    gtk_box_pack_start (GTK_BOX (hbox), scrolled, TRUE, TRUE, 0);

    vbox2 = gtk_box_new (GTK_ORIENTATION_VERTICAL, 6);
    gtk_box_pack_start (GTK_BOX (hbox), vbox2, FALSE, FALSE, 0);

    button = GTK_WIDGET (g_object_new (GTK_TYPE_BUTTON,
                         "label", "gtk-add",
                         "use-stock", TRUE,
                         "use-underline", TRUE,
                         NULL));

    gtk_box_pack_start (GTK_BOX (vbox2), button, FALSE, FALSE, 0);
    g_signal_connect (button, "clicked",
                      G_CALLBACK (add_palette),
                      curr_data);
    set_access_namedesc (button, _("Add button"),
                         _("Click to add a new palette"));

    button = gtk_button_new_with_mnemonic (_("_Edit"));
    gtk_button_set_icon_name (GTK_BUTTON (button), "document-edit");

    gtk_box_pack_start (GTK_BOX (vbox2), button, FALSE, FALSE, 0);
    g_signal_connect (button, "clicked",
                      G_CALLBACK (edit_palette),
                      curr_data);
    g_object_set_data (G_OBJECT (scrolled),
                       "edit_button", button);
    set_access_namedesc (button, _("Edit button"),
                         _("Click to edit the selected palette"));

    button = GTK_WIDGET (g_object_new (GTK_TYPE_BUTTON,
                         "label", "gtk-delete",
                         "use-stock", TRUE,
                         "use-underline", TRUE,
                         NULL));

    gtk_box_pack_start (GTK_BOX (vbox2), button, FALSE, FALSE, 0);
    g_signal_connect (button, "clicked",
                      G_CALLBACK (delete_palette),
                      curr_data);
    g_object_set_data (G_OBJECT (scrolled),
                       "delete_button", button);
    set_access_namedesc (button, _("Delete button"),
                         _("Click to delete the selected palette"));

    g_signal_connect (curr_data->pref_selection, "notify::selected-item",
                      G_CALLBACK (selection_changed), scrolled);
    selection_changed (G_OBJECT (curr_data->pref_selection), NULL, scrolled);

    if (! g_settings_is_writable (curr_data->settings, "chartable"))
        gtk_widget_set_sensitive (vbox3, FALSE);

    return;
}

static void
phelp_cb (GtkDialog *dialog,
          gint       tab,
          gpointer   data)
{
    GError *error = NULL;

    gtk_show_uri_on_window (GTK_WINDOW (dialog),
                            "help:nexaris-char-palette/charpick-prefs",
                            gtk_get_current_event_time (),
                            &error);

    if (error) { /* FIXME: the user needs to see this */
        g_warning ("help error: %s\n", error->message);
        g_error_free (error);
        error = NULL;
    }
}

static void
response_cb (GtkDialog *dialog,
             gint       id,
             gpointer   data)
{
    charpick_data *curr_data = data;

    if (id == GTK_RESPONSE_HELP) {
        phelp_cb (dialog, id, data);
        return;
    }

    gtk_widget_destroy (curr_data->propwindow);
    curr_data->propwindow = NULL;
}

void
show_preferences_dialog (GtkAction     *action,
                         charpick_data *curr_data)
{
    if (curr_data->propwindow) {
        gtk_window_present (GTK_WINDOW (curr_data->propwindow));
        return;
    }

    curr_data->propwindow = nexarisapplets_dialog_new_with_buttons (_("Character Palette Preferences"),
                                                         NULL,
                                                         GTK_DIALOG_DESTROY_WITH_PARENT,
                                                         "gtk-close", GTK_RESPONSE_CLOSE,
                                                         "gtk-help", GTK_RESPONSE_HELP,
                                                         NULL);
    gtk_window_set_default_size (GTK_WINDOW (curr_data->propwindow), 350, 350);
    gtk_container_set_border_width (GTK_CONTAINER (curr_data->propwindow), 5);
    gtk_box_set_spacing (GTK_BOX (gtk_dialog_get_content_area (GTK_DIALOG (curr_data->propwindow))), 2);
    nexarisapplets_dialog_set_default_response (GTK_DIALOG (curr_data->propwindow), GTK_RESPONSE_CLOSE);

    default_chars_frame_create (curr_data);
    g_signal_connect (curr_data->propwindow, "response",
                      G_CALLBACK (response_cb), curr_data);

    gtk_widget_set_visible (curr_data->propwindow, TRUE);
}
