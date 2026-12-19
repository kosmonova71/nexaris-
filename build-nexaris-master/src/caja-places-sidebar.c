/* -*- Mode: C; indent-tabs-mode: t; c-basic-offset: 8; tab-width: 8 -*- */

/*
 *  Caja
 *
 *  This library is free software; you can redistribute it and/or
 *  modify it under the terms of the GNU General Public License as
 *  published by the Free Software Foundation; either version 2 of the
 *  License, or (at your option) any later version.
 *
 *  This library is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 *  General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this library; if not, write to the Free Software
 *  Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301, USA.
 *
 *  Authors : Mr Jamie McCracken (jamiemcc at blueyonder dot co dot uk)
 *            Cosimo Cecchi <cosimoc@gnome.org>
 *            GTK4 port: Nexaris Desktop Team
 */

#include <config.h>
#include <cairo-gobject.h>

#include <gtk/gtk.h>
#include "caja-gtk4-compat.h"
#include <glib/gi18n.h>
#include <gio/gio.h>
#ifdef HAVE_LIBNOTIFY
#include <libnotify/notify.h>
#endif

#include <eel/eel-debug.h>
#include <eel/eel-gtk-extensions.h>
#include <eel/eel-glib-extensions.h>
#include <eel/eel-graphic-effects.h>
#include <eel/eel-string.h>
#include <eel/eel-stock-dialogs.h>

#include <libcaja-private/caja-debug-log.h>
#include <libcaja-private/caja-dnd.h>
#include <libcaja-private/caja-bookmark.h>
#include <libcaja-private/caja-global-preferences.h>
#include <libcaja-private/caja-sidebar-provider.h>
#include <libcaja-private/caja-module.h>
#include <libcaja-private/caja-file.h>
#include <libcaja-private/caja-file-utilities.h>
#include <libcaja-private/caja-file-operations.h>
#include <libcaja-private/caja-trash-monitor.h>
#include <libcaja-private/caja-icon-names.h>
#include <libcaja-private/caja-autorun.h>
#include <libcaja-private/caja-window-info.h>
#include <libcaja-private/caja-window-slot-info.h>

#include "caja-bookmark-list.h"
#include "caja-places-sidebar.h"
#include "caja-window.h"

#define EJECT_BUTTON_XPAD 6

typedef struct _PlaceItem PlaceItem;
typedef struct _CajaPlacesSidebar CajaPlacesSidebar;
typedef struct _CajaPlacesSidebarClass CajaPlacesSidebarClass;

struct _PlaceItem
{
  int row_type;
  int section_type;
  char *uri;
  GDrive *drive;
  GVolume *volume;
  GMount *mount;
  char *name;
  GIcon *icon;
  cairo_surface_t *surface;
  int index;
  gboolean show_eject_button;
  cairo_surface_t *eject_icon;
  char *tooltip;
  char *heading_text;
};

enum
{
  PLACES_BUILT_IN,
  PLACES_MOUNTED_VOLUME,
  PLACES_BOOKMARK,
  PLACES_HEADING,
};

enum {
  SECTION_COMPUTER,
  SECTION_DEVICES,
  SECTION_BOOKMARKS,
  SECTION_NETWORK,
};

struct _CajaPlacesSidebar
{
  GtkWidget parent_instance;
  GtkWidget *column_view;
  GtkWidget *scrolled_window;
  GListModel *model;
  GtkSingleSelection *selection_model;
  CajaWindowInfo *window;
  CajaBookmarkList *bookmarks;
  GVolumeMonitor *volume_monitor;
  char *uri;

  gboolean devices_header_added;
  gboolean bookmarks_header_added;

  GtkWidget *popup_menu;
  GtkWidget *popup_menu_open_in_new_tab_item;
  GtkWidget *popup_menu_remove_item;
  GtkWidget *popup_menu_rename_item;
  GtkWidget *popup_menu_separator_item;
  GtkWidget *popup_menu_mount_item;
  GtkWidget *popup_menu_unmount_item;
  GtkWidget *popup_menu_eject_item;
  GtkWidget *popup_menu_rescan_item;
  GtkWidget *popup_menu_format_item;
  GtkWidget *popup_menu_empty_trash_item;
  GtkWidget *popup_menu_start_item;
  GtkWidget *popup_menu_stop_item;

  gboolean mounting;
  CajaWindowSlotInfo *go_to_after_mount_slot;
  CajaWindowOpenFlags go_to_after_mount_flags;

  /* Drag and drop */
  GdkDropTargetAsync *drop_target;
  GList *drag_list;
  gboolean drag_data_received;
  int drag_data_info;
  gboolean drop_occurred;
  GdkDrop *current_drop;
  GCancellable *read_cancellable;
  int read_in_progress;
  GBytes *drop_data;
  double last_drop_x;
  double last_drop_y;
};

struct _CajaPlacesSidebarClass
{
  GtkWidgetClass parent_class;
};

typedef struct
{
  GObject parent;
} CajaPlacesSidebarProvider;

typedef struct
{
  GObjectClass parent;
} CajaPlacesSidebarProviderClass;

static void caja_places_sidebar_iface_init (CajaSidebarIface *iface);
static void sidebar_provider_iface_init (CajaSidebarProviderIface *iface);
static GType caja_places_sidebar_provider_get_type (void);
static void open_selected_bookmark (CajaPlacesSidebar *sidebar,
                                    GtkTreeModel *model,
                                    GtkTreePath *path,
                                    CajaWindowOpenFlags flags);

static gboolean eject_or_unmount_bookmark (CajaPlacesSidebar *sidebar,
                                           GtkTreePath *path);
static gboolean eject_or_unmount_selection (CajaPlacesSidebar *sidebar);
static void check_unmount_and_eject (GMount *mount,
                                     GVolume *volume,
                                     GDrive *drive,
                                     gboolean *show_unmount,
                                     gboolean *show_eject);

static void bookmarks_check_popup_sensitivity (CajaPlacesSidebar *sidebar);

enum
{
  GTK_TREE_MODEL_ROW,
  TEXT_URI_LIST
};

static GdkContentFormats *get_drop_formats (void);
static void sidebar_drop_read_finished (GObject *source_object,
                                        GAsyncResult *res,
                                        gpointer user_data);
static void sidebar_row_read_finished (GObject *source_object,
                                       GAsyncResult *res,
                                       gpointer user_data);
static GdkDragAction sidebar_drag_motion_update (CajaPlacesSidebar *sidebar,
                                                 GdkDrop *drop,
                                                 double x,
                                                 double y);
static void sidebar_handle_drop (CajaPlacesSidebar *sidebar,
                                 GdkDrop *drop,
                                 int x,
                                 int y);
static gboolean get_drag_data (CajaPlacesSidebar *sidebar,
                               GdkDrop *drop);
static void free_drag_data (CajaPlacesSidebar *sidebar);
static gboolean can_accept_file_as_bookmark (CajaFile *file);
static gboolean can_accept_items_as_bookmarks (const GList *items);
static void sidebar_drag_enter (GtkDropTargetAsync *target,
                                GdkDrop *drop,
                                double x,
                                double y,
                                gpointer user_data);
static GdkDragAction sidebar_drag_motion (GtkDropTargetAsync *target,
                                          GdkDrop *drop,
                                          double x,
                                          double y,
                                          gpointer user_data);
static void sidebar_drag_leave (GtkDropTargetAsync *target,
                                GdkDrop *drop,
                                gpointer user_data);
static const char *drop_uri_data (CajaPlacesSidebar *sidebar);
static void bookmarks_drop_uris (CajaPlacesSidebar *sidebar,
                                 const char *uri_data,
                                 int position);
static GList *uri_list_from_selection (GList *selection);
static GList *build_selection_list (const char *data);
static gboolean get_selected_iter (CajaPlacesSidebar *sidebar,
                                   GtkListItem *list_item);
static void reorder_bookmarks (CajaPlacesSidebar *sidebar,
                               int new_position);
static void sidebar_drop (GtkDropTargetAsync *target,
                          GdkDrop *drop,
                          double x,
                          double y,
                          gpointer user_data);

static void bookmarks_popup_menu_detach_cb (GtkWidget *attach_widget,
                                            GtkMenu *menu);

static void check_visibility (GMount *mount,
                              GVolume *volume,
                              GDrive *drive,
                              gboolean *show_mount,
                              gboolean *show_unmount,
                              gboolean *show_eject,
                              gboolean *show_rescan,
                              gboolean *show_format,
                              gboolean *show_start,
                              gboolean *show_stop);

static void bookmarks_selection_changed_cb (GtkSelectionModel *selection,
                                            CajaPlacesSidebar *sidebar);

static void volume_mounted_cb (GVolume *volume,
                               GObject *user_data);

static void drive_start_from_bookmark_cb (GObject *source_object,
                                          GAsyncResult *res,
                                          gpointer user_data);

static void open_shortcut_from_menu (CajaPlacesSidebar *sidebar,
                                     CajaWindowOpenFlags flags);

static void open_shortcut_cb (GtkWidget *item,
                              CajaPlacesSidebar *sidebar);
static void open_shortcut_in_new_window_cb (GtkWidget *item,
                                            CajaPlacesSidebar *sidebar);
static void open_shortcut_in_new_tab_cb (GtkWidget *item,
                                         CajaPlacesSidebar *sidebar);

static void rename_selected_bookmark (CajaPlacesSidebar *sidebar);
static void rename_shortcut_cb (GtkWidget *item,
                                CajaPlacesSidebar *sidebar);

static void remove_selected_bookmarks (CajaPlacesSidebar *sidebar);
static void remove_shortcut_cb (GtkWidget *item,
                                CajaPlacesSidebar *sidebar);

static void mount_shortcut_cb (GtkWidget *item,
                               CajaPlacesSidebar *sidebar);

static void unmount_done (gpointer data);
static void do_unmount (GMount *mount,
                        CajaPlacesSidebar *sidebar);
static void do_unmount_selection (CajaPlacesSidebar *sidebar);
static void unmount_shortcut_cb (GtkWidget *item,
                                 CajaPlacesSidebar *sidebar);

static void drive_eject_cb (GObject *source_object,
                            GAsyncResult *res,
                            gpointer user_data);
static void volume_eject_cb (GObject *source_object,
                             GAsyncResult *res,
                             gpointer user_data);
static void mount_eject_cb (GObject *source_object,
                            GAsyncResult *res,
                            gpointer user_data);

static void do_eject (GMount *mount,
                      GVolume *volume,
                      GDrive *drive,
                      CajaPlacesSidebar *sidebar);
static void eject_shortcut_cb (GtkWidget *item,
                               CajaPlacesSidebar *sidebar);

static void drive_poll_for_media_cb (GObject *source_object,
                                     GAsyncResult *res,
                                     gpointer user_data);
static void rescan_shortcut_cb (GtkWidget *item,
                                CajaPlacesSidebar *sidebar);

static void format_shortcut_cb (GtkWidget *item,
                                CajaPlacesSidebar *sidebar);

static void drive_start_cb (GObject *source_object,
                            GAsyncResult *res,
                            gpointer user_data);
static void start_shortcut_cb (GtkWidget *item,
                               CajaPlacesSidebar *sidebar);

static void drive_stop_cb (GObject *source_object,
                           GAsyncResult *res,
                           gpointer user_data);
static void stop_shortcut_cb (GtkWidget *item,
                              CajaPlacesSidebar *sidebar);

static void empty_trash_cb (GtkWidget *item,
                            CajaPlacesSidebar *sidebar);

static gboolean bookmarks_key_press_event_cb (GtkEventControllerKey *controller,
                                              guint keyval,
                                              guint keycode,
                                              GdkModifierType state,
                                              CajaPlacesSidebar *sidebar);

static void bookmarks_build_popup_menu (CajaPlacesSidebar *sidebar);
static void bookmarks_update_popup_menu (CajaPlacesSidebar *sidebar);
static void bookmarks_popup_menu (CajaPlacesSidebar *sidebar,
                                  GdkEvent *event);
static gboolean bookmarks_popup_menu_cb (GtkWidget *widget,
                                         CajaPlacesSidebar *sidebar);

static gboolean bookmarks_button_release_event_cb (GtkGestureClick *gesture,
                                                   int n_press,
                                                   double x,
                                                   double y,
                                                   CajaPlacesSidebar *sidebar);

static void bookmarks_edited (GtkEditable *editable,
                              const char *new_text,
                              CajaPlacesSidebar *sidebar);
static void bookmarks_editing_canceled (GtkEditable *editable,
                                        CajaPlacesSidebar *sidebar);

static void trash_state_changed_cb (CajaTrashMonitor *trash_monitor,
                                    gboolean state,
                                    gpointer data);

static void loading_uri_callback (CajaWindowInfo *window,
                                  char *location,
                                  CajaPlacesSidebar *sidebar);

static void update_places (CajaPlacesSidebar *sidebar);
static void add_heading (CajaPlacesSidebar *sidebar,
                         GListStore *store,
                         int section_type,
                         const char *title);
