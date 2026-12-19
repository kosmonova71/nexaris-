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

import os
import re
import xml.dom.minidom
import gi
gi.require_version('Gtk', '4.0')
gi.require_version('Gdk', '4.0')
gi.require_version('Gsk', '4.0')
gi.require_version('Graphene', '1.0')
gi.require_version('NexarisMenu', '2.0')
from collections.abc import Sequence
from gi.repository import GLib, Gtk, Gdk, GdkPixbuf, Gio, Gsk, Graphene
from gi.repository import NexarisMenu

DESKTOP_GROUP = GLib.KEY_FILE_DESKTOP_GROUP
KEY_FILE_FLAGS = GLib.KeyFileFlags.KEEP_COMMENTS | GLib.KeyFileFlags.KEEP_TRANSLATIONS

def fillKeyFile(keyfile, items):
    for key, item in items.items():
        if item is None:
            continue

        if isinstance(item, bool):
            keyfile.set_boolean(DESKTOP_GROUP, key, item)
        elif isinstance(item, Sequence) and not isinstance(item, (str, bytes, bytearray)):
            keyfile.set_string_list(DESKTOP_GROUP, key, item)
        elif isinstance(item, str):
            keyfile.set_string(DESKTOP_GROUP, key, item)

def sanitizeFileName(name):
    name = name.strip()
    name = re.sub(r'[/\\<>:"|?*\x00-\x1f]', '-', name)
    name = name.replace(' ', '-')
    name = name.strip('.')
    if not name:
        name = 'mozo-made'
    return name

def getUniqueFileId(name, extension):
    append = 0
    while 1:
        if append == 0:
            filename = name + extension
        else:
            filename = name + '-' + str(append) + extension
        if extension == '.desktop':
            path = getUserItemPath()
            if not os.path.isfile(os.path.join(path, filename)) and not getItemPath(filename):
                break
        elif extension == '.directory':
            path = getUserDirectoryPath()
            if not os.path.isfile(os.path.join(path, filename)) and not getDirectoryPath(filename):
                break
        append += 1
    return filename

def getUniqueRedoFile(filepath):
    append = 0
    while 1:
        new_filepath = filepath + '.redo-' + str(append)
        if not os.path.isfile(new_filepath):
            break
        else:
            append += 1
    return new_filepath

def getUniqueUndoFile(filepath):
    filename, extension = os.path.split(filepath)[1].rsplit('.', 1)
    append = 0
    while 1:
        if extension == 'desktop':
            path = getUserItemPath()
        elif extension == 'directory':
            path = getUserDirectoryPath()
        elif extension == 'menu':
            path = getUserMenuPath()
        new_filepath = os.path.join(path, filename + '.' + extension + '.undo-' + str(append))
        if not os.path.isfile(new_filepath):
            break
        else:
            append += 1
    return new_filepath

def getItemPath(file_id):
    for path in GLib.get_system_data_dirs():
        file_path = os.path.join(path, 'applications', file_id)
        if os.path.isfile(file_path):
            return file_path
    return None

def getUserItemPath():
    item_dir = os.path.join(GLib.get_user_data_dir(), 'applications')
    if not os.path.isdir(item_dir):
        os.makedirs(item_dir)
    return item_dir

def getDirectoryPath(file_id):
    for path in GLib.get_system_data_dirs():
        for subdir in ('nexaris', 'mate'):
            file_path = os.path.join(path, subdir, 'desktop-directories', file_id)
            if os.path.isfile(file_path):
                return file_path
        file_path = os.path.join(path, 'desktop-directories', file_id)
        if os.path.isfile(file_path):
            return file_path
    return None

def getUserDirectoryPath():
    menu_dir = os.path.join(GLib.get_user_data_dir(), 'desktop-directories')
    if not os.path.isdir(menu_dir):
        os.makedirs(menu_dir)
    return menu_dir

def getUserMenuPath():
    menu_dir = os.path.join(GLib.get_user_config_dir(), 'menus')
    if not os.path.isdir(menu_dir):
        os.makedirs(menu_dir)
    return menu_dir

def getSystemMenuPath(file_id):
    for path in GLib.get_system_config_dirs():
        file_path = os.path.join(path, 'menus', file_id)
        if os.path.isfile(file_path):
            return file_path
    return None

