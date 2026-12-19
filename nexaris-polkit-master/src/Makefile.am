
FULL_LIBEXECDIR=$(libexecdir)

desktopdir = $(sysconfdir)/xdg/autostart
desktop_in_files = polkit-nexaris-authentication-agent-1.desktop.in
desktop_DATA = $(desktop_in_files:.desktop.in=.desktop)

polkit-nexaris-authentication-agent-1.desktop.in : polkit-nexaris-authentication-agent-1.desktop.in.in Makefile
	$(AM_V_GEN)sed \
		-e "s|\@FULL_LIBEXECDIR\@|$(FULL_LIBEXECDIR)|" \
		$< > $@

$(desktop_DATA): $(desktop_in_files)
	$(AM_V_GEN) $(MSGFMT) --desktop --template $< -d $(top_srcdir)/po -o $@

libexec_PROGRAMS = polkit-nexaris-authentication-agent-1

polkit_nexaris_authentication_agent_1_SOURCES = 						\
	polkitnexarislistener.h			polkitnexarislistener.c			\
	polkitnexarisauthenticator.h		polkitnexarisauthenticator.c		\
	polkitnexarisauthenticationdialog.h	polkitnexarisauthenticationdialog.c	\
	main.c										\
	$(BUILT_SOURCES)

polkit_nexaris_authentication_agent_1_CPPFLAGS = 		\
	-I$(top_srcdir)					\
	-DG_LOG_DOMAIN=\"polkit-nexaris-1\"		\
	-DDATADIR=\""$(pkgdatadir)"\"			\
	-DNEXARISLOCALEDIR=\""$(datadir)/locale"\"	\
	-DPOLKIT_AGENT_I_KNOW_API_IS_SUBJECT_TO_CHANGE	\
	$(AM_CPPFLAGS)

polkit_nexaris_authentication_agent_1_CFLAGS = 		\
	$(GTK_CFLAGS)					\
	$(GLIB_CFLAGS)					\
	$(POLKIT_AGENT_CFLAGS)				\
	$(POLKIT_GOBJECT_CFLAGS)			\
	$(AYATANA_APPINDICATOR_CFLAGS)			\
	$(UBUNTU_APPINDICATOR_CFLAGS)			\
	$(WARN_CFLAGS)					\
	$(AM_CFLAGS)

polkit_nexaris_authentication_agent_1_LDFLAGS = 		\
	$(AM_LDFLAGS)

polkit_nexaris_authentication_agent_1_LDADD = 		\
	$(GTK_LIBS)					\
	$(GLIB_LIBS)					\
	$(POLKIT_AGENT_LIBS)				\
	$(POLKIT_GOBJECT_LIBS)				\
	$(AYATANA_APPINDICATOR_LIBS)			\
	$(UBUNTU_APPINDICATOR_LIBS)			

EXTRA_DIST = \
	polkit-nexaris-authentication-agent-1.desktop.in \
	polkit-nexaris-authentication-agent-1.desktop.in.in

clean-local :
	rm -f *~ polkit-nexaris-authentication-agent-1.desktop polkit-nexaris-authentication-agent-1.desktop.in

-include $(top_srcdir)/git.mk
