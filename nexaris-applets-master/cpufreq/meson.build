gnome = import('gnome')

cpufreq_resources = gnome.compile_resources(
  'cpufreq-resources',
  'data/cpufreq-resources.gresource.xml',
  c_name: 'cpufreq',
  source_dir: 'data',
)

executable('mate-cpufreq-applet',
  [
    'src/cpufreq-applet.c',
    'src/cpufreq-utils.c',
    'src/cpufreq-prefs.c',
    'src/cpufreq-selector.c',
    'src/cpufreq-popup.c',
    'src/cpufreq-monitor.c',
    'src/cpufreq-monitor-factory.c',
    'src/cpufreq-monitor-cpuinfo.c',
    'src/cpufreq-monitor-sysfs.c',
    cpufreq_resources,
  ],
  dependencies: [
    panel_applet_dep, compat_dep, gtk_dep, glib_dep, gio_dep, gio_unix_dep,
  ],
  include_directories: compat_inc,
  c_args: [
    '-DCPUFREQ_RESOURCE_PATH="/org/mate/mate-applets/cpufreq/"',
    '-DGETTEXT_PACKAGE="mate-applets"',
    '-DMATE_PIXMAPSDIR="' + join_paths(mate_applets_datadir, 'pixmaps') + '"',
  ],
  link_args: '-lm',
  install: true,
  install_dir: mate_applets_libexecdir,
)

shared_library('mate-cpufreq-applet',
  [
    'src/cpufreq-applet.c',
    'src/cpufreq-utils.c',
    'src/cpufreq-prefs.c',
    'src/cpufreq-selector.c',
    'src/cpufreq-popup.c',
    'src/cpufreq-monitor.c',
    'src/cpufreq-monitor-factory.c',
    'src/cpufreq-monitor-cpuinfo.c',
    'src/cpufreq-monitor-sysfs.c',
    cpufreq_resources,
  ],
  dependencies: [
    panel_applet_dep, compat_dep, gtk_dep, glib_dep, gio_dep, gio_unix_dep,
  ],
  include_directories: compat_inc,
  c_args: [
    '-DENABLE_IN_PROCESS',
    '-DCPUFREQ_RESOURCE_PATH="/org/mate/mate-applets/cpufreq/"',
    '-DGETTEXT_PACKAGE="mate-applets"',
    '-DMATE_PIXMAPSDIR="' + join_paths(mate_applets_datadir, 'pixmaps') + '"',
  ],
  link_args: '-lm',
  install: true,
  install_dir: mate_applets_pkglibdir,
)

install_data(
  files('pixmaps/cpufreq-25.png', 'pixmaps/cpufreq-50.png',
        'pixmaps/cpufreq-75.png', 'pixmaps/cpufreq-100.png',
        'pixmaps/cpufreq-na.png'),
  install_dir: join_paths(mate_applets_datadir, 'pixmaps', 'mate-cpufreq-applet'),
)

appletsdir = join_paths(mate_applets_datadir, 'mate-panel', 'applets')
servicedir = join_paths(mate_applets_datadir, 'dbus-1', 'services')
applet_location = join_paths(mate_applets_pkglibdir, 'libmate-cpufreq-applet.so')
conf = {
  'APPLET_LOCATION': applet_location,
  'APPLET_IN_PROCESS': 'true',
  'GETTEXT_PACKAGE': 'mate-applets',
}

install_data(
  configure_file(
    input: 'data/org.mate.applets.CPUFreqApplet.mate-panel-applet.desktop.in.in',
    output: 'org.mate.applets.CPUFreqApplet.mate-panel-applet',
    configuration: conf,
  ),
  install_dir: appletsdir,
)
install_data(
  configure_file(
    input: 'data/org.mate.panel.applet.CPUFreqAppletFactory.service.in',
    output: 'org.mate.panel.applet.CPUFreqAppletFactory.service',
    configuration: conf,
  ),
  install_dir: servicedir,
)
install_data(
  configure_file(
    input: 'data/org.mate.panel.applet.cpufreq.gschema.xml.in',
    output: 'org.mate.panel.applet.cpufreq.gschema.xml',
    configuration: {'GETTEXT_PACKAGE': 'mate-applets'},
  ),
  install_dir: mate_applets_schemadir,
)