def getUserMenuXml(tree):
    system_file = getSystemMenuPath(os.path.basename(tree.get_canonical_menu_path()))
    name = tree.get_root_directory().get_menu_id()
    menu_xml = "<!DOCTYPE Menu PUBLIC '-//freedesktop//DTD Menu 1.0//EN' 'http://standards.freedesktop.org/menu-spec/menu-1.0.dtd'>\n"
    menu_xml += "<Menu>\n  <Name>" + name + "</Name>\n  "
    menu_xml += "<MergeFile type=\"parent\">" + system_file +       "</MergeFile>\n</Menu>\n"
    return menu_xml

_icon_theme = None
_icon_renderer = None

def _get_icon_theme():
    global _icon_theme
    if _icon_theme is not None:
        return _icon_theme
    display = Gdk.Display.get_default()
    if display is None:
        return None
    _icon_theme = Gtk.IconTheme.get_for_display(display)
    return _icon_theme

def _paintable_to_pixbuf(paintable, size=24):
    global _icon_renderer
    if paintable is None:
        return None
    if _icon_renderer is None:
        _icon_renderer = Gsk.CairoRenderer()
        display = Gdk.Display.get_default()
        if display is not None:
            _icon_renderer.realize_for_display(display)
    snapshot = Gtk.Snapshot()
    paintable.snapshot(snapshot, float(size), float(size))
    node = snapshot.to_node()
    if node is None:
        return None
    viewport = Graphene.Rect()
    viewport.init(0.0, 0.0, float(size), float(size))
    texture = _icon_renderer.render_texture(node, viewport)
    if texture is None:
        return None
    width = texture.get_width()
    height = texture.get_height()
    stride = width * 4
    data = [0] * (height * stride)
    texture.download(data, stride)
    raw = bytearray(data)
    # GdkTexture is premultiplied; GdkPixbuf wants straight alpha
    for i in range(0, len(raw), 4):
        a = raw[i + 3]
        if 0 < a < 255:
            raw[i] = min(255, raw[i] * 255 // a)
            raw[i + 1] = min(255, raw[i + 1] * 255 // a)
            raw[i + 2] = min(255, raw[i + 2] * 255 // a)
    return GdkPixbuf.Pixbuf.new_from_data(bytes(raw), GdkPixbuf.Colorspace.RGB,
                                          True, 8, width, height, stride)

def _load_icon_paintable(icon_name, gicon, size=24):
    theme = _get_icon_theme()
    if theme is None:
        return None
    direction = Gtk.TextDirection.LTR
    try:
        if gicon is not None:
            return theme.lookup_by_gicon(gicon, size, 1, direction, Gtk.IconLookupFlags.NONE)
        if icon_name is not None:
            return theme.lookup_icon(icon_name, None, size, 1, direction, Gtk.IconLookupFlags.NONE)
    except Exception:
        pass
    return None

def getIcon(item):
    iconName = None
    gicon = None
    if isinstance(item, NexarisMenu.TreeDirectory):
        gicon = item.get_icon()
    elif isinstance(item, NexarisMenu.TreeEntry):
        app_info = Gio.DesktopAppInfo.new(item.get_desktop_file_id())
        gicon = app_info.get_icon() if app_info else None
    elif isinstance(item, str):
        iconName = item
    if iconName and not '/' in iconName and iconName[-3:] in ('png', 'svg', 'xpm'):
        iconName = iconName[:-4]

    pixbuf = None
    if iconName is not None and '/' in iconName:
        try:
            pixbuf = GdkPixbuf.Pixbuf.new_from_file_at_size(iconName, 24, 24)
        except Exception:
            pass
    if pixbuf is None:
        paintable = _load_icon_paintable(iconName, gicon)
        if paintable is not None:
            pixbuf = _paintable_to_pixbuf(paintable)
    # fallback to use image-missing icon
    if pixbuf is None:
        paintable = _load_icon_paintable('image-missing', None)
        if paintable is not None:
            pixbuf = _paintable_to_pixbuf(paintable)
    if pixbuf is None:
        return None
    else:
        if pixbuf.get_width() != 24 or pixbuf.get_height() != 24:
            pixbuf = pixbuf.scale_simple(24, 24, GdkPixbuf.InterpType.HYPER)
        return pixbuf

def removeWhitespaceNodes(node):
    remove_list = []
    for child in node.childNodes:
        if child.nodeType == xml.dom.minidom.Node.TEXT_NODE:
            child.data = child.data.strip()
            if not child.data.strip():
                remove_list.append(child)
        elif child.hasChildNodes():
            removeWhitespaceNodes(child)
    for node in remove_list:
        node.parentNode.removeChild(node)
