quick_settings_deps = [
  gtk_dep,
  nexaris_desktop_dep,
]

quick_settings_c_args = [
  '-DNEXARISLOCALEDIR="@0@"'.format(nexaris_panel_localedir),
  '-DPROVIDE_WATCHER_SERVICE=1',
]

# Quick Settings applet resources
quick_settings_resource_deps = files(
  'quick-settings-gresource.xml',
  'quick-settings-ui.xml',
)

quick_settings_resources_c = custom_target('quick-settings-resources',
  input: 'quick-settings-gresource.xml',
  output: 'quick-settings-resources.c',
  depend_files: quick_settings_resource_deps,
  command: [
    glib_compile_resources,
    '--target', '@OUTPUT@',
    '--sourcedir', meson.current_source_dir(),
    '--generate-source',
    '--c-name', 'quick_settings',
    '@INPUT@',
  ],
)

quick_settings_resources_h = custom_target('quick-settings-resources-h',
  input: 'quick-settings-gresource.xml',
  output: 'quick-settings-resources.h',
  depend_files: quick_settings_resource_deps,
  command: [
    glib_compile_resources,
    '--target', '@OUTPUT@',
    '--sourcedir', meson.current_source_dir(),
    '--generate-header',
    '--c-name', 'quick_settings',
    '@INPUT@',
  ],
)

# The Quick Settings applet - a status notifier-based applet for quick system toggles
libquick_settings_sources = [
  'quick-settings-applet.c',
]

libquick_settings = static_library('quick-settings',
  libquick_settings_sources + [quick_settings_resources_c],
  include_directories: [
    include_directories('.'),
    include_directories('../../libnexaris-panel-applet'),
  ],
  dependencies: quick_settings_deps,
  c_args: quick_settings_c_args,
)
