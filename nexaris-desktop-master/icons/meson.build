icons = [
  '16x16/apps/nexaris-desktop.png',
  '22x22/apps/nexaris-desktop.png',
  '24x24/apps/nexaris-desktop.png',
  '32x32/apps/nexaris-desktop.png',
  '48x48/apps/nexaris-desktop.png',
  '128x128/apps/nexaris-desktop.png',
  'scalable/apps/nexaris-desktop.svg',
  'scalable/apps/nexaris-desktop-symbolic.svg',
]

foreach i : icons
  dir = i.split('/')
  install_data(i,
    install_dir: join_paths('share/icons/hicolor', dir[0], dir[1]),
  )
endforeach
