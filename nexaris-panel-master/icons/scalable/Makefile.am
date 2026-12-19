size = scalable

iconsdir = $(datadir)/icons/hicolor/$(size)/apps

icons_DATA =					\
	nexaris-panel-clock.svg			\
	nexaris-panel-drawer.svg			\
	nexaris-panel-fish.svg			\
	nexaris-panel-force-quit.svg		\
	nexaris-panel-launcher.svg		\
	nexaris-panel-notification-area.svg	\
	nexaris-panel-separator.svg		\
	nexaris-panel.svg				\
	nexaris-panel-window-list.svg		\
	nexaris-panel-window-menu.svg		\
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
	$(icons_DATA)

-include $(top_srcdir)/git.mk
