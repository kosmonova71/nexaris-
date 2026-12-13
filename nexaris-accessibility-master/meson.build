project(
  'nexaris-accessibility',
  'c',
  version: '1.0.0',
  meson_version: '>= 0.56.0',
  license: 'GPL-2.0-or-later'
)

nexaris_accessibility_version = meson.project_version()
version_array = nexaris_accessibility_version.split('.')
nexaris_accessibility_major_version = version_array[0].to_int()
nexaris_accessibility_minor_version = version_array[1].to_int()
nexaris_accessibility_micro_version = version_array[2].to_int()

cc = meson.get_compiler('c')

gnome = import('gnome')

warning_flags = ['-Wall', '-Wmissing-prototypes', '-Wmissing-declarations']
foreach flag : warning_flags
  if cc.has_argument(flag)
    add_project_arguments(flag, language: 'c')
  endif
endforeach

add_project_arguments('-DHAVE_CONFIG_H', language: 'c')

glib_dep = dependency('glib-2.0', version: '>= 2.50.0')
gio_dep = dependency('gio-2.0', version: '>= 2.50.0')
gtk_dep = dependency('gtk4', version: '>= 4.0.0')

config_h = configuration_data()
config_h.set_quoted('GETTEXT_PACKAGE', meson.project_name())
config_h.set('ENABLE_NLS', 1)

configure_file(output: 'config.h', configuration: config_h)

subdir('data')
subdir('src')
subdir('ui')
subdir('po')

summary({
  'GLib': glib_dep.found() ? 'yes' : 'no',
  'Gio': gio_dep.found() ? 'yes' : 'no',
  'GTK4': gtk_dep.found() ? 'yes' : 'no',
}, section: 'nexaris-accessibility')

gnome.post_install(glib_compile_schemas: true)
