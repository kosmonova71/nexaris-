panel_applet_private_inc = include_directories('.')

libnexaris_panel_applet_private_sources = [
  'panel-applets-manager-dbus.c',
  'panel-applets-manager-dbus.h',
  'panel-applet-container.c',
  'panel-applet-container.h',
  'panel-applet-frame-dbus.c',
  'panel-applet-frame-dbus.h',
]

libnexaris_panel_applet_private_mini_sources = [
  'panel-applet-mini.c',
  'panel-applets-manager-dbus.c',
  'panel-applets-manager-dbus.h',
  'panel-applet-container.c',
  'panel-applet-container.h',
]

libnexaris_panel_applet_private_common_args = [
  '-DDATADIR="@0@"'.format(nexaris_panel_datadir),
  '-DNexaris_PANEL_APPLETS_DIR="@0@"'.format(nexaris_panel_appletsdir),
] + disable_deprecated_flags

libnexaris_panel_applet_private_inc_dirs = [
  panel_applet_private_inc,
  nexaris_panel_inc,
  libpanel_util_inc,
  libnexaris_panel_applet_inc,
]

libnexaris_panel_applet_private_deps = panel_deps + [dconf_dep]

libnexaris_panel_applet_private = static_library('nexaris-panel-applet-private',
  libnexaris_panel_applet_private_sources,
  panel_marshal,
  include_directories: libnexaris_panel_applet_private_inc_dirs,
  dependencies: libnexaris_panel_applet_private_deps,
  c_args: libnexaris_panel_applet_private_common_args,
)

libnexaris_panel_applet_private_mini = static_library('nexaris-panel-applet-private-mini',
  libnexaris_panel_applet_private_mini_sources,
  panel_marshal,
  include_directories: libnexaris_panel_applet_private_inc_dirs,
  dependencies: libnexaris_panel_applet_private_deps,
  c_args: libnexaris_panel_applet_private_common_args,
)