/*
 * gajim.c
 *       gajim plugin for caja-sendto
 *
 * Copyright (C) 2006 Dimitur Kirov
 *               2006 Roberto Majadas <telemaco@openshine.com>
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License as
 * published by the Free Software Foundation; either version 2 of the
 * License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * General Public License for more av.
 *
 * You should have received a copy of the GNU General Public
 * License along with this program; if not, write to the
 * Free Software Foundation, Inc., 51 Franklin Street, Fifth Floor,
 * Boston, MA 02110-1301  USA.
 *
 */

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include <glib/gi18n-lib.h>

#include <dbus/dbus.h>
#include <dbus/dbus-glib.h>
#include "caja-sendto-plugin.h"

#define OBJ_PATH "/org/gajim/dbus/RemoteObject"
#define INTERFACE "org.gajim.dbus.RemoteInterface"
#define SERVICE "org.gajim.dbus"

const gchar *COMPLETION_PROPS[] = {"name", "jid"};
/* list of contacts, which are not offline */
static GHashTable *jid_table = NULL;
static gchar *iconset;

DBusGProxy *proxy = NULL;

/*
 * contact cb, gets property from contact dict
 * and put online contacts to jid_table
 */
static void
_foreach_contact(gpointer contact, gpointer user_data)
{
	const gchar *show;

	GValue *value;
	GHashTable *contact_table;

	/* holds contact props of already exisiting jid/nick */
	GHashTable *existing_contact;

	/* name of the contact in completion list
	   it may be jid, nick, jid (account), or nick(account) */
	GString *contact_str;

	gchar *jid;
	gchar *account;
	gint i;

	if (contact == NULL) {
		g_warning("Null contact in the list");
		return;
	}
	contact_table = (GHashTable *) contact;
	account = (gchar *) user_data;

	value = g_hash_table_lookup(contact_table, "show");
	if (value == NULL || !G_VALUE_HOLDS_STRING(value)) {
		g_warning("String expected (contact - show)");
		g_hash_table_destroy(contact_table);
		return;
	}
	show = g_value_get_string ((GValue *)value);
	if(g_str_equal(show, "offline") || g_str_equal(show, "error")) {
		g_hash_table_destroy(contact_table);
		return;
	}
	/* remove unneeded item with key resource and add account
	   to contact properties */
	g_hash_table_insert(contact_table, "account", account);
	g_hash_table_remove(contact_table, "resource");

	/* add nick the same way as jid */
	for(i=0;i<2;i++) {
		value = g_hash_table_lookup(contact_table, COMPLETION_PROPS[i]);
		if(value == NULL || !G_VALUE_HOLDS_STRING(value)) {
			g_warning("String expected (contact - name)");
			return;
		}
		jid = g_value_dup_string((GValue *)value);
		existing_contact = g_hash_table_lookup(jid_table, jid);
		if(existing_contact) {
			/* add existing contact as nick (account) */
			contact_str = g_string_new(jid);
			g_string_append(contact_str, " (");
			g_string_append(contact_str,
				g_hash_table_lookup(existing_contact, "account"));
			g_string_append(contact_str, ")");
			g_hash_table_insert(jid_table, contact_str->str,
													existing_contact);
			g_string_free(contact_str, FALSE);

			/* add current contact as nick (account) */
			contact_str = g_string_new(jid);
			g_string_append(contact_str, " (");
			g_string_append(contact_str,
				g_hash_table_lookup(contact_table, "account"));
			g_string_append(contact_str, ")");
			g_hash_table_insert(jid_table, contact_str->str,
													contact_table);
			g_string_free(contact_str, FALSE);
		}
		else {
			g_hash_table_insert(jid_table, jid, contact_table);
		}
	}

}

/*
 * connect to session bus, onsuccess return TRUE
 */
