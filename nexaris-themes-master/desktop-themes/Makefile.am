SUBDIRS = \
	BlackNexaris \
	BlackNexaris-border \
	BlueMenta-border \
	BlueMenta \
	BlueMenta-dark \
	Blue-Submarine \
	Blue-Submarine-border \
	ContrastHigh \
	GreenLaguna \
	GreenLaguna-border \
	Green-Submarine \
	Green-Submarine-border \
	HighContrastInverse \
	Menta \
	Menta-border \
	NexarisEmber \
	TraditionalGreen \
	TraditionalOk \
	YaruOk \
	YaruGreen

themesdir = $(datadir)/themes
gtk4_theme_files = $(shell cd $(srcdir) && find . -type f \( -path '*/gtk-4.0/*' -o -path '*/gtk-3.0/nexaris-lightdm.css' \) -print)
nobase_dist_themes_DATA = $(gtk4_theme_files)

gdm_extensiondir = $(datadir)/gnome-shell/extensions/nexaris-gdm-theme@nexaris
gdm_extension_DATA = \
	gdm/metadata.json \
	gdm/extension.js \
	gdm/stylesheet.css

dist_doc_DATA = gdm/README.md

