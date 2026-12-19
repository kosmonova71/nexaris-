icon_names = [
  'nexaris-panel-clock',
  'nexaris-panel-drawer',
  'nexaris-panel-fish',
  'nexaris-panel-force-quit',
  'nexaris-panel-launcher',
  'nexaris-panel-notification-area',
  'nexaris-panel-separator',
  'nexaris-panel',
  'nexaris-panel-window-list',
  'nexaris-panel-window-menu',
  'nexaris-panel-workspace-switcher',
]

foreach size : ['16x16', '22x22', '24x24', '32x32', '48x48', '64x64', '96x96', '256x256']
  icons_dir = join_paths(nexaris_panel_datadir, 'icons', 'hicolor', size, 'apps')
  install_data(
    sources: [size + '/nexaris-panel-clock.png',
              size + '/nexaris-panel-drawer.png',
              size + '/nexaris-panel-fish.png',
              size + '/nexaris-panel-force-quit.png',
              size + '/nexaris-panel-launcher.png',
              size + '/nexaris-panel-notification-area.png',
              size + '/nexaris-panel-separator.png',
              size + '/nexaris-panel.png',
              size + '/nexaris-panel-window-list.png',
              size + '/nexaris-panel-window-menu.png',
              size + '/nexaris-panel-workspace-switcher.png'],
    install_dir: icons_dir,
  )
endforeach

install_data(
  'scalable/nexaris-panel-clock.svg',
  'scalable/nexaris-panel-drawer.svg',
  'scalable/nexaris-panel-fish.svg',
  'scalable/nexaris-panel-force-quit.svg',
  'scalable/nexaris-panel-launcher.svg',
  'scalable/nexaris-panel-notification-area.svg',
  'scalable/nexaris-panel-separator.svg',
  'scalable/nexaris-panel.svg',
  'scalable/nexaris-panel-window-list.svg',
  'scalable/nexaris-panel-window-menu.svg',
  'scalable/nexaris-panel-workspace-switcher.svg',
  install_dir: join_paths(nexaris_panel_datadir, 'icons', 'hicolor', 'scalable', 'apps'),
)

gnome = import('gnome')

gnome.post_install(
  glib_compile_schemas: false,
  gtk_update_icon_cache: true,
)
