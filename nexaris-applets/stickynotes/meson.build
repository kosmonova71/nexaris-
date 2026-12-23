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
    '-DGRESOURCE="/org/nexaris/nexaris-applets/sticky-notes/"',
    '-DPKG_DATA_DIR="' + nexaris_applets_datadir + '"',
  ],
  include_directories: compat_inc,
  link_args: '-lm',
  install: true,
  install_dir: nexaris_applets_libexecdir,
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
    '-DGRESOURCE="/org/nexaris/nexaris-applets/sticky-notes/"',
    '-DPKG_DATA_DIR="' + nexaris_applets_datadir + '"',
  ],
  include_directories: compat_inc,
  link_args: '-lm',
  install: true,
  install_dir: nexaris_applets_pkglibdir,
)

appletsdir = join_paths(nexaris_applets_datadir, 'nexaris-panel', 'applets')
servicedir = join_paths(nexaris_applets_datadir, 'dbus-1', 'services')
applet_location = join_paths(nexaris_applets_pkglibdir, 'libstickynotes-applet.so')
conf = {
  'APPLET_LOCATION': applet_location,
  'APPLET_IN_PROCESS': 'true',
  'GETTEXT_PACKAGE': 'nexaris-applets',
}

install_data(
  configure_file(
    input: 'org.nexaris.applets.StickyNotesApplet.nexaris-panel-applet.desktop.in.in',
    output: 'org.nexaris.applets.StickyNotesApplet.nexaris-panel-applet',
    configuration: conf,
  ),
  install_dir: appletsdir,
)
install_data(
  configure_file(
    input: 'org.nexaris.panel.applet.StickyNotesAppletFactory.service.in',
    output: 'org.nexaris.panel.applet.StickyNotesAppletFactory.service',
    configuration: conf,
  ),
  install_dir: servicedir,
)
install_data(
  configure_file(
    input: 'org.nexaris.stickynotes.gschema.xml.in',
    output: 'org.nexaris.stickynotes.gschema.xml',
    configuration: {'GETTEXT_PACKAGE': 'nexaris-applets'},
  ),
  install_dir: nexaris_applets_schemadir,
)
