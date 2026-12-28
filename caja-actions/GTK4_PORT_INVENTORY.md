# caja-actions GTK4 port — GUI surface inventory

GTK4 port status per file, generated from `src/`.

## Ported files

- cact-add-capability-dialog.c — Fully ported (GtkListView + GListStore + GtkSignalListItemFactory + GtkSingleSelection)
- cact-clipboard.c — GtkTreeRowReference replaced with NAObject* + g_object_ref/g_object_unref
- cact-match-list.c — Ported to GTK4 list view
- cact-icon-chooser.c — Ported to GTK4 (GtkListView + GListStore + GtkSignalListItemFactory + GtkSingleSelection)
- cact-preferences-editor.c — GtkComboBox/GtkListStore/GtkCellRenderer → GtkDropDown/GtkStringList; gtk_adjustment_configure → individual GTK4 setters
- na-ioptions-list.c — tree_view path ported to GListStore/GtkListView/GtkSingleSelection; gtk_combo_box_set_button_sensitivity → gtk_widget_set_sensitive (na-gtk-utils.c)
- cact-assistant-import.c — GtkTreeView → GtkListView (p2-AskTreeView); all GtkTreeView references updated
- cact-assistant-export.c — GTK_IS_TREE_VIEW → GTK_IS_LIST_VIEW (p3-ExportFormatTreeView already GtkListView in .ui)
- cact-tree-view.c — Ported to GtkListView/GListStore/GtkSingleSelection
- cact-tree-model.c — Ported to GListStore/GtkSingleSelection
- cact-providers-list.c — Ported to GtkListView/GListStore/GtkSingleSelection
- cact-schemes-list.c — Ported to GtkListView/GListStore/GtkSingleSelection

## GTK3-only widgets/APIs remaining in caja-actions

- GtkAction / GtkActionGroup / GtkUIManager (menus, toolbars) — handled via libcaja-private GTK4 compat bridge (caja-ui-manager-gtk4.c); runtime edge cases need verification
- GtkDialog action-area — replaced with GtkWindow + caja_gtk4_dialog_run() compat shim
- gtk_widget_destroy / gtk_widget_show_all — shimmed via nexariscc-gtk4-compat-style macros in caja-gtk4-compat.h

## Build status

- `make -C src -j4` — clean, zero errors, zero new warnings (only pre-existing `gtk_dialog_response` deprecation notices)
- `gtk_dialog_response` deprecation warnings remain in `cact-preferences-editor.c` and `cact-export-ask.c` — benign, wrapped in compat shims