static void check_heading_for_section (CajaPlacesSidebar *sidebar,
                                       GListStore *store,
                                       int section_type);
static void add_place (CajaPlacesSidebar *sidebar,
                       GListStore *store,
                       int place_type,
                       int section_type,
                       const char *name,
                       GIcon *icon,
                       const char *uri,
                       GDrive *drive,
                       GVolume *volume,
                       GMount *mount,
                       int index,
                       const char *tooltip);
static gboolean is_built_in_bookmark (CajaFile *file);

static void compare_for_selection (CajaPlacesSidebar *sidebar,
                                   const char *location,
                                   const char *added_uri,
                                   const char *last_uri,
                                   guint position,
                                   guint *select_position);
static void create_column_view (CajaPlacesSidebar *sidebar);
static void column_view_setup_cb (GtkSignalListItemFactory *factory,
                                  GtkListItem *list_item,
                                  gpointer user_data);
static void column_view_bind_cb (GtkSignalListItemFactory *factory,
                                 GtkListItem *list_item,
                                 gpointer user_data);
static gboolean row_draggable (CajaPlacesSidebar *sidebar,
                               GtkListItem *list_item);
static void on_drag_begin (GtkDragSource *source,
                           GdkDrag *drag,
                           CajaPlacesSidebar *sidebar);
static GdkContentProvider *on_drag_prepare (GtkDragSource *source,
                                            double x,
                                            double y,
                                            CajaPlacesSidebar *sidebar);

G_DEFINE_TYPE_WITH_CODE (CajaPlacesSidebar, caja_places_sidebar, GTK_TYPE_WIDGET,
                         G_IMPLEMENT_INTERFACE (CAJA_TYPE_SIDEBAR,
                                 caja_places_sidebar_iface_init))

G_DEFINE_TYPE_WITH_CODE (CajaPlacesSidebarProvider, caja_places_sidebar_provider, G_TYPE_OBJECT,
                         G_IMPLEMENT_INTERFACE (CAJA_TYPE_SIDEBAR_PROVIDER,
                                 sidebar_provider_iface_init))

static cairo_surface_t *
get_eject_icon (gboolean highlighted)
{
    GdkPixbuf *eject;
    cairo_surface_t *eject_surface;
    CajaIconInfo *eject_icon_info;
    int icon_size, icon_scale;
    GdkDisplay *display;
    GdkMonitor *monitor;

    icon_size = caja_get_icon_size_for_stock_size (GTK_ICON_SIZE_MENU);
    display = gdk_display_get_default ();
    monitor = gdk_display_get_monitor_at_surface (display, gdk_surface_get_surface (gtk_widget_get_surface (GTK_WIDGET (NULL))));
    if (!monitor)
        monitor = gdk_display_get_primary_monitor (display);
    icon_scale = gdk_monitor_get_scale_factor (monitor);

    eject_icon_info = caja_icon_info_lookup_from_name ("media-eject", icon_size, icon_scale);
    eject = caja_icon_info_get_pixbuf_at_size (eject_icon_info, icon_size);

    if (highlighted) {
        GdkPixbuf *high;
        high = eel_create_spotlight_pixbuf (eject);
        g_object_unref (eject);
        eject = high;
    }

    eject_surface = gdk_cairo_surface_create_from_pixbuf (eject, icon_scale, NULL);

    g_object_unref (eject_icon_info);
    g_object_unref (eject);

    return eject_surface;
}

static gboolean
is_built_in_bookmark (CajaFile *file)
{
    gboolean built_in;
    gint idx;

    built_in = FALSE;

    for (idx = 0; idx < G_USER_N_DIRECTORIES; idx++) {
        if (caja_file_is_user_special_directory (file, idx)) {
            if (idx != G_USER_DIRECTORY_PUBLIC_SHARE && idx != G_USER_DIRECTORY_TEMPLATES) {
                built_in = TRUE;
            }
            break;
        }
    }

    return built_in;
}

static void
check_heading_for_section (CajaPlacesSidebar *sidebar,
                           GListStore *store,
                           int section_type)
{
    switch (section_type) {
    case SECTION_DEVICES:
        if (!sidebar->devices_header_added) {
            add_heading (sidebar, store, SECTION_DEVICES, _("Devices"));
            sidebar->devices_header_added = TRUE;
        }
        break;
    case SECTION_BOOKMARKS:
        if (!sidebar->bookmarks_header_added) {
            add_heading (sidebar, store, SECTION_BOOKMARKS, _("Bookmarks"));
            sidebar->bookmarks_header_added = TRUE;
        }
        break;
    default:
        break;
    }
}

static void
add_heading (CajaPlacesSidebar *sidebar,
             GListStore *store,
             int section_type,
             const char *title)
{
    PlaceItem *item = g_new0 (PlaceItem, 1);
    item->row_type = PLACES_HEADING;
    item->section_type = section_type;
    item->heading_text = g_strdup (title);
    item->show_eject_button = FALSE;
    g_list_store_append (store, item);
}

static void
add_place (CajaPlacesSidebar *sidebar,
           GListStore *store,
           int place_type,
           int section_type,
           const char *name,
           GIcon *icon,
           const char *uri,
           GDrive *drive,
           GVolume *volume,
           GMount *mount,
           int index,
           const char *tooltip)
{
    PlaceItem *item = g_new0 (PlaceItem, 1);
    cairo_surface_t *surface = NULL;
    cairo_surface_t *eject = NULL;
    GdkPixbuf *pixbuf;
    CajaIconInfo *icon_info;
    int icon_size;
    int icon_scale;
    gboolean show_eject;
    gboolean show_unmount;
    gboolean show_eject_button;
    GdkDisplay *display;
    GdkMonitor *monitor;

    check_heading_for_section (sidebar, store, section_type);

    icon_size = caja_get_icon_size_for_stock_size (GTK_ICON_SIZE_MENU);
    display = gdk_display_get_default ();
    monitor = gdk_display_get_primary_monitor (display);
    icon_scale = gdk_monitor_get_scale_factor (monitor);
    icon_info = caja_icon_info_lookup (icon, icon_size, icon_scale);

    pixbuf = caja_icon_info_get_pixbuf_at_size (icon_info, icon_size);
    g_object_unref (icon_info);

    if (pixbuf != NULL)
    {
       surface = gdk_cairo_surface_create_from_pixbuf (pixbuf, icon_scale, NULL);
       g_object_unref (pixbuf);
    }

    check_unmount_and_eject (mount, volume, drive,
                             &show_unmount, &show_eject);

    if (show_unmount || show_eject)
    {
        g_assert (place_type != PLACES_BOOKMARK);
    }

    if (mount == NULL)
    {
        show_eject_button = FALSE;
    }
    else
    {
        show_eject_button = (show_unmount || show_eject);
    }

    if (show_eject_button) {
        eject = get_eject_icon (FALSE);
    }

    item->row_type = place_type;
    item->section_type = section_type;
    item->name = g_strdup (name);
    item->icon = g_object_ref (icon);
    item->surface = surface;
    item->uri = g_strdup (uri);
    item->drive = drive ? g_object_ref (drive) : NULL;
    item->volume = volume ? g_object_ref (volume) : NULL;
    item->mount = mount ? g_object_ref (mount) : NULL;
    item->index = index;
    item->show_eject_button = show_eject_button;
    item->eject_icon = eject;
    item->tooltip = g_strdup (tooltip);

    g_list_store_append (store, item);
}

static void
compare_for_selection (CajaPlacesSidebar *sidebar,
                       const char *location,
                       const char *added_uri,
                       const char *last_uri,
                       guint position,
                       guint *select_position)
{
    int res;

    res = g_strcmp0 (added_uri, last_uri);

    if (res == 0)
    {
        *select_position = position;
    }
    else if (g_strcmp0 (location, added_uri) == 0)
    {
        if (*select_position == G_MAXUINT)
        {
            *select_position = position;
        }
    }
}

