gnome = import('gnome')

netspeed_resources = gnome.compile_resources(
  'netspeed-resources',
  'data/netspeed-resources.gresource.xml',
  c_name: 'netspeed',
  source_dir: 'data',
)

executable('nexaris-netspeed-applet',
  [
    'src/backend.c',
    'src/netspeed.c',
    'src/netspeed-preferences.c',
    netspeed_resources,
  ],
  dependencies: [
    panel_applet_dep, compat_dep, gtk_dep, glib_dep, gio_dep, gio_unix_dep,
    libgtop_dep,
  ],
  include_directories: compat_inc,
  c_args: [
    '-DNETSPEED_RESOURCE_PATH="/org/nexaris/nexaris-applets/netspeed/"',
    '-DGETTEXT_PACKAGE="nexaris-applets"',
    '-I' + join_paths(meson.project_source_root(), '..', 'local-rpms', 'usr', 'include', 'libgtop-2.0'),
  ],
  link_args: [
    '-L' + join_paths(meson.project_source_root(), '..', 'local-rpms', 'usr', 'lib64'),
    '-lm',
  ],
  install: true,
  install_dir: nexaris_applets_libexecdir,
)

shared_library('nexaris-netspeed-applet',
  [
    'src/backend.c',
    'src/netspeed.c',
    'src/netspeed-preferences.c',
    netspeed_resources,
  ],
  dependencies: [
    panel_applet_dep, compat_dep, gtk_dep, glib_dep, gio_dep, gio_unix_dep,
    libgtop_dep,
  ],
  include_directories: compat_inc,
  c_args: [
    '-DENABLE_IN_PROCESS',
    '-DNETSPEED_RESOURCE_PATH="/org/nexaris/nexaris-applets/netspeed/"',
    '-DGETTEXT_PACKAGE="nexaris-applets"',
    '-I' + join_paths(meson.project_source_root(), '..', 'local-rpms', 'usr', 'include', 'libgtop-2.0'),
  ],
  link_args: [
    '-L' + join_paths(meson.project_source_root(), '..', 'local-rpms', 'usr', 'lib64'),
    '-lm',
  ],
  install: true,
  install_dir: nexaris_applets_pkglibdir,
)

appletsdir = join_paths(nexaris_applets_datadir, 'nexaris-panel', 'applets')
servicedir = join_paths(nexaris_applets_datadir, 'dbus-1', 'services')
applet_location = join_paths(nexaris_applets_pkglibdir, 'libnexaris-netspeed-applet.so')
conf = {
  'APPLET_LOCATION': applet_location,
  'APPLET_IN_PROCESS': 'true',
  'GETTEXT_PACKAGE': 'nexaris-applets',
}

install_data(
  configure_file(
    input: 'data/org.nexaris.applets.NetspeedApplet.nexaris-panel-applet.desktop.in.in',
    output: 'org.nexaris.applets.NetspeedApplet.nexaris-panel-applet',
    configuration: conf,
  ),
  install_dir: appletsdir,
)
install_data(
  configure_file(
    input: 'data/org.nexaris.panel.applet.NetspeedAppletFactory.service.in',
    output: 'org.nexaris.panel.applet.NetspeedAppletFactory.service',
    configuration: conf,
  ),
  install_dir: servicedir,
)
install_data(
  configure_file(
    input: 'data/org.nexaris.panel.applet.netspeed.gschema.xml.in',
    output: 'org.nexaris.panel.applet.netspeed.gschema.xml',
    configuration: {'GETTEXT_PACKAGE': 'nexaris-applets'},
  ),
  install_dir: nexaris_applets_schemadir,
)
