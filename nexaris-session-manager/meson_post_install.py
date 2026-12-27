#!/usr/bin/env python3

import os
import stat
import subprocess
import sys

libdir = sys.argv[1]
datadir = sys.argv[2]
bindir = sys.argv[3] if len(sys.argv) > 3 else 'bin'

prefix = os.environ.get('MESON_INSTALL_DESTDIR_PREFIX', '')
destdir = os.environ.get('DESTDIR', '')

# Packaging tools define DESTDIR and this isn't needed for them
if 'DESTDIR' not in os.environ:
    print('Compiling gsettings schemas...')
    subprocess.call(['glib-compile-schemas',
                     os.path.join(datadir, 'glib-2.0', 'schemas')])

    print('Updating icon cache...')
    subprocess.call(['gtk-update-icon-cache', '-qtf',
                     os.path.join(datadir, 'icons', 'hicolor')])

    print('Updating desktop database...')
    subprocess.call(['update-desktop-database', '-q',
                     os.path.join(datadir, 'applications')])

# Installed shell scripts need their executable bit (configure_file
# installs them as 0644)
for script in ('nexaris-wm', 'startnexariswayland', 'nexaris-screenshot', 'nexaris-media-keys'):
    path = os.path.join(destdir, prefix, bindir, script)
    if os.path.exists(path):
        os.chmod(path, os.stat(path).st_mode | stat.S_IXUSR | stat.S_IXGRP | stat.S_IXOTH)
