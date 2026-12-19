gnome = import('gnome')

multiload_resources = gnome.compile_resources(
  'multiload-resources',
  'data/multiload-resources.gresource.xml',
  c_name: 'multiload',
  source_dir: 'data',
)

executable('nexaris-multiload-applet',
  [
    'src/linux-proc.c',
    'src/load-graph.c',
    'src/main.c',
    'src/properties.c',
    'src/netspeed.c',
    'src/autoscaler.c',
    multiload_resources,
  ],
  dependencies: [
    panel_applet_dep, compat_dep, gtk_dep, glib_dep, gio_dep, gio_unix_dep,
    libgtop_dep,
  ],
  include_directories: [compat_inc, include_directories('src')],
  c_args: [
    '-DMULTILOAD_RESOURCE_PATH="/org/nexaris/nexaris-applets/multiload/"',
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

shared_library('nexaris-multiload-applet',
  [
    'src/linux-proc.c',
    'src/load-graph.c',
    'src/main.c',
    'src/properties.c',
    'src/netspeed.c',
    'src/autoscaler.c',
    multiload_resources,
  ],
  dependencies: [
    panel_applet_dep, compat_dep, gtk_dep, glib_dep, gio_dep, gio_unix_dep,
    libgtop_dep,
  ],
  include_directories: [compat_inc, include_directories('src')],
  c_args: [
    '-DENABLE_IN_PROCESS',
    '-DMULTILOAD_RESOURCE_PATH="/org/nexaris/nexaris-applets/multiload/"',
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
applet_location = join_paths(nexaris_applets_pkglibdir, 'libnexaris-multiload-applet.so')
conf = {
  'APPLET_LOCATION': applet_location,
  'APPLET_IN_PROCESS': 'true',
  'GETTEXT_PACKAGE': 'nexaris-applets',
}

install_data(
  configure_file(
    input: 'data/org.nexaris.applets.MultiLoadApplet.nexaris-panel-applet.desktop.in.in',
    output: 'org.nexaris.applets.MultiLoadApplet.nexaris-panel-applet',
    configuration: conf,
  ),
  install_dir: appletsdir,
)
install_data(
  configure_file(
    input: 'data/org.nexaris.panel.applet.MultiLoadAppletFactory.service.in',
    output: 'org.nexaris.panel.applet.MultiLoadAppletFactory.service',
    configuration: conf,
  ),
  install_dir: servicedir,
)
install_data(
  configure_file(
    input: 'data/org.nexaris.panel.applet.multiload.gschema.xml.in',
    output: 'org.nexaris.panel.applet.multiload.gschema.xml',
    configuration: {'GETTEXT_PACKAGE': 'nexaris-applets'},
  ),
  install_dir: nexaris_applets_schemadir,
)