static gboolean
init_dbus (void)
{
	DBusGConnection *connection;
	GError *error;
	gchar **accounts;

	error = NULL;
	connection = dbus_g_bus_get (DBUS_BUS_SESSION, &error);
	if(error != NULL) {
		g_warning("[Gajim] unable to get session bus, error was:\n %s", error->message);
		g_error_free(error);
		return FALSE;
	}
	proxy = dbus_g_proxy_new_for_name(connection,
									 SERVICE,
									 OBJ_PATH,
									 INTERFACE);
	dbus_g_connection_unref(connection);
	if (proxy == NULL){
		return FALSE;
	}

	error = NULL;
	if (!dbus_g_proxy_call (proxy, "list_accounts", &error, G_TYPE_INVALID,
				G_TYPE_STRV, &accounts, G_TYPE_INVALID))
	{
		g_object_unref(proxy);
		g_error_free(error);
		return FALSE;
	}
	g_strfreev(accounts);
	return TRUE;
}

/*
 * Print appropriate warnings when dbus raised error
 * on queries
 */
static void
_handle_dbus_exception (GError *error, gboolean empty_list_messages)
{
	if (error == NULL) {
		g_warning("[Gajim] unable to parse result");
		return;
	}
	else if (error->domain == DBUS_GERROR && error->code == DBUS_GERROR_REMOTE_EXCEPTION) {
		g_warning ("[Gajim] caught remote method exception %s: %s",
			dbus_g_error_get_name (error),
			error->message);
	}
	else if(empty_list_messages) {
		/* empty list and error goes here */
		g_warning ("[Gajim] empty result set: %d %d %s\n", error->domain,
			   error->code, error->message);
	}
	g_error_free (error);
}

/*
 * query object, about the contact list for each account
 * and fill all available contacts in the contacts table
 */
static gboolean
_get_contacts (void)
{
	GError *error;
	GSList *contacts_list;
	GHashTable *prefs_map;
	gchar **accounts;
	gchar **account_iter;
	gchar *account;

	error = NULL;

	if (proxy == NULL) {
		g_warning("[Gajim] unable to connect to session bus");
		return FALSE;
	}
	/* get gajim prefs and lookup for iconset */
	if (!dbus_g_proxy_call(proxy, "prefs_list", &error, G_TYPE_INVALID,
			dbus_g_type_get_map ("GHashTable", G_TYPE_STRING, G_TYPE_STRING),
			&prefs_map, G_TYPE_INVALID))
	{
		_handle_dbus_exception(error, TRUE);
		return FALSE;
	}
	gpointer iconset_ptr = g_hash_table_lookup(prefs_map, "iconset");
	if (iconset_ptr != NULL) {
		iconset = g_strdup((gchar *)iconset_ptr);
	} else {
		g_warning("[Gajim] unable to get prefs value for iconset");
		return FALSE;
	}
	g_hash_table_destroy(prefs_map);
	/* END get gajim prefs */
	error= NULL;
	if (!dbus_g_proxy_call (proxy, "list_accounts", &error, G_TYPE_INVALID,
			G_TYPE_STRV,
			&accounts, G_TYPE_INVALID))
	{
		_handle_dbus_exception(error, TRUE);
		return FALSE;
	}
	for(account_iter = accounts; *account_iter ; account_iter++) {
		account = g_strdup(*account_iter);
		error = NULL;
		/* query gajim remote object and put results in 'contacts_list' */
		if (!dbus_g_proxy_call (proxy, "list_contacts", &error,
				G_TYPE_STRING, account, /* call arguments */
				G_TYPE_INVALID, /* delimiter */
				/* return value is collection of maps */
				dbus_g_type_get_collection ("GSList",
					dbus_g_type_get_map ("GHashTable",
						G_TYPE_STRING, G_TYPE_VALUE)),
				&contacts_list, G_TYPE_INVALID))
		{
			_handle_dbus_exception(error, FALSE);
			error = NULL;
			continue;
		}
		g_slist_foreach (contacts_list, _foreach_contact, account);
		g_slist_free(contacts_list);
	}
	g_strfreev (accounts);
	return TRUE;
}

