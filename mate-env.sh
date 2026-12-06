# Source this file to build/run against the locally staged MATE GTK4
# components:  source ./mate-env.sh
#
# Covers: stage/ (meson install dest), local-rpms/ (unpacked dependency
# RPMs), and local-tools/ (helper prefixes). Paths are relative to this
# file, so it works regardless of checkout location.

MATE_ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"

_STAGE="$MATE_ROOT/stage/usr"
_STAGE_LOCAL="$_STAGE/local"
_RPMS="$MATE_ROOT/local-rpms/usr"
_TOOLS="$MATE_ROOT/local-tools/usr"

export PATH="$_STAGE/bin:$_STAGE_LOCAL/bin:$_RPMS/bin:$_TOOLS/bin:${PATH:-}"
export LD_LIBRARY_PATH="$_STAGE/lib64:$_STAGE/lib:$_STAGE_LOCAL/lib64:$_STAGE_LOCAL/lib:$_RPMS/lib64:$_RPMS/lib:$_TOOLS/lib64:$_TOOLS/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export LIBRARY_PATH="$LD_LIBRARY_PATH"
export PKG_CONFIG_PATH="$_STAGE/lib64/pkgconfig:$_STAGE/lib/pkgconfig:$_STAGE/share/pkgconfig:$_STAGE_LOCAL/lib64/pkgconfig:$_STAGE_LOCAL/share/pkgconfig:$_RPMS/lib64/pkgconfig:$_RPMS/lib/pkgconfig:$_RPMS/share/pkgconfig:$_TOOLS/lib64/pkgconfig:$_TOOLS/share/pkgconfig${PKG_CONFIG_PATH:+:$PKG_CONFIG_PATH}"
export XDG_DATA_DIRS="$_STAGE/share:$_STAGE_LOCAL/share:$_RPMS/share:$_TOOLS/share:${XDG_DATA_DIRS:-/usr/local/share:/usr/share}"
export XDG_CONFIG_DIRS="$_STAGE/etc/xdg:$_STAGE_LOCAL/etc/xdg:$_RPMS/etc/xdg:${XDG_CONFIG_DIRS:-/etc/xdg}"
export GSETTINGS_SCHEMA_DIR="$_STAGE/share/glib-2.0/schemas:$_STAGE_LOCAL/share/glib-2.0/schemas${GSETTINGS_SCHEMA_DIR:+:$GSETTINGS_SCHEMA_DIR}"
export GI_TYPELIB_PATH="$_STAGE/lib64/girepository-1.0:$_STAGE/lib/girepository-1.0:$_STAGE_LOCAL/lib64/girepository-1.0:$_STAGE_LOCAL/lib/girepository-1.0:$_RPMS/lib64/girepository-1.0:$_RPMS/lib/girepository-1.0${GI_TYPELIB_PATH:+:$GI_TYPELIB_PATH}"
