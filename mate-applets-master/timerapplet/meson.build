gnome = import('gnome')

timer_resources = gnome.compile_resources(
  'timerapplet-resources',
  'data/timerapplet-resources.gresource.xml',
  c_name: 'timerapplet',
  source_dir: 'data',
)

executable('timer-applet',
  ['src/timerapplet.c', timer_resources],
  dependencies: [
    panel_applet_dep, compat_dep, gtk_dep, glib_dep, gio_dep, gio_unix_dep,
    libnotify_dep,
  ],
  include_directories: compat_inc,
  link_args: '-lm',
  install: true,
  install_dir: mate_applets_libexecdir,
)

shared_library('timer-applet',
  ['src/timerapplet.c', timer_resources],
  dependencies: [
    panel_applet_dep, compat_dep, gtk_dep, glib_dep, gio_dep, gio_unix_dep,
    libnotify_dep,
  ],
  include_directories: compat_inc,
  c_args: ['-DENABLE_IN_PROCESS'],
  link_args: '-lm',
  install: true,
  install_dir: mate_applets_pkglibdir,
)

appletsdir = join_paths(mate_applets_datadir, 'mate-panel', 'applets')
servicedir = join_paths(mate_applets_datadir, 'dbus-1', 'services')
applet_location = join_paths(mate_applets_pkglibdir, 'libtimer-applet.so')
conf = {
  'APPLET_LOCATION': applet_location,
  'APPLET_IN_PROCESS': 'true',
  'GETTEXT_PACKAGE': 'mate-applets',
}

install_data(
  configure_file(
    input: 'data/org.mate.applets.TimerApplet.mate-panel-applet.desktop.in.in',
    output: 'org.mate.applets.TimerApplet.mate-panel-applet',
    configuration: conf,
  ),
  install_dir: appletsdir,
)
install_data(
  configure_file(
    input: 'data/org.mate.panel.applet.TimerAppletFactory.service.in',
    output: 'org.mate.panel.applet.TimerAppletFactory.service',
    configuration: conf,
  ),
  install_dir: servicedir,
)
install_data(
  configure_file(
    input: 'data/org.mate.panel.applet.timer.gschema.xml.in',
    output: 'org.mate.panel.applet.timer.gschema.xml',
    configuration: {'GETTEXT_PACKAGE': 'mate-applets'},
  ),
  install_dir: mate_applets_schemadir,
)
