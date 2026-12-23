# Data files: desktop entries, menus, gsettings schemas, D-Bus service,
# pkg-config, man pages, images, and the PAM service file.

# ---------------------------------------------------------------------------
# Saver theme .desktop files -> datadir/applications/screensavers
# ---------------------------------------------------------------------------

saver_desktop_substitutions = configuration_data()
saver_desktop_substitutions.set('SAVERDIR',
  join_paths(get_option('prefix'), get_option('libexecdir'), 'nexaris-screensaver'))
saver_desktop_substitutions.set('SLIDESHOW_COSMOS_DIR',
  join_paths(get_option('datadir'), 'backgrounds', 'cosmos'))
saver_desktop_substitutions.set('FLOATERS_FOOT_LOGO_IMAGE',
  join_paths(get_option('datadir'), 'pixmaps', 'nexaris-logo-white.svg'))
saver_desktop_substitutions.set('FLOATERS_FOOT_GNOME_LOGO_IMAGE',
  join_paths(get_option('datadir'), 'pixmaps', 'gnome-logo-white.svg'))

saver_desktops = {
  'cosmos-slideshow.desktop': 'cosmos-slideshow.desktop.in.in',
  'footlogo-floaters.desktop': 'footlogo-floaters.desktop.in.in',
  'gnomelogo-floaters.desktop': 'gnomelogo-floaters.desktop.in.in',
  'personal-slideshow.desktop': 'personal-slideshow.desktop.in.in',
  'popsquares.desktop': 'popsquares.desktop.in.in',
  'starfield.desktop': 'starfield.desktop.in.in',
}

foreach name, src : saver_desktops
  configure_file(
    input: '../savers/' + src,
    output: name,
    configuration: saver_desktop_substitutions,
    install: true,
    install_dir: join_paths(get_option('datadir'), 'applications', 'screensavers'),
  )
endforeach

# ---------------------------------------------------------------------------
# Desktop/database files
# ---------------------------------------------------------------------------

install_data('nexaris-screensavers.menu.in',
  rename: 'nexaris-screensavers.menu',
  install_dir: join_paths(get_option('sysconfdir'), 'xdg', 'menus'))

install_data('nexaris-screensaver.directory.desktop.in',
  rename: 'nexaris-screensaver.directory',
  install_dir: join_paths(get_option('datadir'), 'desktop-directories'))

install_data('nexaris-screensaver-preferences.desktop.in',
  install_dir: join_paths(get_option('datadir'), 'applications'))

# Session autostart entry -> sysconfdir/xdg/autostart
session_autostart_conf = configuration_data()
session_autostart_conf.set('VERSION', meson.project_version())

configure_file(
  input: '../src/nexaris-screensaver.desktop.in.in',
  output: 'nexaris-screensaver.desktop',
  configuration: session_autostart_conf,
  install: true,
  install_dir: join_paths(get_option('sysconfdir'), 'xdg', 'autostart'),
)

install_data('lock-dialog-default.ui',
  install_dir: join_paths(get_option('datadir'), 'nexaris-screensaver'))

install_data('images/nexaris-logo-white.svg',
  'images/gnome-logo-white.svg',
  install_dir: join_paths(get_option('datadir'), 'pixmaps'))

# ---------------------------------------------------------------------------
# D-Bus session service file
# ---------------------------------------------------------------------------

dbus_service_conf = configuration_data()
dbus_service_conf.set('EXPANDED_BINDIR', join_paths(get_option('prefix'), get_option('bindir')))
dbus_service_conf.set('prefix', get_option('prefix'))
dbus_service_conf.set('exec_prefix', get_option('prefix'))
dbus_service_conf.set('libdir', get_option('libdir'))
dbus_service_conf.set('libexecdir', get_option('libexecdir'))
dbus_service_conf.set('includedir', get_option('includedir'))
dbus_service_conf.set('datarootdir', get_option('datadir'))
dbus_service_conf.set('datadir', get_option('datadir'))
dbus_service_conf.set('privlibexecdir', join_paths(get_option('libexecdir'), 'nexaris-screensaver'))
dbus_service_conf.set('privdatadir', join_paths(get_option('datadir'), 'nexaris-screensaver'))
dbus_service_conf.set('themesdir', join_paths(get_option('datadir'), 'applications', 'screensavers'))

