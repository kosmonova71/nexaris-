gnome = import('gnome')

geyes_resources = gnome.compile_resources(
  'geyes-resources',
  'data/geyes-resources.gresource.xml',
  c_name: 'eyes',
  source_dir: 'data',
)

executable('nexaris-geyes-applet',
  ['src/geyes.c', 'src/themes.c', geyes_resources],
  dependencies: [
    panel_applet_dep, compat_dep, gtk_dep, glib_dep, gio_dep, gio_unix_dep,
  ],
  include_directories: compat_inc,
  c_args: [
    '-lm',
    '-DGEYES_RESOURCE_PATH="/org/nexaris/nexaris-applets/eyes/"',
    '-DGEYES_THEMES_DIR="' + join_paths(nexaris_applets_datadir, 'geyes') + '/"',
  ],
  link_args: '-lm',
  install: true,
  install_dir: nexaris_applets_libexecdir,
)

shared_library('nexaris-geyes-applet',
  ['src/geyes.c', 'src/themes.c', geyes_resources],
  dependencies: [
    panel_applet_dep, compat_dep, gtk_dep, glib_dep, gio_dep, gio_unix_dep,
  ],
  include_directories: compat_inc,
  c_args: [
    '-DENABLE_IN_PROCESS',
    '-lm',
    '-DGEYES_RESOURCE_PATH="/org/nexaris/nexaris-applets/eyes/"',
    '-DGEYES_THEMES_DIR="' + join_paths(nexaris_applets_datadir, 'geyes') + '/"',
  ],
  link_args: '-lm',
  install: true,
  install_dir: nexaris_applets_pkglibdir,
)

appletsdir = join_paths(nexaris_applets_datadir, 'nexaris-panel', 'applets')
servicedir = join_paths(nexaris_applets_datadir, 'dbus-1', 'services')
applet_location = join_paths(nexaris_applets_pkglibdir, 'libnexaris-geyes-applet.so')
conf = {
  'APPLET_LOCATION': applet_location,
  'APPLET_IN_PROCESS': 'true',
  'GETTEXT_PACKAGE': 'nexaris-applets',
}

install_data(
  configure_file(
    input: 'data/org.nexaris.applets.GeyesApplet.nexaris-panel-applet.desktop.in.in',
    output: 'org.nexaris.applets.GeyesApplet.nexaris-panel-applet',
    configuration: conf,
  ),
  install_dir: appletsdir,
)
install_data(
  configure_file(
    input: 'data/org.nexaris.panel.applet.GeyesAppletFactory.service.in',
    output: 'org.nexaris.panel.applet.GeyesAppletFactory.service',
    configuration: conf,
  ),
  install_dir: servicedir,
)
install_data(
  configure_file(
    input: 'data/org.nexaris.panel.applet.geyes.gschema.xml.in',
    output: 'org.nexaris.panel.applet.geyes.gschema.xml',
    configuration: {'GETTEXT_PACKAGE': 'nexaris-applets'},
  ),
  install_dir: nexaris_applets_schemadir,
)
