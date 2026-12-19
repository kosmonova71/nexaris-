size = 256x256

iconsdir = $(datadir)/icons/hicolor/$(size)/apps

icons_DATA =					\
	nexaris-panel-clock.png			\
	nexaris-panel-drawer.png			\
	nexaris-panel-fish.png			\
	nexaris-panel-force-quit.png		\
	nexaris-panel-launcher.png			\
	nexaris-panel-notification-area.png	\
	nexaris-panel.png				\
	nexaris-panel-separator.png		\
	nexaris-panel-window-list.png		\
	nexaris-panel-window-menu.png		\
	nexaris-panel-workspace-switcher.png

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
