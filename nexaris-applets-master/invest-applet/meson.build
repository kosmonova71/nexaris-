# The extracted json-glib-devel RPM lives under ../local-rpms; its .pc
# still has prefix=/usr, so point at the real include/lib dirs here.
local_rpms = meson.project_source_root() / '..' / 'local-rpms' / 'usr'
invest_c_args = [
  '-I' + join_paths(local_rpms, 'include', 'json-glib-1.0'),
]
invest_link_args = [
  '-L' + join_paths(local_rpms, 'lib64'),
  '-L' + join_paths(local_rpms, 'lib'),
]

executable('invest-applet',
  ['invest/invest-applet.c', 'invest/invest-applet-chart.c'],
  dependencies: [
    panel_applet_dep, compat_dep, gtk_dep, glib_dep, gio_dep, gio_unix_dep,
    json_glib_dep, soup_dep,
  ],
  include_directories: compat_inc,
  c_args: invest_c_args,
  link_args: invest_link_args,
  install: true,
  install_dir: mate_applets_libexecdir,
)

shared_library('invest-applet',
  ['invest/invest-applet.c', 'invest/invest-applet-chart.c'],
  dependencies: [
    panel_applet_dep, compat_dep, gtk_dep, glib_dep, gio_dep, gio_unix_dep,
    json_glib_dep, soup_dep,
  ],
  include_directories: compat_inc,
  c_args: invest_c_args + ['-DENABLE_IN_PROCESS'],
  link_args: invest_link_args,
  install: true,
  install_dir: mate_applets_pkglibdir,
)

appletsdir = join_paths(mate_applets_datadir, 'mate-panel', 'applets')
servicedir = join_paths(mate_applets_datadir, 'dbus-1', 'services')
applet_location = join_paths(mate_applets_pkglibdir, 'libinvest-applet.so')
conf = {
  'APPLET_LOCATION': applet_location,
  'APPLET_IN_PROCESS': 'true',
  'GETTEXT_PACKAGE': 'mate-applets',
  'VERSION': meson.project_version(),
}

install_data(
  configure_file(
    input: 'data/org.mate.applets.InvestApplet.mate-panel-applet.in.in',
    output: 'org.mate.applets.InvestApplet.mate-panel-applet',
    configuration: conf,
  ),
  install_dir: appletsdir,
)
install_data(
  configure_file(
    input: 'data/org.mate.panel.applet.InvestAppletFactory.service.in',
    output: 'org.mate.panel.applet.InvestAppletFactory.service',
    configuration: conf,
  ),
  install_dir: servicedir,
)
install_data(
  configure_file(
    input: 'data/org.mate.panel.applet.invest.gschema.xml.in',
    output: 'org.mate.panel.applet.invest.gschema.xml',
    configuration: {'GETTEXT_PACKAGE': 'mate-applets'},
  ),
  install_dir: mate_applets_schemadir,
)