static gboolean
init (NstPlugin *plugin)
{
	g_print ("Init gajim plugin\n");

#ifdef ENABLE_NLS
	bindtextdomain (GETTEXT_PACKAGE, NEXARISLOCALEDIR);
	bind_textdomain_codeset (GETTEXT_PACKAGE, "UTF-8");
#endif /* ENABLE_NLS */

	/* connect to gajim dbus service */
	jid_table = g_hash_table_new (g_str_hash, g_str_equal);
	if (!init_dbus()) {
		return FALSE;
	}
	return TRUE;
}

/* Item type used as the model for the contact-completion popover. */
typedef struct _GajimContactItem GajimContactItem;

struct _GajimContactItem {
	GObject parent_instance;
	gchar *name;
	GdkTexture *icon;
};

typedef struct _GajimContactItemClass GajimContactItemClass;
struct _GajimContactItemClass {
	GObjectClass parent_class;
};

#define GAJIM_TYPE_CONTACT_ITEM (gajim_contact_item_get_type ())
#define GAJIM_CONTACT_ITEM(obj) (G_TYPE_CHECK_INSTANCE_CAST ((obj), GAJIM_TYPE_CONTACT_ITEM, GajimContactItem))

G_DEFINE_TYPE (GajimContactItem, gajim_contact_item, G_TYPE_OBJECT)

static void
gajim_contact_item_init (GajimContactItem *item)
{
}

static void
gajim_contact_item_finalize (GObject *object)
{
	GajimContactItem *item = GAJIM_CONTACT_ITEM (object);

	g_free (item->name);
	g_clear_object (&item->icon);

	G_OBJECT_CLASS (gajim_contact_item_parent_class)->finalize (object);
}

static void
gajim_contact_item_class_init (GajimContactItemClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS (klass);

	object_class->finalize = gajim_contact_item_finalize;
}

static GajimContactItem *
gajim_contact_item_new (const gchar *name, GdkTexture *icon)
{
	GajimContactItem *item;

	item = g_object_new (GAJIM_TYPE_CONTACT_ITEM, NULL);
	item->name = g_strdup (name);
	item->icon = icon;

	return item;
}

static void
contact_item_setup (GtkSignalListItemFactory *factory,
		    GtkListItem *list_item,
		    gpointer user_data)
{
	GtkWidget *box, *image, *label;

	box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);

	image = gtk_image_new ();
	gtk_image_set_pixel_size (GTK_IMAGE (image), 16);
	gtk_box_append (GTK_BOX (box), image);

	label = gtk_label_new (NULL);
	gtk_label_set_xalign (GTK_LABEL (label), 0.0);
	gtk_box_append (GTK_BOX (box), label);

	gtk_list_item_set_child (list_item, box);

	g_object_set_data (G_OBJECT (list_item), "icon", image);
	g_object_set_data (G_OBJECT (list_item), "label", label);
}

static void
contact_item_bind (GtkSignalListItemFactory *factory,
		   GtkListItem *list_item,
		   gpointer user_data)
{
	GajimContactItem *item;
	GtkWidget *image, *label;
	gpointer list_item_obj;

	list_item_obj = gtk_list_item_get_item (list_item);
	item = list_item_obj != NULL ? GAJIM_CONTACT_ITEM (list_item_obj) : NULL;

	image = g_object_get_data (G_OBJECT (list_item), "icon");
	label = g_object_get_data (G_OBJECT (list_item), "label");

	if (item != NULL) {
		gtk_image_set_from_paintable (GTK_IMAGE (image),
					      GDK_PAINTABLE (item->icon));
		gtk_label_set_text (GTK_LABEL (label), item->name);
	} else {
		gtk_image_set_from_paintable (GTK_IMAGE (image), NULL);
		gtk_label_set_text (GTK_LABEL (label), "");
	}
}

