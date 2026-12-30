project('singularity-loginui', 'c',
  version: '0.1.0',
  meson_version: '>= 0.59.0',
)

pkgconfig = import('pkgconfig')
i18n = import('i18n')
cc = meson.get_compiler('c')

loginui_deps = [
  dependency('cairo'),
  dependency('pangocairo'),
  dependency('gdk-pixbuf-2.0'),
  dependency('gio-2.0'),
  dependency('wayland-client'),
  dependency('xkbcommon'),
  cc.find_library('m', required: false),
]

loginui_sources = files(
  'src/image.c',
  'src/access.c',
  'src/brand.c',
  'src/gpu.c',
  'src/channel.c',
  'src/buffer.c',
  'src/draw.c',
  'src/render.c',
  'src/style.c',
  'src/caret.c',
  'src/widget.c',
  'src/keypad.c',
  'src/language.c',
  'src/pattern.c',
  'src/gesture.c',
  'src/wakeup.c',
)

loginui_lib = static_library('loginui',
  loginui_sources,
  dependencies: loginui_deps,
  include_directories: include_directories('.', 'src'),
  c_args: [
    '-DLOGINUI_DOMAIN="singularity-loginui"',
    '-DLOGINUI_LOCALEDIR="@0@"'.format(get_option('prefix') / get_option('localedir')),
  ],
  install: true,
)

install_headers('loginui.h', 'widget.h')

pkgconfig.generate(loginui_lib,
  name: 'singularity-loginui',
  description: 'Shared Cairo render library for the Singularity login surfaces',
  filebase: 'singularity-loginui',
  requires: ['cairo', 'pangocairo', 'gdk-pixbuf-2.0', 'gio-2.0', 'wayland-client', 'xkbcommon'],
)

loginui_dep = declare_dependency(
  link_with: loginui_lib,
  include_directories: include_directories('.'),
  dependencies: loginui_deps,
)

widget_test = executable('widget-test',
  'test/widget_test.c',
  dependencies: [loginui_dep],
  include_directories: include_directories('.', 'src'),
  install: false,
)
test('widget', widget_test)

gpu_test = executable('gpu-test',
  'test/gpu_test.c',
  dependencies: [loginui_dep],
  install: false,
)
test('gpu notice', gpu_test)

keypad_test = executable('keypad-test',
  'test/keypad_test.c',
  dependencies: [loginui_dep],
  install: false,
)
test('keypad', keypad_test)

gesture_test = executable('gesture-test',
  'test/gesture_test.c',
  dependencies: [loginui_dep],
  install: false,
)
test('gesture', gesture_test)

access_test = executable('access-test',
  'test/access_test.c',
  dependencies: [loginui_dep],
  install: false,
)
test('access', access_test)

wakeup_test = executable('wakeup-test',
  'test/wakeup_test.c',
  dependencies: [loginui_dep],
  install: false,
)
test('wakeup', wakeup_test)

subdir('po')
