# Source this file to build/run against the locally staged Nexaris GTK4
# components:  source ./nexaris-env.sh
#
# Covers: stage/ (meson install dest), local-rpms/ (unpacked dependency
# RPMs), and local-tools/ (helper prefix). Paths are relative to this
# file, so it works regardless of checkout location. Restores the
# pre-rename nexaris-env.sh (the nexaris-* rename left a dangling symlink
# to it, which broke test-wayland-session.sh and manual staged builds).

NEXARIS_ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
Nexaris_ROOT="$NEXARIS_ROOT"

_STAGE="$NEXARIS_ROOT/stage/usr"
_STAGE_LOCAL="$_STAGE/local"
_RPMS="$NEXARIS_ROOT/local-rpms/usr"
_TOOLS="$NEXARIS_ROOT/local-tools"

export PATH="$_STAGE/bin:$_STAGE_LOCAL/bin:$_RPMS/bin:$_TOOLS/bin:${PATH:-}"
export LD_LIBRARY_PATH="$_STAGE/lib64:$_STAGE/lib:$_STAGE_LOCAL/lib64:$_STAGE_LOCAL/lib:$_RPMS/lib64:$_RPMS/lib:$_TOOLS/lib64:$_TOOLS/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export LIBRARY_PATH="$LD_LIBRARY_PATH"
export PKG_CONFIG_PATH="$_STAGE/lib64/pkgconfig:$_STAGE/lib/pkgconfig:$_STAGE/share/pkgconfig:$_STAGE_LOCAL/lib64/pkgconfig:$_STAGE_LOCAL/share/pkgconfig:$_RPMS/lib64/pkgconfig:$_RPMS/lib/pkgconfig:$_RPMS/share/pkgconfig:$_TOOLS/lib64/pkgconfig:$_TOOLS/lib/pkgconfig:$_TOOLS/share/pkgconfig${PKG_CONFIG_PATH:+:$PKG_CONFIG_PATH}"
export XDG_DATA_DIRS="$_STAGE/share:$_STAGE_LOCAL/share:$_RPMS/share:$_TOOLS/share:${XDG_DATA_DIRS:-/usr/local/share:/usr/share}"
export XDG_CONFIG_DIRS="$_STAGE/etc/xdg:$_STAGE_LOCAL/etc/xdg:$_RPMS/etc/xdg:${XDG_CONFIG_DIRS:-/etc/xdg}"
export GSETTINGS_SCHEMA_DIR="$_STAGE/share/glib-2.0/schemas:$_STAGE_LOCAL/share/glib-2.0/schemas${GSETTINGS_SCHEMA_DIR:+:$GSETTINGS_SCHEMA_DIR}"
# Caja is built for /usr; add extension directories from the staged prefixes.
export CAJA_EXTENSION_DIRS="$_STAGE/lib/caja/extensions-2.0:$_STAGE/lib64/caja/extensions-2.0:$_STAGE_LOCAL/lib/caja/extensions-2.0:$_STAGE_LOCAL/lib64/caja/extensions-2.0${CAJA_EXTENSION_DIRS:+:$CAJA_EXTENSION_DIRS}"
export GI_TYPELIB_PATH="$_STAGE/lib64/girepository-1.0:$_STAGE/lib/girepository-1.0:$_STAGE_LOCAL/lib64/girepository-1.0:$_STAGE_LOCAL/lib/girepository-1.0:$_RPMS/lib64/girepository-1.0:$_RPMS/lib/girepository-1.0${GI_TYPELIB_PATH:+:$GI_TYPELIB_PATH}"
# The panel's applets dir is a compile-time path (/usr/share/<panel>/
# applets); override it so a staged install finds its own applet
# factories. The staged tree still uses nexaris-* names in places, so
# pick whichever layout is actually present.
if [[ -d "$_STAGE/share/nexaris-panel/applets" ]]; then
    export NEXARIS_PANEL_APPLETS_DIR="$_STAGE/share/nexaris-panel/applets"
    export Nexaris_PANEL_APPLETS_DIR="$_STAGE/share/nexaris-panel/applets${Nexaris_PANEL_APPLETS_DIR:+:$Nexaris_PANEL_APPLETS_DIR}"
else
    export Nexaris_PANEL_APPLETS_DIR="$_STAGE/share/nexaris-panel/applets${Nexaris_PANEL_APPLETS_DIR:+:$Nexaris_PANEL_APPLETS_DIR}"
    export NEXARIS_PANEL_APPLETS_DIR="$_STAGE/share/nexaris-panel/applets${NEXARIS_PANEL_APPLETS_DIR:+:$NEXARIS_PANEL_APPLETS_DIR}"
fi
# Staged python modules (mozo's Mozo package, python-caja, ...) live under
# <prefix>/lib/pythonX.Y/site-packages which is not on sys.path by default.
for _pydir in "$_STAGE"/lib/python*/site-packages "$_STAGE_LOCAL"/lib/python*/site-packages "$_RPMS"/lib/python*/site-packages; do
    [ -d "$_pydir" ] && export PYTHONPATH="$_pydir${PYTHONPATH:+:$PYTHONPATH}"
done
unset _pydir
