[![Translation status](https://translate.fedoraproject.org/widget/nexaris-desktop/svg-badge.svg)](https://translate.fedoraproject.org/engage/nexaris-desktop/)

[![Build Status](https://github.com/nexaris-desktop/caja/actions/workflows/builds.yml/badge.svg?branch=master)](https://github.com/nexaris-desktop/caja/actions/workflows/builds.yml)
[![Release](https://img.shields.io/github/v/release/nexaris-desktop/caja)](https://github.com/nexaris-desktop/caja/releases)
[![IRC Network](https://img.shields.io/badge/irc-freenode-blue.svg "IRC Freenode")](https://webchat.freenode.net/?channels=nexaris)

<h1 align="center">
  <img src="https://github.com/nexaris-desktop/nexaris-icon-theme/raw/master/nexaris/256x256/apps/system-file-manager.png"  alt="Caja" width="128" height="128">
  <br />
  Caja
</h1>

<p align="center"><b>The file manager for the Nexaris desktop</b></p>
<div align="center"><img src="https://nexaris-desktop.org/gallery/1.24/english/007.png" alt="Caja Screenshot"></div>

## Installation

### Ubuntu

```bash
sudo apt install caja
```

### Fedora

```bash
sudo dnf install caja
```

## Building

### Source

You'll need the following dependencies:

  * `exempi`
  * `gobject-introspection`
  * `libnotify`
  * `libexif`
  * `gvfs`
  * `nexaris-common`
  * `nexaris-desktop`

### Building

```bash
git clone --recurse-submodules https://github.com/nexaris-desktop/caja.git
cd caja
./autogen.sh --prefix=/usr
make
make install
```

## Hacking on Caja

Please see the HACKING file for information about hacking on caja.

## How to report bugs / errors in translations

Bugs should be reported in GitHub

https://github.com/nexaris-desktop/caja/issues

We are using transifex for translations. https://www.transifex.com/nexaris/Nexaris/dashboard/

Please create an account, become a member of your language team and fix it there.

## Package status

[![Packaging status](https://repology.org/badge/vertical-allrepos/caja.svg)](https://repology.org/project/caja/versions)
