project(
  'nexaris-applets',
  'c',
  version: '1.28.1',
  meson_version: '>= 0.56.0',
  license: ['GPL-2', 'LGPL-2'],
  default_options: [
    'c_std=gnu11',
    'warning_level=1',
  ],
)

nexaris_applets_version = meson.project_version()

nexaris_applets_prefix = get_option('prefix')
nexaris_applets_datadir = join_paths(nexaris_applets_prefix, get_option('datadir'))
nexaris_applets_libexecdir = join_paths(nexaris_applets_prefix, get_option('libexecdir'))
nexaris_applets_pkglibdir = join_paths(nexaris_applets_prefix, get_option('libdir'), 'nexaris-panel')
nexaris_applets_localedir = join_paths(nexaris_applets_prefix, get_option('localedir'))
nexaris_applets_schemadir = join_paths(nexaris_applets_datadir, 'glib-2.0', 'schemas')
nexaris_applets_applet_location = join_paths(nexaris_applets_libexecdir, 'APPLETSUBDIR')

cc = meson.get_compiler('c')

# This tree is the GTK4 port of nexaris-applets.  The GTK3 build remains
# available through the autotools build system (configure.ac /
# Makefile.am), which is left untouched.

config_h = configuration_data()
config_h.set_quoted('GETTEXT_PACKAGE', 'nexaris-applets')
config_h.set_quoted('PACKAGE', meson.project_name())
config_h.set_quoted('PACKAGE_NAME', meson.project_name())
config_h.set_quoted('PACKAGE_STRING', '@0@ @1@'.format(meson.project_name(), nexaris_applets_version))
config_h.set_quoted('PACKAGE_TARNAME', meson.project_name())
config_h.set_quoted('PACKAGE_URL', 'https://nexaris-desktop.org')
config_h.set_quoted('PACKAGE_VERSION', nexaris_applets_version)
config_h.set_quoted('VERSION', nexaris_applets_version)
config_h.set_quoted('NEXARISLOCALEDIR', nexaris_applets_localedir)
config_h.set_quoted('NexarisLOCALEDIR', nexaris_applets_localedir)
config_h.set_quoted('NEXARISLOCALEDIR', nexaris_applets_localedir)
config_h.set_quoted('DATADIR', nexaris_applets_datadir)
config_h.set('ENABLE_NLS', 1)
config_h.set('STDC_HEADERS', 1)

foreach header : [
    'dirent.h',
    'dlfcn.h',
    'errno.h',
    'fcntl.h',
    'float.h',
    'inttypes.h',
    'langinfo.h',
    'limits.h',
    'locale.h',
    'malloc.h',
    'math.h',
    'memory.h',
    'pty.h',
    'signal.h',
    'stdarg.h',
    'stdint.h',
    'stdio.h',
    'stdlib.h',
    'string.h',
    'strings.h',
    'sys/ioctl.h',
    'sys/param.h',
    'sys/resource.h',
    'sys/select.h',
    'sys/socket.h',
    'sys/stat.h',
    'sys/sysctl.h',
    'sys/time.h',
    'sys/types.h',
    'sys/wait.h',
    'termios.h',
    'time.h',
    'unistd.h',
    'values.h',
    'wchar.h',
    'wctype.h',
  ]
  if cc.has_header(header)
    config_h.set('HAVE_' + header.underscorify().to_upper(), 1)
  endif
endforeach

# Standard glibc/Linux functions used across the applets.
foreach func : [
    'NL_LANGINFO', 'STRDUP', 'STRNDUP', 'STRERROR', 'STRTOK_R',
    'LOCALTIME_R', 'GMTIME_R', 'GETTIMEOFDAY', 'SETLOCALE',
    'BIND_TEXTDOMAIN_CODESET', 'DCGETTEXT', 'DGETTEXT', 'GETTEXT',
    'NGETTEXT', 'BINDTEXTDOMAIN', 'TEXTDOMAIN', 'G_MODULE_OPEN',
    'MKDTEMP', 'MKSTEMP', 'STRSIGNAL', 'HSTRERROR',
  ]
  config_h.set('HAVE_' + func, 1)
endforeach

# ------------------------------------------------------------------
# Dependencies
# ------------------------------------------------------------------

gtk_dep = dependency('gtk4')
gio_dep = dependency('gio-2.0')
gio_unix_dep = dependency('gio-unix-2.0')
glib_dep = dependency('glib-2.0')
libxml_dep = dependency('libxml-2.0')

panel_applet_dep = dependency('libnexaris-panelapplet-4.0')

dependency_names = []
foreach d : [gtk_dep, gio_dep, gio_unix_dep, glib_dep, libxml_dep, panel_applet_dep]
  dependency_names += d.name()
endforeach

# Optional dependencies; applets are skipped when their deps are absent.
libnotify_dep = dependency('libnotify', required: false)
if libnotify_dep.found()
  config_h.set('HAVE_LIBNOTIFY', 1)
endif

libgtop_dep = dependency('libgtop-2.0', required: false)

