# -*- coding: utf-8 -*-
#   Mozo Menu Editor - Simple fd.o Compliant Menu Editor
#   Copyright (C) 2006  Travis Watkins
#   Copyright (C) 2012-2021 nexaris- Developers
#
#   This library is free software; you can redistribute it and/or
#   modify it under the terms of the GNU Library General Public
#   License as published by the Free Software Foundation; either
#   version 2 of the License, or (at your option) any later version.
#
#   This library is distributed in the hope that it will be useful,
#   but WITHOUT ANY WARRANTY; without even the implied warranty of
#   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
#   Library General Public License for more details.
#
#   You should have received a copy of the GNU Library General Public
#   License along with this library; if not, write to the Free Software
#   Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA

import gi
gi.require_version('Gtk', '4.0')
gi.require_version('Gdk', '4.0')
gi.require_version('NexarisMenu', '2.0')
from gi.repository import GLib, Gio
from gi.repository import Gtk, Gdk, GdkPixbuf
from gi.repository import NexarisMenu
import html
import os
import gettext
import locale
import subprocess
import filecmp
import shutil
import urllib.parse
try:
    from Mozo import config
    gettext.bindtextdomain(config.GETTEXT_PACKAGE,config.localedir)
    gettext.textdomain(config.GETTEXT_PACKAGE)
    locale.bindtextdomain(config.GETTEXT_PACKAGE,config.localedir)
    locale.textdomain(config.GETTEXT_PACKAGE)
    GETTEXT_PACKAGE = config.GETTEXT_PACKAGE
except Exception:
    GETTEXT_PACKAGE = "mozo"
_ = gettext.gettext
from Mozo.MenuEditor import MenuEditor
from Mozo import util

DND_MENU_MIME = 'application/x-mozo-menu-row'
DND_ITEM_MIME = 'application/x-mozo-item-row'