static void
update_places (CajaPlacesSidebar *sidebar)
{
    CajaBookmark *bookmark;
    GtkTreeSelection *selection;
    GtkTreeIter last_iter;
    GtkTreePath *select_path;
    GtkTreeModel *model;
    GVolumeMonitor *volume_monitor;
    GList *mounts, *l, *ll;
    GMount *mount;
    GList *drives;
    GDrive *drive;
    GList *volumes;
    GVolume *volume;
    int bookmark_count, index;
    char *location, *mount_uri, *name, *desktop_path, *last_uri;
    const gchar *path;
    GIcon *icon;
    GFile *root;
    CajaWindowSlotInfo *slot;
    char *tooltip;
    GList *network_mounts;
    GList *xdg_dirs;
    CajaFile *file;
    GListStore *store;
    guint select_position = G_MAXUINT;
    guint position = 0;

    last_uri = NULL;
    select_path = NULL;
    bookmark = NULL;

    selection = GTK_TREE_SELECTION (sidebar->selection_model);

    if (gtk_single_selection_get_selected (sidebar->selection_model) != GTK_INVALID_LIST_POSITION)
    {
        guint pos = gtk_single_selection_get_selected (sidebar->selection_model);
        GListModel *m = gtk_single_selection_get_model (sidebar->selection_model);
        PlaceItem *item = g_list_model_get_item (m, pos);
        if (item && item->uri)
            last_uri = g_strdup (item->uri);
        if (item)
            g_object_unref (item);
    }

    store = g_list_store_new (G_TYPE_OBJECT);
    g_clear_object (&sidebar->model);
    sidebar->model = G_LIST_MODEL (store);

    sidebar->devices_header_added = FALSE;
    sidebar->bookmarks_header_added = FALSE;

    slot = caja_window_info_get_active_slot (sidebar->window);
    location = caja_window_slot_info_get_current_location (slot);

    volume_monitor = sidebar->volume_monitor;

    /* COMPUTER */
    add_heading (sidebar, store, SECTION_COMPUTER, _("Computer"));

    /* home folder */
    char *display_name;

    mount_uri = caja_get_home_directory_uri ();
    display_name = g_filename_display_basename (g_get_home_dir ());
    icon = g_themed_icon_new (CAJA_ICON_HOME);
    add_place (sidebar, store, PLACES_BUILT_IN,
               SECTION_COMPUTER,
               display_name, icon,
               mount_uri, NULL, NULL, NULL, 0,
               _("Open your personal folder"));
    compare_for_selection (sidebar,
                           location, mount_uri, last_uri,
                           position++, &select_position);
    g_object_unref (icon);
    g_free (display_name);
    g_free (mount_uri);

    /* desktop */
    desktop_path = caja_get_desktop_directory ();
    if (strcmp (g_get_home_dir(), desktop_path) != 0) {
        mount_uri = g_filename_to_uri (desktop_path, NULL, NULL);
        icon = g_themed_icon_new (CAJA_ICON_DESKTOP);
        add_place (sidebar, store, PLACES_BUILT_IN,
                   SECTION_COMPUTER,
                   _("Desktop"), icon,
                   mount_uri, NULL, NULL, NULL, 0,
                   _("Open the contents of your desktop in a folder"));
        compare_for_selection (sidebar,
                               location, mount_uri, last_uri,
                               position++, &select_position);
        g_object_unref (icon);
        g_free (mount_uri);
    }
    g_free (desktop_path);

    /* file system root */
    mount_uri = "file:///";
    icon = g_themed_icon_new (CAJA_ICON_FILESYSTEM);
    add_place (sidebar, store, PLACES_BUILT_IN,
               SECTION_COMPUTER,
               _("File System"), icon,
               mount_uri, NULL, NULL, NULL, 0,
               _("Open the contents of the File System"));
    compare_for_selection (sidebar,
                           location, mount_uri, last_uri,
                           position++, &select_position);
    g_object_unref (icon);

    /* XDG directories */
    xdg_dirs = NULL;
    for (index = 0; index < G_USER_N_DIRECTORIES; index++) {

        if (index == G_USER_DIRECTORY_DESKTOP ||
            index == G_USER_DIRECTORY_TEMPLATES ||
            index == G_USER_DIRECTORY_PUBLIC_SHARE) {
            continue;
        }

        path = g_get_user_special_dir (index);

        if (path == NULL
            || g_strcmp0 (path, g_get_home_dir ()) == 0
            || g_list_find_custom (xdg_dirs, path, (GCompareFunc) g_strcmp0) != NULL) {
            continue;
        }

        root = g_file_new_for_path (path);
        name = g_file_get_basename (root);
        icon = caja_user_special_directory_get_gicon (index);
        mount_uri = g_file_get_uri (root);
        tooltip = g_file_get_parse_name (root);

        add_place (sidebar, store, PLACES_BUILT_IN,
                   SECTION_COMPUTER,
                   name, icon, mount_uri,
                   NULL, NULL, NULL, 0,
                   tooltip);
        compare_for_selection (sidebar,
                               location, mount_uri, last_uri,
                               position++, &select_position);
        g_free (name);
        g_object_unref (root);
        g_object_unref (icon);
        g_free (mount_uri);
        g_free (tooltip);

        xdg_dirs = g_list_prepend (xdg_dirs, (char *)path);
    }
    g_list_free (xdg_dirs);

    mount_uri = "trash:///";
    icon = caja_trash_monitor_get_icon ();
    add_place (sidebar, store, PLACES_BUILT_IN,
               SECTION_COMPUTER,
               _("Trash"), icon, mount_uri,
               NULL, NULL, NULL, 0,
               _("Open the trash"));
    compare_for_selection (sidebar,
                           location, mount_uri, last_uri,
                           position++, &select_position);
    g_object_unref (icon);

    /* first go through all connected drives */
    drives = g_volume_monitor_get_connected_drives (volume_monitor);

    for (l = drives; l != NULL; l = l->next)
    {
        drive = l->data;

        volumes = g_drive_get_volumes (drive);
        if (volumes != NULL)
        {
            for (ll = volumes; ll != NULL; ll = ll->next)
            {
                volume = ll->data;
                mount = g_volume_get_mount (volume);
                if (mount != NULL)
                {
                    icon = g_mount_get_icon (mount);
                    root = g_mount_get_default_location (mount);
                    mount_uri = g_file_get_uri (root);
                    name = g_mount_get_name (mount);
                    tooltip = g_file_get_parse_name (root);

                    add_place (sidebar, store, PLACES_MOUNTED_VOLUME,
                               SECTION_DEVICES,
                               name, icon, mount_uri,
                               drive, volume, mount, 0, tooltip);
                    compare_for_selection (sidebar,
                                           location, mount_uri, last_uri,
                                           position++, &select_position);
                    g_object_unref (root);
                    g_object_unref (mount);
                    g_object_unref (icon);
                    g_free (tooltip);
                    g_free (name);
                    g_free (mount_uri);
                }
                else
                {
                    icon = g_volume_get_icon (volume);
                    name = g_volume_get_name (volume);
                    tooltip = g_strdup_printf (_("Mount and open %s"), name);

                    add_place (sidebar, store, PLACES_MOUNTED_VOLUME,
                               SECTION_DEVICES,
                               name, icon, NULL,
                               drive, volume, NULL, 0, tooltip);
                    g_object_unref (icon);
                    g_free (name);
                    g_free (tooltip);
                }
                g_object_unref (volume);
            }
            g_list_free (volumes);
        }
        else
        {
            if (g_drive_is_media_removable (drive) && !g_drive_is_media_check_automatic (drive))
            {
                icon = g_drive_get_icon (drive);
                name = g_drive_get_name (drive);
                tooltip = g_strdup_printf (_("Mount and open %s"), name);

                add_place (sidebar, store, PLACES_BUILT_IN,
                           SECTION_DEVICES,
                           name, icon, NULL,
                           drive, NULL, NULL, 0, tooltip);
                g_object_unref (icon);
                g_free (tooltip);
                g_free (name);
            }
        }
        g_object_unref (drive);
    }
    g_list_free (drives);

    /* add all volumes that is not associated with a drive */
    volumes = g_volume_monitor_get_volumes (volume_monitor);
    for (l = volumes; l != NULL; l = l->next)
    {
        volume = l->data;
        drive = g_volume_get_drive (volume);
        if (drive != NULL)
        {
            g_object_unref (volume);
            g_object_unref (drive);
            continue;
        }
        mount = g_volume_get_mount (volume);
        if (mount != NULL)
        {
            icon = g_mount_get_icon (mount);
            root = g_mount_get_default_location (mount);
            mount_uri = g_file_get_uri (root);
            tooltip = g_file_get_parse_name (root);
            g_object_unref (root);
            name = g_mount_get_name (mount);
            add_place (sidebar, store, PLACES_MOUNTED_VOLUME,
                       SECTION_DEVICES,
                       name, icon, mount_uri,
                       NULL, volume, mount, 0, tooltip);
            compare_for_selection (sidebar,
                                   location, mount_uri, last_uri,
                                   position++, &select_position);
            g_object_unref (mount);
            g_object_unref (icon);
            g_free (name);
            g_free (tooltip);
            g_free (mount_uri);
        }
        else
        {
            icon = g_volume_get_icon (volume);
            name = g_volume_get_name (volume);
            add_place (sidebar, store, PLACES_MOUNTED_VOLUME,
                       SECTION_DEVICES,
                       name, icon, NULL,
                       NULL, volume, NULL, 0, name);
            g_object_unref (icon);
            g_free (name);
        }
        g_object_unref (volume);
    }
    g_list_free (volumes);

    /* add mounts that has no volume (/etc/mtab mounts, ftp, sftp,...) */
    network_mounts = NULL;
    mounts = g_volume_monitor_get_mounts (volume_monitor);

    for (l = mounts; l != NULL; l = l->next)
    {
        mount = l->data;
        if (g_mount_is_shadowed (mount))
        {
            g_object_unref (mount);
            continue;
        }
        volume = g_mount_get_volume (mount);
        if (volume != NULL)
        {
            g_object_unref (volume);
            g_object_unref (mount);
            continue;
        }
        root = g_mount_get_default_location (mount);

        if (!g_file_is_native (root)) {
            network_mounts = g_list_prepend (network_mounts, g_object_ref (mount));
            continue;
        }

        icon = g_mount_get_icon (mount);
        mount_uri = g_file_get_uri (root);
        name = g_mount_get_name (mount);
        tooltip = g_file_get_parse_name (root);
        add_place (sidebar, store, PLACES_MOUNTED_VOLUME,
                   SECTION_COMPUTER,
                   name, icon, mount_uri,
                   NULL, NULL, mount, 0, tooltip);
        compare_for_selection (sidebar,
                               location, mount_uri, last_uri,
                               position++, &select_position);
        g_object_unref (root);
        g_object_unref (mount);
        g_object_unref (icon);
        g_free (name);
        g_free (mount_uri);
        g_free (tooltip);
    }
    g_list_free (mounts);

    /* add bookmarks */
    bookmark_count = caja_bookmark_list_length (sidebar->bookmarks);

    for (index = 0; index < bookmark_count; ++index) {
        bookmark = caja_bookmark_list_item_at (sidebar->bookmarks, index);

        if (caja_bookmark_uri_known_not_to_exist (bookmark)) {
            continue;
        }

        root = caja_bookmark_get_location (bookmark);
        file = caja_file_get (root);

        if (is_built_in_bookmark (file)) {
            g_object_unref (root);
            caja_file_unref (file);
            continue;
        }

        name = caja_bookmark_get_name (bookmark);
        icon = caja_bookmark_get_icon (bookmark);
        mount_uri = caja_bookmark_get_uri (bookmark);
        tooltip = g_file_get_parse_name (root);

        add_place (sidebar, store, PLACES_BOOKMARK,
                   SECTION_BOOKMARKS,
                   name, icon, mount_uri,
                   NULL, NULL, NULL, index,
                   tooltip);
        compare_for_selection (sidebar,
                               location, mount_uri, last_uri,
                               position++, &select_position);
        g_free (name);
        g_object_unref (root);
        g_object_unref (icon);
        g_free (mount_uri);
        g_free (tooltip);
    }

    /* network */
    add_heading (sidebar, store, SECTION_NETWORK, _("Network"));

    network_mounts = g_list_reverse (network_mounts);
    for (l = network_mounts; l != NULL; l = l->next) {
        mount = l->data;
        root = g_mount_get_default_location (mount);
        icon = g_mount_get_icon (mount);
        mount_uri = g_file_get_uri (root);
        name = g_mount_get_name (mount);
        tooltip = g_file_get_parse_name (root);
        add_place (sidebar, store, PLACES_MOUNTED_VOLUME,
                   SECTION_NETWORK,
                   name, icon, mount_uri,
                   NULL, NULL, mount, 0, tooltip);
        compare_for_selection (sidebar,
                               location, mount_uri, last_uri,
                               position++, &select_position);
        g_object_unref (root);
        g_object_unref (mount);
        g_object_unref (icon);
        g_free (name);
        g_free (mount_uri);
        g_free (tooltip);
    }

    g_list_free_full (network_mounts, g_object_unref);

    /* network:// */
    mount_uri = "network:///";
    icon = g_themed_icon_new (CAJA_ICON_NETWORK);
    add_place (sidebar, store, PLACES_BUILT_IN,
               SECTION_NETWORK,
               _("Browse Network"), icon,
               mount_uri, NULL, NULL, NULL, 0,
               _("Browse the contents of the network"));
    g_object_unref (icon);
    compare_for_selection (sidebar,
                           location, mount_uri, last_uri,
                           position++, &select_position);

    g_free (location);

    if (select_position != G_MAXUINT)
    {
        gtk_single_selection_set_selected (sidebar->selection_model, select_position);
    }

    g_free (last_uri);
}

static void
mount_added_callback (GVolumeMonitor *volume_monitor,
                      GMount *mount,
                      CajaPlacesSidebar *sidebar)
{
    update_places (sidebar);
}

static void
mount_removed_callback (GVolumeMonitor *volume_monitor,
                        GMount *mount,
                        CajaPlacesSidebar *sidebar)
{
    update_places (sidebar);
}

static void
mount_changed_callback (GVolumeMonitor *volume_monitor,
                        GMount *mount,
                        CajaPlacesSidebar *sidebar)
{
    update_places (sidebar);
}

static void
volume_added_callback (GVolumeMonitor *volume_monitor,
                       GVolume *volume,
                       CajaPlacesSidebar *sidebar)
{
    update_places (sidebar);
}

static void
volume_removed_callback (GVolumeMonitor *volume_monitor,
                         GVolume *volume,
                         CajaPlacesSidebar *sidebar)
{
    update_places (sidebar);
}

static void
volume_changed_callback (GVolumeMonitor *volume_monitor,
                         GVolume *volume,
                         CajaPlacesSidebar *sidebar)
{
    update_places (sidebar);
}

static void
drive_disconnected_callback (GVolumeMonitor *volume_monitor,
                             GDrive *drive,
                             CajaPlacesSidebar *sidebar)
{
    update_places (sidebar);
}

static void
drive_connected_callback (GVolumeMonitor *volume_monitor,
                          GDrive *drive,
                          CajaPlacesSidebar *sidebar)
{
    update_places (sidebar);
}

static void
drive_changed_callback (GVolumeMonitor *volume_monitor,
                        GDrive *drive,
                        CajaPlacesSidebar *sidebar)
{
    update_places (sidebar);
}

static GdkContentFormats *
get_drop_formats (void)
{
    static GdkContentFormats *formats = NULL;
    GdkContentFormatsBuilder *builder;

    if (formats == NULL)
    {
        builder = gdk_content_formats_builder_new ();
        gdk_content_formats_builder_add_gtype (builder, GTK_TYPE_TREE_ROW_DATA);
        gdk_content_formats_builder_add_mime_type (builder,
                                                   CAJA_ICON_DND_URI_LIST_TYPE);
        formats = gdk_content_formats_builder_free_to_formats (builder);
    }

    return formats;
}

static void
free_drag_data (CajaPlacesSidebar *sidebar)
{
    sidebar->drag_data_received = FALSE;
    sidebar->drag_data_info = 0;
    sidebar->read_in_progress = FALSE;

    if (sidebar->drag_list)
    {
        caja_drag_destroy_selection_list (sidebar->drag_list);
        sidebar->drag_list = NULL;
    }

    if (sidebar->drop_data)
    {
        g_bytes_unref (sidebar->drop_data);
        sidebar->drop_data = NULL;
    }
}

static gboolean
can_accept_file_as_bookmark (CajaFile *file)
{
    return (caja_file_is_directory (file) &&
            !is_built_in_bookmark (file));
}

static gboolean
can_accept_items_as_bookmarks (const GList *items)
{
    int max;
    CajaFile *file = NULL;

    for (max = 100; items != NULL && max >= 0; items = items->next, max--)
    {
        char *uri;

        uri = ((CajaDragSelectionItem *)items->data)->uri;
        file = caja_file_get_by_uri (uri);
        if (!can_accept_file_as_bookmark (file))
        {
            caja_file_unref (file);
            return FALSE;
        }
        caja_file_unref (file);
    }

    return TRUE;
}

static GdkDragAction
sidebar_drag_motion_update (CajaPlacesSidebar *sidebar,
                            GdkDrop *drop,
                            double x,
                            double y)
{
    GtkTreeView *tree_view;
    GtkTreePath *path;
    GtkTreeViewDropPosition pos;
    int action = 0;
    GtkTreeIter iter;
    char *uri;
    gboolean res;

    sidebar->last_drop_x = x;
    sidebar->last_drop_y = y;

    if (sidebar->drag_data_info < 0)
    {
        return 0;
    }

    if (!sidebar->drag_data_received)
    {
        if (!get_drag_data (sidebar, drop))
        {
            return 0;
        }
    }

    /* For GTK4 we need different approach - use column view position */
    /* TODO: implement proper drop position calculation for column view */

    if (sidebar->drag_data_received &&
        sidebar->drag_data_info == GTK_TREE_MODEL_ROW)
    {
        action = GDK_ACTION_MOVE;
    }
    else if (can_accept_items_as_bookmarks (sidebar->drag_list))
    {
        action = GDK_ACTION_COPY;
    }
    else
    {
        action = 0;
    }

    return action;
}

