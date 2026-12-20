dep_gtk3 = dependency('gtk+-3.0', version: '>=3.24')
dep_x11 = dependency('x11')

gtk_dependencies = dependencies + [dep_gtk3, dep_x11]
gtk_cpp_args = ['-DGTK_DISABLE_DEPRECATED']

gnome = import('gnome')

gresource = gnome.compile_resources(
  'gresource', 'desmume.gresource.xml',
)

desmume_src = [
  '../shared/avout_flac.cpp',
  '../shared/avout_pipe_base.cpp',
  '../shared/avout_x264.cpp',
  '../shared/ctrlssdl.cpp',
  '../shared/sndsdl.cpp',
  'config.cpp',
  'desmume.cpp',
  'dToolsList.cpp',
  'tools/ioregsView.cpp',
  'utilsGTK.cpp',
  'cheatsGTK.cpp',
  'main.cpp',
  gresource,
]

if get_option('lua-hud')
  dep_lua = dependency('lua5.4', required: false)
  if not dep_lua.found()
    dep_lua = dependency('lua5.3')
  endif
  gtk_dependencies += dep_lua
  gtk_cpp_args += '-DHAVE_GTK_LUA_HUD'
  desmume_src += 'lua-hud-gtk.cpp'
endif

if get_option('glx') and dep_gl.found()
  desmume_src += [
    '../shared/glx_3Demu.cpp',
  ]
elif get_option('egl') and dep_egl.found()
  desmume_src += [
    '../shared/egl_3Demu.cpp',
  ]
else
  desmume_src += [
    '../shared/sdl_3Demu.cpp',
  ]
endif

# TODO: why do we have to redeclare it here with one more fs level?
includes = include_directories(
  '../../../../src',
  '../../../../src/libretro-common/include',
  '../../../../src/frontend',
)

executable('desmume',
  desmume_src,
  dependencies: gtk_dependencies,
  include_directories: includes,
  link_with: libdesmume,
  cpp_args: gtk_cpp_args,
  install: true,
)

if get_option('lua-hud')
  hud_test = executable('test-lua-hud',
    ['tests/lua-hud.cpp', 'lua-hud-gtk.cpp', '../shared/avout_pipe_base.cpp', '../shared/avout_x264.cpp'],
    dependencies: gtk_dependencies,
    include_directories: includes,
    cpp_args: gtk_cpp_args,
    link_with: libdesmume,
    build_by_default: false,
  )
  test('gtk-lua-hud', hud_test, args: files('tests/lua-hud.lua'))
  if find_program('x264', required: false).found() and \
     find_program('ffmpeg', required: false).found() and \
     find_program('ffprobe', required: false).found()
    test('gtk-lua-hud-video', find_program('python3'),
      args: [join_paths(meson.current_source_dir(), 'tests', 'recording.py'), hud_test],
    )
  endif
endif

install_data('org.desmume.DeSmuME.desktop', install_dir: join_paths(get_option('datadir'), 'applications'))
install_data('org.desmume.DeSmuME.metainfo.xml', install_dir: join_paths(get_option('datadir'), 'metainfo'))
install_data('org.desmume.DeSmuME.svg', install_dir: join_paths(get_option('datadir'), 'icons', 'hicolor', 'scalable', 'apps'))
install_man('doc/desmume.1')
