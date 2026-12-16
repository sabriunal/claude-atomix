app_sources = [
    'atomix-application.c', 'atomix-application.h',
    'main.c',
    'atomix-window.c', 'atomix-window.h',
    'game.c', 'game.h',
    'board-gtk.c', 'board-gtk.h', 'board-private.h',
    'board-animation.c', 'board-selector.c',
    'undo.c', 'undo.h',
    'goal.c', 'goal.h',
    'goal-view.c', 'goal-view.h',
    'clock.c', 'clock.h',
    'scale-bin.c', 'scale-bin.h',
    'scaled-paintable.c', 'scaled-paintable.h',
    resources,
]

app_c_flags = [
  '-DPKGDATADIR="@0@"'.format(pkgdatadir),
  '-DGNOMELOCALEDIR="@0@"'.format(localedir),
  '-DGETTEXT_PACKAGE="@0@"'.format(meson.project_name()),
]

library_sources = [
    'tile.c','tile.h',
    'xml-util.c','xml-util.h',
    'theme.c','theme.h','theme-private.h',
    'theme-manager.c','theme-manager.h',
    'level.c','level.h','level-private.h',
    'level-manager.c','level-manager.h',
    'canvas_helper.c','canvas_helper.h',
    'playfield.c','playfield.h',
]

app_dependencies = [
    gtk_dep,
    adw_dep,
    glib_dep,
    gee_dep,
    gdk_pixbuf_dep,
    rsvg_dep,
    libgnome_games_support_dep,
    libm_dep,
]

atomix_lib = static_library('atomix', library_sources,
    install: false,
    dependencies: app_dependencies,
    include_directories: config_h_inc,
    c_args: app_c_flags,
)

executable(meson.project_name(), app_sources,
    dependencies: app_dependencies,
    link_with: atomix_lib,
    include_directories: config_h_inc,
    c_args: app_c_flags,
    install: true,
)

playfield_test = executable('pf-test', 'pf-test.c',
    dependencies: app_dependencies,
    link_with: atomix_lib,
    include_directories: config_h_inc,
    c_args: app_c_flags,
    install: false,
)
test('playfield', playfield_test)
