gnome = import('gnome')

charpick_resources = gnome.compile_resources(
  'charpick-resources',
  'charpick-resources.gresource.xml',
  c_name: 'charpick',
)

executable('nexaris-charpick-applet',
  ['charpick.c', 'properties.c', charpick_resources],
  dependencies: [
    dependency('atk'),
    panel_applet_dep, compat_dep, gtk_dep, glib_dep, gio_dep, gio_unix_dep,
    gucharmap_dep,
  ],
  include_directories: compat_inc,
  c_args: ['-DCHARPICK_RESOURCE_PATH="/org/nexaris/nexaris-applets/charpick/"'],
  link_args: '-lm',
  install: true,
  install_dir: nexaris_applets_libexecdir,
)

shared_library('nexaris-charpick-applet',
  ['charpick.c', 'properties.c', charpick_resources],
  dependencies: [
    dependency('atk'),
    panel_applet_dep, compat_dep, gtk_dep, glib_dep, gio_dep, gio_unix_dep,
    gucharmap_dep,
  ],
  include_directories: compat_inc,
  c_args: ['-DENABLE_IN_PROCESS', '-DCHARPICK_RESOURCE_PATH="/org/nexaris/nexaris-applets/charpick/"'],
  link_args: '-lm',
  install: true,
  install_dir: nexaris_applets_pkglibdir,
)

appletsdir = join_paths(nexaris_applets_datadir, 'nexaris-panel', 'applets')
servicedir = join_paths(nexaris_applets_datadir, 'dbus-1', 'services')
applet_location = join_paths(nexaris_applets_pkglibdir, 'libnexaris-charpick-applet.so')
conf = {
  'APPLET_LOCATION': applet_location,
  'APPLET_IN_PROCESS': 'true',
  'GETTEXT_PACKAGE': 'nexaris-applets',
}

install_data(
  configure_file(
    input: 'org.nexaris.applets.CharpickerApplet.nexaris-panel-applet.desktop.in.in',
    output: 'org.nexaris.applets.CharpickerApplet.nexaris-panel-applet',
    configuration: conf,
  ),
  install_dir: appletsdir,
)
install_data(
  configure_file(
    input: 'org.nexaris.panel.applet.CharpickerAppletFactory.service.in',
    output: 'org.nexaris.panel.applet.CharpickerAppletFactory.service',
    configuration: conf,
  ),
  install_dir: servicedir,
)
install_data(
  configure_file(
    input: 'org.nexaris.panel.applet.charpick.gschema.xml.in',
    output: 'org.nexaris.panel.applet.charpick.gschema.xml',
    configuration: {'GETTEXT_PACKAGE': 'nexaris-applets'},
  ),
  install_dir: nexaris_applets_schemadir,
)
