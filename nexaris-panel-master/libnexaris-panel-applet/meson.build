libnexaris_panel_applet_inc = include_directories('.')

glib_mkenums = find_program('glib-mkenums')

# generated marshallers
libnexaris_panel_applet_marshal = gnome.genmarshal('nexaris-panel-applet-marshal',
  sources: 'nexaris-panel-applet-marshal.list',
  prefix: 'nexaris_panel_applet_marshal',
)

# generated enumerations
nexaris_panel_applet_enum_headers = files('nexaris-panel-applet.h')

libnexaris_panel_applet_enums_h = custom_target('nexaris-panel-applet-enums.h',
  input: nexaris_panel_applet_enum_headers,
  output: 'nexaris-panel-applet-enums.h',
  install: true,
  install_dir: join_paths(get_option('includedir'),
    'nexaris-panel-@0@/libnexaris-panel-applet'.format(nexaris_panel_api_version)),
  command: [
    glib_mkenums,
    '--fhead', '#ifndef __Nexaris_PANEL_APPLET_ENUMS_H__\n#define __Nexaris_PANEL_APPLET_ENUMS_H__\n\n#ifdef __cplusplus\nextern "C" {\n#endif\n\n',
    '--ftail', '#ifdef __cplusplus\n}\n#endif\n\n#endif /* __Nexaris_PANEL_APPLET_ENUMS_H__ */\n',
    '--fprod', '\n/* --- @filename@ --- */',
    '--eprod', '#define PANEL_TYPE_@ENUMNAME@ @enum_name@_get_type()\nGType @enum_name@_get_type (void);\n',
    '--output', '@OUTPUT@',
    '@INPUT@',
  ],
)

libnexaris_panel_applet_enums_c = custom_target('nexaris-panel-applet-enums.c',
  input: nexaris_panel_applet_enum_headers,
  output: 'nexaris-panel-applet-enums.c',
  command: [
    glib_mkenums,
    '--fhead', '#include <glib-object.h>\n#include "nexaris-panel-applet-enums.h"\n',
    '--fprod', '\n/* enumerations from "@filename@" */\n#include "@filename@"\n',
    '--vhead', 'static const G@Type@Value _@enum_name@_values[] = {',
    '--vprod', '  { @VALUENAME@, "@VALUENAME@", "@valuenick@" },',
    '--vtail', '  { 0, NULL, NULL }\n};\n\n',
    '--vtail', 'GType\n@enum_name@_get_type (void)\n{\n',
    '--vtail', '  static GType type = 0;\n\n',
    '--vtail', '  if (!type)\n',
    '--vtail', '    type = g_@type@_register_static ("@EnumName@", _@enum_name@_values);\n\n',
    '--vtail', '  return type;\n}\n\n',
    '--output', '@OUTPUT@',
    '@INPUT@',
  ],
)