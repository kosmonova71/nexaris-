gnome = import('gnome')

sticky_resources = gnome.compile_resources(
  'sticky-notes-resources',
  'sticky-notes-resources.gresource.xml',
  c_name: 'sticky',
)

executable('stickynotes-applet',
  [
    'stickynotes_applet.c',
    'stickynotes_applet_callbacks.c',
    'stickynotes.c',
    'stickynotes_callbacks.c',
    'util.c',
    sticky_resources,
  ],
  dependencies: [
    panel_applet_dep, compat_dep, gtk_dep, glib_dep, gio_dep, gio_unix_dep,
    libwnck_dep, x11_dep,
  ],
  c_args: [
    '-DGRESOURCE="/org/mate/mate-applets/sticky-notes/"',
    '-DPKG_DATA_DIR="' + mate_applets_datadir + '"',
  ],
  include_directories: compat_inc,
  link_args: '-lm',
  install: true,
  install_dir: mate_applets_libexecdir,
)

shared_library('stickynotes-applet',
  [
    'stickynotes_applet.c',
    'stickynotes_applet_callbacks.c',
    'stickynotes.c',
    'stickynotes_callbacks.c',
    'util.c',
    sticky_resources,
  ],
  dependencies: [
    panel_applet_dep, compat_dep, gtk_dep, glib_dep, gio_dep, gio_unix_dep,
    libwnck_dep, x11_dep,
  ],
  c_args: [
    '-DENABLE_IN_PROCESS',
    '-DGRESOURCE="/org/mate/mate-applets/sticky-notes/"',
    '-DPKG_DATA_DIR="' + mate_applets_datadir + '"',
  ],
  include_directories: compat_inc,
  link_args: '-lm',
  install: true,
  install_dir: mate_applets_pkglibdir,
)

appletsdir = join_paths(mate_applets_datadir, 'mate-panel', 'applets')
servicedir = join_paths(mate_applets_datadir, 'dbus-1', 'services')
applet_location = join_paths(mate_applets_pkglibdir, 'libstickynotes-applet.so')
conf = {
  'APPLET_LOCATION': applet_location,
  'APPLET_IN_PROCESS': 'true',
  'GETTEXT_PACKAGE': 'mate-applets',
}

install_data(
  configure_file(
    input: 'org.mate.applets.StickyNotesApplet.mate-panel-applet.desktop.in.in',
    output: 'org.mate.applets.StickyNotesApplet.mate-panel-applet',
    configuration: conf,
  ),
  install_dir: appletsdir,
)
install_data(
  configure_file(
    input: 'org.mate.panel.applet.StickyNotesAppletFactory.service.in',
    output: 'org.mate.panel.applet.StickyNotesAppletFactory.service',
    configuration: conf,
  ),
  install_dir: servicedir,
)
install_data(
  configure_file(
    input: 'org.mate.stickynotes.gschema.xml.in',
    output: 'org.mate.stickynotes.gschema.xml',
    configuration: {'GETTEXT_PACKAGE': 'mate-applets'},
  ),
  install_dir: mate_applets_schemadir,
)