static GdkTexture *
_get_icon_texture (const gchar *show)
{
	GString *pixbuf_path;
	GdkTexture *texture = NULL;

	pixbuf_path = g_string_new(GAJIM_SHARE_DIR);
	g_string_append_c(pixbuf_path, '/');
	g_string_append(pixbuf_path, "data");
	g_string_append_c(pixbuf_path, '/');
	g_string_append(pixbuf_path, "iconsets");
	g_string_append_c(pixbuf_path, '/');
	g_string_append(pixbuf_path, iconset);
	g_string_append_c(pixbuf_path, '/');
	g_string_append(pixbuf_path, "16x16");
	g_string_append_c(pixbuf_path, '/');
	g_string_append(pixbuf_path, show);
	g_string_append(pixbuf_path, ".png");
	if(g_file_test(pixbuf_path->str, G_FILE_TEST_EXISTS) &&
		g_file_test(pixbuf_path->str, G_FILE_TEST_IS_REGULAR)) {
		GError *error = NULL;

		texture = gdk_texture_new_from_filename (pixbuf_path->str, &error);
		if(error != NULL) {
			g_error_free(error);
		}
	}
	g_string_free(pixbuf_path, FALSE);

	return texture;
}

/* Rebuild the completion model with the contacts matching the
 * text currently typed in the entry (prefix match, case-insensitive).
 */
static void
update_completion_model (GtkEntry *entry, GListStore *store)
{
	GHashTableIter iter;
	gpointer key, value;
	const gchar *text;
	gchar *prefix;

	g_list_store_remove_all (store);

	text = gtk_editable_get_text (GTK_EDITABLE (entry));
	if (text == NULL || *text == '\0')
		return;

	prefix = g_utf8_strdown (text, -1);

	g_hash_table_iter_init (&iter, jid_table);
	while (g_hash_table_iter_next (&iter, &key, &value)) {
		GHashTable *contact_props = value;
		GValue *val;
		const gchar *show;
		gchar *lower;
		gboolean match;

		lower = g_utf8_strdown ((const gchar *) key, -1);
		match = g_str_has_prefix (lower, prefix);
		g_free (lower);

		if (match) {
			GdkTexture *texture = NULL;

			val = g_hash_table_lookup (contact_props, "show");
			if (val != NULL && G_VALUE_HOLDS_STRING (val)) {
				show = g_value_get_string (val);
				texture = _get_icon_texture (show);
			}

			/* item_new() takes ownership of texture */
			g_list_store_append (store,
					     gajim_contact_item_new ((const gchar *) key,
								     texture));
		}
	}

	g_free (prefix);
}

static void
completion_entry_changed (GtkEditable *editable, gpointer user_data)
{
	GtkEntry *entry = GTK_ENTRY (user_data);
	GtkWidget *box, *popover;
	GListStore *store;
	graphene_rect_t bounds;
	GdkRectangle rect;

	box = gtk_widget_get_parent (GTK_WIDGET (entry));
	popover = g_object_get_data (G_OBJECT (entry), "popover");
	store = g_object_get_data (G_OBJECT (entry), "store");

	update_completion_model (entry, store);

	if (g_list_model_get_n_items (G_LIST_MODEL (store)) > 0) {
		if (!gtk_widget_get_visible (popover) &&
		    gtk_widget_compute_bounds (GTK_WIDGET (entry), box, &bounds)) {
			rect.x = (int) bounds.origin.x;
			rect.y = (int) bounds.origin.y;
			rect.width = (int) bounds.size.width;
			rect.height = (int) bounds.size.height;
			gtk_popover_set_pointing_to (GTK_POPOVER (popover), &rect);
			gtk_popover_set_position (GTK_POPOVER (popover), GTK_POS_BOTTOM);
			gtk_popover_popup (GTK_POPOVER (popover));
		}
	} else {
		gtk_popover_popdown (GTK_POPOVER (popover));
	}
}

static void
completion_activated (GtkListView *list_view, guint position, gpointer user_data)
{
	GtkEntry *entry = GTK_ENTRY (user_data);
	GtkWidget *popover;
	GListStore *store;
	GajimContactItem *item;

	popover = g_object_get_data (G_OBJECT (entry), "popover");
	store = g_object_get_data (G_OBJECT (entry), "store");

	item = g_list_model_get_item (G_LIST_MODEL (store), position);
	if (item != NULL) {
		gtk_editable_set_text (GTK_EDITABLE (entry), item->name);
		g_object_unref (item);
	}

	gtk_popover_popdown (GTK_POPOVER (popover));
}