static gboolean
get_drag_data (CajaPlacesSidebar *sidebar,
               GdkDrop *drop)
{
    GdkContentFormats *formats;
    const char *mime_types[2];

    if (sidebar->drag_data_received || sidebar->read_in_progress)
    {
        return TRUE;
    }

    formats = gdk_drop_get_formats (drop);

    if (sidebar->read_cancellable == NULL)
    {
        sidebar->read_cancellable = g_cancellable_new ();
    }
    else
    {
        g_cancellable_reset (sidebar->read_cancellable);
    }

    sidebar->read_in_progress = TRUE;
    sidebar->current_drop = drop;

    if (gdk_content_formats_contain_gtype (formats, GTK_TYPE_TREE_ROW_DATA))
    {
        gdk_drop_read_value_async (drop, GTK_TYPE_TREE_ROW_DATA,
                                   G_PRIORITY_DEFAULT,
                                   sidebar->read_cancellable,
                                   sidebar_row_read_finished, sidebar);
    }
    else if (gdk_content_formats_contain_mime_type (formats,
                                                    CAJA_ICON_DND_URI_LIST_TYPE))
    {
        mime_types[0] = CAJA_ICON_DND_URI_LIST_TYPE;
        mime_types[1] = NULL;

        gdk_drop_read_async (drop, mime_types, G_PRIORITY_DEFAULT,
                             sidebar->read_cancellable,
                             sidebar_drop_read_finished, sidebar);
    }
    else
    {
        sidebar->read_in_progress = FALSE;
        sidebar->current_drop = NULL;
        return FALSE;
    }

    return TRUE;
}

static void
sidebar_drop_read_finished (GObject *source_object,
                            GAsyncResult *res,
                            gpointer user_data)
{
    CajaPlacesSidebar *sidebar;
    GdkDrop *drop;
    GInputStream *stream;
    const char *out_mime_type = NULL;
    GError *error = NULL;
    guchar buffer[8192];
    GString *accum;
    gssize n_read;
    GBytes *bytes;
    const char *raw;
    gsize raw_len;
    char *copy;

    drop = GDK_DROP (source_object);
    sidebar = CAJA_PLACES_SIDEBAR (user_data);
    sidebar->read_in_progress = FALSE;

    if (drop != sidebar->current_drop)
    {
        return;
    }

    stream = gdk_drop_read_finish (drop, res, &out_mime_type, &error);
    if (stream == NULL)
    {
        g_clear_error (&error);
        sidebar->drag_data_received = TRUE;
        sidebar->drag_data_info = -1;
        return;
    }

    accum = g_string_new (NULL);
    while ((n_read = g_input_stream_read (stream, buffer,
                                          sizeof (buffer), NULL,
                                          &error)) > 0)
    {
        g_string_append_len (accum, (const char *) buffer, n_read);
    }
    g_input_stream_close (stream, NULL, NULL);
    g_object_unref (stream);

    if (error != NULL)
    {
        g_string_free (accum, TRUE);
        g_clear_error (&error);
        sidebar->drag_data_received = TRUE;
        sidebar->drag_data_info = -1;
        return;
    }

    bytes = g_string_free_to_bytes (accum);
    raw = g_bytes_get_data (bytes, &raw_len);

    copy = g_strndup (raw, raw_len);
    sidebar->drop_data = g_bytes_new_take (copy, raw_len + 1);
    g_bytes_unref (bytes);

    sidebar->drag_list = build_selection_list (drop_uri_data (sidebar));
    sidebar->drag_data_received = TRUE;
    sidebar->drag_data_info = TEXT_URI_LIST;

    if (sidebar->drop_occurred)
    {
        sidebar_handle_drop (sidebar, drop,
                             (int) sidebar->last_drop_x,
                             (int) sidebar->last_drop_y);
    }
    else
    {
        sidebar_drag_motion_update (sidebar, drop,
                                    sidebar->last_drop_x,
                                    sidebar->last_drop_y);
    }
}

static void
sidebar_row_read_finished (GObject *source_object,
                           GAsyncResult *res,
                           gpointer user_data)
{
    CajaPlacesSidebar *sidebar;
    GdkDrop *drop;
    const GValue *value;
    GtkTreeModel *model;
    GtkTreePath *path;
    GError *error = NULL;

    drop = GDK_DROP (source_object);
    sidebar = CAJA_PLACES_SIDEBAR (user_data);
    sidebar->read_in_progress = FALSE;

    if (drop != sidebar->current_drop)
    {
        return;
    }

    value = gdk_drop_read_value_finish (drop, res, &error);
    if (value == NULL || error != NULL)
    {
        g_clear_error (&error);
        sidebar->drag_data_received = TRUE;
        sidebar->drag_data_info = -1;
        return;
    }

    model = NULL;
    path = NULL;

    if (gtk_tree_get_row_drag_data (value, &model, &path) &&
            model == sidebar->model)
    {
        sidebar->drag_data_received = TRUE;
        sidebar->drag_data_info = GTK_TREE_MODEL_ROW;
    }
    else
    {
        sidebar->drag_data_received = TRUE;
        sidebar->drag_data_info = -1;
    }

    if (path != NULL)
    {
        gtk_tree_path_free (path);
    }

    if (sidebar->drop_occurred)
    {
        sidebar_handle_drop (sidebar, drop,
                             (int) sidebar->last_drop_x,
                             (int) sidebar->last_drop_y);
    }
    else
    {
        sidebar_drag_motion_update (sidebar, drop,
                                    sidebar->last_drop_x,
                                    sidebar->last_drop_y);
    }
}

static const char *
drop_uri_data (CajaPlacesSidebar *sidebar)
{
    const char *data;
    gsize length;

    if (sidebar->drop_data == NULL)
    {
        return NULL;
    }

    data = g_bytes_get_data (sidebar->drop_data, &length);
    return data;
}

static void
bookmarks_drop_uris (CajaPlacesSidebar *sidebar,
                     const char *uri_data,
                     int position)
{
    CajaBookmark *bookmark;
    char *name;
    char **uris;
    int i;
    GFile *location;
    GIcon *icon;
    CajaFile *file = NULL;

    uris = g_uri_list_extract_uris (uri_data);
    if (!uris)
        return;

    for (i = 0; uris[i]; i++)
    {
        char *uri;

        uri = uris[i];
        file = caja_file_get_by_uri (uri);

        if (!can_accept_file_as_bookmark (file))
        {
            caja_file_unref (file);
            continue;
        }

        uri = caja_file_get_drop_target_uri (file);
        location = g_file_new_for_uri (uri);
        caja_file_unref (file);

        name = caja_compute_title_for_location (location);
        icon = g_themed_icon_new (CAJA_ICON_FOLDER);
        bookmark = caja_bookmark_new (location, name, TRUE, icon);

        if (!caja_bookmark_list_contains (sidebar->bookmarks, bookmark))
        {
            caja_bookmark_list_insert_item (sidebar->bookmarks, bookmark, position++);
        }

        g_object_unref (location);
        g_object_unref (bookmark);
        g_object_unref (icon);
        g_free (name);
        g_free (uri);
    }

    g_strfreev (uris);
}

static GList *
uri_list_from_selection (GList *selection)
{
    GList *ret;
    GList *l;
    CajaDragSelectionItem *item = NULL;

    ret = NULL;
    for (l = selection; l != NULL; l = l->next)
    {
        item = l->data;
        ret = g_list_prepend (ret, item->uri);
    }

    return g_list_reverse (ret);
}

static GList *
build_selection_list (const char *data)
{
    GList *result;
    char **uris;
    int i;
    CajaDragSelectionItem *item = NULL;

    uris = g_uri_list_extract_uris (data);

    result = NULL;
    for (i = 0; uris[i]; i++)
    {
        char *uri;

        uri = uris[i];
        item = caja_drag_selection_item_new ();
        item->uri = g_strdup (uri);
        item->got_icon_position = FALSE;
        result = g_list_prepend (result, item);
    }

    g_strfreev (uris);

    return g_list_reverse (result);
}

static void
sidebar_handle_drop (CajaPlacesSidebar *sidebar,
                     GdkDrop *drop,
                     int x,
                     int y)
{
    GtkTreePath *tree_path = NULL;
    GtkTreeViewDropPosition tree_pos;
    GtkTreeIter iter;
    int position;
    GtkTreeModel *model;
    char *drop_uri;
    GList *selection_list, *uris;
    gboolean success;

    sidebar->drop_occurred = FALSE;
    free_drag_data (sidebar);
    sidebar->current_drop = NULL;

    /* For GTK4 column view we need a simpler approach */
    if (sidebar->drag_data_received &&
        sidebar->drag_data_info == GTK_TREE_MODEL_ROW)
    {
        /* Reorder bookmarks - get selected position */
        guint pos = gtk_single_selection_get_selected (sidebar->selection_model);
        if (pos != GTK_INVALID_LIST_POSITION)
        {
            reorder_bookmarks (sidebar, pos);
            success = TRUE;
        }
        else
        {
            success = FALSE;
        }
    }
    else if (sidebar->drag_data_info == TEXT_URI_LIST)
    {
        /* Add bookmarks at end */
        bookmarks_drop_uris (sidebar, drop_uri_data (sidebar),
                             caja_bookmark_list_length (sidebar->bookmarks));
        success = TRUE;
    }
    else
    {
        success = FALSE;
    }

    gdk_drop_finish (drop, success ? caja_drag_drop_selected_action (drop) : (GdkDragAction) 0);
}

static void
sidebar_drag_enter (GtkDropTargetAsync *target,
                    GdkDrop *drop,
                    double x,
                    double y,
                    gpointer user_data)
{
    CajaPlacesSidebar *sidebar;

    sidebar = CAJA_PLACES_SIDEBAR (user_data);

    sidebar->current_drop = drop;
    sidebar->drop_occurred = FALSE;
    sidebar->last_drop_x = x;
    sidebar->last_drop_y = y;

    free_drag_data (sidebar);

    sidebar_drag_motion_update (sidebar, drop, x, y);
}

static GdkDragAction
sidebar_drag_motion (GtkDropTargetAsync *target,
                     GdkDrop *drop,
                     double x,
                     double y,
                     gpointer user_data)
{
    CajaPlacesSidebar *sidebar;

    sidebar = CAJA_PLACES_SIDEBAR (user_data);

    return sidebar_drag_motion_update (sidebar, drop, x, y);
}

static void
sidebar_drag_leave (GtkDropTargetAsync *target,
                    GdkDrop *drop,
                    gpointer user_data)
{
    CajaPlacesSidebar *sidebar;

    sidebar = CAJA_PLACES_SIDEBAR (user_data);

    if (sidebar->read_cancellable != NULL)
    {
        g_cancellable_cancel (sidebar->read_cancellable);
    }

    free_drag_data (sidebar);
    sidebar->current_drop = NULL;
}

static void
sidebar_drop (GtkDropTargetAsync *target,
              GdkDrop *drop,
              double x,
              double y,
              gpointer user_data)
{
    CajaPlacesSidebar *sidebar;

    sidebar = CAJA_PLACES_SIDEBAR (user_data);

    sidebar->current_drop = drop;
    sidebar->drop_occurred = TRUE;
    sidebar->last_drop_x = x;
    sidebar->last_drop_y = y;

    if (!get_drag_data (sidebar, drop))
    {
        return;
    }

    if (sidebar->read_in_progress)
    {
        return;
    }

    sidebar_handle_drop (sidebar, drop, (int) x, (int) y);
}

static void
bookmarks_popup_menu_detach_cb (GtkWidget *attach_widget,
                                GtkMenu *menu)
{
    CajaPlacesSidebar *sidebar;

    sidebar = CAJA_PLACES_SIDEBAR (attach_widget);
    g_assert (CAJA_IS_PLACES_SIDEBAR (sidebar));

    sidebar->popup_menu = NULL;
    sidebar->popup_menu_remove_item = NULL;
    sidebar->popup_menu_rename_item = NULL;
    sidebar->popup_menu_separator_item = NULL;
    sidebar->popup_menu_mount_item = NULL;
    sidebar->popup_menu_unmount_item = NULL;
    sidebar->popup_menu_eject_item = NULL;
    sidebar->popup_menu_rescan_item = NULL;
    sidebar->popup_menu_format_item = NULL;
    sidebar->popup_menu_start_item = NULL;
    sidebar->popup_menu_stop_item = NULL;
    sidebar->popup_menu_empty_trash_item = NULL;
}

static void
check_unmount_and_eject (GMount *mount,
                         GVolume *volume,
                         GDrive *drive,
                         gboolean *show_unmount,
                         gboolean *show_eject)
{
    *show_unmount = FALSE;
    *show_eject = FALSE;

    if (drive != NULL)
    {
        *show_eject = g_drive_can_eject (drive);
    }

    if (volume != NULL)
    {
        *show_eject |= g_volume_can_eject (volume);
    }
    if (mount != NULL)
    {
        *show_eject |= g_mount_can_eject (mount);
        *show_unmount = g_mount_can_unmount (mount) && !*show_eject;
    }
}

