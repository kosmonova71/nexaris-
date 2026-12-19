#!/usr/bin/bash

set -eo pipefail

# Use grouped output messages
infobegin() {
	echo "::group::${1}"
}
infoend() {
	echo "::endgroup::"
}

# Required packages on Fedora
requires=(
	ccache # Use ccache to speed up build
)

# https://src.fedoraproject.org/cgit/rpms/nexaris-notification-daemon.git
requires+=(
	autoconf-archive
	desktop-file-utils
	file
	git
	libcanberra-devel
	libnotify-devel
	libwnck3-devel
	libxml2-devel
	make
	nexaris-common
	nexaris-desktop-devel
	nexaris-panel-devel
)

infobegin "Update system"
dnf update -y
infoend

infobegin "Install dependency packages"
dnf install -y ${requires[@]}
infoend
