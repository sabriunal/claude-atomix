# Level files
levels = [
          'aceticacid.atomix.xml',
          'acetone.atomix.xml',
          'butanol.atomix.xml',
          'cyclobutane.atomix.xml',
          'dimethylether.atomix.xml',
          'ethane.atomix.xml',
          'ethanal.atomix.xml',
          'ethanol.atomix.xml',
          'ethylene.atomix.xml',
          'glycerin.atomix.xml',
          'lactic-acid.atomix.xml',
          'methanal.atomix.xml',
          'methane.atomix.xml',
          'methanol.atomix.xml',
          'propanal.atomix.xml',
          'propylene.atomix.xml',
          'pyran.atomix.xml',
          'transbutylen.atomix.xml',
          'water.atomix.xml',
         ]

# Translate level files
merged_levels = []
foreach level : levels
  merged_levels += i18n.merge_file(
    input: level + '.in',
    output: level,
    type: 'xml',
    po_dir: podir,
    data_dirs: itsdir,
  )
endforeach

# The levels and their sequence are built into the application
level_resource_xml = configuration_data()
level_resource_files = ''
foreach level : levels
  level_resource_files += '    <file preprocess="xml-stripblanks">@0@</file>\n'.format(level)
endforeach
level_resource_xml.set('files', level_resource_files)

level_resources = gnome.compile_resources('atomix-level-resources',
  configure_file(
    input: 'levels.gresource.xml.in',
    output: 'levels.gresource.xml',
    configuration: level_resource_xml,
  ),
  source_dir: [meson.current_build_dir(), meson.current_source_dir()],
  dependencies: merged_levels,
  c_name: 'atomix_levels',
)