static void
check_visibility (GMount *mount,
                  GVolume *volume,
                  GDrive *drive,
                  gboolean *show_mount,
                  gboolean *show_unmount,
                  gboolean *show_eject,
                  gboolean *show_rescan,
                  gboolean *show_format,
                  gboolean *show_start,
                  gboolean *show_stop)
{
    *show_mount = FALSE;
    *show_format = FALSE;
    *show_rescan = FALSE;
    *show_start = FALSE;
    *show_stop = FALSE;

    check_unmount_and_eject (mount, volume, drive, show_unmount, show_eject);

    if (drive != NULL)
    {
        if (g_drive_is_media_removable (drive) &&
                !g_drive_is_media_check_automatic (drive) &&
                g_drive_can_poll_for_media (drive))
            *show_rescan = TRUE;

        *show_start = g_drive_can_start (drive) || g_drive_can_start_degraded (drive);
        *show_stop  = g_drive_can_stop (drive);

        if (*show_stop)
            *show_unmount = FALSE;

        if (volume != NULL)
        {
            gchar *unix_device_id;
            gchar *disks_path;

            unix_device_id = g_volume_get_identifier (volume, G_VOLUME_IDENTIFIER_KIND_UNIX_DEVICE);
            disks_path = g_find_program_in_path ("gnome-disks");
            *show_format = (unix_device_id != NULL) && (disks_path != NULL);
            g_free (unix_device_id);
            g_free (disks_path);
        }
    }

    if (volume != NULL)
    {
        if (mount == NULL)
            *show_mount = g_volume_can_mount (volume);
    }
}

static void
bookmarks_check_popup_sensitivity (CajaPlacesSidebar *sidebar)
{
    GtkListItem *list_item;
    PlaceItem *item;
    PlaceType type;
    GDrive *drive = NULL;
    GVolume *volume = NULL;
    GMount *mount = NULL;
    gboolean show_mount;
    gboolean show_unmount;
    gboolean show_eject;
    gboolean show_rescan;
    gboolean show_format;
    gboolean show_start;
    gboolean show_stop;
    gboolean show_empty_trash;
    char *uri = NULL;

    type = PLACES_BUILT_IN;

    if (sidebar->popup_menu == NULL)
    {
        return;
    }

    guint pos = gtk_single_selection_get_selected (sidebar->selection_model);
    if (pos != GTK_INVALID_LIST_POSITION)
    {
        GListModel *model = gtk_single_selection_get_model (sidebar->selection_model);
        item = g_list_model_get_item (model, pos);
        if (item)
        {
            type = item->row_type;
            drive = item->drive ? g_object_ref (item->drive) : NULL;
            volume = item->volume ? g_object_ref (item->volume) : NULL;
            mount = item->mount ? g_object_ref (item->mount) : NULL;
            uri = item->uri ? g_strdup (item->uri) : NULL;
            g_object_unref (item);
        }
    }

    gtk_widget_set_visible (sidebar->popup_menu_open_in_new_tab_item, TRUE);

    gtk_widget_set_sensitive (sidebar->popup_menu_remove_item, (type == PLACES_BOOKMARK));
    gtk_widget_set_sensitive (sidebar->popup_menu_rename_item, (type == PLACES_BOOKMARK));
    gtk_widget_set_sensitive (sidebar->popup_menu_empty_trash_item, !caja_trash_monitor_is_empty ());

    check_visibility (mount, volume, drive,
                      &show_mount, &show_unmount, &show_eject, &show_rescan, &show_format, &show_start, &show_stop);

    show_empty_trash = (uri != NULL) &&
                       (!strcmp (uri, "trash:///"));

    gtk_widget_set_visible (sidebar->popup_menu_separator_item,
                              show_mount || show_unmount || show_eject || show_format || show_empty_trash);
    gtk_widget_set_visible (sidebar->popup_menu_mount_item, show_mount);
    gtk_widget_set_visible (sidebar->popup_menu_unmount_item, show_unmount);
    gtk_widget_set_visible (sidebar->popup_menu_eject_item, show_eject);
    gtk_widget_set_visible (sidebar->popup_menu_rescan_item, show_rescan);
    gtk_widget_set_visible (sidebar->popup_menu_format_item, show_format);
    gtk_widget_set_visible (sidebar->popup_menu_start_item, show_start);
    gtk_widget_set_visible (sidebar->popup_menu_stop_item, show_stop);
    gtk_widget_set_visible (sidebar->popup_menu_empty_trash_item, show_empty_trash);

    if ((show_start || show_stop) && drive != NULL)
    {
        switch (g_drive_get_start_stop_type (drive))
        {
        case G_DRIVE_START_STOP_TYPE_SHUTDOWN:
            gtk_widget_set_label (GTK_WIDGET (sidebar->popup_menu_start_item), _("_Power On"));
            gtk_widget_set_label (GTK_WIDGET (sidebar->popup_menu_stop_item), _("_Safely Remove Drive"));
            break;
        case G_DRIVE_START_STOP_TYPE_NETWORK:
            gtk_widget_set_label (GTK_WIDGET (sidebar->popup_menu_start_item), _("_Connect Drive"));
            gtk_widget_set_label (GTK_WIDGET (sidebar->popup_menu_stop_item), _("_Disconnect Drive"));
            break;
        case G_DRIVE_START_STOP_TYPE_MULTIDISK:
            gtk_widget_set_label (GTK_WIDGET (sidebar->popup_menu_start_item), _("_Start Multi-disk Device"));
            gtk_widget_set_label (GTK_WIDGET (sidebar->popup_menu_stop_item), _("_Stop Multi-disk Device"));
            break;
        case G_DRIVE_START_STOP_TYPE_PASSWORD:
            gtk_widget_set_label (GTK_WIDGET (sidebar->popup_menu_start_item), _("_Unlock Drive"));
            gtk_widget_set_label (GTK_WIDGET (sidebar->popup_menu_stop_item), _("_Lock Drive"));
            break;
        default:
        case G_DRIVE_START_STOP_TYPE_UNKNOWN:
            break;
        }
    }

    g_free (uri);
    if (drive) g_object_unref (drive);
    if (volume) g_object_unref (volume);
    if (mount) g_object_unref (mount);
}

static void
bookmarks_selection_changed_cb (GtkSelectionModel *selection,
                                CajaPlacesSidebar *sidebar)
{
    bookmarks_check_popup_sensitivity (sidebar);
}

static void
volume_mounted_cb (GVolume *volume,
                   GObject *user_data)
{
    GMount *mount;
    CajaPlacesSidebar *sidebar;

    sidebar = CAJA_PLACES_SIDEBAR (user_data);

    sidebar->mounting = FALSE;

    mount = g_volume_get_mount (volume);
    if (mount != NULL)
    {
        GFile *location;

        location = g_mount_get_default_location (mount);

        if (sidebar->go_to_after_mount_slot != NULL)
        {
            if ((sidebar->go_to_after_mount_flags & CAJA_WINDOW_OPEN_FLAG_NEW_WINDOW) == 0)
            {
                caja_window_slot_info_open_location (sidebar->go_to_after_mount_slot, location,
                                                     CAJA_WINDOW_OPEN_ACCORDING_TO_MODE,
                                                     sidebar->go_to_after_mount_flags, NULL);
            }
            else
            {
                CajaWindow *cur, *new;

                cur = CAJA_WINDOW (sidebar->window);
                new = caja_application_create_navigation_window (cur->application,
                        gtk_window_get_display (GTK_WINDOW (cur)));
                caja_window_go_to (new, location);
            }
        }

        g_object_unref (G_OBJECT (location));
        g_object_unref (G_OBJECT (mount));
    }

    eel_remove_weak_pointer (&(sidebar->go_to_after_mount_slot));
}

static void
drive_start_from_bookmark_cb (GObject *source_object,
                              GAsyncResult *res,
                              gpointer user_data)
{
    GError *error;

    error = NULL;
    if (!g_drive_start_finish (G_DRIVE (source_object), res, &error))
    {
        if (error->code != G_IO_ERROR_FAILED_HANDLED)
        {
            char *primary;
            char *name;

            name = g_drive_get_name (G_DRIVE (source_object));
            primary = g_strdup_printf (_("Unable to start %s"), name);
            g_free (name);
            eel_show_error_dialog (primary,
                                   error->message,
                                   NULL);
            g_free (primary);
        }
        g_error_free (error);
    }
}

static void
open_selected_bookmark (CajaPlacesSidebar *sidebar,
                        GtkTreeModel *model,
                        GtkTreePath *path,
                        CajaWindowOpenFlags flags)
{
    CajaWindowSlotInfo *slot;
    char *uri;

    if (!path)
    {
        return;
    }

    /* In GTK4, we need to get the item from the model */
    guint pos = gtk_tree_path_get_indices (path)[0];
    PlaceItem *item = g_list_model_get_item (sidebar->model, pos);
    if (!item)
        return;

    uri = item->uri ? g_strdup (item->uri) : NULL;
    g_object_unref (item);

    if (uri != NULL)
    {
        GFile *location;

        caja_debug_log (FALSE, CAJA_DEBUG_LOG_DOMAIN_USER,
                        "activate from places sidebar window=%p: %s",
                        sidebar->window, uri);
        location = g_file_new_for_uri (uri);
        if ((flags & CAJA_WINDOW_OPEN_FLAG_NEW_WINDOW) == 0)
        {
            slot = caja_window_info_get_active_slot (sidebar->window);
            caja_window_slot_info_open_location (slot, location,
                                                 CAJA_WINDOW_OPEN_ACCORDING_TO_MODE,
                                                 flags, NULL);
        }
        else
        {
            CajaWindow *cur, *new;

            cur = CAJA_WINDOW (sidebar->window);
            new = caja_application_create_navigation_window (cur->application,
                    gtk_window_get_display (GTK_WINDOW (cur)));
            caja_window_go_to (new, location);
        }
        g_object_unref (location);
        g_free (uri);
    }
    else
    {
        GDrive *drive;
        GVolume *volume;

        item = g_list_model_get_item (sidebar->model, pos);
        drive = item->drive ? g_object_ref (item->drive) : NULL;
        volume = item->volume ? g_object_ref (item->volume) : NULL;
        g_object_unref (item);

        if (volume != NULL && !sidebar->mounting)
        {
            sidebar->mounting = TRUE;

            g_assert (sidebar->go_to_after_mount_slot == NULL);

            slot = caja_window_info_get_active_slot (sidebar->window);
            sidebar->go_to_after_mount_slot = slot;
            eel_add_weak_pointer (&(sidebar->go_to_after_mount_slot));

            sidebar->go_to_after_mount_flags = flags;

            caja_file_operations_mount_volume_full (NULL, volume, FALSE,
                                                    volume_mounted_cb,
                                                    G_OBJECT (sidebar));
        }
        else if (volume == NULL && drive != NULL &&
                 (g_drive_can_start (drive) || g_drive_can_start_degraded (drive)))
        {
            GMountOperation *mount_op;

            mount_op = gtk_mount_operation_new (GTK_WINDOW (gtk_widget_get_ancestor (GTK_WIDGET (sidebar), GTK_TYPE_WINDOW)));
            g_drive_start (drive, G_DRIVE_START_NONE, mount_op, NULL, drive_start_from_bookmark_cb, NULL);
            g_object_unref (mount_op);
        }

        if (drive != NULL)
            g_object_unref (drive);
        if (volume != NULL)
            g_object_unref (volume);
    }
}

static void
open_shortcut_from_menu (CajaPlacesSidebar *sidebar,
                         CajaWindowOpenFlags flags)
{
    guint pos = gtk_single_selection_get_selected (sidebar->selection_model);
    if (pos != GTK_INVALID_LIST_POSITION)
    {
        GtkTreePath *path = gtk_tree_path_new_from_indices (pos, -1);
        open_selected_bookmark (sidebar, GTK_TREE_MODEL (sidebar->model), path, flags);
        gtk_tree_path_free (path);
    }
}

static void
open_shortcut_cb (GtkWidget *item,
                  CajaPlacesSidebar *sidebar)
{
    open_shortcut_from_menu (sidebar, 0);
}

static void
open_shortcut_in_new_window_cb (GtkWidget *item,
                                CajaPlacesSidebar *sidebar)
{
    open_shortcut_from_menu (sidebar, CAJA_WINDOW_OPEN_FLAG_NEW_WINDOW);
}

static void
open_shortcut_in_new_tab_cb (GtkWidget *item,
                             CajaPlacesSidebar *sidebar)
{
    open_shortcut_from_menu (sidebar, CAJA_WINDOW_OPEN_FLAG_NEW_TAB);
}

static void
rename_selected_bookmark (CajaPlacesSidebar *sidebar)
{
    guint pos = gtk_single_selection_get_selected (sidebar->selection_model);
    if (pos != GTK_INVALID_LIST_POSITION)
    {
        /* Start editing - we use a GtkEditableLabel in the column */
        /* This would require a more complex implementation with custom cell editing */
    }
}

