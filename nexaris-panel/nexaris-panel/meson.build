nexaris_panel_inc = include_directories('.')
nexaris_submodules_inc = include_directories('nexaris-submodules')
libpanel_util_inc = include_directories('libpanel-util')

glib_mkenums = find_program('glib-mkenums')
glib_compile_resources = find_program('glib-compile-resources')

# --- generated sources ---

# marshallers
panel_marshal = gnome.genmarshal('panel-marshal',
  sources: 'panel-marshal.list',
  prefix: 'panel_marshal',
)

# enumerations
panel_enum_headers = [
  'panel-enums.h',
  'panel-enums-gsettings.h',
  'panel-types.h',
]

panel_typebuiltins_c = custom_target('panel-typebuiltins.c',
  input: panel_enum_headers,
  output: 'panel-typebuiltins.c',
  command: [
    glib_mkenums,
    '--fhead', '#include <glib-object.h>\n',
    '--fhead', '#include "panel-typebuiltins.h"\n\n',
    '--fprod', '\n/* enumerations from "@filename@" */',
    '--fprod', '\n#include "@filename@"\n',
    '--vhead', 'static const GEnumValue _@enum_name@_values[] = {',
    '--vprod', '  { @VALUENAME@, "@VALUENAME@", "@valuenick@" },',
    '--vtail', '  { 0, NULL, NULL }\n};\n\n',
    '--vtail', 'GType\n@enum_name@_get_type (void)\n{\n',
    '--vtail', '  static GType type = 0;\n\n',
    '--vtail', '  if (!type)\n',
    '--vtail', '    type = g_enum_register_static ("@EnumName@", _@enum_name@_values);\n\n',
    '--vtail', '  return type;\n}\n\n',
    '--output', '@OUTPUT@',
    '@INPUT@',
  ],
)

panel_typebuiltins_h = custom_target('panel-typebuiltins.h',
  input: panel_enum_headers,
  output: 'panel-typebuiltins.h',
  command: [
    glib_mkenums,
    '--fhead', '#ifndef __PANEL_TYPEBUILTINS_H__\n',
    '--fhead', '#define __PANEL_TYPEBUILTINS_H__ 1\n\n',
    '--fhead', '#ifdef __cplusplus\nextern "C" {\n#endif\n\n',
    '--ftail', '#ifdef __cplusplus\n}\n#endif\n\n',
    '--ftail', '#endif /* __PANEL_TYPEBUILTINS_H__ */\n',
    '--fprod', '\n/* --- @filename@ --- */',
    '--eprod', '#define PANEL_TYPE_@ENUMSHORT@ @enum_name@_get_type()\n',
    '--eprod', 'GType @enum_name@_get_type (void);\n',
    '--output', '@OUTPUT@',
    '@INPUT@',
  ],
)

# resources
panel_resource_deps = [
  'panel-ditem-editor-dialog.ui',
  'panel-properties-dialog.ui',
  'panel-run-dialog.ui',
  '../data/theme/nexaris-panel.css',
  '../data/theme/panel-grid-symbolic.svg',
]

panel_resources_c = custom_target('panel-resources.c',
  input: 'panel.gresource.xml',
  output: 'panel-resources.c',
  depend_files: panel_resource_deps,
  command: [
    glib_compile_resources,
    '--target', '@OUTPUT@',
    '--sourcedir', meson.current_source_dir(),
    '--generate-source',
    '--c-name', 'panel',
    '@INPUT@',
  ],
)

panel_resources_h = custom_target('panel-resources.h',
  input: 'panel.gresource.xml',
  output: 'panel-resources.h',
  depend_files: panel_resource_deps,
  command: [
    glib_compile_resources,
    '--target', '@OUTPUT@',
    '--sourcedir', meson.current_source_dir(),
    '--generate-header',
    '--c-name', 'panel',
    '@INPUT@',
  ],
)

# --- sub-libraries ---

