# caja-actions-master GTK4 port — GUI surface inventory

GTK3-era APIs in use, grouped by migration category. Generated from `src/`.

## GTK3-only widgets/APIs requiring port

- GtkAction / GtkActionGroup / GtkUIManager (menus, toolbars) — removed in GTK4; replace with GMenu/GAction
- GtkAssistant (wizard dialogs) — removed in GTK4; replace with custom notebook/stack
- GtkDialog (modal run loop) — removed action-area; use GtkWindow + response helpers
- GtkTreeView / GtkListStore / GtkTreeModel / GtkTreeModelFilter / GtkTreeSelection — port to GtkListView/GListStore/GtkFilterListModel/GtkSingleSelection
- GtkCellRenderer* (text/pixbuf/toggle) — port to GtkListItemFactory rows
- GtkComboBox / GtkComboBoxText — port to GtkDropDown
- GtkFileChooserDialog — port to GtkFileDialog async
- GtkIconSize — removed; use named icons
- GtkBin / GtkContainer (get_child, foreach, remove) — gone in GTK4
- gtk_box_pack_start / gtk_box_reorder_child — use gtk_box_append/prepend
- gtk_widget_destroy / gtk_widget_hide / gtk_widget_show_all — use gtk_widget_set_visible
- gtk_drag_begin / gtk_drag_begin_with_coordinates / gtk_drag_highlight — port to GtkDragSource
- GtkClipboard (set_with_data/wait_for_contents) — port to GdkClipboard
- GtkAdjustment (configure) — verify GTK4 API
- gtk_init / gtk_main_quit — GTK4 application lifecycle

## Counts (top APIs)

See `grep` output; dominant surfaces are GtkTreeView/GtkListStore (tree model) and GtkAction/GtkUIManager (menus). GtkAssistant wizard is significant.

## Recommended port order

1. Replace GtkUIManager/GtkAction with GMenu/GAction (menu + toolbar)
2. Port tree views to GtkListView/GListStore
3. Convert assistants to GtkWindow+GtkStack
4. Convert file chooser / combo boxes / dialogs
5. DnD and clipboard
6. Build verification under GTK4
