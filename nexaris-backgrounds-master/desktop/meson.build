# replace @datadir@ and translate
metadata = 'nexaris-desktop.xml'
i18n.merge_file(
  input: configure_file(
    input: metadata + '.in.in',
    output: metadata + '.in',
    configuration : conf
    ),
  output: metadata,
  po_dir: '../po',
  data_dirs: '..',
  install: true,
  install_dir: metadatadir
  )

backgrounds = [
  'Float-into-nexaris.png',
  'GreenTraditional.jpg',
  'nexaris-Stripes-Dark.png',
  'nexaris-Stripes-Light.png',
  'Stripes.png',
  'Ubuntu-nexaris-Cold-no-logo.png',
  'Ubuntu-nexaris-Dark-no-logo.png',
  'Ubuntu-nexaris-Radioactive-no-logo.png',
  'Ubuntu-nexaris-Warm-no-logo.png',
]
install_data(backgrounds, install_dir: join_paths(backgrounddir, 'desktop'))
