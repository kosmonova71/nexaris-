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
  install_dir: nexaris_applets_libexecdir,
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
  install_dir: nexaris_applets_pkglibdir,
)

appletsdir = join_paths(nexaris_applets_datadir, 'nexaris-panel', 'applets')
servicedir = join_paths(nexaris_applets_datadir, 'dbus-1', 'services')
applet_location = join_paths(nexaris_applets_pkglibdir, 'libtimer-applet.so')
conf = {
  'APPLET_LOCATION': applet_location,
  'APPLET_IN_PROCESS': 'true',
  'GETTEXT_PACKAGE': 'nexaris-applets',
}

install_data(
  configure_file(
    input: 'data/org.nexaris.applets.TimerApplet.nexaris-panel-applet.desktop.in.in',
    output: 'org.nexaris.applets.TimerApplet.nexaris-panel-applet',
    configuration: conf,
  ),
  install_dir: appletsdir,
)
install_data(
  configure_file(
    input: 'data/org.nexaris.panel.applet.TimerAppletFactory.service.in',
    output: 'org.nexaris.panel.applet.TimerAppletFactory.service',
    configuration: conf,
  ),
  install_dir: servicedir,
)
install_data(
  configure_file(
    input: 'data/org.nexaris.panel.applet.timer.gschema.xml.in',
    output: 'org.nexaris.panel.applet.timer.gschema.xml',
    configuration: {'GETTEXT_PACKAGE': 'nexaris-applets'},
  ),
  install_dir: nexaris_applets_schemadir,
)
