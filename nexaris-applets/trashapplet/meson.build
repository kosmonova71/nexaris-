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
    libnotify_dep,
  ],
  c_args: ['-DGRESOURCE="/org/nexaris/nexaris-applets/trash/"'],
  include_directories: compat_inc,
  link_args: '-lm',
  install: true,
  install_dir: nexaris_applets_libexecdir,
)

shared_library('trashapplet',
  ['src/trashapplet.c', 'src/trash-empty.c', trash_resources],
  dependencies: [
    panel_applet_dep, compat_dep, gtk_dep, glib_dep, gio_dep, gio_unix_dep,
    libnotify_dep,
  ],
  c_args: ['-DENABLE_IN_PROCESS', '-DGRESOURCE="/org/nexaris/nexaris-applets/trash/"'],
  include_directories: compat_inc,
  link_args: '-lm',
  install: true,
  install_dir: nexaris_applets_pkglibdir,
)

appletsdir = join_paths(nexaris_applets_datadir, 'nexaris-panel', 'applets')
servicedir = join_paths(nexaris_applets_datadir, 'dbus-1', 'services')
applet_location = join_paths(nexaris_applets_pkglibdir, 'libtrashapplet.so')
conf = {
  'APPLET_LOCATION': applet_location,
  'APPLET_IN_PROCESS': 'true',
  'GETTEXT_PACKAGE': 'nexaris-applets',
}

install_data(
  configure_file(
    input: 'data/org.nexaris.applets.TrashApplet.nexaris-panel-applet.desktop.in.in',
    output: 'org.nexaris.applets.TrashApplet.nexaris-panel-applet',
    configuration: conf,
  ),
  install_dir: appletsdir,
)
install_data(
  configure_file(
    input: 'data/org.nexaris.panel.applet.TrashAppletFactory.service.in',
    output: 'org.nexaris.panel.applet.TrashAppletFactory.service',
    configuration: conf,
  ),
  install_dir: servicedir,
)
