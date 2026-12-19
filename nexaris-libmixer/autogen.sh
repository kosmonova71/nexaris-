#!/bin/sh
# Run this to generate all the initial makefiles, etc.

srcdir=`dirname $0`
test -z "$srcdir" && srcdir=.

PKG_NAME="libnexaris-mixer"

(test -f $srcdir/configure.ac) || {
    echo -n "**Error**: Directory "\`$srcdir\'" does not look like the"
    echo " top-level $PKG_NAME directory"
    exit 1
}

# Resolve nexaris-autogen location
# Priority: nexaris-common-master macros dir > current directory > PATH
AUTOGEN_SCRIPT="nexaris-autogen"

# Try nexaris-common master directory first (most reliable)
if [ -f "../nexaris-common-master/macros/$AUTOGEN_SCRIPT" ]; then
    . "../nexaris-common-master/macros/$AUTOGEN_SCRIPT"
# Try current directory
elif [ -x "./$AUTOGEN_SCRIPT" ]; then
    . "./$AUTOGEN_SCRIPT"
# Try PATH (including ~/.local/bin)
else
    if which "$AUTOGEN_SCRIPT" >/dev/null 2>&1; then
        . "$(which "$AUTOGEN_SCRIPT")"
    else
        echo "You need to install nexaris-common from the Nexaris Git"
        exit 1
    fi
fi

REQUIRED_AUTOMAKE_VERSION=1.9
REQUIRED_INTLTOOL_VERSION=0.35
REQUIRED_GTK_DOC_VERSION=1.9
USE_COMMON_DOC_BUILD=yes
