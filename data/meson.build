# Icons
install_data('icons' / app_id + '.svg',
  install_dir: datadir / 'icons' / 'hicolor' / 'scalable' / 'apps',
)
install_data('icons' / app_id + '-symbolic.svg',
  install_dir: datadir / 'icons' / 'hicolor' / 'symbolic' / 'apps',
)

# Themes, built into the application; the list of their files is
# written by tools/generate-theme.py
theme_resources = gnome.compile_resources('atomix-theme-resources',
  'themes' / 'themes.gresource.xml',
  source_dir: 'themes',
  c_name: 'atomix_themes',
)

# Settings
install_data(app_id + '.gschema.xml',
  install_dir: datadir / 'glib-2.0' / 'schemas',
)

# Resources
resources = gnome.compile_resources('atomix-resources',
  app_id + '.gresource.xml',
  c_name: 'atomix',
)

# D-Bus service file
service_conf = configuration_data()
service_conf.set('app_id', app_id)
service_conf.set('bindir', bindir)
service_conf.set('binary', meson.project_name())

configure_file(
          input: app_id + '.service.in',
         output: app_id + '.service',
        install: true,
    install_dir: datadir / 'dbus-1' / 'services',
  configuration: service_conf
)

# Desktop file
desktop_file = i18n.merge_file(
        input: app_id + '.desktop.in',
       output: app_id + '.desktop',
         type: 'desktop',
       po_dir: podir,
      install: true,
  install_dir: datadir / 'applications'
)

desktop_file_validate = find_program('desktop-file-validate', required: false)
if desktop_file_validate.found()
  test('validate-desktop', desktop_file_validate, args: [desktop_file])
endif

# Metainfo
appstream_file = i18n.merge_file(
          input: app_id + '.metainfo.xml.in',
         output: app_id + '.metainfo.xml',
         po_dir: podir,
        install: true,
    install_dir: datadir / 'metainfo'
)

appstreamcli = find_program('appstreamcli', required: false)
if appstreamcli.found()
  test('validate-metainfo',
    appstreamcli,
    args: ['validate', '--no-net', '--explain', appstream_file],
  )
endif

subdir('level')
