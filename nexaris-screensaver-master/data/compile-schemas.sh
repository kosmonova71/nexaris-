#!/bin/sh
# Installed by meson.add_install_script() to run glib-compile-schemas over
# the just-installed GSettings schema directory.
set -e

schemas_dir="$1"
if [ -n "$DESTDIR" ]; then
    schemas_dir="$DESTDIR$schemas_dir"
fi

glib-compile-schemas --strict "$schemas_dir"