# gucharmap-2.90's pkg-config file drags in gtk+-3.0 cflags (the
# GtkChaptersView widgets are still GTK3), but charpick only uses
# gucharmap_get_unicode_name() from gucharmap-unicode-info.h, which is
# glib-only.  Link the library directly instead.
gucharmap_libdir = meson.project_source_root() / '..' / 'local-rpms' / 'usr' / 'lib64'
gucharmap_dep = cc.find_library('gucharmap_2_90', dirs: [gucharmap_libdir], required: false)
if not gucharmap_dep.found()
  gucharmap_dep = dependency('', required: false)
else
  config_h.set('HAVE_GUCHARMAP', 1)
endif

upower_dep = dependency('upower-glib', required: false)
if upower_dep.found()
  config_h.set('HAVE_UPOWER', 1)
endif

json_glib_dep = dependency('json-glib-1.0', required: false)
soup_dep = dependency('libsoup-3.0', required: false)

nexarisweather_dep = dependency('nexarisweather', required: false)
nexaris_desktop_dep = dependency('nexaris-desktop-2.0', required: false)
libwnck_dep = dependency('libwnck-4.0', required: false)

dbus_glib_dep = dependency('dbus-glib-1', required: false)
polkit_dep = dependency('polkit-gobject-1', required: false)
if dbus_glib_dep.found() and polkit_dep.found()
  config_h.set('HAVE_POLKIT', 1)
endif

# X11 is kept for the applets that are inherently X11 (accessx-status
# uses XKB; trash/stickynotes have X11-only code paths gated behind
# GDK_WINDOWING_X11, which the GTK4 compat header disables). Applets
# that link x11 are skipped entirely when libX11 is absent rather than
# failing at link time.
x11_dep = dependency('x11', required: false)
have_x11 = x11_dep.found()

configure_file(output: 'config.h', configuration: config_h)

# ------------------------------------------------------------------
# GTK4 compat layer (GtkUIManager/GtkAction + assorted GTK3 shims)
# ------------------------------------------------------------------

compat_inc = include_directories('gtk4-compat', '.')

# Force-include the compat header for every C file in this project so
# GTK3 API call sites keep compiling while being mapped onto GTK4.
compat_header = files('gtk4-compat/nexarisapplets-gtk4-compat.h')
add_project_arguments(
  '-include', join_paths(meson.project_source_root(), 'gtk4-compat', 'nexarisapplets-gtk4-compat.h'),
  '-I' + meson.current_build_dir(),
  '-DHAVE_CONFIG_H',
  language: 'c',
)

compat_lib = static_library(
  'nexarisapplets-compat',
  [
    'gtk4-compat/nexarisapplets-ui-manager-gtk4.c',
    'gtk4-compat/nexarisapplets-menu-compat.c',
    'gtk4-compat/nexarisapplets-panel-menu.c',
  ],
  include_directories: compat_inc,
  dependencies: [gtk_dep, libxml_dep, panel_applet_dep],
  install: false,
)
compat_dep = declare_dependency(
  link_with: compat_lib,
  include_directories: compat_inc,
)

# ------------------------------------------------------------------
# Applets
# ------------------------------------------------------------------
#
# Meson has no user-defined functions or include() mechanism, so each
# applet's meson.build repeats the same small boilerplate:
#   - optional gresource bundle compiled in via gnome.compile_resources
#   - libexec binary linking the GTK4 compat layer
#   - .nexaris-panel-applet desktop file, D-Bus service file and
#     gsettings schema installed under the standard locations
#
# The substitution values mirror the autotools rules:
#   @APPLET_LOCATION@  -> <libexecdir>/<applet-binary>
#   @APPLET_IN_PROCESS@ -> false (all applets here are out-of-process)
#   @GETTEXT_PACKAGE@   -> nexaris-applets

subdir('timerapplet')
subdir('command')
subdir('geyes')
subdir('trashapplet')
subdir('drivemount')
if gucharmap_dep.found()
  subdir('charpick')
endif
if have_x11
  subdir('accessx-status')
  # stickynotes includes <X11/Xatom.h> unconditionally
  subdir('stickynotes')
endif
subdir('invest-applet')
if upower_dep.found()
  subdir('battstat')
endif
subdir('cpufreq')
if libgtop_dep.found()
  subdir('multiload')
  subdir('netspeed')
endif
if nexarisweather_dep.found()
  subdir('nexarisweather')
endif

# Compile the installed gsettings schemas after install.
gnome = import('gnome')
gnome.post_install(glib_compile_schemas: true)

summary({
  'libgtop applets (multiload, netspeed)': libgtop_dep.found(),
  'nexarisweather applet': nexarisweather_dep.found(),
  'libnotify': libnotify_dep.found(),
  'upower (battstat)': upower_dep.found(),
  'gucharmap (charpick)': gucharmap_dep.found(),
  'json-glib/libsoup (invest)': json_glib_dep.found() and soup_dep.found(),
  'polkit/dbus-glib': dbus_glib_dep.found() and polkit_dep.found(),
  'libwnck (stickynotes)': libwnck_dep.found(),
  'libX11 (accessx-status, stickynotes)': have_x11,
}, section: 'nexaris-applets')
