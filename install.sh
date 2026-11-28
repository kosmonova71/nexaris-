#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
PREFIX="/usr"
BUILD_TYPE="release"
NO_TESTS=false
DRY_RUN=false
WITH_DOCUMENTATION=false

usage() {
    cat <<'EOF'
Usage: ./install.sh [options]

Builds and installs the local MATE desktop projects in dependency order.

Options:
  --prefix PATH          Installation prefix (default: /usr)
  --buildtype TYPE       Meson build type: debug, debugoptimized, release,
                         plain, or minsize (default: release)
  --with-documentation   Build GTK-Doc documentation where supported
  --no-tests             Skip Meson test suites after each build
  --dry-run              Print commands without building or installing
  -h, --help             Show this help

Examples:
  sudo ./install.sh
  sudo ./install.sh --prefix=/opt/mate-gtk4 --buildtype=debugoptimized
EOF
}

log() {
    printf '\n==> %s\n' "$*"
}

fail() {
    printf 'ERROR: %s\n' "$*" >&2
    exit 1
}

run() {
    if [[ "$DRY_RUN" == true ]]; then
        printf '  %q' "$@"
        printf '\n'
    else
        "$@"
    fi
}

while (($#)); do
    case "$1" in
        --prefix)
            (($# >= 2)) || fail "--prefix requires a path"
            PREFIX="$2"
            shift 2
            ;;
        --prefix=*)
            PREFIX="${1#*=}"
            shift
            ;;
        --buildtype)
            (($# >= 2)) || fail "--buildtype requires a value"
            BUILD_TYPE="$2"
            shift 2
            ;;
        --buildtype=*)
            BUILD_TYPE="${1#*=}"
            shift
            ;;
        --with-documentation)
            WITH_DOCUMENTATION=true
            shift
            ;;
        --no-tests)
            NO_TESTS=true
            shift
            ;;
        --dry-run)
            DRY_RUN=true
            shift
            ;;
        -h|--help)
            usage
            exit 0
            ;;
        *)
            fail "Unknown option: $1"
            ;;
    esac
done

case "$BUILD_TYPE" in
    debug|debugoptimized|release|plain|minsize) ;;
    *) fail "Invalid build type: $BUILD_TYPE" ;;
esac