configure_file(
  input: 'org.nexaris.ScreenSaver.service.in',
  output: 'org.nexaris.ScreenSaver.service',
  configuration: dbus_service_conf,
  install: true,
  install_dir: join_paths(get_option('datadir'), 'dbus-1', 'services'),
)

# ---------------------------------------------------------------------------
# pkg-config file
# ---------------------------------------------------------------------------

pkgconfig_conf = configuration_data()
pkgconfig_conf.set('prefix', get_option('prefix'))
pkgconfig_conf.set('exec_prefix', get_option('prefix'))
pkgconfig_conf.set('libdir', get_option('libdir'))
pkgconfig_conf.set('libexecdir', get_option('libexecdir'))
pkgconfig_conf.set('includedir', get_option('includedir'))
pkgconfig_conf.set('datarootdir', get_option('datadir'))
pkgconfig_conf.set('datadir', get_option('datadir'))
pkgconfig_conf.set('privlibexecdir', join_paths(get_option('libexecdir'), 'nexaris-screensaver'))
pkgconfig_conf.set('privdatadir', join_paths(get_option('datadir'), 'nexaris-screensaver'))
pkgconfig_conf.set('themesdir', join_paths(get_option('datadir'), 'applications', 'screensavers'))
pkgconfig_conf.set('VERSION', meson.project_version())

configure_file(
  input: 'nexaris-screensaver.pc.in',
  output: 'nexaris-screensaver.pc',
  configuration: pkgconfig_conf,
  install: true,
  install_dir: join_paths(get_option('libdir'), 'pkgconfig'),
)

# ---------------------------------------------------------------------------
# GSettings schema
# ---------------------------------------------------------------------------

gschema_conf = configuration_data()
gschema_conf.set('datadir', get_option('datadir'))

gschema_xml = configure_file(
  input: 'org.nexaris.screensaver.gschema.xml.in',
  output: 'org.nexaris.screensaver.gschema.xml',
  configuration: gschema_conf,
)

schemas_dir = join_paths(get_option('datadir'), 'glib-2.0', 'schemas')

install_data(gschema_xml,
  install_dir: schemas_dir)

# glib-compile-schemas must run over the installed schema directory.
find_program('glib-compile-schemas', required: true)
meson.add_install_script(
  files('compile-schemas.sh'),
  join_paths(get_option('prefix'), schemas_dir),
)

# ---------------------------------------------------------------------------
# Man pages
# ---------------------------------------------------------------------------

install_man('nexaris-screensaver.1',
            'nexaris-screensaver-command.1',
            'nexaris-screensaver-preferences.1')

# ---------------------------------------------------------------------------
# PAM service file (only meaningful when built with PAM support)
# ---------------------------------------------------------------------------

if pam_dep.found()
  install_data('nexaris-screensaver',
    install_dir: join_paths(get_option('sysconfdir'), 'pam.d'))
endif

# ---------------------------------------------------------------------------
# Cosmos slideshow images + wallpaper metadata
# ---------------------------------------------------------------------------

install_data(
  files([
    'images/cosmos/blue-marble-west.jpg',
    'images/cosmos/cloud.jpg',
    'images/cosmos/comet.jpg',
    'images/cosmos/earth-horizon.jpg',
    'images/cosmos/galaxy-ngc3370.jpg',
    'images/cosmos/helix-nebula.jpg',
    'images/cosmos/jupiter.jpg',
    'images/cosmos/sombrero.jpg',
    'images/cosmos/whirlpool.jpg',
  ]),
  install_dir: join_paths(get_option('datadir'), 'backgrounds', 'cosmos'),
)

cosmos_xml_conf = configuration_data()
cosmos_xml_conf.set('IMAGESDIR',
  join_paths(get_option('datadir'), 'backgrounds', 'cosmos'))

configure_file(
  input: 'images/cosmos/background-1.xml.in',
  output: 'background-1.xml',
  configuration: cosmos_xml_conf,
  install: true,
  install_dir: join_paths(get_option('datadir'), 'backgrounds', 'cosmos'),
)

configure_file(
  input: 'images/cosmos/cosmos.xml.in.in',
  output: 'cosmos.xml',
  configuration: cosmos_xml_conf,
  install: true,
  install_dir: join_paths(get_option('datadir'), 'nexaris-background-properties'),
)
