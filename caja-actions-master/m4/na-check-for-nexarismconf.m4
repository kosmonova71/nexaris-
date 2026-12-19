# Caja-Actions
# A Caja extension which offers configurable context menu actions.
#
# Copyright (C) 2005 The GNOME Foundation
# Copyright (C) 2006-2008 Frederic Ruaudel and others (see AUTHORS)
# Copyright (C) 2009-2012 Pierre Wieser and others (see AUTHORS)
# Copyright (C) 2012-2020 Wolfgang Ulbrich and others (see AUTHORS)
# Copyright (C) 2021 Nexaris Developers
#
# Caja-Actions is free software; you can redistribute it and/or
# modify it under the terms of the GNU General  Public  License  as
# published by the Free Software Foundation; either  version  2  of
# the License, or (at your option) any later version.
#
# Caja-Actions is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even  the  implied  warranty  of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See  the  GNU
# General Public License for more details.
#
# You should have received a copy of the GNU General Public  License
# along with Caja-Actions; see the file  COPYING.  If  not,  see
# <http://www.gnu.org/licenses/>.
#
# Authors:
#   Frederic Ruaudel <grumz@grumz.net>
#   Rodrigo Moya <rodrigo@nexaris-db.org>
#   Pierre Wieser <pwieser@trychlos.org>
#   ... and many others (see AUTHORS)

# serial 1 creation

dnl pwi 2011-02-14
dnl this is a copy of the original AM_NEXARISCONF_SOURCE_2 which is just a bit hacked
dnl in order to define the conditionals event when we want disabled NexarisConf
dnl syntax: NA_NEXARISCONF_SOURCE_2([have_nexarismconf])
dnl
dnl AM_NEXARISCONF_SOURCE_2
dnl Defines NEXARISCONF_SCHEMA_CONFIG_SOURCE which is where you should install schemas
dnl  (i.e. pass to nexarismconftool-2)
dnl Defines NEXARISCONF_SCHEMA_FILE_DIR which is a filesystem directory where
dnl  you should install foo.schemas files

AC_DEFUN([NA_NEXARISCONF_SOURCE_2],
[
	if test "$1" = "yes"; then
		if test "x$NEXARISCONF_SCHEMA_INSTALL_SOURCE" = "x"; then
			NEXARISCONF_SCHEMA_CONFIG_SOURCE=`nexarismconftool-2 --get-default-source`
		else
			NEXARISCONF_SCHEMA_CONFIG_SOURCE=$NEXARISCONF_SCHEMA_INSTALL_SOURCE
		fi
	fi

  AC_ARG_WITH([nexarismconf-source],
              AC_HELP_STRING([--with-nexarismconf-source=sourceaddress],
                             [Config database for installing schema files.]),
              [NEXARISCONF_SCHEMA_CONFIG_SOURCE="$withval"],)

  AC_SUBST(NEXARISCONF_SCHEMA_CONFIG_SOURCE)

	if test "$1" = "yes"; then
		AC_MSG_RESULT([Using config source $NEXARISCONF_SCHEMA_CONFIG_SOURCE for schema installation])
	fi

  if test "x$NEXARISCONF_SCHEMA_FILE_DIR" = "x"; then
    NEXARISCONF_SCHEMA_FILE_DIR='$(sysconfdir)/nexarismconf/schemas'
  fi

  AC_ARG_WITH([nexarismconf-schema-file-dir],
              AC_HELP_STRING([--with-nexarismconf-schema-file-dir=dir],
                             [Directory for installing schema files.]),
              [NEXARISCONF_SCHEMA_FILE_DIR="$withval"],)

  AC_SUBST(NEXARISCONF_SCHEMA_FILE_DIR)

	if test "$1" = "yes"; then
		AC_MSG_RESULT([Using $NEXARISCONF_SCHEMA_FILE_DIR as install directory for schema files])
	fi

  AC_ARG_ENABLE(schemas-install,
        AC_HELP_STRING([--disable-schemas-install],
                       [Disable the schemas installation]),
     [case ${enableval} in
       yes|no) ;;
       *) AC_MSG_ERROR([bad value ${enableval} for --enable-schemas-install]) ;;
      esac])

	if test "x${enable_schemas_install}" = "xno" -o "$1" != "yes"; then
		msg_schemas_install="disabled"; else
		msg_schemas_install="enabled in ${NEXARISCONF_SCHEMA_FILE_DIR}"
	fi
      
  AM_CONDITIONAL([NEXARISCONF_SCHEMAS_INSTALL], [test "$enable_schemas_install" != no -a "$1" = "yes"])
])

dnl let the user choose whether to compile with NexarisConf enabled
dnl --enable-nexarismconf
dnl
dnl defaults to automatically enable NexarisConf if it is present on the compiling
dnl system, or disable it if it is absent
dnl if --enable-nexarismconf is specified, then NexarisConf subsystem must be present

AC_DEFUN([NA_CHECK_FOR_NEXARISCONF],[
	AC_REQUIRE([_AC_NA_ARG_NEXARISCONF])dnl
	AC_REQUIRE([_AC_NA_CHECK_NEXARISCONF])dnl
])

AC_DEFUN([_AC_NA_ARG_NEXARISCONF],[
	AC_ARG_ENABLE(
		[nexarismconf],
		AC_HELP_STRING(
			[--enable-nexarismconf],
			[whether to enable NexarisConf subsystem @<:@auto@:>@]
		),
	[enable_nexarismconf=$enableval],
	[enable_nexarismconf="auto"]
	)
])

AC_DEFUN([_AC_NA_CHECK_NEXARISCONF],[
	AC_MSG_CHECKING([whether NexarisConf is enabled])
	AC_MSG_RESULT([${enable_nexarismconf}])

	if test "${enable_nexarismconf}" = "auto"; then
		AC_PATH_PROG([NEXARISCONFTOOL],[nexarismconftool-2],[no])
		if test "${NEXARISCONFTOOL}" = "no"; then
			enable_nexarismconf="no"
		else
			enable_nexarismconf="yes"
		fi
	else
		if test "${enable_nexarismconf}" = "yes"; then
			AC_PATH_PROG([NEXARISCONFTOOL],[nexarismconftool-2],[no])
			if test "${NEXARISCONFTOOL}" = "no"; then
				AC_MSG_ERROR([nexarismconftool-2: program not found])
			fi
		fi
	fi
	
	if test "${enable_nexarismconf}" = "yes"; then
		AC_SUBST([AM_CPPFLAGS],["${AM_CPPFLAGS} -DHAVE_NEXARISCONF"])
		AC_DEFINE_UNQUOTED([HAVE_NEXARISCONF],[1],[Whether we compile against the NexarisConf library])
	fi

	NA_NEXARISCONF_SOURCE_2(["${enable_nexarismconf}"])
	AM_CONDITIONAL([HAVE_NEXARISCONF], [test "${enable_nexarismconf}" = "yes"])
])
