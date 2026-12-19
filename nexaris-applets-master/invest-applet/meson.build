executable('invest-applet',
  ['invest/invest-applet.c', 'invest/invest-applet-chart.c'],
  dependencies: [
    panel_applet_dep, compat_dep, gtk_dep, glib_dep, gio_dep, gio_unix_dep,
    json_glib_dep, soup_dep,
  ],
  include_directories: compat_inc,
  install: true,
  install_dir: nexaris_applets_libexecdir,
)

shared_library('invest-applet',
  ['invest/invest-applet.c', 'invest/invest-applet-chart.c'],
  dependencies: [
    panel_applet_dep, compat_dep, gtk_dep, glib_dep, gio_dep, gio_unix_dep,
    json_glib_dep, soup_dep,
  ],
  include_directories: compat_inc,
  c_args: ['-DENABLE_IN_PROCESS'],
  install: true,
  install_dir: nexaris_applets_pkglibdir,
)

appletsdir = join_paths(nexaris_applets_datadir, 'nexaris-panel', 'applets')
servicedir = join_paths(nexaris_applets_datadir, 'dbus-1', 'services')
applet_location = join_paths(nexaris_applets_pkglibdir, 'libinvest-applet.so')
conf = {
  'APPLET_LOCATION': applet_location,
  'APPLET_IN_PROCESS': 'true',
  'GETTEXT_PACKAGE': 'nexaris-applets',
  'VERSION': meson.project_version(),
}

install_data(
  configure_file(
    input: 'data/org.nexaris.applets.InvestApplet.nexaris-panel-applet.in.in',
    output: 'org.nexaris.applets.InvestApplet.nexaris-panel-applet',
    configuration: conf,
  ),
  install_dir: appletsdir,
)
install_data(
  configure_file(
    input: 'data/org.nexaris.panel.applet.InvestAppletFactory.service.in',
    output: 'org.nexaris.panel.applet.InvestAppletFactory.service',
    configuration: conf,
  ),
  install_dir: servicedir,
)
install_data(
  configure_file(
    input: 'data/org.nexaris.panel.applet.invest.gschema.xml.in',
    output: 'org.nexaris.panel.applet.invest.gschema.xml',
    configuration: {'GETTEXT_PACKAGE': 'nexaris-applets'},
  ),
  install_dir: nexaris_applets_schemadir,
)