/*
 * fill completion model for the entry, using list of
 * available gajim contacts
 */
static GtkWidget *
get_contacts_widget (NstPlugin *plugin)
{
	GtkWidget *box, *entry, *popover, *scrolled, *list_view;
	GtkListItemFactory *factory;
	GListStore *store;
	GtkSingleSelection *selection;

	entry = gtk_entry_new ();
	gtk_widget_set_hexpand (entry, TRUE);

	box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_set_hexpand (box, TRUE);
	gtk_box_append (GTK_BOX (box), entry);

	/* Completion popover with the list of available contacts */
	store = g_list_store_new (GAJIM_TYPE_CONTACT_ITEM);
	selection = gtk_single_selection_new (G_LIST_MODEL (store));
	factory = gtk_signal_list_item_factory_new ();
	g_signal_connect (factory, "setup",
			  G_CALLBACK (contact_item_setup), NULL);
	g_signal_connect (factory, "bind",
			  G_CALLBACK (contact_item_bind), NULL);
	list_view = gtk_list_view_new (GTK_SELECTION_MODEL (selection), factory);
	gtk_list_view_set_single_click_activate (GTK_LIST_VIEW (list_view), TRUE);
	g_object_unref (selection);
	g_object_unref (factory);

	scrolled = gtk_scrolled_window_new ();
	gtk_scrolled_window_set_child (GTK_SCROLLED_WINDOW (scrolled), list_view);
	gtk_scrolled_window_set_propagate_natural_height (GTK_SCROLLED_WINDOW (scrolled), TRUE);
	gtk_scrolled_window_set_max_content_height (GTK_SCROLLED_WINDOW (scrolled), 200);

	popover = gtk_popover_new ();
	gtk_popover_set_child (GTK_POPOVER (popover), scrolled);
	gtk_popover_set_autohide (GTK_POPOVER (popover), TRUE);
	gtk_box_append (GTK_BOX (box), popover);

	g_object_set_data (G_OBJECT (entry), "popover", popover);
	g_object_set_data (G_OBJECT (entry), "store", store);

	g_signal_connect (entry, "changed",
			  G_CALLBACK (completion_entry_changed), entry);
	g_signal_connect (list_view, "activate",
			  G_CALLBACK (completion_activated), entry);

	/* Query gajim for the contact list; disable the entry if
	 * there is no connection or no contacts are available.
	 */
	if (!_get_contacts() || g_hash_table_size (jid_table) == 0) {
		gtk_widget_set_sensitive (entry, FALSE);
	}

	return box;
}

static void
show_error (const gchar *title, const gchar *message)
{
	GtkWidget *dialog, *box, *label, *button;
	GMainLoop *loop;
	gchar *msg;

	dialog = gtk_window_new ();
	gtk_window_set_modal (GTK_WINDOW (dialog), TRUE);
	gtk_window_set_title (GTK_WINDOW (dialog), title);

	box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 12);
	gtk_widget_set_margin_start (box, 12);
	gtk_widget_set_margin_end (box, 12);
	gtk_widget_set_margin_top (box, 12);
	gtk_widget_set_margin_bottom (box, 12);
	gtk_window_set_child (GTK_WINDOW (dialog), box);

	msg = g_markup_printf_escaped ("<b>%s</b>\n\n%s", title, message);
	label = gtk_label_new (NULL);
	gtk_label_set_markup (GTK_LABEL (label), msg);
	gtk_label_set_xalign (GTK_LABEL (label), 0.0);
	gtk_label_set_wrap (GTK_LABEL (label), TRUE);
	g_free (msg);
	gtk_box_append (GTK_BOX (box), label);

	button = gtk_button_new_with_label (_("Close"));
	gtk_widget_set_halign (button, GTK_ALIGN_END);
	gtk_box_append (GTK_BOX (box), button);

	loop = g_main_loop_new (NULL, FALSE);
	g_signal_connect_swapped (button, "clicked",
				  G_CALLBACK (g_main_loop_quit), loop);
	g_signal_connect_swapped (dialog, "close-request",
				  G_CALLBACK (g_main_loop_quit), loop);
	gtk_window_present (GTK_WINDOW (dialog));
	g_main_loop_run (loop);
	g_main_loop_unref (loop);
}

