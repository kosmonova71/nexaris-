gnome = import('gnome')

drivemount_resources = gnome.compile_resources(
  'drivemount-resources',
  'data/drivemount-resources.gresource.xml',
  c_name: 'drivemount',
  source_dir: 'data',
)

executable('nexaris-drivemount-applet',
  [
    'src/drivemount.c',
    'src/drive-list.c',
    'src/drive-button.c',
    drivemount_resources,
  ],
  dependencies: [
    panel_applet_dep, compat_dep, gtk_dep, glib_dep, gio_dep, gio_unix_dep,
    nexaris_desktop_dep,
  ],
  include_directories: compat_inc,
  c_args: ['-DDRIVEMOUNT_RESOURCE_PATH="/org/nexaris/nexaris-applets/drivemount/"'],
  link_args: '-lm',
  install: true,
  install_dir: nexaris_applets_libexecdir,
)

shared_library('nexaris-drivemount-applet',
  [
    'src/drivemount.c',
    'src/drive-list.c',
    'src/drive-button.c',
    drivemount_resources,
  ],
  dependencies: [
    panel_applet_dep, compat_dep, gtk_dep, glib_dep, gio_dep, gio_unix_dep,
    nexaris_desktop_dep,
  ],
  include_directories: compat_inc,
  c_args: ['-DENABLE_IN_PROCESS', '-DDRIVEMOUNT_RESOURCE_PATH="/org/nexaris/nexaris-applets/drivemount/"'],
  link_args: '-lm',
  install: true,
  install_dir: nexaris_applets_pkglibdir,
)

appletsdir = join_paths(nexaris_applets_datadir, 'nexaris-panel', 'applets')
servicedir = join_paths(nexaris_applets_datadir, 'dbus-1', 'services')
applet_location = join_paths(nexaris_applets_pkglibdir, 'libnexaris-drivemount-applet.so')
conf = {
  'APPLET_LOCATION': applet_location,
  'APPLET_IN_PROCESS': 'true',
  'GETTEXT_PACKAGE': 'nexaris-applets',
}

install_data(
  configure_file(
    input: 'data/org.nexaris.applets.DriveMountApplet.nexaris-panel-applet.desktop.in.in',
    output: 'org.nexaris.applets.DriveMountApplet.nexaris-panel-applet',
    configuration: conf,
  ),
  install_dir: appletsdir,
)
install_data(
  configure_file(
    input: 'data/org.nexaris.panel.applet.DriveMountAppletFactory.service.in',
    output: 'org.nexaris.panel.applet.DriveMountAppletFactory.service',
    configuration: conf,
  ),
  install_dir: servicedir,
)
install_data(
  configure_file(
    input: 'data/org.nexaris.drivemount.gschema.xml.in',
    output: 'org.nexaris.drivemount.gschema.xml',
    configuration: {'GETTEXT_PACKAGE': 'nexaris-applets'},
  ),
  install_dir: nexaris_applets_schemadir,
)