static void
rename_shortcut_cb (GtkWidget *item,
                    CajaPlacesSidebar *sidebar)
{
    rename_selected_bookmark (sidebar);
}

static void
remove_selected_bookmarks (CajaPlacesSidebar *sidebar)
{
    guint pos = gtk_single_selection_get_selected (sidebar->selection_model);
    if (pos != GTK_INVALID_LIST_POSITION)
    {
        GListModel *model = gtk_single_selection_get_model (sidebar->selection_model);
        PlaceItem *item = g_list_model_get_item (model, pos);
        if (item && item->row_type == PLACES_BOOKMARK)
        {
            caja_bookmark_list_delete_item_at (sidebar->bookmarks, item->index);
        }
        if (item) g_object_unref (item);
    }
}

static void
remove_shortcut_cb (GtkWidget *item,
                    CajaPlacesSidebar *sidebar)
{
    remove_selected_bookmarks (sidebar);
}

static void
mount_shortcut_cb (GtkWidget *item,
                   CajaPlacesSidebar *sidebar)
{
    guint pos = gtk_single_selection_get_selected (sidebar->selection_model);
    if (pos != GTK_INVALID_LIST_POSITION)
    {
        GListModel *model = gtk_single_selection_get_model (sidebar->selection_model);
        PlaceItem *item = g_list_model_get_item (model, pos);
        if (item && item->volume)
        {
            caja_file_operations_mount_volume (NULL, item->volume, FALSE);
        }
        if (item) g_object_unref (item);
    }
}

static void
unmount_done (gpointer data)
{
    CajaWindow *window;

    window = data;
    caja_window_info_set_initiated_unmount (window, FALSE);
    g_object_unref (window);
}

static void
do_unmount (GMount *mount,
            CajaPlacesSidebar *sidebar)
{
    if (mount != NULL)
    {
        caja_window_info_set_initiated_unmount (sidebar->window, TRUE);
        caja_file_operations_unmount_mount_full (NULL, mount, FALSE, TRUE,
                unmount_done,
                g_object_ref (sidebar->window));
    }
}

static void
do_unmount_selection (CajaPlacesSidebar *sidebar)
{
    guint pos = gtk_single_selection_get_selected (sidebar->selection_model);
    if (pos != GTK_INVALID_LIST_POSITION)
    {
        GListModel *model = gtk_single_selection_get_model (sidebar->selection_model);
        PlaceItem *item = g_list_model_get_item (model, pos);
        if (item && item->mount)
        {
            do_unmount (item->mount, sidebar);
        }
        if (item) g_object_unref (item);
    }
}

static void
unmount_shortcut_cb (GtkWidget *item,
                     CajaPlacesSidebar *sidebar)
{
    do_unmount_selection (sidebar);
}

static void
drive_eject_cb (GObject *source_object,
                GAsyncResult *res,
                gpointer user_data)
{
    CajaWindow *window;
    GError *error;

    window = user_data;
    caja_window_info_set_initiated_unmount (window, FALSE);
    g_object_unref (window);

    error = NULL;
    if (!g_drive_eject_with_operation_finish (G_DRIVE (source_object), res, &error))
    {
        if (error->code != G_IO_ERROR_FAILED_HANDLED)
        {
            char *primary;
            char *name;

            name = g_drive_get_name (G_DRIVE (source_object));
            primary = g_strdup_printf (_("Unable to eject %s"), name);
            g_free (name);
            eel_show_error_dialog (primary,
                                   error->message,
                                   NULL);
            g_free (primary);
        }
        g_error_free (error);
    }
}

static void
volume_eject_cb (GObject *source_object,
                 GAsyncResult *res,
                 gpointer user_data)
{
    CajaWindow *window;
    GError *error;

    window = user_data;
    caja_window_info_set_initiated_unmount (window, FALSE);
    g_object_unref (window);

    error = NULL;
    if (!g_volume_eject_with_operation_finish (G_VOLUME (source_object), res, &error))
    {
        if (error->code != G_IO_ERROR_FAILED_HANDLED)
        {
            char *primary;
            char *name;

            name = g_volume_get_name (G_VOLUME (source_object));
            primary = g_strdup_printf (_("Unable to eject %s"), name);
            g_free (name);
            eel_show_error_dialog (primary,
                                   error->message,
                                   NULL);
            g_free (primary);
        }
        g_error_free (error);
    }
    else {
        caja_application_notify_unmount_show (_("It is now safe to remove the drive"));
    }
}

static void
mount_eject_cb (GObject *source_object,
                GAsyncResult *res,
                gpointer user_data)
{
    CajaWindow *window;
    GError *error;

    window = user_data;
    caja_window_info_set_initiated_unmount (window, FALSE);
    g_object_unref (window);

    error = NULL;
    if (!g_mount_eject_with_operation_finish (G_MOUNT (source_object), res, &error))
    {
        if (error->code != G_IO_ERROR_FAILED_HANDLED)
        {
            char *primary;
            char *name;

            name = g_mount_get_name (G_MOUNT (source_object));
            primary = g_strdup_printf (_("Unable to eject %s"), name);
            g_free (name);
            eel_show_error_dialog (primary,
                                   error->message,
                                   NULL);
            g_free (primary);
        }
        g_error_free (error);
    }
    else {
        caja_application_notify_unmount_show (_("It is now safe to remove the drive"));
    }
}

static void
do_eject (GMount *mount,
          GVolume *volume,
          GDrive *drive,
          CajaPlacesSidebar *sidebar)
{
    GMountOperation *mount_op;

    mount_op = gtk_mount_operation_new (GTK_WINDOW (gtk_widget_get_ancestor (GTK_WIDGET (sidebar), GTK_TYPE_WINDOW)));

    if (mount != NULL)
    {
        caja_window_info_set_initiated_unmount (sidebar->window, TRUE);
        g_mount_eject_with_operation (mount, 0, mount_op, NULL, mount_eject_cb,
                                      g_object_ref (sidebar->window));
    }
    else if (volume != NULL)
    {
        caja_window_info_set_initiated_unmount (sidebar->window, TRUE);
        g_volume_eject_with_operation (volume, 0, mount_op, NULL, volume_eject_cb,
                                       g_object_ref (sidebar->window));
    }
    else if (drive != NULL)
    {
        caja_window_info_set_initiated_unmount (sidebar->window, TRUE);
        g_drive_eject_with_operation (drive, 0, mount_op, NULL, drive_eject_cb,
                                      g_object_ref (sidebar->window));
    }

    caja_application_notify_unmount_show (_("Writing data to the drive -- do not unplug"));
    g_object_unref (mount_op);
}

static void
eject_shortcut_cb (GtkWidget *item,
                   CajaPlacesSidebar *sidebar)
{
    guint pos = gtk_single_selection_get_selected (sidebar->selection_model);
    if (pos != GTK_INVALID_LIST_POSITION)
    {
        GListModel *model = gtk_single_selection_get_model (sidebar->selection_model);
        PlaceItem *item = g_list_model_get_item (model, pos);
        if (item)
        {
            do_eject (item->mount, item->volume, item->drive, sidebar);
        }
        if (item) g_object_unref (item);
    }
}

static void
drive_poll_for_media_cb (GObject *source_object,
                         GAsyncResult *res,
                         gpointer user_data)
{
    GError *error;

    error = NULL;
    if (!g_drive_poll_for_media_finish (G_DRIVE (source_object), res, &error))
    {
        if (error->code != G_IO_ERROR_FAILED_HANDLED)
        {
            char *primary;
            char *name;

            name = g_drive_get_name (G_DRIVE (source_object));
            primary = g_strdup_printf (_("Unable to poll %s for media changes"), name);
            g_free (name);
            eel_show_error_dialog (primary,
                                   error->message,
                                   NULL);
            g_free (primary);
        }
        g_error_free (error);
    }
}

static void
rescan_shortcut_cb (GtkWidget *item,
                    CajaPlacesSidebar *sidebar)
{
    guint pos = gtk_single_selection_get_selected (sidebar->selection_model);
    if (pos != GTK_INVALID_LIST_POSITION)
    {
        GListModel *model = gtk_single_selection_get_model (sidebar->selection_model);
        PlaceItem *item = g_list_model_get_item (model, pos);
        if (item && item->drive)
        {
            g_drive_poll_for_media (item->drive, NULL, drive_poll_for_media_cb, NULL);
        }
        if (item) g_object_unref (item);
    }
}

static void
format_shortcut_cb (GtkWidget *item,
                    CajaPlacesSidebar *sidebar)
{
    guint pos = gtk_single_selection_get_selected (sidebar->selection_model);
    if (pos != GTK_INVALID_LIST_POSITION)
    {
        GListModel *model = gtk_single_selection_get_model (sidebar->selection_model);
        PlaceItem *item = g_list_model_get_item (model, pos);
        if (item && item->volume)
        {
            GAppInfo *app_info;
            char *cmdline;
            char *device_identifier;

            device_identifier = g_volume_get_identifier (item->volume, G_VOLUME_IDENTIFIER_KIND_UNIX_DEVICE);

            cmdline = g_strjoin (" ",
                                 "gnome-disks", "--format-device",
                                 "--block-device", device_identifier,
                                 NULL);

            app_info = g_app_info_create_from_commandline (cmdline, NULL, 0, NULL);
            g_app_info_launch (app_info, NULL, NULL, NULL);

            g_free (cmdline);
            g_free (device_identifier);
            g_clear_object (&app_info);
        }
        if (item) g_object_unref (item);
    }
}

static void
drive_start_cb (GObject *source_object,
                GAsyncResult *res,
                gpointer user_data)
{
    GError *error;

    error = NULL;
    if (!g_drive_start_finish (G_DRIVE (source_object), res, &error))
    {
        if (error->code != G_IO_ERROR_FAILED_HANDLED)
        {
            char *primary;
            char *name;

            name = g_drive_get_name (G_DRIVE (source_object));
            primary = g_strdup_printf (_("Unable to start %s"), name);
            g_free (name);
            eel_show_error_dialog (primary,
                                   error->message,
                                   NULL);
            g_free (primary);
        }
        g_error_free (error);
    }
}

static void
start_shortcut_cb (GtkWidget *item,
                   CajaPlacesSidebar *sidebar)
{
    guint pos = gtk_single_selection_get_selected (sidebar->selection_model);
    if (pos != GTK_INVALID_LIST_POSITION)
    {
        GListModel *model = gtk_single_selection_get_model (sidebar->selection_model);
        PlaceItem *item = g_list_model_get_item (model, pos);
        if (item && item->drive)
        {
            GMountOperation *mount_op;

            mount_op = gtk_mount_operation_new (GTK_WINDOW (gtk_widget_get_ancestor (GTK_WIDGET (sidebar), GTK_TYPE_WINDOW)));

            g_drive_start (item->drive, G_DRIVE_START_NONE, mount_op, NULL, drive_start_cb, NULL);

            g_object_unref (mount_op);
        }
        if (item) g_object_unref (item);
    }
}

static void
drive_stop_cb (GObject *source_object,
               GAsyncResult *res,
               gpointer user_data)
{
    CajaWindow *window;
    GError *error;

    window = user_data;
    caja_window_info_set_initiated_unmount (window, FALSE);
    g_object_unref (window);

    error = NULL;
    if (!g_drive_stop_finish(G_DRIVE (source_object), res, &error))
    {
        if (error->code != G_IO_ERROR_FAILED_HANDLED)
        {
            char *primary;
            char *name;

            name = g_drive_get_name (G_DRIVE (source_object));
            primary = g_strdup_printf (_("Unable to stop %s"), name);
            g_free (name);
            eel_show_error_dialog (primary,
                                   error->message,
                                   NULL);
            g_free (primary);
        }
        g_error_free (error);
    }
}

static void
stop_shortcut_cb (GtkWidget *item,
                  CajaPlacesSidebar *sidebar)
{
    guint pos = gtk_single_selection_get_selected (sidebar->selection_model);
    if (pos != GTK_INVALID_LIST_POSITION)
    {
        GListModel *model = gtk_single_selection_get_model (sidebar->selection_model);
        PlaceItem *item = g_list_model_get_item (model, pos);
        if (item && item->drive)
        {
            GMountOperation *mount_op;

            mount_op = gtk_mount_operation_new (GTK_WINDOW (gtk_widget_get_ancestor (GTK_WIDGET (sidebar), GTK_TYPE_WINDOW)));
            caja_window_info_set_initiated_unmount (sidebar->window, TRUE);
            g_drive_stop (item->drive, G_MOUNT_UNMOUNT_NONE, mount_op, NULL, drive_stop_cb,
                          g_object_ref (sidebar->window));
            g_object_unref (mount_op);
        }
        if (item) g_object_unref (item);
    }
}

static void
empty_trash_cb (GtkWidget *item,
                CajaPlacesSidebar *sidebar)
{
    caja_file_operations_empty_trash (GTK_WIDGET (sidebar->window));
}

