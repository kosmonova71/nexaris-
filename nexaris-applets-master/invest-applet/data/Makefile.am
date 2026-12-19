SUBDIRS = art

# ******************************************************************************
# Panel stuff
# ******************************************************************************
appletdir       = $(datadir)/nexaris--panel/applets

# ******************************************************************************
# GSettings schemas
# ******************************************************************************
gschema_in_files = org.nexaris-.panel.applet.invest.gschema.xml.in
gsettings_SCHEMAS = $(gschema_in_files:.xml.in=.xml)
@GSETTINGS_RULES@

# ******************************************************************************
# Misc data
# ******************************************************************************

investbindir = $(libdir)/invest-applet

service_in_files = org.nexaris-.panel.applet.InvestAppletFactory.service.in

# ******************************************************************************
# Build rules
# ******************************************************************************

CLEANFILES = \
	$(gsettings_SCHEMAS) \
	*.gschema.valid

EXTRA_DIST = \
	org.nexaris-.applets.InvestApplet.nexaris--panel-applet.in.in \
	$(service_in_files) \
	$(gschema_in_files)

-include $(top_srcdir)/git.mk
