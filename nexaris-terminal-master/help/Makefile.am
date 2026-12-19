@YELP_HELP_RULES@

HELP_ID = nexaris-terminal
HELP_FILES =                                \
    index.page                              \
    legal.xml                               \
    nexaris-terminal-contents.page             \
    nexaris-terminal-encoding.page             \
    nexaris-terminal-first-start.page          \
    nexaris-terminal-introduction.page         \
    nexaris-terminal-manage-profiles.page      \
    nexaris-terminal-more-windows.page         \
    nexaris-terminal-prefs-colors.page         \
    nexaris-terminal-prefs-compatibility.page  \
    nexaris-terminal-prefs-effects.page        \
    nexaris-terminal-prefs-general.page        \
    nexaris-terminal-prefs-scrolling.page      \
    nexaris-terminal-prefs-title.page          \
    nexaris-terminal-profiles.page             \
    nexaris-terminal-reset.page                \
    nexaris-terminal-resize.page               \
    nexaris-terminal-shortcuts.page            \
    nexaris-terminal-tabs.page                 \
    nexaris-terminal-title.page                \
    nexaris-terminal-to-start.page             \
    nexaris-terminal-windows.page

HELP_MEDIA = figures/nexaris-terminal-default.png \
             figures/nexaris-terminal-tabbed.png 
#	      figures/terminal-window.png   This image is not used.

# Add linguas to be ignored, e.g. IGNORE_HELP_LINGUAS = ca de es fr
IGNORE_HELP_LINGUAS =
HELP_LINGUAS = $(if $(IGNORE_HELP_LINGUAS), \
	$(filter-out $(IGNORE_HELP_LINGUAS),$(subst /,,$(dir $(wildcard */*.po)))), \
	$(subst /,,$(dir $(wildcard */*.po))) )

-include $(top_srcdir)/git.mk