# libegg is built from the nexaris-submodules git submodule, whose working tree
# is not tracked by this repository.  Build it directly from here so that a
# fresh checkout (with the submodule populated) needs no extra meson files.
libegg_sources = files(
  'nexaris-submodules/libegg/eggdesktopfile.c',
  'nexaris-submodules/libegg/eggdesktopfile.h',
  'nexaris-submodules/libegg/eggsmclient.c',
  'nexaris-submodules/libegg/eggsmclient.h',
  'nexaris-submodules/libegg/eggsmclient-private.h',
  'nexaris-submodules/libegg/eggsmclient-xsmp.c',
)

# GtkTargetList/GtkSelectionData/GdkDragContext were removed in GTK4.
# eggtreemultidnd is GTK3-only and is no longer built.

libegg = static_library('egg',
  libegg_sources,
  include_directories: libnexaris_panel_applet_inc,
  dependencies: [ice_dep, sm_dep, gtk_dep, glib_dep],
  c_args: [
    '-DEGG_SM_CLIENT_BACKEND_XSMP',
    '-DG_LOG_DOMAIN="EggSMClient"',
  ] + disable_deprecated_flags,
)

subdir('libnexaris-panel-applet-private')
subdir('libpanel-util')

# --- programs ---

panel_common_cpp_args = [
  '-DNexarisLOCALEDIR="@0@"'.format(nexaris_panel_localedir),
  '-DPANELDATADIR="@0@"'.format(nexaris_panel_pkgdatadir),
  '-DPANEL_MODULES_DIR="@0@"'.format(nexaris_panel_modulesdir),
  '-DNexarisMENU_I_KNOW_THIS_IS_UNSTABLE',
  '-DNEXARIS_MENU_I_KNOW_THIS_IS_UNSTABLE',
] + disable_deprecated_flags

panel_common_inc_dirs = [
  nexaris_panel_inc,
  libpanel_util_inc,
  libnexaris_panel_applet_inc,
  nexaris_submodules_inc,
]

panel_common_deps = panel_deps
if dconf_dep.found()
  panel_common_deps += [dconf_dep]
endif

panel_sources = [
  panel_marshal,
  panel_typebuiltins_c,
  panel_typebuiltins_h,
  panel_resources_c,
  panel_resources_h,
  'main.c',
  'panel-widget.c',
  'button-widget.c',
  'panel-session.c',
  'panel.c',
  'applet.c',
  'drawer.c',
  'panel-config-global.c',
  'panel-util.c',
  'panel-properties-dialog.c',
  'panel-run-dialog.c',
  'menu.c',
  'panel-context-menu.c',
  'launcher.c',
  'panel-applet-frame.c',
  'panel-applets-manager.c',
  'panel-shell.c',
  'panel-background.c',
  'panel-stock-icons.c',
  'panel-action-button.c',
  'panel-menu-bar.c',
  'panel-menu-button.c',
  'panel-menu-items.c',
  'panel-separator.c',
  'panel-toplevel.c',
  'panel-frame.c',
  'panel-multimonitor.c',
  'panel-a11y.c',
  'panel-bindings.c',
  'panel-layout.c',
  'panel-profile.c',
  'panel-lockdown.c',
  'panel-addto.c',
  'panel-ditem-editor.c',
  'panel-modules.c',
  'panel-applet-info.c',
  'panel-reset.c',
  'panel-force-quit.c',
  'panel-action-protocol.c',
  'panel-types.h',
  'panel-widget.h',
  'panel-globals.h',
  'button-widget.h',
  'panel-session.h',
  'panel.h',
  'applet.h',
  'drawer.h',
  'drawer-private.h',
  'panel-util.h',
  'panel-properties-dialog.h',
  'panel-config-global.h',
  'panel-run-dialog.h',
  'menu.h',
  'panel-context-menu.h',
  'launcher.h',
  'panel-applet-frame.h',
  'panel-applets-manager.h',
  'panel-shell.h',
  'panel-background.h',
  'panel-stock-icons.h',
  'panel-action-button.h',
  'panel-menu-bar.h',
  'panel-menu-button.h',
  'panel-menu-items.h',
  'panel-separator.h',
  'panel-toplevel.h',
  'panel-frame.h',
  'panel-multimonitor.h',
  'panel-a11y.h',
  'panel-bindings.h',
  'panel-layout.h',
  'panel-profile.h',
  'panel-enums-gsettings.h',
  'panel-enums.h',
  'panel-lockdown.h',
  'panel-addto.h',
  'panel-ditem-editor.h',
  'panel-icon-names.h',
  'panel-modules.h',
  'panel-applet-info.h',
  'panel-reset.h',
  'panel-schemas.h',
  'panel-force-quit.h',
  'panel-action-protocol.h',
]

