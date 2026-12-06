gnome = import('gnome')

trash_resources = gnome.compile_resources(
  'trashapplet-resources',
  'data/trashapplet-resources.gresource.xml',
  c_name: 'trashapplet',
  source_dir: 'data',
)

executable('trashapplet',
  ['src/trashapplet.c', 'src/trash-empty.c', trash_resources],
  dependencies: [
    panel_applet_dep, compat_dep, gtk_dep, glib_dep, gio_dep, gio_unix_dep,
    libnotify_dep, x11_dep,
  ],
  c_args: ['-DGRESOURCE="/org/mate/mate-applets/trash/"'],
  include_directories: compat_inc,
  link_args: '-lm',
  install: true,
  install_dir: mate_applets_libexecdir,
)

shared_library('trashapplet',
  ['src/trashapplet.c', 'src/trash-empty.c', trash_resources],
  dependencies: [
    panel_applet_dep, compat_dep, gtk_dep, glib_dep, gio_dep, gio_unix_dep,
    libnotify_dep, x11_dep,
  ],
  c_args: ['-DENABLE_IN_PROCESS', '-DGRESOURCE="/org/mate/mate-applets/trash/"'],
  include_directories: compat_inc,
  link_args: '-lm',
  install: true,
  install_dir: mate_applets_pkglibdir,
)

appletsdir = join_paths(mate_applets_datadir, 'mate-panel', 'applets')
servicedir = join_paths(mate_applets_datadir, 'dbus-1', 'services')
applet_location = join_paths(mate_applets_pkglibdir, 'libtrashapplet.so')
conf = {
  'APPLET_LOCATION': applet_location,
  'APPLET_IN_PROCESS': 'true',
  'GETTEXT_PACKAGE': 'mate-applets',
}

install_data(
  configure_file(
    input: 'data/org.mate.applets.TrashApplet.mate-panel-applet.desktop.in.in',
    output: 'org.mate.applets.TrashApplet.mate-panel-applet',
    configuration: conf,
  ),
  install_dir: appletsdir,
)
install_data(
  configure_file(
    input: 'data/org.mate.panel.applet.TrashAppletFactory.service.in',
    output: 'org.mate.panel.applet.TrashAppletFactory.service',
    configuration: conf,
  ),
  install_dir: servicedir,
)
