project('nexaris-common',
  version: '1.28.1',
  meson_version: '>=0.50.0',
  license: 'GPLv3+',
)

prefix = get_option('prefix')
datadir = join_paths([ get_option('prefix'),get_option('datadir') ])
pkgdatadir = join_paths([ get_option('prefix'),get_option('datadir'),'nexaris-common' ])
bindir = join_paths([ get_option('prefix'), 'bin' ])
aclocaldir = join_paths([ datadir, 'aclocal' ])

subdir('macros')
subdir('doc')
subdir('doc-build')
