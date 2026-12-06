gnome = import('gnome')

accessx_resources = gnome.compile_resources(
  'accessx-status-resources',
  'data/accessx-status-resources.gresource.xml',
  c_name: 'accessx',
  source_dir: 'data',
)

executable('accessx-status-applet',
  ['src/applet.c', accessx_resources],
  dependencies: [
    panel_applet_dep, compat_dep, gtk_dep, glib_dep, gio_dep, gio_unix_dep,
    x11_dep,
  ],
  include_directories: compat_inc,
  c_args: ['-DACCESSX_RESOURCE_PATH="/org/mate/mate-applets/accessx-status/"'],
  link_args: '-lm',
  install: true,
  install_dir: mate_applets_libexecdir,
)

shared_library('accessx-status-applet',
  ['src/applet.c', accessx_resources],
  dependencies: [
    panel_applet_dep, compat_dep, gtk_dep, glib_dep, gio_dep, gio_unix_dep,
    x11_dep,
  ],
  include_directories: compat_inc,
  c_args: ['-DENABLE_IN_PROCESS', '-DACCESSX_RESOURCE_PATH="/org/mate/mate-applets/accessx-status/"'],
  link_args: '-lm',
  install: true,
  install_dir: mate_applets_pkglibdir,
)

appletsdir = join_paths(mate_applets_datadir, 'mate-panel', 'applets')
servicedir = join_paths(mate_applets_datadir, 'dbus-1', 'services')
applet_location = join_paths(mate_applets_pkglibdir, 'libaccessx-status-applet.so')
conf = {
  'APPLET_LOCATION': applet_location,
  'APPLET_IN_PROCESS': 'true',
  'GETTEXT_PACKAGE': 'mate-applets',
}

install_data(
  configure_file(
    input: 'data/org.mate.applets.AccessxStatusApplet.mate-panel-applet.desktop.in.in',
    output: 'org.mate.applets.AccessxStatusApplet.mate-panel-applet',
    configuration: conf,
  ),
  install_dir: appletsdir,
)
install_data(
  configure_file(
    input: 'data/org.mate.panel.applet.AccessxStatusAppletFactory.service.in',
    output: 'org.mate.panel.applet.AccessxStatusAppletFactory.service',
    configuration: conf,
  ),
  install_dir: servicedir,
)