[[ "$PREFIX" == /* ]] || fail "Installation prefix must be an absolute path"

if [[ "$DRY_RUN" != true ]] && [[ "$(id -u)" -ne 0 ]]; then
    # Allow unprivileged staged installs into a user-writable prefix.
    if [[ -d "$(dirname -- "$PREFIX")" || "$PREFIX" == /* ]] &&
       [[ -w "$(dirname -- "$PREFIX")" ]]; then
        :
    elif ! command -v sudo >/dev/null 2>&1; then
        fail "Installing outside a user prefix requires root; install sudo or use sudo directly"
    else
        exec sudo "$0" "$@"
    fi
fi

require_command() {
    command -v "$1" >/dev/null 2>&1 || fail "Required command not found: $1"
}

check_meson_project() {
    [[ -f "$1/meson.build" ]]
}

meson_options() {
    local directory="$1"
    local project
    project="$(basename "$directory")"
    local gtk_doc_opt=disabled
    if [[ "$WITH_DOCUMENTATION" == true ]]; then
        gtk_doc_opt=enabled
    fi
    local -a options=(
        --prefix="$PREFIX"
        --buildtype="$BUILD_TYPE"
    )

    case "$project" in
        libwnck-gtk4)
            options+=(
                -Dgtk_doc="$WITH_DOCUMENTATION"
                -Dintrospection=disabled
                -Ddeprecation_flags=true
                -Dinstall_tools=false
            )
            ;;
        libmateweather-gtk4)
            ;;
        mate-desktop-master)
            options+=(
                -Dgtk-doc="$WITH_DOCUMENTATION"
                -Dintrospection=false
                -Denable-deprecation-flags=true
                -Dlibadapta-theme=true
                -Dstartup-notification=enabled
                -Dsystemd=enabled
            )
            ;;
        mate-menus)
            options+=(
                -Dintrospection=false
                -Dvapi=false
                -Dcollection=false
                -Dtests=false
            )
            ;;
        mate-panel-master)
            options+=(
                -Dgtk-doc="$gtk_doc_opt"
                -Dhelp=disabled
                -Dintrospection=disabled
                -Denable-deprecation-flags=true
                -Dcompile-warnings=yes
                -Denable-debug=disabled
                -Denable-x11=enabled
                -Denable-wayland=auto
                -Denable-eds=disabled
                -Din-process-applets=all
            )
            ;;
        mate-session-manager-master)
            options+=(
                -Denable-deprecation-flags=true
                -Dstartup-notification=enabled
                -Dsystemd=enabled
            )
            ;;
        marco-master)
            options+=(
                -Dsm=true
                -Dstartup-notification=true
            )
            ;;
        mate-terminal-master)
            options+=(
                -Dskey=false
                -Dsm=false
            )
            ;;
        *)
            fail "No Meson option mapping for project: $project"
            ;;
    esac

    printf '%s\n' "${options[@]}"
}

configure_meson_project() {
    local directory="$1"
    local build_dir="$2"
    shift 2
    local -a command=(meson setup "$build_dir" "$directory" --wipe)
    while IFS= read -r option; do
        command+=("$option")
    done < <(meson_options "$directory")
    command+=("$@")
    run "${command[@]}"
}

build_meson_project() {
    local directory="$1"
    local build_dir="$2"
    log "Building $(basename "$directory")"
    run meson compile -C "$build_dir"
    if [[ "$NO_TESTS" == false ]]; then
        run meson test -C "$build_dir" --print-errorlogs
    fi
    run meson install -C "$build_dir"
}

build_autotools_project() {
    local directory="$1"
    shift
    log "Building $(basename "$directory")"
    (
        cd "$directory"
        if [[ ! -x ./autogen.sh ]]; then
            fail "Missing executable autogen.sh in $directory"
        fi
        run ./autogen.sh "--prefix=$PREFIX" "$@"
        run make -j"$(nproc)"
        if [[ "$NO_TESTS" == false ]]; then
            run make check
        fi
        run make install
    )
}

build_project() {
    local directory="$1"
    shift
    local build_dir="$directory/builddir_installer"

    if ! [[ -d "$directory" ]]; then
        fail "Project directory not found: $directory"
    fi

    if check_meson_project "$directory"; then
        configure_meson_project "$directory" "$build_dir" "$@"
        build_meson_project "$directory" "$build_dir"
    elif [[ -x "$directory/autogen.sh" ]]; then
        build_autotools_project "$directory" "$@"
    else
        fail "Unsupported build system in $directory"
    fi
}

# Keep shared-library lookups usable by Python-based install scripts.
export LD_LIBRARY_PATH="$PREFIX/lib64:$PREFIX/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export PKG_CONFIG_PATH="$PREFIX/lib/pkgconfig:$PREFIX/lib64/pkgconfig:$PREFIX/share/pkgconfig${PKG_CONFIG_PATH:+:$PKG_CONFIG_PATH}"
# Vendored dependency packages unpacked under local-rpms/ (e.g. libsoup3
# -devel, wayfire) must be visible to meson/pkg-config during builds.
if [[ -d "$SCRIPT_DIR/local-rpms/usr/lib64/pkgconfig" ]]; then
    export PKG_CONFIG_PATH="$SCRIPT_DIR/local-rpms/usr/lib64/pkgconfig:$SCRIPT_DIR/local-rpms/usr/lib/pkgconfig:$SCRIPT_DIR/local-rpms/usr/share/pkgconfig:$PKG_CONFIG_PATH"
fi
if [[ -d "$SCRIPT_DIR/local-tools/lib64/pkgconfig" ]]; then
    export PKG_CONFIG_PATH="$SCRIPT_DIR/local-tools/lib64/pkgconfig:$SCRIPT_DIR/local-tools/share/pkgconfig:$PKG_CONFIG_PATH"
fi

log "Installing build tools and MATE dependencies with dnf"
# shellcheck disable=SC2206
packages=(
    autoconf-archive
    automake
    cairo-gobject-devel
    dconf-devel
    desktop-file-utils
    gcc
    gcc-c++
    git
    gobject-introspection-devel
    gtk-layer-shell-devel
    gtk4-devel
    iso-codes-devel
    itstool
    libayatana-appindicator-gtk3-devel
    libSM-devel
    libcanberra-devel
    libexif-devel
    libmatekbd-devel
    libmatemixer-devel
    libnotify-devel
    libsecret-devel
    libselinux-devel
    startup-notification-devel
    libX11-devel
    libXdamage-devel
    libXext-devel
    libXinerama-devel
    libXrandr-devel
    libXtst-devel
    make
    mate-common
    meson
    ninja-build
    pkgconf-pkg-config
    polkit-devel
    pulseaudio-libs-devel
    python3
    redhat-rpm-config
    vte291-devel
    wayland-devel
    wayland-protocols-devel
    xorg-x11-proto-devel
)

if [[ "$(id -u)" -eq 0 ]]; then
    if [[ "$DRY_RUN" == true ]]; then
        printf '  dnf install -y %s\n' "${packages[*]}"
    else
        run dnf install -y "${packages[@]}"
    fi
else
    log "Skipping dnf dependency install (not root); using existing system packages"
fi
require_command meson
require_command ninja
require_command make
require_command pkg-config

# Components are ordered by dependency. GTK4-specific forks are used where the
# classic source tree has not yet been ported.
projects=(
    "libwnck-gtk4"
    "libmateweather-gtk4"
    "mate-desktop-master"
    "mate-menus"
    "mate-panel-master"
    "mate-session-manager-master"
    "mate-settings-daemon-master"
    "marco-master"
    "caja-master"
    "mate-terminal-master"
)

log "Configuring and building ${#projects[@]} local projects"
for project in "${projects[@]}"; do
    directory="$SCRIPT_DIR/$project"
    log "Preparing $project"
    build_project "$directory"
done

log "Refreshing desktop database and icon cache"
if command -v update-desktop-database >/dev/null 2>&1; then
    run update-desktop-database "$PREFIX/share/applications"
fi
if command -v gtk-update-icon-cache >/dev/null 2>&1; then
    run gtk-update-icon-cache -f -t "$PREFIX/share/icons/hicolor"
fi

log "Installation complete"
cat <<EOF
MATE components were installed under $PREFIX.
To use the locally built session, select the MATE session at the display
manager or start it with your preferred session launcher.
EOF