static gboolean
send_files (NstPlugin *plugin,
	    GtkWidget *contact_widget,
	    GList *file_list)
{
	GError *error;
	GValue *value;
	GList *file_iter;
	GHashTable *contact_props;

	gchar *send_to;
	gchar *jid;
	gchar *account;
	gchar *file_path;

	if(proxy == NULL) {
		show_error(_("Unable to send file"),
			   _("There is no connection to gajim remote service."));
		return FALSE;
	}
	/* contact_widget is the box wrapping the entry and the
	 * completion popover; the entry is its first child.
	 */
	send_to = (gchar *) gtk_editable_get_text (
		GTK_EDITABLE (gtk_widget_get_first_child (contact_widget)));
	g_debug("[Gajim] sending to: %s", send_to);
	if (strlen (send_to) != 0){
		contact_props = g_hash_table_lookup (jid_table, send_to);
		if(contact_props == NULL) {
			jid = send_to;
			account = NULL;
		}
		else {
			value = g_hash_table_lookup(contact_props, "jid");
			if(value == NULL || !G_VALUE_HOLDS_STRING(value)) {
				g_warning("[Gajim] string expected (contact - jid)");
				return FALSE;
			}

			jid = g_value_dup_string((GValue *)value);
			account = g_hash_table_lookup(contact_props, "account");
		}
	}
	else {
		g_warning("[Gajim] missing recipient");
		show_error(_("Sending file failed"),
						_("Recipient is missing."));
		return FALSE;
	}

	error= NULL;
	for(file_iter = file_list; file_iter != NULL; file_iter = file_iter->next) {
		char *uri = file_iter->data;

		g_debug("[Gajim] file: %s", uri);
		error= NULL;
		file_path = g_filename_from_uri(uri, NULL, &error);
		if(error != NULL) {
			g_warning("%d Unable to convert URI `%s' to absolute file path",
				error->code, uri);
			g_error_free(error);
			continue;
		}

		g_debug("[Gajim] file: %s", file_path);
		if(account) {
			dbus_g_proxy_call (proxy, "send_file", &error,
					   G_TYPE_STRING, file_path,
					   G_TYPE_STRING, jid,
					   G_TYPE_STRING, account,
					   G_TYPE_INVALID,
					   G_TYPE_INVALID);
		} else {
			dbus_g_proxy_call (proxy, "send_file", &error,
					   G_TYPE_STRING, file_path,
					   G_TYPE_STRING, jid,
					   G_TYPE_INVALID,
					   G_TYPE_INVALID);
		}
		g_free(file_path);
		if(error != NULL)
		{
			if(error->domain != DBUS_GERROR || error->code != DBUS_GERROR_INVALID_ARGS) {
				g_warning("[Gajim] sending file %s to %s failed:", uri, send_to);
				g_error_free(error);
				show_error(_("Sending file failed"), _("Unknown recipient."));
				return FALSE;
			}
			g_error_free(error);
		}
	}
	return TRUE;
}

static gboolean
destroy (NstPlugin *plugin)
{
	if (proxy != NULL) {
		g_object_unref(proxy);
	}
	g_hash_table_destroy(jid_table);
	return TRUE;
}

static
NstPluginInfo plugin_info = {
	"im-jabber",
	"gajim",
	N_("Instant Message (Gajim)"),
	NULL,
	CAJA_CAPS_NONE,
	init,
	get_contacts_widget,
	NULL,
	send_files,
	destroy
};

NST_INIT_PLUGIN (plugin_info)
