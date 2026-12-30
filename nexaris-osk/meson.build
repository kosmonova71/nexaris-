project('nexaris-osk', 'c',
  version: '1.0.0',
  license: 'GPL-2.0-or-later',
  meson_version: '>=1.0')

gtk4_dep        = dependency('gtk4')
wayland_dep     = dependency('wayland-client')
xkb_dep         = dependency('xkbcommon')
layer_shell_dep = dependency('gtk4-layer-shell-0', required: false)
if not layer_shell_dep.found()
  layer_shell_dep = dependency('gtk-layer-shell-0', required: true)
endif

# Runtime datadir for the libAdapta CSS overrides; honors --prefix so
# staged installs (stage/usr) find their own files.
add_project_arguments('-DOSK_DATADIR="@0"'.format(join_paths(get_option('prefix'), get_option('datadir'))), language: 'c')

wayland_scanner = find_program('wayland-scanner')

# zwp_virtual_keyboard_manager_v1 client protocol code
vkbd_protocol_c = 'zwp-virtual-keyboard-manager-v1-protocol.c'
vkbd_protocol_h = 'zwp-virtual-keyboard-manager-v1-client.h'

# Generate protocol code from XML (private-code for C implementation, client-header for header)
vkbd_protocol_c_gen = custom_target('vkbd-protocol-c',
  input: 'protocols/virtual-keyboard-protocol.xml',
  output: vkbd_protocol_c,
  command: [wayland_scanner, 'private-code', '@INPUT@', '@OUTPUT@'],
  build_by_default: true)

vkbd_protocol_h_gen = custom_target('vkbd-protocol-h',
  input: 'protocols/virtual-keyboard-protocol.xml',
  output: vkbd_protocol_h,
  command: [wayland_scanner, 'client-header', '@INPUT@', '@OUTPUT@'],
  build_by_default: true)

# zwf_shell_manager_v2 (Wayfire shell) protocol for layer positioning
wf_shell_protocol_c = 'zwf-shell-manager-v2-protocol.c'
wf_shell_protocol_h = 'zwf-shell-manager-v2-client.h'

wf_shell_protocol_c_gen = custom_target('wf-shell-protocol-c',
  input: 'protocols/wayfire-shell-protocol.xml',
  output: wf_shell_protocol_c,
  command: [wayland_scanner, 'private-code', '@INPUT@', '@OUTPUT@'],
  build_by_default: true)

wf_shell_protocol_h_gen = custom_target('wf-shell-protocol-h',
  input: 'protocols/wayfire-shell-protocol.xml',
  output: wf_shell_protocol_h,
  command: [wayland_scanner, 'client-header', '@INPUT@', '@OUTPUT@'],
  build_by_default: true)

sources = [
  'src/osk.c',
  vkbd_protocol_c_gen,
  vkbd_protocol_h_gen,
  wf_shell_protocol_c_gen,
  wf_shell_protocol_h_gen,
]

executable('nexaris-osk', sources,
  include_directories: [include_directories('src')],
  dependencies: [gtk4_dep, layer_shell_dep, wayland_dep, xkb_dep],
  install: true)

# Install .desktop file
desktop_file = configure_file(
  input: 'data/org.nexaris.OSK.desktop.in',
  output: 'org.nexaris.OSK.desktop',
  copy: true,
  install: true,
  install_dir: join_paths(get_option('datadir'), 'applications'))

# Install a Hidden autostart entry into the Nexaris session's autostart
# directory (gsm_util_get_autostart_dirs() scans <datadir>/nexaris/autostart).
# It appears in Startup Applications as an opt-in item.
configure_file(
  input: 'data/autostart/nexaris-osk.desktop.in',
  output: 'nexaris-osk.desktop',
  copy: true,
  install: true,
  install_dir: join_paths(get_option('datadir'), 'nexaris', 'autostart'))

# Install libAdapta theme overrides for the OSK
install_data(
  'data/libadapta-1.5/general.css',
  'data/libadapta-1.5/other.css',
  'data/libadapta-1.5/border.css',
  install_dir: join_paths(get_option('datadir'), 'libadapta-1.5', 'nexaris-osk'))