static gboolean
bookmarks_key_press_event_cb (GtkEventControllerKey *controller,
                              guint keyval,
                              guint keycode,
                              GdkModifierType state,
                              CajaPlacesSidebar *sidebar)
{
    guint modifiers;

    modifiers = gtk_accelerator_get_default_mod_mask ();

    if (keyval == GDK_KEY_Return ||
        keyval == GDK_KEY_KP_Enter ||
        keyval == GDK_KEY_ISO_Enter ||
        keyval == GDK_KEY_space)
    {
        CajaWindowOpenFlags flags = 0;

        if ((state & modifiers) == GDK_SHIFT_MASK)
            flags = CAJA_WINDOW_OPEN_FLAG_NEW_TAB;
        else if ((state & modifiers) == GDK_CONTROL_MASK)
            flags = CAJA_WINDOW_OPEN_FLAG_NEW_WINDOW;

        open_shortcut_from_menu (sidebar, flags);

        return TRUE;
    }

    if (keyval == GDK_KEY_Down &&
            (state & modifiers) == GDK_MOD1_MASK)
    {
        return eject_or_unmount_selection (sidebar);
    }

    if ((keyval == GDK_KEY_Delete
            || keyval == GDK_KEY_KP_Delete)
            && (state & modifiers) == 0)
    {
        remove_selected_bookmarks (sidebar);
        return TRUE;
    }

    if ((keyval == GDK_KEY_F2)
            && (state & modifiers) == 0)
    {
        rename_selected_bookmark (sidebar);
        return TRUE;
    }

    return FALSE;
}

static void
bookmarks_build_popup_menu (CajaPlacesSidebar *sidebar)
{
    GtkWidget *item;
    GtkWidget *menu_box;

    if (sidebar->popup_menu)
    {
        return;
    }

    sidebar->popup_menu = gtk_popover_new ();
    menu_box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);
    gtk_popover_set_child (GTK_POPOVER (sidebar->popup_menu), menu_box);

    g_object_set_data (G_OBJECT (sidebar->popup_menu), "menu-box", menu_box);

#define CAJA_POPUP_MENU_BOX \
    ((GtkBox *) g_object_get_data (G_OBJECT (sidebar->popup_menu), "menu-box"))

    item = eel_image_menu_item_new_from_icon ("document-open", _("_Open"));

    g_signal_connect (item, "clicked",
                      G_CALLBACK (open_shortcut_cb), sidebar);
    gtk_widget_set_visible (item, TRUE);
    gtk_box_append (CAJA_POPUP_MENU_BOX, item);

    item = eel_image_menu_item_new_from_icon (NULL, _("Open in New _Tab"));
    sidebar->popup_menu_open_in_new_tab_item = item;
    g_signal_connect (item, "clicked",
                      G_CALLBACK (open_shortcut_in_new_tab_cb), sidebar);
    gtk_widget_set_visible (item, TRUE);
    gtk_box_append (CAJA_POPUP_MENU_BOX, item);

    item = eel_image_menu_item_new_from_icon (NULL, _("Open in New _Window"));
    g_signal_connect (item, "clicked",
                      G_CALLBACK (open_shortcut_in_new_window_cb), sidebar);
    gtk_widget_set_visible (item, TRUE);
    gtk_box_append (CAJA_POPUP_MENU_BOX, item);

    eel_gtk_box_append_separator (CAJA_POPUP_MENU_BOX);

    item = eel_image_menu_item_new_from_icon ("list-remove", _("Remove"));

    sidebar->popup_menu_remove_item = item;

    g_signal_connect (item, "clicked",
                      G_CALLBACK (remove_shortcut_cb), sidebar);
    gtk_widget_set_visible (item, TRUE);
    gtk_box_append (CAJA_POPUP_MENU_BOX, item);

    item = eel_image_menu_item_new_from_icon (NULL, _("Rename..."));
    sidebar->popup_menu_rename_item = item;
    g_signal_connect (item, "clicked",
                      G_CALLBACK (rename_shortcut_cb), sidebar);
    gtk_widget_set_visible (item, TRUE);
    gtk_box_append (CAJA_POPUP_MENU_BOX, item);

    sidebar->popup_menu_separator_item =
        eel_gtk_box_append_separator (CAJA_POPUP_MENU_BOX);

    item = eel_image_menu_item_new_from_icon (NULL, _("_Mount"));
    sidebar->popup_menu_mount_item = item;
    g_signal_connect (item, "clicked",
                      G_CALLBACK (mount_shortcut_cb), sidebar);
    gtk_widget_set_visible (item, TRUE);
    gtk_box_append (CAJA_POPUP_MENU_BOX, item);

    item = eel_image_menu_item_new_from_icon ("media-eject", _("_Unmount"));
    sidebar->popup_menu_unmount_item = item;
    g_signal_connect (item, "clicked",
                      G_CALLBACK (unmount_shortcut_cb), sidebar);
    gtk_widget_set_visible (item, TRUE);
    gtk_box_append (CAJA_POPUP_MENU_BOX, item);

    item = eel_image_menu_item_new_from_icon ("media-eject", _("_Eject"));
    sidebar->popup_menu_eject_item = item;
    g_signal_connect (item, "clicked",
                      G_CALLBACK (eject_shortcut_cb), sidebar);
    gtk_widget_set_visible (item, TRUE);
    gtk_box_append (CAJA_POPUP_MENU_BOX, item);

    item = eel_image_menu_item_new_from_icon (NULL, _("_Detect Media"));
    sidebar->popup_menu_rescan_item = item;
    g_signal_connect (item, "clicked",
                      G_CALLBACK (rescan_shortcut_cb), sidebar);
    gtk_widget_set_visible (item, TRUE);
    gtk_box_append (CAJA_POPUP_MENU_BOX, item);

    item = eel_image_menu_item_new_from_icon (NULL, _("_Format"));
    sidebar->popup_menu_format_item = item;
    g_signal_connect (item, "clicked",
                      G_CALLBACK (format_shortcut_cb), sidebar);
    gtk_widget_set_visible (item, TRUE);
    gtk_box_append (CAJA_POPUP_MENU_BOX, item);

    item = eel_image_menu_item_new_from_icon (NULL, _("_Start"));
    sidebar->popup_menu_start_item = item;
    g_signal_connect (item, "clicked",
                      G_CALLBACK (start_shortcut_cb), sidebar);
    gtk_widget_set_visible (item, TRUE);
    gtk_box_append (CAJA_POPUP_MENU_BOX, item);

    item = eel_image_menu_item_new_from_icon (NULL, _("_Stop"));
    sidebar->popup_menu_stop_item = item;
    g_signal_connect (item, "clicked",
                      G_CALLBACK (stop_shortcut_cb), sidebar);
    gtk_widget_set_visible (item, TRUE);
    gtk_box_append (CAJA_POPUP_MENU_BOX, item);

    item = eel_image_menu_item_new_from_icon (CAJA_ICON_TRASH, _("Empty _Trash"));
    sidebar->popup_menu_empty_trash_item = item;
    g_signal_connect (item, "clicked",
                      G_CALLBACK (empty_trash_cb), sidebar);
    gtk_widget_set_visible (item, TRUE);
    gtk_box_append (CAJA_POPUP_MENU_BOX, item);

    bookmarks_check_popup_sensitivity (sidebar);
#undef CAJA_POPUP_MENU_BOX
}

static void
bookmarks_update_popup_menu (CajaPlacesSidebar *sidebar)
{
    bookmarks_build_popup_menu (sidebar);
}

static void
bookmarks_popup_menu (CajaPlacesSidebar *sidebar,
                      GdkEvent *event)
{
    double x = 0, y = 0;

    bookmarks_update_popup_menu (sidebar);

    if (event != NULL)
        gdk_event_get_position (event, &x, &y);

    eel_pop_up_context_menu (GTK_POPOVER (sidebar->popup_menu),
                             GTK_WIDGET (sidebar->column_view),
                             x, y);
}

static gboolean
bookmarks_popup_menu_cb (GtkWidget *widget,
                         CajaPlacesSidebar *sidebar)
{
    bookmarks_popup_menu (sidebar, NULL);
    return TRUE;
}

static gboolean
bookmarks_button_release_event_cb (GtkGestureClick *gesture,
                                   int n_press,
                                   double x,
                                   double y,
                                   CajaPlacesSidebar *sidebar)
{
    guint button = gtk_gesture_single_get_current_button (GTK_GESTURE_SINGLE (gesture));
    GtkTreePath *path = NULL;

    if (button == 3)
    {
        bookmarks_popup_menu (sidebar, NULL);
        return TRUE;
    }
    else if (button == 2)
    {
        /* Middle click - open in new tab */
        open_shortcut_from_menu (sidebar, CAJA_WINDOW_OPEN_FLAG_NEW_TAB);
        return TRUE;
    }
    else if (button == 1 && n_press == 2)
    {
        /* Double click */
        open_shortcut_from_menu (sidebar, 0);
        return TRUE;
    }

    return FALSE;
}

static void
bookmarks_edited (GtkEditable *editable,
                  const char *new_text,
                  CajaPlacesSidebar *sidebar)
{
    guint pos = gtk_single_selection_get_selected (sidebar->selection_model);
    if (pos != GTK_INVALID_LIST_POSITION)
    {
        GListModel *model = gtk_single_selection_get_model (sidebar->selection_model);
        PlaceItem *item = g_list_model_get_item (model, pos);
        if (item && item->row_type == PLACES_BOOKMARK)
        {
            CajaBookmark *bookmark = caja_bookmark_list_item_at (sidebar->bookmarks, item->index);
            if (bookmark)
            {
                caja_bookmark_set_name (bookmark, new_text);
                g_object_unref (bookmark);
            }
        }
        if (item) g_object_unref (item);
    }
}

static void
bookmarks_editing_canceled (GtkEditable *editable,
                            CajaPlacesSidebar *sidebar)
{
}

static void
trash_state_changed_cb (CajaTrashMonitor *trash_monitor,
                        gboolean state,
                        gpointer data)
{
    CajaPlacesSidebar *sidebar;

    sidebar = CAJA_PLACES_SIDEBAR (data);

    update_places (sidebar);

    bookmarks_check_popup_sensitivity (sidebar);
}

static void
loading_uri_callback (CajaWindowInfo *window,
                      char *location,
                      CajaPlacesSidebar *sidebar)
{
    if (g_strcmp0 (sidebar->uri, location) != 0)
    {
        guint pos;
        gboolean valid;
        char *uri;

        g_free (sidebar->uri);
        sidebar->uri = g_strdup (location);

        valid = gtk_single_selection_get_selected (sidebar->selection_model) != GTK_INVALID_LIST_POSITION;

        /* Update selection */
        gtk_single_selection_unselect_all (sidebar->selection_model);

        /* Find matching item */
        guint n_items = g_list_model_get_n_items (sidebar->model);
        for (guint i = 0; i < n_items; i++)
        {
            PlaceItem *item = g_list_model_get_item (sidebar->model, i);
            if (item && item->uri && g_strcmp0 (item->uri, location) == 0)
            {
                gtk_single_selection_set_selected (sidebar->selection_model, i);
                break;
            }
            if (item) g_object_unref (item);
        }
    }
}

static gboolean
row_draggable (CajaPlacesSidebar *sidebar,
               GtkListItem *list_item)
{
    PlaceItem *item = gtk_list_item_get_item (list_item);
    if (item && item->row_type == PLACES_BOOKMARK)
        return TRUE;
    return FALSE;
}

static GdkContentProvider *
on_drag_prepare (GtkDragSource *source,
                 double x,
                 double y,
                 CajaPlacesSidebar *sidebar)
{
    guint pos = gtk_single_selection_get_selected (sidebar->selection_model);
    if (pos != GTK_INVALID_LIST_POSITION)
    {
        GListModel *model = gtk_single_selection_get_model (sidebar->selection_model);
        PlaceItem *item = g_list_model_get_item (model, pos);
        if (item && item->row_type == PLACES_BOOKMARK)
        {
            /* Create row drag data */
            GValue value = G_VALUE_INIT;
            g_value_init (&value, GTK_TYPE_TREE_ROW_DATA);
            gtk_tree_set_row_drag_data (&value, GTK_TREE_MODEL (sidebar->model), NULL);
            GdkContentProvider *provider = gdk_content_provider_new_for_value (&value);
            g_value_unset (&value);
            if (item) g_object_unref (item);
            return provider;
        }
        if (item) g_object_unref (item);
    }
    return NULL;
}

static void
on_drag_begin (GtkDragSource *source,
               GdkDrag *drag,
               CajaPlacesSidebar *sidebar)
{
}

static void
column_view_setup_cb (GtkSignalListItemFactory *factory,
                      GtkListItem *list_item,
                      gpointer user_data)
{
    GtkWidget *box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
    GtkWidget *image = gtk_image_new ();
    GtkWidget *label = gtk_label_new (NULL);

    gtk_label_set_ellipsize (GTK_LABEL (label), PANGO_ELLIPSIZE_END);
    gtk_label_set_xalign (GTK_LABEL (label), 0.0);
    gtk_widget_set_hexpand (label, TRUE);

    gtk_box_append (GTK_BOX (box), image);
    gtk_box_append (GTK_BOX (box), label);
    gtk_list_item_set_child (list_item, box);
}

