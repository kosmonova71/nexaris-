gnome = import('gnome')

battstat_resources = gnome.compile_resources(
  'battstat-resources',
  'battstat-resources.gresource.xml',
  c_name: 'battstat',
)

executable('battstat-applet',
  [
    'battstat_applet.c',
    'battstat-preferences.c',
    'battstat-upower.c',
    'power-management.c',
    'acpi-linux.c',
    'apmlib/apmlib.c',
    battstat_resources,
  ],
  dependencies: [
    panel_applet_dep, compat_dep, gtk_dep, glib_dep, gio_dep, gio_unix_dep,
    libnotify_dep, upower_dep,
  ],
  include_directories: [compat_inc, include_directories('apmlib')],
  c_args: [
    '-DBATTSTAT_RESOURCE_PATH="/org/nexaris/nexaris-applets/battstat/"',
    '-DG_LOG_DOMAIN="battstat_applet"',
    # extracted upower-devel lives under ../local-rpms (pc prefix=/usr)
    '-I' + join_paths(meson.project_source_root(), '..', 'local-rpms', 'usr', 'include', 'libupower-glib'),
  ],
  link_args: [
    '-L' + join_paths(meson.project_source_root(), '..', 'local-rpms', 'usr', 'lib64'),
    '-lm',
  ],
  install: true,
  install_dir: nexaris_applets_libexecdir,
)

shared_library('battstat-applet',
  [
    'battstat_applet.c',
    'battstat-preferences.c',
    'battstat-upower.c',
    'power-management.c',
    'acpi-linux.c',
    'apmlib/apmlib.c',
    battstat_resources,
  ],
  dependencies: [
    panel_applet_dep, compat_dep, gtk_dep, glib_dep, gio_dep, gio_unix_dep,
    libnotify_dep, upower_dep,
  ],
  include_directories: [compat_inc, include_directories('apmlib')],
  c_args: [
    '-DENABLE_IN_PROCESS',
    '-DBATTSTAT_RESOURCE_PATH="/org/nexaris/nexaris-applets/battstat/"',
    '-DG_LOG_DOMAIN="battstat_applet"',
    # extracted upower-devel lives under ../local-rpms (pc prefix=/usr)
    '-I' + join_paths(meson.project_source_root(), '..', 'local-rpms', 'usr', 'include', 'libupower-glib'),
  ],
  link_args: [
    '-L' + join_paths(meson.project_source_root(), '..', 'local-rpms', 'usr', 'lib64'),
    '-lm',
  ],
  install: true,
  install_dir: nexaris_applets_pkglibdir,
)

appletsdir = join_paths(nexaris_applets_datadir, 'nexaris-panel', 'applets')
servicedir = join_paths(nexaris_applets_datadir, 'dbus-1', 'services')
applet_location = join_paths(nexaris_applets_pkglibdir, 'libbattstat-applet.so')
conf = {
  'APPLET_LOCATION': applet_location,
  'APPLET_IN_PROCESS': 'true',
  'GETTEXT_PACKAGE': 'nexaris-applets',
}

install_data(
  configure_file(
    input: 'org.nexaris.applets.BattstatApplet.nexaris-panel-applet.desktop.in.in',
    output: 'org.nexaris.applets.BattstatApplet.nexaris-panel-applet',
    configuration: conf,
  ),
  install_dir: appletsdir,
)
install_data(
  configure_file(
    input: 'org.nexaris.panel.applet.BattstatAppletFactory.service.in',
    output: 'org.nexaris.panel.applet.BattstatAppletFactory.service',
    configuration: conf,
  ),
  install_dir: servicedir,
)
install_data(
  configure_file(
    input: 'org.nexaris.panel.applet.battstat.gschema.xml.in',
    output: 'org.nexaris.panel.applet.battstat.gschema.xml',
    configuration: {'GETTEXT_PACKAGE': 'nexaris-applets'},
  ),
  install_dir: nexaris_applets_schemadir,
)