if have_wayland
  panel_sources += ['wayland-backend.c', 'wayland-backend.h']
endif

# X11 disabled - Wayland is the primary backend
# panel_sources += [
#   'xstuff.c',
#   'panel-xutils.c',
#   'panel-struts.c',
#   'xstuff.h',
#   'panel-xutils.h',
#   'panel-struts.h',
# ]

nexaris_panel_deps = panel_common_deps
if have_randr
  nexaris_panel_deps += randr_dep
endif
# X11 disabled - Wayland is the primary backend
# nexaris_panel_deps += x11_dep  # disabled for Wayland-only build
# panel-force-quit uses the Wayfire IPC socket + json-glib on Wayland.
# Resolved through pkg-config like every other dependency; install.sh and
# nexaris-env.sh already put the staged/local-rpms prefixes on
# PKG_CONFIG_PATH.
json_glib_dep = dependency('json-glib-1.0', required: false)
if have_wayland
  nexaris_panel_deps += wayland_deps
  if json_glib_dep.found()
    config_h.set('HAVE_JSON_GLIB', true)
    nexaris_panel_deps += json_glib_dep
endif

endif

executable('nexaris-panel',
  panel_sources,
  include_directories: panel_common_inc_dirs,
  dependencies: nexaris_panel_deps,
  c_args: panel_common_cpp_args,
  link_with: [libegg, libnexaris_panel_applet_private, libpanel_util],
  export_dynamic: true,
  install: true,
)

nexaris_desktop_item_edit_sources = [
  'nexaris-desktop-item-edit.c',
  'panel-ditem-editor.c',
  panel_resources_c,
  panel_resources_h,
  panel_marshal,
  'panel-util.c',
]

  # X11 disabled - Wayland is the primary backend
# nexaris_desktop_item_edit_sources += ['xstuff.c']

nexaris_desktop_item_edit_deps = panel_common_deps
# X11 disabled - Wayland is the primary backend
# nexaris_panel_deps += x11_dep  # disabled for Wayland-only build

executable('nexaris-desktop-item-edit',
  nexaris_desktop_item_edit_sources,
  include_directories: panel_common_inc_dirs,
  dependencies: nexaris_desktop_item_edit_deps,
  c_args: panel_common_cpp_args,
  link_with: libpanel_util,
  export_dynamic: true,
  install: true,
)

# panel-test-applets was a GTK3-only development tool; removed.

# desktop file
nexaris_panel_desktop = i18n.merge_file(
  input: 'nexaris-panel.desktop.in',
  output: 'nexaris-panel.desktop',
  type: 'desktop',
  po_dir: '../po',
  install: true,
  install_dir: join_paths(nexaris_panel_datadir, 'applications'),
)

# Autostart entry for the session manager (X-Nexaris-Autostart-Phase=Panel)
install_data(nexaris_panel_desktop.full_path(),
  install_dir: join_paths(nexaris_panel_datadir, 'nexaris', 'autostart'))

desktop_file_validate = find_program('desktop-file-validate', required: false)
if desktop_file_validate.found()
  test(
    'validate-desktop',
    desktop_file_validate,
    args: [nexaris_panel_desktop.full_path()],
  )
endif