static void
column_view_bind_cb (GtkSignalListItemFactory *factory,
                     GtkListItem *list_item,
                     gpointer user_data)
{
    CajaPlacesSidebar *sidebar = CAJA_PLACES_SIDEBAR (user_data);
    GtkWidget *box = gtk_list_item_get_child (list_item);
    GtkWidget *image = gtk_widget_get_first_child (box);
    GtkWidget *label = gtk_widget_get_next_sibling (image);

    PlaceItem *item = gtk_list_item_get_item (list_item);
    if (!item)
        return;

    if (item->row_type == PLACES_HEADING)
    {
        gtk_image_clear (GTK_IMAGE (image));
        gtk_label_set_text (GTK_LABEL (label), item->heading_text);
        PangoAttrList *attrs = pango_attr_list_new ();
        PangoAttribute *attr = pango_attr_weight_new (PANGO_WEIGHT_BOLD);
        pango_attr_list_insert (attrs, attr);
        gtk_label_set_attributes (GTK_LABEL (label), attrs);
        pango_attr_list_unref (attrs);
    }
    else
    {
        if (item->surface)
        {
            GdkTexture *texture = gdk_texture_new_for_pixbuf (
                gdk_pixbuf_get_from_surface (item->surface, 0, 0,
                                             cairo_image_surface_get_width (item->surface),
                                             cairo_image_surface_get_height (item->surface)));
            gtk_image_set_from_paintable (GTK_IMAGE (image), GDK_PAINTABLE (texture));
            g_object_unref (texture);
        }
        else
        {
            gtk_image_clear (GTK_IMAGE (image));
        }

        gtk_label_set_text (GTK_LABEL (label), item->name);
        gtk_label_set_attributes (GTK_LABEL (label), NULL);

        if (item->show_eject_button && item->eject_icon)
        {
            /* Add eject button - simplified for now */
        }
    }
}

static void
create_column_view (CajaPlacesSidebar *sidebar)
{
    sidebar->selection_model = gtk_single_selection_new (sidebar->model);
    g_signal_connect (sidebar->selection_model, "selection-changed",
                      G_CALLBACK (bookmarks_selection_changed_cb), sidebar);

    sidebar->column_view = gtk_column_view_new (GTK_SELECTION_MODEL (sidebar->selection_model));
    gtk_column_view_set_show_row_separators (GTK_COLUMN_VIEW (sidebar->column_view), FALSE);
    gtk_column_view_set_show_column_separators (GTK_COLUMN_VIEW (sidebar->column_view), FALSE);

    GtkColumnViewColumn *column = gtk_column_view_column_new (NULL,
                                                               gtk_signal_list_item_factory_new ());
    g_signal_connect (gtk_column_view_column_get_factory (column),
                      "setup", G_CALLBACK (column_view_setup_cb), sidebar);
    g_signal_connect (gtk_column_view_column_get_factory (column),
                      "bind", G_CALLBACK (column_view_bind_cb), sidebar);
    gtk_column_view_append_column (GTK_COLUMN_VIEW (sidebar->column_view), column);

    gtk_widget_set_visible (GTK_WIDGET (sidebar->column_view), TRUE);

    GtkDragSource *drag_source = gtk_drag_source_new ();
    g_signal_connect (drag_source, "prepare", G_CALLBACK (on_drag_prepare), sidebar);
    g_signal_connect (drag_source, "drag-begin", G_CALLBACK (on_drag_begin), sidebar);
    gtk_widget_add_controller (GTK_WIDGET (sidebar->column_view), GTK_EVENT_CONTROLLER (drag_source));

    sidebar->drop_target = gtk_drop_target_async_new (get_drop_formats (),
                                                       GDK_ACTION_MOVE |
                                                       GDK_ACTION_COPY |
                                                       GDK_ACTION_LINK);
    g_signal_connect (sidebar->drop_target, "drag-enter",
                      G_CALLBACK (sidebar_drag_enter), sidebar);
    g_signal_connect (sidebar->drop_target, "drag-motion",
                      G_CALLBACK (sidebar_drag_motion), sidebar);
    g_signal_connect (sidebar->drop_target, "drag-leave",
                      G_CALLBACK (sidebar_drag_leave), sidebar);
    g_signal_connect (sidebar->drop_target, "drop",
                      G_CALLBACK (sidebar_drop), sidebar);
    gtk_widget_add_controller (GTK_WIDGET (sidebar->column_view),
                               GTK_EVENT_CONTROLLER (sidebar->drop_target));

    GtkEventControllerKey *key_controller = gtk_event_controller_key_new ();
    g_signal_connect (key_controller, "key-pressed",
                      G_CALLBACK (bookmarks_key_press_event_cb), sidebar);
    gtk_widget_add_controller (GTK_WIDGET (sidebar->column_view),
                               GTK_EVENT_CONTROLLER (key_controller));

    GtkGesture *gesture = gtk_gesture_click_new ();
    gtk_gesture_single_set_button (GTK_GESTURE_SINGLE (gesture), 0);
    g_signal_connect (gesture, "released",
                      G_CALLBACK (bookmarks_button_release_event_cb), sidebar);
    gtk_widget_add_controller (GTK_WIDGET (sidebar->column_view),
                               GTK_EVENT_CONTROLLER (gesture));

    GtkGesture *gesture_popup = gtk_gesture_click_new ();
    gtk_gesture_single_set_button (GTK_GESTURE_SINGLE (gesture_popup), 3);
    g_signal_connect (gesture_popup, "pressed",
                      G_CALLBACK (bookmarks_popup_menu_cb), sidebar);
    gtk_widget_add_controller (GTK_WIDGET (sidebar->column_view),
                               GTK_EVENT_CONTROLLER (gesture_popup));
}

static void
caja_places_sidebar_init (CajaPlacesSidebar *sidebar)
{
    sidebar->volume_monitor = g_volume_monitor_get ();

    sidebar->scrolled_window = gtk_scrolled_window_new ();
    gtk_scrolled_window_set_policy (GTK_SCROLLED_WINDOW (sidebar->scrolled_window),
                                    GTK_POLICY_NEVER,
                                    GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_overlay_scrolling (GTK_SCROLLED_WINDOW (sidebar->scrolled_window), FALSE);

    gtk_widget_set_parent (sidebar->scrolled_window, GTK_WIDGET (sidebar));

    create_column_view (sidebar);

    gtk_scrolled_window_set_child (GTK_SCROLLED_WINDOW (sidebar->scrolled_window),
                                   GTK_WIDGET (sidebar->column_view));
    gtk_widget_set_hexpand (sidebar->scrolled_window, TRUE);
    gtk_widget_set_vexpand (sidebar->scrolled_window, TRUE);

    gtk_widget_set_visible (GTK_WIDGET (sidebar), TRUE);
    gtk_widget_set_visible (GTK_WIDGET (sidebar->scrolled_window), TRUE);
    gtk_widget_set_visible (GTK_WIDGET (sidebar->column_view), TRUE);

    g_signal_connect_swapped (caja_preferences, "changed::" CAJA_PREFERENCES_DESKTOP_IS_HOME_DIR,
                              G_CALLBACK (desktop_location_changed_callback),
                              sidebar);

    g_signal_connect_object (caja_trash_monitor_get (),
                             "trash_state_changed",
                             G_CALLBACK (trash_state_changed_cb),
                             sidebar, 0);
}

static void
desktop_location_changed_callback (gpointer user_data)
{
    CajaPlacesSidebar *sidebar;

    sidebar = CAJA_PLACES_SIDEBAR (user_data);

    update_places (sidebar);
}

static void
caja_places_sidebar_dispose (GObject *object)
{
    CajaPlacesSidebar *sidebar;

    sidebar = CAJA_PLACES_SIDEBAR (object);

    sidebar->window = NULL;

    free_drag_data (sidebar);

    g_free (sidebar->uri);
    sidebar->uri = NULL;

    g_clear_object (&sidebar->model);
    g_clear_object (&sidebar->volume_monitor);
    g_clear_object (&sidebar->bookmarks);
    g_clear_object (&sidebar->selection_model);
    g_clear_object (&sidebar->column_view);
    g_clear_object (&sidebar->drop_target);
    g_clear_object (&sidebar->popup_menu);

    eel_remove_weak_pointer (&(sidebar->go_to_after_mount_slot));

    g_signal_handlers_disconnect_by_func (caja_preferences,
                                          desktop_location_changed_callback,
                                          sidebar);

    G_OBJECT_CLASS (caja_places_sidebar_parent_class)->dispose (object);
}

static void
caja_places_sidebar_class_init (CajaPlacesSidebarClass *class)
{
    G_OBJECT_CLASS (class)->dispose = caja_places_sidebar_dispose;
}

static const char *
caja_places_sidebar_get_sidebar_id (CajaSidebar *sidebar)
{
    return CAJA_PLACES_SIDEBAR_ID;
}

static char *
caja_places_sidebar_get_tab_label (CajaSidebar *sidebar)
{
    return g_strdup (_("Places"));
}

static char *
caja_places_sidebar_get_tab_tooltip (CajaSidebar *sidebar)
{
    return g_strdup (_("Show Places"));
}

static GdkPixbuf *
caja_places_sidebar_get_tab_icon (CajaSidebar *sidebar)
{
    return NULL;
}

static void
caja_places_sidebar_is_visible_changed (CajaSidebar *sidebar,
                                        gboolean is_visible)
{
}

static void
caja_places_sidebar_iface_init (CajaSidebarIface *iface)
{
    iface->get_sidebar_id = caja_places_sidebar_get_sidebar_id;
    iface->get_tab_label = caja_places_sidebar_get_tab_label;
    iface->get_tab_tooltip = caja_places_sidebar_get_tab_tooltip;
    iface->get_tab_icon = caja_places_sidebar_get_tab_icon;
    iface->is_visible_changed = caja_places_sidebar_is_visible_changed;
}

static void
caja_places_sidebar_set_parent_window (CajaPlacesSidebar *sidebar,
                                       CajaWindowInfo *window)
{
    CajaWindowSlotInfo *slot;

    sidebar->window = window;

    slot = caja_window_info_get_active_slot (window);

    sidebar->bookmarks = caja_bookmark_list_new ();
    sidebar->uri = caja_window_slot_info_get_current_location (slot);

    g_signal_connect_object (sidebar->bookmarks, "contents_changed",
                             G_CALLBACK (update_places),
                             sidebar, G_CONNECT_SWAPPED);

    g_signal_connect_object (window, "loading_uri",
                             G_CALLBACK (loading_uri_callback),
                             sidebar, 0);

    g_signal_connect_object (sidebar->volume_monitor, "volume_added",
                             G_CALLBACK (volume_added_callback), sidebar, 0);
    g_signal_connect_object (sidebar->volume_monitor, "volume_removed",
                             G_CALLBACK (volume_removed_callback), sidebar, 0);
    g_signal_connect_object (sidebar->volume_monitor, "volume_changed",
                             G_CALLBACK (volume_changed_callback), sidebar, 0);
    g_signal_connect_object (sidebar->volume_monitor, "mount_added",
                             G_CALLBACK (mount_added_callback), sidebar, 0);
    g_signal_connect_object (sidebar->volume_monitor, "mount_removed",
                             G_CALLBACK (mount_removed_callback), sidebar, 0);
    g_signal_connect_object (sidebar->volume_monitor, "mount_changed",
                             G_CALLBACK (mount_changed_callback), sidebar, 0);
    g_signal_connect_object (sidebar->volume_monitor, "drive_disconnected",
                             G_CALLBACK (drive_disconnected_callback), sidebar, 0);
    g_signal_connect_object (sidebar->volume_monitor, "drive_connected",
                             G_CALLBACK (drive_connected_callback), sidebar, 0);
    g_signal_connect_object (sidebar->volume_monitor, "drive_changed",
                             G_CALLBACK (drive_changed_callback), sidebar, 0);

    update_places (sidebar);
}

static CajaSidebar *
caja_places_sidebar_create (CajaSidebarProvider *provider,
                            CajaWindowInfo *window)
{
    CajaPlacesSidebar *sidebar;

    sidebar = g_object_new (caja_places_sidebar_get_type (), NULL);
    caja_places_sidebar_set_parent_window (sidebar, window);
    g_object_ref_sink (sidebar);

    return CAJA_SIDEBAR (sidebar);
}

static void
sidebar_provider_iface_init (CajaSidebarProviderIface *iface)
{
    iface->create = caja_places_sidebar_create;
}

static void
caja_places_sidebar_provider_init (CajaPlacesSidebarProvider *sidebar)
{
}

static void
caja_places_sidebar_provider_class_init (CajaPlacesSidebarProviderClass *class)
{
}

void
caja_places_sidebar_register (void)
{
    caja_module_add_type (caja_places_sidebar_provider_get_type ());
}