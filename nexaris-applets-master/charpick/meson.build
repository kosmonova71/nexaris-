gnome = import('gnome')

charpick_resources = gnome.compile_resources(
  'charpick-resources',
  'charpick-resources.gresource.xml',
  c_name: 'charpick',
)

executable('mate-charpick-applet',
  ['charpick.c', 'properties.c', charpick_resources],
  dependencies: [
    dependency('atk'),
    panel_applet_dep, compat_dep, gtk_dep, glib_dep, gio_dep, gio_unix_dep,
    gucharmap_dep,
  ],
  include_directories: compat_inc,
  c_args: ['-DCHARPICK_RESOURCE_PATH="/org/mate/mate-applets/charpick/"'],
  link_args: '-lm',
  install: true,
  install_dir: mate_applets_libexecdir,
)

shared_library('mate-charpick-applet',
  ['charpick.c', 'properties.c', charpick_resources],
  dependencies: [
    dependency('atk'),
    panel_applet_dep, compat_dep, gtk_dep, glib_dep, gio_dep, gio_unix_dep,
    gucharmap_dep,
  ],
  include_directories: compat_inc,
  c_args: ['-DENABLE_IN_PROCESS', '-DCHARPICK_RESOURCE_PATH="/org/mate/mate-applets/charpick/"'],
  link_args: '-lm',
  install: true,
  install_dir: mate_applets_pkglibdir,
)

appletsdir = join_paths(mate_applets_datadir, 'mate-panel', 'applets')
servicedir = join_paths(mate_applets_datadir, 'dbus-1', 'services')
applet_location = join_paths(mate_applets_pkglibdir, 'libmate-charpick-applet.so')
conf = {
  'APPLET_LOCATION': applet_location,
  'APPLET_IN_PROCESS': 'true',
  'GETTEXT_PACKAGE': 'mate-applets',
}

install_data(
  configure_file(
    input: 'org.mate.applets.CharpickerApplet.mate-panel-applet.desktop.in.in',
    output: 'org.mate.applets.CharpickerApplet.mate-panel-applet',
    configuration: conf,
  ),
  install_dir: appletsdir,
)
install_data(
  configure_file(
    input: 'org.mate.panel.applet.CharpickerAppletFactory.service.in',
    output: 'org.mate.panel.applet.CharpickerAppletFactory.service',
    configuration: conf,
  ),
  install_dir: servicedir,
)
install_data(
  configure_file(
    input: 'org.mate.panel.applet.charpick.gschema.xml.in',
    output: 'org.mate.panel.applet.charpick.gschema.xml',
    configuration: {'GETTEXT_PACKAGE': 'mate-applets'},
  ),
  install_dir: mate_applets_schemadir,
)
