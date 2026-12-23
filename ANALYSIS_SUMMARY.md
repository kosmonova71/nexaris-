# Nexaris GTK4 Porting - Worst Issues Analysis

## Summary of Worst Issues

Based on thorough analysis of GTK4_Porting_Status.md, TODOs_Audit.md, and capplet porting plans:

### 1. 6 unported capplets in nexaris-control-center (HIGH priority)
Per the Priority Matrix: `[in-progress] Nexariscontrol-center 6 unported capplets`

**Unported capplets:**
- **about-me**: Medium complexity - GtkAboutDialog UI update, .ui property migration
- **accessibility**: High complexity - X11-specific code needs rewriting (GdkScreen → GdkDisplay/GdkMonitor, clipboard protocol migration)
- **default-applications**: Medium complexity - GtkRecentManager API updates, .ui property stripping
- **network**: High complexity - StatusIcon → MsdStatusIcon pattern, .ui migration, NetworkManager D-Bus integration
- **system-info**: Moderate complexity - GdkScreen migration, GtkStatusIcon → MsdStatusIcon, .ui updates
- **typing-break**: Deleted entirely (never wired into build)

**Ported capplets (5/12):** appearance, display, keybindings, keyboard, mouse + shell

### 2. time-admin capplet (Priority #1 - lowest hanging fruit)
- .ui file already GTK4-ready: notes confirm "removed GTK3 properties (can-focus, visible, receives_default, use_underline, homogeneous, label_xalign, frame shadow) dropped"
- Header uses `G_DECLARE_DERIVABLE_TYPE` (GTK4 pattern)
- Porting plan says: "Can reuse libNexarisweather location widgets (already in progress)"
- Main remaining work: GdkPixbuf→GdkTexture conversion (grep found no GdkPixbuf usages - may already be complete)

### 3. Nexarispanel dependency resolution
- Final Summary: "Resolve Nexarisd esktop dependency for Nexarispanel - either install built library or make fully optional"

## Recommended Action Plan

### Phase 1 - Immediate (Highest Impact)
1. Complete time-admin capplet port - .ui already GTK4-ready, reuse libNexarisweather widgets
2. Port system-info capplet - moderate complexity, reuses common patterns

### Phase 2 - High Priority
3. Port about-me capplet - Medium complexity, GtkAboutDialog UI update
4. Address accessibility capplet - High complexity, X11-specific code rewriting

### Phase 3 - Remaining
5. Port default-applications capplet - Medium complexity
6. Port network capplet - High complexity, StatusIcon + D-Bus
7. Resolve Nexarispanel dependency - install built library or make fully optional

### Key Success Criteria
- All capplets compile with `-Denable-deprecation-flags=true` → zero warnings
- All capplets link against `libgtk-4.so.1`
- All capplets runtime-verified in headless wayfire session
- No GDK/X11-only code without `#ifdef` guards
- All `.ui` files GTK4-compatible (no GTK3-only properties)
- `meson test` passes for Nexariscontrol-center