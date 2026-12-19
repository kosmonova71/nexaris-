size = 22x22

iconsdir = $(datadir)/icons/hicolor/$(size)/apps

icons_DATA =					\
	nexaris-panel-clock.png			\
	nexaris-panel-drawer.png			\
	nexaris-panel-fish.png			\
	nexaris-panel-force-quit.png		\
	nexaris-panel-launcher.png		\
	nexaris-panel-notification-area.png	\
	nexaris-panel-separator.png		\
	nexaris-panel.png				\
	nexaris-panel-window-list.png		\
	nexaris-panel-window-menu.png		\
	nexaris-panel-workspace-switcher.png

icons_SOURCE =					\
	nexaris-panel-clock.svg			\
	nexaris-panel-drawer.svg			\
	nexaris-panel-fish.xcf.bz2		\
	nexaris-panel-force-quit.xcf.bz2		\
	nexaris-panel-launcher.svg		\
	nexaris-panel-notification-area.svg	\
	nexaris-panel-separator.svg		\
	nexaris-panel.svg				\
	nexaris-panel-window-list.xcf.bz2		\
	nexaris-panel-window-menu.xcf.bz2		\
	nexaris-panel-workspace-switcher.svg

gtk_update_icon_cache = gtk-update-icon-cache -f -t $(datadir)/icons/hicolor

install-data-hook: update-icon-cache
uninstall-hook: update-icon-cache
update-icon-cache:
	@-if test -z "$(DESTDIR)"; then \
		echo "Updating Gtk icon cache."; \
		$(gtk_update_icon_cache); \
	else \
		echo "*** Icon cache not updated. After (un)install, run this:"; \
		echo "***   $(gtk_update_icon_cache)"; \
	fi

EXTRA_DIST =		\
	$(icons_DATA)	\
	$(icons_SOURCE)

-include $(top_srcdir)/git.mk
