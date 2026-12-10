gnome = import('gnome')

drivemount_resources = gnome.compile_resources(
  'drivemount-resources',
  'data/drivemount-resources.gresource.xml',
  c_name: 'drivemount',
  source_dir: 'data',
)

executable('mate-drivemount-applet',
  [
    'src/drivemount.c',
    'src/drive-list.c',
    'src/drive-button.c',
    drivemount_resources,
  ],
  dependencies: [
    panel_applet_dep, compat_dep, gtk_dep, glib_dep, gio_dep, gio_unix_dep,
    mate_desktop_dep,
  ],
  include_directories: compat_inc,
  c_args: ['-DDRIVEMOUNT_RESOURCE_PATH="/org/mate/mate-applets/drivemount/"'],
  link_args: '-lm',
  install: true,
  install_dir: mate_applets_libexecdir,
)

shared_library('mate-drivemount-applet',
  [
    'src/drivemount.c',
    'src/drive-list.c',
    'src/drive-button.c',
    drivemount_resources,
  ],
  dependencies: [
    panel_applet_dep, compat_dep, gtk_dep, glib_dep, gio_dep, gio_unix_dep,
    mate_desktop_dep,
  ],
  include_directories: compat_inc,
  c_args: ['-DENABLE_IN_PROCESS', '-DDRIVEMOUNT_RESOURCE_PATH="/org/mate/mate-applets/drivemount/"'],
  link_args: '-lm',
  install: true,
  install_dir: mate_applets_pkglibdir,
)

appletsdir = join_paths(mate_applets_datadir, 'mate-panel', 'applets')
servicedir = join_paths(mate_applets_datadir, 'dbus-1', 'services')
applet_location = join_paths(mate_applets_pkglibdir, 'libmate-drivemount-applet.so')
conf = {
  'APPLET_LOCATION': applet_location,
  'APPLET_IN_PROCESS': 'true',
  'GETTEXT_PACKAGE': 'mate-applets',
}

install_data(
  configure_file(
    input: 'data/org.mate.applets.DriveMountApplet.mate-panel-applet.desktop.in.in',
    output: 'org.mate.applets.DriveMountApplet.mate-panel-applet',
    configuration: conf,
  ),
  install_dir: appletsdir,
)
install_data(
  configure_file(
    input: 'data/org.mate.panel.applet.DriveMountAppletFactory.service.in',
    output: 'org.mate.panel.applet.DriveMountAppletFactory.service',
    configuration: conf,
  ),
  install_dir: servicedir,
)
install_data(
  configure_file(
    input: 'data/org.mate.drivemount.gschema.xml.in',
    output: 'org.mate.drivemount.gschema.xml',
    configuration: {'GETTEXT_PACKAGE': 'mate-applets'},
  ),
  install_dir: mate_applets_schemadir,
)
