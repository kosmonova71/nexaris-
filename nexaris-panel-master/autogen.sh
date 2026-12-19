#!/bin/sh
# Run this to generate all the initial makefiles, etc.

srcdir=`dirname $0`
test -z "$srcdir" && srcdir=.

PKG_NAME="nexaris-panel"

(test -f $srcdir/configure.ac) || {
    echo -n "**Error**: Directory "\`$srcdir\'" does not look like the"
    echo " top-level $PKG_NAME directory"
    exit 1
}

cd $srcdir

# gettext template for po/Makefile.in (AM_GNU_GETTEXT)
if command -v autopoint >/dev/null 2>&1; then
    autopoint --force --copy
fi

# gtk-doc macros and build rules (needed by configure.ac)
if command -v gtkdocize >/dev/null 2>&1; then
    gtkdocize --copy
fi

# yelp-tools provides yelp.m4 in the system aclocal dir (YELP_HELP_INIT)

autoreconf --verbose --force --install || exit 1

if test -z "$NOCONFIGURE"; then
    echo "Running ./configure $@ ..."
    ./configure "$@" || exit 1
fi
