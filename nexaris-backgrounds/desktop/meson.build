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
  'NexarisStripes-Dark.png',
  'NexarisStripes-Light.png',
  'Stripes.png',
  'Ubuntu-NexarisCold-no-logo.png',
  'Ubuntu-NexarisDark-no-logo.png',
  'Ubuntu-NexarisRadioactive-no-logo.png',
  'Ubuntu-NexarisWarm-no-logo.png',
]
install_data(backgrounds, install_dir: join_paths(backgrounddir, 'desktop'))