class MainWindow:
    #hack to make editing menu properties work
    allow_update = True
    #drag-and-drop stuff
    drag_data = None
    drag_kind = None
    edit_pool = []

    def __init__(self, datadir, version, argv):
        self.file_path = datadir
        self.version = version
        Gtk.Window.set_default_icon_name('mozo')
        self.tree = Gtk.Builder(scope_object_or_map=self)
        self.tree.set_translation_domain(GETTEXT_PACKAGE)
        self.tree.add_from_file(os.path.join(self.file_path, 'mozo.ui'))
        self.editor = MenuEditor(undo_button=self.tree.get_object('undo_button'),
                                 redo_button=self.tree.get_object('redo_button'))
        self.main_window = self.tree.get_object('mainwindow')
        self._build_edit_popup()
        self._build_menu_popup()
        self._connect_revert_dialog()
        self.setupMenuTree()
        self.setupItemTree()
        self._popup_delete.set_sensitive(False)
        self._popup_revert.set_sensitive(False)
        self._popup_properties.set_sensitive(False)
        self.tree.get_object('move_up_button').set_sensitive(False)
        self.tree.get_object('move_down_button').set_sensitive(False)
        self.tree.get_object('new_separator_button').set_sensitive(False)
        self.tree.get_object('properties_button').set_sensitive(False)
        self.tree.get_object('delete_button').set_sensitive(False)
        key_controller = Gtk.EventControllerKey()
        key_controller.connect('key-pressed', self._on_window_key_pressed)
        self.main_window.add_controller(key_controller)

    def _build_edit_popup(self):
        box = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=0)
        self._popup_delete = Gtk.Button(label=_('_Delete'))
        self._popup_delete.set_use_underline(True)
        self._popup_delete.set_halign(Gtk.Align.START)
        self._popup_delete.connect('clicked', lambda b: self.on_edit_delete_activate(None))
        self._popup_revert = Gtk.Button(label=_('_Revert to Original'))
        self._popup_revert.set_use_underline(True)
        self._popup_revert.set_halign(Gtk.Align.START)
        self._popup_revert.connect('clicked', lambda b: self.on_edit_revert_to_original_activate(None))
        self._popup_properties = Gtk.Button(label=_('_Properties'))
        self._popup_properties.set_use_underline(True)
        self._popup_properties.set_halign(Gtk.Align.START)
        self._popup_properties.connect('clicked', lambda b: self.on_edit_properties_activate(None))
        for button in (self._popup_delete, self._popup_revert, self._popup_properties):
            button.add_css_class('flat')
            box.append(button)
        self._popup = Gtk.Popover(child=box)
        # the builder has no widgets with these ids anymore; alias them so
        # the rest of the code can keep using get_object()-style lookups
        self._popup_delete.set_sensitive(False)
        self._popup_revert.set_sensitive(False)
        self._popup_properties.set_sensitive(False)

    def _build_menu_popup(self):
        box = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=2)
        self._menu_popup_new = Gtk.Button(label=_('_New Menu'))
        self._menu_popup_new.set_use_underline(True)
        self._menu_popup_new.set_halign(Gtk.Align.START)
        self._menu_popup_new.connect('clicked', lambda b: self.on_new_menu_button_clicked(None))
        self._menu_popup_properties = Gtk.Button(label=_('_Properties'))
        self._menu_popup_properties.set_use_underline(True)
        self._menu_popup_properties.set_halign(Gtk.Align.START)
        self._menu_popup_properties.connect('clicked', lambda b: self.on_menu_properties_activate(None))
        self._menu_popup_delete = Gtk.Button(label=_('_Delete'))
        self._menu_popup_delete.set_use_underline(True)
        self._menu_popup_delete.set_halign(Gtk.Align.START)
        self._menu_popup_delete.connect('clicked', lambda b: self.on_menu_delete_activate(None))
        self._menu_popup_up = Gtk.Button(label=_('Move _Up'))
        self._menu_popup_up.set_use_underline(True)
        self._menu_popup_up.set_halign(Gtk.Align.START)
        self._menu_popup_up.connect('clicked', lambda b: self.on_menu_move_up_button_clicked(None))
        self._menu_popup_down = Gtk.Button(label=_('Move _Down'))
        self._menu_popup_down.set_use_underline(True)
        self._menu_popup_down.set_halign(Gtk.Align.START)
        self._menu_popup_down.connect('clicked', lambda b: self.on_menu_move_down_button_clicked(None))
        for button in (self._menu_popup_new, self._menu_popup_properties,
                       self._menu_popup_delete, self._menu_popup_up,
                       self._menu_popup_down):
            button.add_css_class('flat')
            box.append(button)
        self._menu_popup = Gtk.Popover(child=box)

    def _connect_revert_dialog(self):
        dialog = self.tree.get_object('revertdialog')
        dialog.set_transient_for(self.main_window)
        self.tree.get_object('revert_button1').connect('clicked', self._on_revert_dialog_confirm)
        self.tree.get_object('cancel_revert_button').connect('clicked', lambda b: dialog.hide())

    def _on_revert_dialog_confirm(self, button):
        self.editor.revert()
        self.tree.get_object('revertdialog').hide()

    def _on_window_key_pressed(self, controller, keyval, keycode, state):
        ctrl = state & Gdk.ModifierType.CONTROL_MASK
        shift = state & Gdk.ModifierType.SHIFT_MASK
        if keyval == Gdk.KEY_z and ctrl and shift:
            self.on_redo_button_clicked(None)
            return True
        if keyval == Gdk.KEY_z and ctrl:
            self.on_undo_button_clicked(None)
            return True
        if keyval == Gdk.KEY_F1:
            self.on_help_button_clicked(None)
            return True
        return False

    def run(self):
        self.loadMenus()
        self.editor.applications.tree.connect("changed", self.menuChanged)
        self.editor.settings.tree.connect("changed", self.menuChanged)
        self.main_window.present()
        self._main_loop = GLib.MainLoop()
        self._main_loop.run()

    def menuChanged(self, *a):
        self.loadUpdates()

    def loadUpdates(self):
        if not self.allow_update:
            return False
        menu_tree = self.tree.get_object('menu_tree')
        item_tree = self.tree.get_object('item_tree')
        items, iter = item_tree.get_selection().get_selected()
        update_items = False
        update_type = None
        item_id = None
        if iter and (isinstance(items[iter][3], NexarisMenu.TreeSeparator) or items[iter][3].get_desktop_file_path()):
            update_items = True
            if isinstance(items[iter][3], NexarisMenu.TreeDirectory):
                item_id = os.path.split(items[iter][3].get_desktop_file_path())[1]
                update_type = NexarisMenu.TreeItemType.DIRECTORY
            elif isinstance(items[iter][3], NexarisMenu.TreeEntry):
                item_id = items[iter][3].get_desktop_file_id()
                update_type = NexarisMenu.TreeItemType.ENTRY
            elif isinstance(items[iter][3], NexarisMenu.TreeSeparator):
                item_id = items.get_path(iter)
                update_type = NexarisMenu.TreeItemType.SEPARATOR
        menus, iter = menu_tree.get_selection().get_selected()
        update_menus = False
        menu_id = None
        if iter:
            if menus[iter][2].get_desktop_file_path():
                menu_id = os.path.split(menus[iter][2].get_desktop_file_path())[1]
            else:
                menu_id = menus[iter][2].get_menu_id()
            update_menus = True
        self.loadMenus()
        #find current menu in new tree
        if update_menus:
            menu_tree.get_model().foreach(self.findMenu, menu_id)
            menus, iter = menu_tree.get_selection().get_selected()
            if iter:
                self.on_menu_tree_cursor_changed(menu_tree)
        #find current item in new list
        if update_items:
            i = 0
            for item in item_tree.get_model():
                found = False
                if update_type != NexarisMenu.TreeItemType.SEPARATOR:
                    if isinstance (item[3], NexarisMenu.TreeEntry) and item[3].get_desktop_file_id() == item_id:
                        found = True
                    if isinstance (item[3], NexarisMenu.TreeDirectory) and item[3].get_desktop_file_path() and update_type == NexarisMenu.TreeItemType.DIRECTORY:
                        if os.path.split(item[3].get_desktop_file_path())[1] == item_id:
                            found = True
                if isinstance(item[3], NexarisMenu.TreeSeparator):
                    if not isinstance(item_id, tuple):
                        #we may not skip the increment via "continue"
                        i += 1
                        continue
                    #separators have no id, have to find them manually
                    #probably won't work with two separators together
                    if (item_id[0] - 1,) == (i,):
                        found = True
                    elif (item_id[0] + 1,) == (i,):
                        found = True
                    elif (item_id[0],) == (i,):
                        found = True
                if found:
                    item_tree.get_selection().select_path((i,))
                    self.on_item_tree_cursor_changed(item_tree)
                    break
                i += 1
        return False

    def findMenu(self, menus, path, iter, menu_id):
        if not menus[path][2].get_desktop_file_path():
            if menu_id == menus[path][2].get_menu_id():
                menu_tree = self.tree.get_object('menu_tree')
                menu_tree.expand_to_path(path)
                menu_tree.get_selection().select_path(path)
                return True
            return False
        if os.path.split(menus[path][2].get_desktop_file_path())[1] == menu_id:
            menu_tree = self.tree.get_object('menu_tree')
            menu_tree.expand_to_path(path)
            menu_tree.get_selection().select_path(path)
            return True

    def setupMenuTree(self):
        self.menu_store = Gtk.TreeStore(GdkPixbuf.Pixbuf, str, object)
        menus = self.tree.get_object('menu_tree')
        column = Gtk.TreeViewColumn(_('Name'))
        column.set_spacing(4)
        cell = Gtk.CellRendererPixbuf()
        column.pack_start(cell, False)
        column.add_attribute(cell, 'pixbuf', 0)
        cell = Gtk.CellRendererText()
        cell.set_fixed_size(-1, 25)
        column.pack_start(cell, True)
        column.add_attribute(cell, 'markup', 1)
        column.set_sizing(Gtk.TreeViewColumnSizing.FIXED)
        menus.append_column(column)
        drag_source = Gtk.DragSource()
        drag_source.set_actions(Gdk.DragAction.MOVE)
        drag_source.connect('prepare', self._menu_drag_prepare)
        drag_source.connect('drag-end', self._drag_end)
        menus.add_controller(drag_source)
        drop_target = Gtk.DropTarget(
            formats=Gdk.ContentFormats.new([DND_MENU_MIME, DND_ITEM_MIME]),
            actions=Gdk.DragAction.MOVE)
        drop_target.connect('drop', self._menu_drop)
        menus.add_controller(drop_target)
        menus.get_selection().set_mode(Gtk.SelectionMode.BROWSE)
        menus.connect('cursor-changed', self.on_menu_tree_cursor_changed)
        keys = Gtk.EventControllerKey()
        keys.connect('key-pressed', self._on_menu_tree_key_pressed)
        menus.add_controller(keys)
        click = Gtk.GestureClick()
        click.set_button(3)
        click.connect('pressed', self._on_menu_tree_right_click)
        menus.add_controller(click)

    def setupItemTree(self):
        items = self.tree.get_object('item_tree')
        column = Gtk.TreeViewColumn(_('Show'))
        cell = Gtk.CellRendererToggle()
        cell.connect('toggled', self.on_item_tree_show_toggled)
        column.pack_start(cell, True)
        column.add_attribute(cell, 'active', 0)
        #hide toggle for separators
        column.set_cell_data_func(cell, self._cell_data_toggle_func)
        items.append_column(column)
        column = Gtk.TreeViewColumn(_('Item'))
        column.set_spacing(4)
        cell = Gtk.CellRendererPixbuf()
        column.pack_start(cell, False)
        column.add_attribute(cell, 'pixbuf', 1)
        cell = Gtk.CellRendererText()
        cell.set_fixed_size(-1, 25)
        column.pack_start(cell, True)
        column.add_attribute(cell, 'markup', 2)
        items.append_column(column)
        self.item_store = Gtk.ListStore(bool, GdkPixbuf.Pixbuf, str, object)
        items.set_model(self.item_store)
        items.connect('row-activated', self.on_item_tree_row_activated)
        drag_source = Gtk.DragSource()
        drag_source.set_actions(Gdk.DragAction.MOVE)
        drag_source.connect('prepare', self._item_drag_prepare)
        drag_source.connect('drag-end', self._drag_end)
        items.add_controller(drag_source)
        drop_target = Gtk.DropTarget(
            formats=Gdk.ContentFormats.new([DND_ITEM_MIME, 'text/uri-list', 'text/plain']),
            actions=Gdk.DragAction.MOVE)
        drop_target.connect('drop', self._item_drop)
        items.add_controller(drop_target)
        click = Gtk.GestureClick()
        click.set_button(3)
        click.connect('pressed', self._on_item_tree_right_click)
        items.add_controller(click)
        keys = Gtk.EventControllerKey()
        keys.connect('key-pressed', self._on_item_tree_key_pressed)
        items.add_controller(keys)
        items.connect('cursor-changed', self.on_item_tree_cursor_changed)

    def _cell_data_toggle_func(self, tree_column, renderer, model, treeiter, data=None):
        if isinstance(model[treeiter][3], NexarisMenu.TreeSeparator):
            renderer.set_property('visible', False)
        else:
            renderer.set_property('visible', True)

    def _drag_end(self, *args):
        self.drag_data = None
        self.drag_kind = None

    def _menu_drag_prepare(self, source, x, y):
        menus, iter = self.tree.get_object('menu_tree').get_selection().get_selected()
        if iter is None:
            return None
        self.drag_data = menus[iter][2]
        self.drag_kind = 'menu'
        return Gdk.ContentProvider.new_for_bytes(DND_MENU_MIME, GLib.Bytes.new(b'mozo'))

    def _item_drag_prepare(self, source, x, y):
        items, iter = self.tree.get_object('item_tree').get_selection().get_selected()
        if iter is None:
            return None
        self.drag_data = items[iter][3]
        self.drag_kind = 'item'
        return Gdk.ContentProvider.new_for_bytes(DND_ITEM_MIME, GLib.Bytes.new(b'mozo'))

    def _menu_drop(self, target, value, x, y):
        menu_tree = self.tree.get_object('menu_tree')
        menus = menu_tree.get_model()
        drop_info = menu_tree.get_dest_row_at_pos(int(x), int(y))
        if drop_info is None:
            return False
        path, position = drop_info
        types = (Gtk.TreeViewDropPosition.INTO_OR_BEFORE, Gtk.TreeViewDropPosition.INTO_OR_AFTER)
        if position not in types:
            return False
        if self.drag_data is None or self.drag_kind not in ('menu', 'item'):
            return False
        item = self.drag_data
        new_parent = menus[path][2]
        if isinstance(item, NexarisMenu.TreeEntry):
            self.editor.moveItem(item, new_parent)
        elif isinstance(item, NexarisMenu.TreeDirectory):
            if not self.editor.moveMenu(item, new_parent):
                self.loadUpdates()
        elif isinstance(item, NexarisMenu.TreeSeparator):
            self.editor.moveSeparator(item, new_parent)
        else:
            return False
        self.drag_data = None
        self.drag_kind = None
        return True

    def _item_drop(self, target, value, x, y):
        item_tree = self.tree.get_object('item_tree')
        items = item_tree.get_model()
        types_before = (Gtk.TreeViewDropPosition.BEFORE, Gtk.TreeViewDropPosition.INTO_OR_BEFORE)
        types_into = (Gtk.TreeViewDropPosition.INTO_OR_BEFORE, Gtk.TreeViewDropPosition.INTO_OR_AFTER)
        types_after = (Gtk.TreeViewDropPosition.AFTER, Gtk.TreeViewDropPosition.INTO_OR_AFTER)
        if self.drag_kind == 'item':
            drop_info = item_tree.get_dest_row_at_pos(int(x), int(y))
            before = None
            after = None
            if self.drag_data is None:
                return False
            item = self.drag_data
            # by default we assume, that the items stays in the same menu
            destination = item.get_parent()
            if drop_info:
                path, position = drop_info
                target_item = items[path][3]
                # move the item to the directory, if the item was dropped into it
                if isinstance(target_item, NexarisMenu.TreeDirectory) and (position in types_into):
                    # append the selected item to the choosen menu
                    destination = target_item
                elif position in types_before:
                    before = target_item
                elif position in types_after:
                    after = target_item
                else:
                    # this does not happen
                    pass
            else:
                path = (len(items) - 1,)
                after = items[path][3]
            if isinstance(item, NexarisMenu.TreeEntry):
                self.editor.moveItem(item, destination, before, after)
            elif isinstance(item, NexarisMenu.TreeDirectory):
                if not self.editor.moveMenu(item, destination, before, after):
                    self.loadUpdates()
            elif isinstance(item, NexarisMenu.TreeSeparator):
                self.editor.moveSeparator(item, destination, before, after)
            self.drag_data = None
            self.drag_kind = None
            return True
        #external drop: a file URI list
        if value is None:
            return False
        if isinstance(value, (bytes, bytearray)):
            text = bytes(value).decode('utf-8', 'replace')
        elif hasattr(value, 'get_data'):
            text = value.get_data().decode('utf-8', 'replace')
        else:
            text = str(value)
        file_uri = None
        for line in text.splitlines():
            line = urllib.parse.unquote(line.strip())
            if line.startswith('file:'):
                file_uri = line
                break
        if file_uri is None:
            return False
        menus, iter = self.tree.get_object('menu_tree').get_selection().get_selected()
        if iter is None:
            return False
        parent = menus[iter][2]
        drop_info = item_tree.get_dest_row_at_pos(int(x), int(y))
        before = None
        after = None
        if drop_info:
            path, position = drop_info
            if position in types_before:
                before = items[path][3]
            else:
                after = items[path][3]
        else:
            path = (len(items) - 1,)
            after = items[path][3]
        file_path = file_uri
        myfile = Gio.File.new_for_uri(uri=file_path)
        try:
            file_info = myfile.query_info(Gio.FILE_ATTRIBUTE_STANDARD_CONTENT_TYPE, Gio.FileQueryInfoFlags.NONE)
            content_type = file_info.get_content_type()
        except Exception:
            return False
        if content_type == 'application/x-desktop':
            input_stream = myfile.read()
            keyfile = GLib.KeyFile()
            keyfile.load_from_bytes(input_stream.read_bytes(1024*1024), GLib.KeyFileFlags.NONE)
            self.editor.createItem(parent, before, after, KeyFile=keyfile)
        elif content_type in ('application/x-shellscript', 'application/x-executable'):
            self.editor.createItem(parent, before, after,
                                   Name=os.path.split(file_path)[1].strip(),
                                   Exec=file_path.replace('file://', '').strip(),
                                   Terminal=False)
        return True

    def loadMenus(self):
        self.menu_store.clear()
        for menu in self.editor.getMenus():
            iters = [None]*20
            self.loadMenu(iters, menu)
        menu_tree = self.tree.get_object('menu_tree')
        menu_tree.set_model(self.menu_store)
        for menu in self.menu_store:
            #this might not work for some reason
            try:
                menu_tree.expand_to_path(menu.path)
            except:
                pass
        menu_tree.get_selection().select_path((0,))
        self.on_menu_tree_cursor_changed(menu_tree)

    def loadMenu(self, iters, parent, depth=0):
        if depth == 0:
            icon = util.getIcon(parent)
            iters[depth] = self.menu_store.append(None, (icon, html.escape(parent.get_name()), parent))
        depth += 1
        for menu, show in self.editor.getMenus(parent):
            if show:
                name = html.escape(menu.get_name())
            else:
                name = '<small><i>' + html.escape(menu.get_name()) + '</i></small>'
            icon = util.getIcon(menu)
            iters[depth] = self.menu_store.append(iters[depth-1], (icon, name, menu))
            self.loadMenu(iters, menu, depth)
        depth -= 1

    def loadItems(self, menu, menu_path):
        self.item_store.clear()
        for item, show in self.editor.getItems(menu):
            icon = util.getIcon(item)
            if isinstance(item, NexarisMenu.TreeSeparator):
                name = '---'
            elif isinstance(item, NexarisMenu.TreeEntry):
                app_info = Gio.DesktopAppInfo.new(item.get_desktop_file_id())
                display_name = app_info.get_display_name() if app_info else item.get_desktop_file_id()
                if show:
                    name = html.escape(display_name)
                else:
                    name = '<small><i>' + html.escape(display_name) + '</i></small>'
            else:
                if show:
                    name = html.escape(item.get_name())
                else:
                    name = '<small><i>' + html.escape(item.get_name()) + '</i></small>'
            self.item_store.append((show, icon, name, item))

    def _renameToNameBased(self, file_path, extension):
        try:
            keyfile = GLib.KeyFile()
            keyfile.load_from_file(file_path, util.KEY_FILE_FLAGS)
            name = keyfile.get_string(GLib.KEY_FILE_DESKTOP_GROUP, 'Name')
            name = util.sanitizeFileName(name)
        except Exception:
            return file_path
        new_file_id = util.getUniqueFileId(name, extension)
        new_path = os.path.join(os.path.split(file_path)[0], new_file_id)
        if new_path != file_path:
            os.rename(file_path, new_path)
        return new_path

    #this is a little timeout callback to insert new items after
    #nexaris -desktop-item-edit has finished running
    def waitForNewItemProcess(self, process, parent_id, file_path):
        if process.poll() is not None:
            if os.path.isfile(file_path):
                file_path = self._renameToNameBased(file_path, '.desktop')
                self.editor.insertExternalItem(os.path.split(file_path)[1], parent_id)
            return False
        return True

    def waitForNewMenuProcess(self, process, parent_id, file_path):
        if process.poll() is not None:
            #hack for broken nexaris -desktop-item-edit
            broken_path = os.path.join(os.path.split(file_path)[0], '.directory')
            if os.path.isfile(broken_path):
                os.rename(broken_path, file_path)
            if os.path.isfile(file_path):
                file_path = self._renameToNameBased(file_path, '.directory')
                self.editor.insertExternalMenu(os.path.split(file_path)[1], parent_id)
            return False
        return True

    #this callback keeps you from editing the same item twice
    def waitForEditProcess(self, process, file_path, original_path):
        if process.poll() is not None:
            self.edit_pool.remove(file_path)
            if original_path is not None and os.path.isfile(file_path):
                if filecmp.cmp(file_path, original_path, shallow=False):
                    os.remove(file_path)
                    self.editor._MenuEditor__undo.pop()
                    self.editor.update_undo_redo_button_state()
            return False
        return True

    def on_delete_event(self, widget):
        self.quit()
        return False

    def on_new_menu_button_clicked(self, button):
        menu_tree = self.tree.get_object('menu_tree')
        menus, iter = menu_tree.get_selection().get_selected()
        if not iter:
            parent = menus[(0,)][2]
            menu_tree.expand_to_path((0,))
            menu_tree.get_selection().select_path((0,))
        else:
            parent = menus[iter][2]
        file_path = os.path.join(util.getUserDirectoryPath(), util.getUniqueFileId('mozo-made', '.directory'))
        process = subprocess.Popen(['nexaris -desktop-item-edit', file_path], env=os.environ)
        GLib.timeout_add(100, self.waitForNewMenuProcess, process, parent.get_menu_id(), file_path)

    def on_new_item_button_clicked(self, button):
        menu_tree = self.tree.get_object('menu_tree')
        menus, iter = menu_tree.get_selection().get_selected()
        if not iter:
            parent = menus[(0,)][2]
            menu_tree.expand_to_path((0,))
            menu_tree.get_selection().select_path((0,))
        else:
            parent = menus[iter][2]
        file_path = os.path.join(util.getUserItemPath(), util.getUniqueFileId('mozo-made', '.desktop'))
        process = subprocess.Popen(['nexaris -desktop-item-edit', file_path], env=os.environ)
        GLib.timeout_add(100, self.waitForNewItemProcess, process, parent.get_menu_id(), file_path)

    def on_new_separator_button_clicked(self, button):
        item_tree = self.tree.get_object('item_tree')
        items, iter = item_tree.get_selection().get_selected()
        if not iter:
            return
        else:
            after = items[iter][3]
            menu_tree = self.tree.get_object('menu_tree')
            menus, iter = menu_tree.get_selection().get_selected()
            parent = menus[iter][2]
            self.editor.createSeparator(parent, after=after)

    def on_edit_delete_activate(self, menu):
        item_tree = self.tree.get_object('item_tree')
        items, iter = item_tree.get_selection().get_selected()
        if not iter:
            return
        item = items[iter][3]
        if isinstance(item, NexarisMenu.TreeEntry):
            self.editor.deleteItem(item)
        elif isinstance(item, NexarisMenu.TreeDirectory):
            self.editor.deleteMenu(item)
        elif isinstance(item, NexarisMenu.TreeSeparator):
            self.editor.deleteSeparator(item)

    def on_edit_revert_to_original_activate(self, menu):
        item_tree = self.tree.get_object('item_tree')
        items, iter = item_tree.get_selection().get_selected()
        if not iter:
            return
        item = items[iter][3]
        if isinstance(item, NexarisMenu.TreeEntry):
            self.editor.revertItem(item)
        elif isinstance(item, NexarisMenu.TreeDirectory):
            self.editor.revertMenu(item)

    def on_edit_properties_activate(self, menu):
        items, iter = self.tree.get_object('item_tree').get_selection().get_selected()
        if not iter:
            return
        self._openProperties(items[iter][3])

    def _openProperties(self, item):
        if isinstance(item, NexarisMenu.TreeEntry):
            file_path = os.path.join(util.getUserItemPath(), item.get_desktop_file_id())
            file_type = 'Item'
        elif isinstance(item, NexarisMenu.TreeDirectory):
            if not item.get_desktop_file_path():
                return
            file_path = os.path.join(util.getUserDirectoryPath(), os.path.split(item.get_desktop_file_path())[1])
            file_type = 'Menu'
        else:
            return

        copied = False
        if not os.path.isfile(file_path):
            shutil.copy(item.get_desktop_file_path(), file_path)
            self.editor._MenuEditor__addUndo([(file_type, os.path.split(file_path)[1]),])
            copied = True
        else:
            self.editor._MenuEditor__addUndo([item,])
        if file_path not in self.edit_pool:
            self.edit_pool.append(file_path)
            original_path = item.get_desktop_file_path() if copied else None
            process = subprocess.Popen(['nexaris -desktop-item-edit', file_path], env=os.environ)
            GLib.timeout_add(100, self.waitForEditProcess, process, file_path, original_path)

    def _get_selected_menu(self):
        menus, iter = self.tree.get_object('menu_tree').get_selection().get_selected()
        if iter is None:
            return None
        return menus[iter][2]

    def on_menu_properties_activate(self, button):
        menu = self._get_selected_menu()
        if menu is None:
            return
        self._openProperties(menu)

    def on_menu_delete_activate(self, button):
        menu = self._get_selected_menu()
        if menu is None:
            return
        self.editor.deleteMenu(menu)
        self.loadUpdates()

    def _get_sibling(self, menus, iter, offset):
        indices = menus.get_path(iter).get_indices()
        parent = menus.iter_parent(iter)
        index = indices[-1] + offset
        if index < 0 or index >= menus.iter_n_children(parent):
            return None
        return menus[menus.get_iter(tuple(indices[:-1]) + (index,))][2]

    def on_menu_move_up_button_clicked(self, button):
        menus, iter = self.tree.get_object('menu_tree').get_selection().get_selected()
        if iter is None:
            return
        before = self._get_sibling(menus, iter, -1)
        if before is None:
            return
        menu = menus[iter][2]
        if not self.editor.moveMenu(menu, menu.get_parent(), before=before):
            self.loadUpdates()

    def on_menu_move_down_button_clicked(self, button):
        menus, iter = self.tree.get_object('menu_tree').get_selection().get_selected()
        if iter is None:
            return
        after = self._get_sibling(menus, iter, 1)
        if after is None:
            return
        menu = menus[iter][2]
        if not self.editor.moveMenu(menu, menu.get_parent(), after=after):
            self.loadUpdates()

    def _on_menu_tree_key_pressed(self, controller, keyval, keycode, state):
        if keyval == Gdk.KEY_Delete:
            self.on_menu_delete_activate(None)
            return True
        if keyval == Gdk.KEY_Menu or (keyval == Gdk.KEY_F10 and state & Gdk.ModifierType.SHIFT_MASK):
            self._show_menu_popup(self.tree.get_object('menu_tree'))
            return True
        return False

    def _on_menu_tree_right_click(self, gesture, n_press, x, y):
        menu_tree = self.tree.get_object('menu_tree')
        info = menu_tree.get_path_at_pos(int(x), int(y))
        if info is not None:
            path, col, cellx, celly = info
            menu_tree.grab_focus()
            menu_tree.set_cursor(path, col, False)
        self._show_menu_popup(menu_tree, (x, y))

    def _show_menu_popup(self, menu_tree, point=None):
        if point is None:
            self._menu_popup.set_pointing_to(None)
        else:
            rect = Gdk.Rectangle()
            rect.x = int(point[0]) - 1
            rect.y = int(point[1]) - 1
            rect.width = 2
            rect.height = 2
            self._menu_popup.set_pointing_to(rect)
        self._menu_popup.set_parent(menu_tree)
        self._menu_popup.popup()

    def _update_menu_popup_sensitivity(self, menus, iter):
        menu = menus[iter][2]
        parent = menus.iter_parent(iter)
        index = menus.get_path(iter).get_indices()[-1]
        count = menus.iter_n_children(parent)
        self._menu_popup_new.set_sensitive(True)
        self._menu_popup_properties.set_sensitive(bool(menu.get_desktop_file_path()))
        self._menu_popup_delete.set_sensitive(True)
        self._menu_popup_up.set_sensitive(index > 0)
        self._menu_popup_down.set_sensitive(index < count - 1)

    def _update_item_action_buttons(self, has_item, can_go_up=False, can_go_down=False):
        self.tree.get_object('new_separator_button').set_sensitive(has_item)
        self.tree.get_object('properties_button').set_sensitive(has_item)
        self.tree.get_object('delete_button').set_sensitive(has_item)
        self.tree.get_object('move_up_button').set_sensitive(has_item and can_go_up)
        self.tree.get_object('move_down_button').set_sensitive(has_item and can_go_down)

    def on_menu_tree_cursor_changed(self, treeview):
        selection = treeview.get_selection()
        if selection is None:
            return
        menus, iter = selection.get_selected()
        if iter is None:
            return
        menu_path = menus.get_path(iter)
        item_tree = self.tree.get_object('item_tree')
        item_tree.get_selection().unselect_all()
        self.loadItems(self.menu_store[menu_path][2], menu_path)
        self._update_menu_popup_sensitivity(menus, iter)
        self._update_item_action_buttons(False)

    def on_item_tree_show_toggled(self, cell, path):
        item = self.item_store[path][3]
        if isinstance(item, NexarisMenu.TreeSeparator):
            return
        if self.item_store[path][0]:
            self.editor.setVisible(item, False)
        else:
            self.editor.setVisible(item, True)
        self.item_store[path][0] = not self.item_store[path][0]

    def on_item_tree_cursor_changed(self, treeview):
        selection = treeview.get_selection()
        if selection is None:
            return
        items, iter = selection.get_selected()
        if iter is None:
            return

        item = items[iter][3]
        self._popup_delete.set_sensitive(True)
        self._popup_revert.set_sensitive(True)
        self._popup_properties.set_sensitive(True)
        self.tree.get_object('new_separator_button').set_sensitive(True)
        self.tree.get_object('delete_button').set_sensitive(True)

        can_revert = self.editor.canRevert(item)
        self._popup_revert.set_sensitive(can_revert)

        can_edit = not isinstance(item, NexarisMenu.TreeSeparator)
        self._popup_properties.set_sensitive(can_edit)
        self._popup_delete.set_sensitive(True)
        self.tree.get_object('properties_button').set_sensitive(can_edit)

        index = items.get_path(iter).get_indices()[0]
        can_go_up = index > 0
        can_go_down = index < items.iter_n_children(None) - 1
        self._update_item_action_buttons(True, can_go_up, can_go_down)

    def on_item_tree_row_activated(self, treeview, path, column):
        self.on_edit_properties_activate(None)

    def _show_edit_popup(self, item_tree, point=None):
        if point is None:
            self._popup.set_pointing_to(None)
        else:
            rect = Gdk.Rectangle()
            rect.x = int(point[0]) - 1
            rect.y = int(point[1]) - 1
            rect.width = 2
            rect.height = 2
            self._popup.set_pointing_to(rect)
        self._popup.set_parent(item_tree)
        self._popup.popup()

    def _on_item_tree_right_click(self, gesture, n_press, x, y):
        if gesture.get_current_button() != 3:
            return
        item_tree = self.tree.get_object('item_tree')
        info = item_tree.get_path_at_pos(int(x), int(y))
        if info is not None:
            path, col, cellx, celly = info
            item_tree.grab_focus()
            item_tree.set_cursor(path, col, False)
        self._show_edit_popup(item_tree, (x, y))

    def _on_item_tree_key_pressed(self, controller, keyval, keycode, state):
        item_tree = self.tree.get_object('item_tree')
        if keyval == Gdk.KEY_Delete:
            self.on_edit_delete_activate(item_tree)
            return True
        if keyval == Gdk.KEY_Menu or (keyval == Gdk.KEY_F10 and state & Gdk.ModifierType.SHIFT_MASK):
            self._show_edit_popup(item_tree)
            return True
        return False

    def on_move_up_button_clicked(self, button):
        item_tree = self.tree.get_object('item_tree')
        items, iter = item_tree.get_selection().get_selected()
        if not iter:
            return
        path = items.get_path(iter)
        #at top, can't move up
        if path.get_indices()[0] == 0:
            return
        item = items[path][3]
        before = items[(path.get_indices()[0] - 1,)][3]
        if isinstance(item, NexarisMenu.TreeEntry):
            self.editor.moveItem(item, item.get_parent(), before=before)
        elif isinstance(item, NexarisMenu.TreeDirectory):
            self.editor.moveMenu(item, item.get_parent(), before=before)
        elif isinstance(item, NexarisMenu.TreeSeparator):
            self.editor.moveSeparator(item, item.get_parent(), before=before)

    def on_move_down_button_clicked(self, button):
        item_tree = self.tree.get_object('item_tree')
        items, iter = item_tree.get_selection().get_selected()
        if not iter:
            return
        path = items.get_path(iter)
        #at bottom, can't move down
        if path.get_indices()[0] == (len(items) - 1):
            return
        item = items[path][3]
        after = items[path][3]
        if isinstance(item, NexarisMenu.TreeEntry):
            self.editor.moveItem(item, item.get_parent(), after=after)
        elif isinstance(item, NexarisMenu.TreeDirectory):
            self.editor.moveMenu(item, item.get_parent(), after=after)
        elif isinstance(item, NexarisMenu.TreeSeparator):
            self.editor.moveSeparator(item, item.get_parent(), after=after)

    def on_undo_button_clicked(self, *_args):
        self.editor.undo()

    def on_redo_button_clicked(self, *_args):
        self.editor.redo()

    def on_help_button_clicked(self, *_args):
        Gtk.UriLauncher.new('help:nexaris -user-guide/menu-editor').launch()

    def on_revert_button_clicked(self, button):
        dialog = self.tree.get_object('revertdialog')
        dialog.present()

    def on_close_button_clicked(self, button):
        try:
            self.tree.get_object('mainwindow').hide()
        except:
            pass
        GLib.timeout_add(10, self.quit)

    def on_properties_button_clicked(self, button):
        self.on_edit_properties_activate(None)

    def on_delete_button_clicked(self, button):
        self.on_edit_delete_activate(None)

    def on_style_updated(self, *args):
        self.loadUpdates()

    def quit(self):
        self.editor.quit()
        if hasattr(self, '_main_loop') and self._main_loop.is_running():
            self._main_loop.quit()
