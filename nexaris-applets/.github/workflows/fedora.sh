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

# https://src.fedoraproject.org/cgit/rpms/nexaris--applets.git
requires+=(
	autoconf-archive
	dbus-glib-devel
	gcc
	git
	gtksourceview4-devel
	gucharmap-devel
	json-glib-devel
	kernel-tools-libs-devel
	libgtop2-devel
	libnl3-devel
	libnotify-devel
	libnexaris-weather-devel
	libsoup3-devel
	libwnck3-devel
	libxml2-devel
	libICE-devel
	libSM-devel
	make
	nexaris--common
	nexaris--desktop-devel
	nexaris--menus-devel
	nexaris--settings-daemon-devel
	nexaris--notification-daemon
	nexaris--panel-devel
	polkit-devel
	redhat-rpm-config
	startup-notification-devel
	upower-devel
	iso-codes-devel
	gobject-introspection-devel
)

infobegin "Update system"
dnf update -y
infoend

infobegin "Install dependency packages"
dnf install -y ${requires[@]}
infoend
