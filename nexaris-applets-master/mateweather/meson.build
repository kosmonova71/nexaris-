gnome = import('gnome')

mateweather_resources = gnome.compile_resources(
  'mateweather-resources',
  'data/mateweather-resources.gresource.xml',
  c_name: 'mateweather',
  source_dir: 'data',
)

executable('mateweather-applet',
  [
    'src/main.c',
    'src/mateweather-about.c',
    'src/mateweather-pref.c',
    'src/mateweather-dialog.c',
    'src/mateweather-applet.c',
    mateweather_resources,
  ],
  dependencies: [
    panel_applet_dep, compat_dep, gtk_dep, glib_dep, gio_dep, gio_unix_dep,
    libnotify_dep, mateweather_dep, dependency('atk'),
  ],
  include_directories: compat_inc,
  c_args: [
    '-DWEATHER_RESOURCE_PATH="/org/mate/mate-applets/mateweather/"',
    '-DGETTEXT_PACKAGE="mate-applets"',
  ],
  link_args: '-lm',
  install: true,
  install_dir: mate_applets_libexecdir,
)

shared_library('mateweather-applet',
  [
    'src/main.c',
    'src/mateweather-about.c',
    'src/mateweather-pref.c',
    'src/mateweather-dialog.c',
    'src/mateweather-applet.c',
    mateweather_resources,
  ],
  dependencies: [
    panel_applet_dep, compat_dep, gtk_dep, glib_dep, gio_dep, gio_unix_dep,
    libnotify_dep, mateweather_dep, dependency('atk'),
  ],
  include_directories: compat_inc,
  c_args: [
    '-DENABLE_IN_PROCESS',
    '-DWEATHER_RESOURCE_PATH="/org/mate/mate-applets/mateweather/"',
    '-DGETTEXT_PACKAGE="mate-applets"',
  ],
  link_args: '-lm',
  install: true,
  install_dir: mate_applets_pkglibdir,
)

appletsdir = join_paths(mate_applets_datadir, 'mate-panel', 'applets')
servicedir = join_paths(mate_applets_datadir, 'dbus-1', 'services')
applet_location = join_paths(mate_applets_pkglibdir, 'libmateweather-applet.so')
conf = {
  'APPLET_LOCATION': applet_location,
  'APPLET_IN_PROCESS': 'true',
  'GETTEXT_PACKAGE': 'mate-applets',
}

install_data(
  configure_file(
    input: 'data/org.mate.applets.MateWeatherApplet.mate-panel-applet.desktop.in.in',
    output: 'org.mate.applets.MateWeatherApplet.mate-panel-applet',
    configuration: conf,
  ),
  install_dir: appletsdir,
)
install_data(
  configure_file(
    input: 'data/org.mate.panel.applet.MateWeatherAppletFactory.service.in',
    output: 'org.mate.panel.applet.MateWeatherAppletFactory.service',
    configuration: conf,
  ),
  install_dir: servicedir,
)
