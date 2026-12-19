gnome = import('gnome')

command_resources = gnome.compile_resources(
  'command-resources',
  'data/command-resources.gresource.xml',
  c_name: 'command',
  source_dir: 'data',
)

executable('command-applet',
  ['src/command.c', 'src/ma-command.c', command_resources],
  dependencies: [
    panel_applet_dep, compat_dep, gtk_dep, glib_dep, gio_dep, gio_unix_dep,
  ],
  include_directories: compat_inc,
  link_args: '-lm',
  install: true,
  install_dir: nexaris_applets_libexecdir,
)

shared_library('command-applet',
  ['src/command.c', 'src/ma-command.c', command_resources],
  dependencies: [
    panel_applet_dep, compat_dep, gtk_dep, glib_dep, gio_dep, gio_unix_dep,
  ],
  include_directories: compat_inc,
  c_args: ['-DENABLE_IN_PROCESS'],
  link_args: '-lm',
  install: true,
  install_dir: nexaris_applets_pkglibdir,
)

appletsdir = join_paths(nexaris_applets_datadir, 'nexaris-panel', 'applets')
servicedir = join_paths(nexaris_applets_datadir, 'dbus-1', 'services')
applet_location = join_paths(nexaris_applets_pkglibdir, 'libcommand-applet.so')
conf = {
  'APPLET_LOCATION': applet_location,
  'APPLET_IN_PROCESS': 'true',
  'GETTEXT_PACKAGE': 'nexaris-applets',
}

install_data(
  configure_file(
    input: 'data/org.nexaris.applets.CommandApplet.nexaris-panel-applet.desktop.in.in',
    output: 'org.nexaris.applets.CommandApplet.nexaris-panel-applet',
    configuration: conf,
  ),
  install_dir: appletsdir,
)
install_data(
  configure_file(
    input: 'data/org.nexaris.panel.applet.CommandAppletFactory.service.in',
    output: 'org.nexaris.panel.applet.CommandAppletFactory.service',
    configuration: conf,
  ),
  install_dir: servicedir,
)
install_data(
  configure_file(
    input: 'data/org.nexaris.panel.applet.command.gschema.xml.in',
    output: 'org.nexaris.panel.applet.command.gschema.xml',
    configuration: {'GETTEXT_PACKAGE': 'nexaris-applets'},
  ),
  install_dir: nexaris_applets_schemadir,
)
