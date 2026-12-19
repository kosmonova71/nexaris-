gnome = import('gnome')

nexarisweather_resources = gnome.compile_resources(
  'nexarisweather-resources',
  'data/nexarisweather-resources.gresource.xml',
  c_name: 'nexarisweather',
  source_dir: 'data',
)

executable('nexarisweather-applet',
  [
    'src/main.c',
    'src/nexarisweather-about.c',
    'src/nexarisweather-pref.c',
    'src/nexarisweather-dialog.c',
    'src/nexarisweather-applet.c',
    nexarisweather_resources,
  ],
  dependencies: [
    panel_applet_dep, compat_dep, gtk_dep, glib_dep, gio_dep, gio_unix_dep,
    libnotify_dep, nexarisweather_dep, dependency('atk'),
  ],
  include_directories: compat_inc,
  c_args: [
    '-DWEATHER_RESOURCE_PATH="/org/nexaris/nexaris-applets/nexarisweather/"',
    '-DGETTEXT_PACKAGE="nexaris-applets"',
  ],
  link_args: '-lm',
  install: true,
  install_dir: nexaris_applets_libexecdir,
)

shared_library('nexarisweather-applet',
  [
    'src/main.c',
    'src/nexarisweather-about.c',
    'src/nexarisweather-pref.c',
    'src/nexarisweather-dialog.c',
    'src/nexarisweather-applet.c',
    nexarisweather_resources,
  ],
  dependencies: [
    panel_applet_dep, compat_dep, gtk_dep, glib_dep, gio_dep, gio_unix_dep,
    libnotify_dep, nexarisweather_dep, dependency('atk'),
  ],
  include_directories: compat_inc,
  c_args: [
    '-DENABLE_IN_PROCESS',
    '-DWEATHER_RESOURCE_PATH="/org/nexaris/nexaris-applets/nexarisweather/"',
    '-DGETTEXT_PACKAGE="nexaris-applets"',
  ],
  link_args: '-lm',
  install: true,
  install_dir: nexaris_applets_pkglibdir,
)

appletsdir = join_paths(nexaris_applets_datadir, 'nexaris-panel', 'applets')
servicedir = join_paths(nexaris_applets_datadir, 'dbus-1', 'services')
applet_location = join_paths(nexaris_applets_pkglibdir, 'libnexarisweather-applet.so')
conf = {
  'APPLET_LOCATION': applet_location,
  'APPLET_IN_PROCESS': 'true',
  'GETTEXT_PACKAGE': 'nexaris-applets',
}

install_data(
  configure_file(
    input: 'data/org.nexaris.applets.NexarisWeatherApplet.nexaris-panel-applet.desktop.in.in',
    output: 'org.nexaris.applets.NexarisWeatherApplet.nexaris-panel-applet',
    configuration: conf,
  ),
  install_dir: appletsdir,
)
install_data(
  configure_file(
    input: 'data/org.nexaris.panel.applet.NexarisWeatherAppletFactory.service.in',
    output: 'org.nexaris.panel.applet.NexarisWeatherAppletFactory.service',
    configuration: conf,
  ),
  install_dir: servicedir,
)
