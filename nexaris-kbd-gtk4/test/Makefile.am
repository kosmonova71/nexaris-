noinst_PROGRAMS = nexariskbd-indicator-test \
                  nexariskbd-keyboard-drawing-test \
                  nexariskbd-status-test

common_CFLAGS = $(WARN_CFLAGS) -I$(top_srcdir) -Wall \
	$(GTK_CFLAGS) \
	$(LIBXKLAVIER_CFLAGS) \
	-DNexarisLOCALEDIR="\"$(datadir)/locale\""

common_LDFLAGS = $(GTK_LIBS) \
	$(LIBXKLAVIER_LIBS) \
	$(top_builddir)/libnexaris-kbd/libnexaris-kbd.la	\
	$(top_builddir)/libnexaris-kbd/libnexaris-kbdui.la

nexariskbd_indicator_test_CFLAGS=$(common_CFLAGS)

nexariskbd_indicator_test_LDFLAGS=$(common_LDFLAGS)

nexariskbd_keyboard_drawing_test_CFLAGS=$(common_CFLAGS)

nexariskbd_keyboard_drawing_test_LDFLAGS=$(common_LDFLAGS)

nexariskbd_status_test_CFLAGS=$(common_CFLAGS)

nexariskbd_status_test_LDFLAGS=$(common_LDFLAGS)

-include $(top_srcdir)/git.mk
