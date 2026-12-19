osk_applet_deps = [
  gtk_dep,
  nexaris_desktop_dep,
]

osk_applet_c_args = [
  '-DNEXARISLOCALEDIR="@0@"'.format(nexaris_panel_localedir),
]

# The OSK applet - a simple button to launch the on-screen keyboard
libosk_applet_sources = [
  'osk-applet.c',
]

libosk_applet = static_library('osk-applet',
  libosk_applet_sources,
  include_directories: [
    include_directories('.'),
    include_directories('../../libnexaris-panel-applet'),
  ],
  dependencies: osk_applet_deps,
  c_args: osk_applet_c_args,
)

# Check if this applet should be built in-process
osk_in_process = 'osk' in in_process_applets

# In-process applet shared library
if osk_in_process
  osk_applet_in_process = 'true'
  osk_applet_location = join_paths(nexaris_panel_pkglibdir, 'libosk-applet.so')
  osk_applet_lib = shared_library('osk-applet',
    libosk_applet_sources,
    include_directories: [
      include_directories('.'),
      include_directories('../../libnexaris-panel-applet'),
    ],
    dependencies: osk_applet_deps,
    c_args: osk_applet_c_args,
    link_with: libnexaris_panel_applet_lib,
    install: true,
    install_dir: nexaris_panel_pkglibdir,
  )
else
  osk_applet_in_process = 'false'
  osk_applet_location = join_paths(nexaris_panel_libexecdir, 'osk-applet')
  osk_applet_exe = executable('osk-applet',
    libosk_applet_sources,
    include_directories: [
      include_directories('.'),
      include_directories('../../libnexaris-panel-applet'),
    ],
    dependencies: osk_applet_deps,
    c_args: osk_applet_c_args,
    link_with: libnexaris_panel_applet_lib,
    install: true,
    install_dir: nexaris_panel_libexecdir,
  )
endif

# applet registration file
osk_applet_desktop_in = configure_file(
  input: 'org.nexaris.panel.OSKApplet.nexaris-panel-applet.desktop.in.in',
  output: 'org.nexaris.panel.OSKApplet.nexaris-panel-applet.desktop.in',
  configuration: {
    'IN_PROCESS': osk_applet_in_process,
    'LOCATION': osk_applet_location,
    'VERSION': nexaris_panel_version,
  },
)

osk_applet_desktop = i18n.merge_file(
  input: osk_applet_desktop_in,
  output: 'org.nexaris.panel.OSKApplet.nexaris-panel-applet',
  type: 'desktop',
  po_dir: '../../po',
  install: true,
  install_dir: nexaris_panel_appletsdir,
)

if not osk_in_process
  osk_service = configure_file(
    input: 'org.nexaris.panel.applet.OSKAppletFactory.service.in',
    output: 'org.nexaris.panel.applet.OSKAppletFactory.service',
    configuration: {
      'LOCATION': osk_applet_location,
    },
  )
  install_data(osk_service,
    install_dir: join_paths(nexaris_panel_datadir, 'dbus-1', 'services'),
  )
endif