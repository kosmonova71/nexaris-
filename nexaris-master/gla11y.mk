GLA11Y_OUTPUT = ui-a11y.err
GLA11Y_SUPPR  = ui-a11y.suppr
GLA11Y_FALSE  = ui-a11y.false

a11y_verbose = $(a11y_verbose_@AM_V@)
a11y_verbose_ = $(a11y_verbose_@AM_DEFAULT_V@)
a11y_verbose_0 = @echo "  A11Y    " $@;
a11y_verbose_1 = 


# gla11y is the nexaris-common GTK3 UI-XML accessibility checker.  It is not
# available for the GTK4 port (the GtkUIManager layer is stubbed anyway),
# so skip the check when the tool was not found.
all-local: $(GLA11Y_OUTPUT)
$(GLA11Y_OUTPUT): $(ui_files)
	@if test -n "$(GLA11Y)"; then \
		$(a11y_verbose) $(GLA11Y) -P $(srcdir)/ -f $(srcdir)/$(GLA11Y_FALSE) -s $(srcdir)/$(GLA11Y_SUPPR) -o $@ $(ui_files:%=$(srcdir)/%); \
	else \
		touch $@; \
	fi

clean-local: clean-local-check
clean-local-check:
	-rm -f $(GLA11Y_OUTPUT)

.PHONY: clean-local-check
