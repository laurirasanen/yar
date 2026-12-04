project(
  'yar',
  ['c', 'cpp'],
  default_options: [
    'default_library=shared',
    'c_std=c23',
    'cpp_std=c++23',
    'b_ndebug=if-release',
    'b_coverage=true',
    'warning_level=3',
  ],
  meson_version: '>1.1',
)

cpp = meson.get_compiler('cpp')
host_system = host_machine.system()
buildtype = get_option('buildtype')
source_dir = meson.current_source_dir()
cmake = import('cmake')

compiler_args = [
  '-Wcast-align',
  '-Wconversion',
  '-Wdouble-promotion',
  '-Wduplicated-branches',
  '-Wduplicated-cond',
  '-Wformat=2',
  '-Wimplicit-fallthrough',
  '-Wlogical-op',
  '-Wmisleading-indentation',
  '-Wnon-virtual-dtor',
  '-Wnrvo',
  '-Wnull-dereference',
  '-Wold-style-cast',
  '-Woverloaded-virtual',
  '-Wshadow',
  '-Wsign-conversion',
  '-Wsuggest-override',
  '-Wunused',
  '-Wuseless-cast',

  '-DGLM_FORCE_DEPTH_ZERO_TO_ONE',

  '-m64',
]

linker_args = [
  '-m64',
  '-static-libstdc++',
]

# OS
if host_system == 'windows'
  compiler_args += [
    '-D_WINDOWS',
  ]
  compiler_args += [
    '-DWIN64',
    '-D_WIN64',
  ]
elif host_system == 'linux'
  compiler_args += [
    '-DLINUX',
    '-D_LINUX',
    '-DPOSIX',
  ]
  if buildtype == 'debug'
    linker_args += [
      '-rdynamic',
    ]
  endif
endif

add_project_arguments(cpp.get_supported_arguments(compiler_args), language: 'cpp')
add_project_link_arguments(cpp.get_supported_link_arguments(linker_args), language: 'cpp')

thirdparty_inc = include_directories(
  # Has to be first, otherwise will override our vulkan-headers.
  # is_system reverses include order.
  # https://mesonbuild.com/Reference-manual_functions_include_directories.html
  'subprojects/KTX-Software/external/dfdutils',
  'subprojects/KTX-Software/lib/include',

  'thirdparty/cgltf',

  'thirdparty/glm',

  'thirdparty/imgui',
  'thirdparty/imgui/backends',

  'thirdparty/slang/build/slang-2026.3-linux-x86_64/include',

  'thirdparty/stb',

  'thirdparty/VulkanMemoryAllocator/include',

  'thirdparty/vulkan-headers/include',

  is_system: true,
)

sdl_dep = dependency('sdl3', include_type: 'system')
vk_dep = dependency('vulkan', include_type: 'system')

slang_dep = cpp.find_library(
  'slang-compiler',
  dirs: [source_dir + '/thirdparty/slang/build/slang-2026.3-linux-x86_64/lib']
)

ktx_opt = cmake.subproject_options()
ktx_opt.add_cmake_defines({
  # 2.8.12 in 2026? Khronos please
  # support for < 3.5 has been dropped
  'CMAKE_POLICY_VERSION_MINIMUM': '3.5',
  'LIBKTX_VERSION_READ_ONLY': false,
  'LIBKTX_VERSION_FULL': true,
  'LIBKTX_FEATURE_KTX1': true,
  'LIBKTX_FEATURE_KTX2': true,
  'LIBKTX_FEATURE_VK_UPLOAD': true,
  'LIBKTX_FEATURE_GL_UPLOAD': false,
  'LIBKTX_FEATURE_ETC_UNPACK': false,
  'KTX_FEATURE_TOOLS': true,
  'KTX_FEATURE_TESTS': false,
})
ktx_opt.set_override_option('warning_level', '0')
ktx_opt.append_compile_args('c', '-w')
ktx_opt.append_compile_args('cpp', '-w')
ktx_proj = cmake.subproject('KTX-Software', options: ktx_opt)
ktx_dep = ktx_proj.dependency('ktx').partial_dependency(links: true)

box3d_opt = cmake.subproject_options()
box3d_opt.add_cmake_defines({
  'BUILD_SHARED_LIBS': true,
  'BOX3D_SANITIZE': false,
  'BOX3D_DISABLE_SIMD': false,
  'BOX3D_COMPILE_WARNING_AS_ERROR': false,
  'BOX3D_DOUBLE_PRECISION': false,
  'BOX3D_SAMPLES': false,
  'BOX3D_BENCHMARKS': false,
  'BOX3D_DOCS': false,
  'BOX3D_PROFILE': false,
  'BOX3D_VALIDATE': false,
  'BOX3D_UNIT_TESTS': false,
  'BOX3D_BUILD_SHADERS': false,
})
box3d_proj = cmake.subproject('box3d', options: box3d_opt)
box3d_dep = box3d_proj.dependency('box3d', include_type: 'system')

engine_deps = [
    sdl_dep,
    vk_dep,
    slang_dep,
    ktx_dep,
    box3d_dep,
]

engine_src = files([
  'src/assets/gltf.cpp',

  'src/ecs/component.cpp',

  'src/engine/engine.cpp',
  'src/engine/entry.cpp',
  'src/engine/hot_reload.cpp',
  'src/engine/physics.cpp',
  'src/engine/time.cpp',

  'src/platform/fs.cpp',

  'src/renderer/buffer.cpp',
  'src/renderer/descriptor_set.cpp',
  'src/renderer/device.cpp',
  'src/renderer/instance.cpp',
  'src/renderer/post_process.cpp',
  'src/renderer/render_graph.cpp',
  'src/renderer/render_graph_pool.cpp',
  'src/renderer/renderer.cpp',
  'src/renderer/scene.cpp',
  'src/renderer/vma.cpp',

  'src/resource/texture.cpp',

  'src/shader/compiler.cpp',

  'src/ui/ui.cpp',

  'src/window/window.cpp',

  'src/world/world.cpp',
])

imgui_src = [
  'thirdparty/imgui/imgui.cpp',
  'thirdparty/imgui/imgui_demo.cpp',
  'thirdparty/imgui/imgui_draw.cpp',
  'thirdparty/imgui/imgui_tables.cpp',
  'thirdparty/imgui/imgui_widgets.cpp',

  'thirdparty/imgui/backends/imgui_impl_sdl3.cpp',
  'thirdparty/imgui/backends/imgui_impl_vulkan.cpp',
]

imgui_lib = static_library(
  'imgui',
  imgui_src,
  dependencies: [sdl_dep, vk_dep],
  include_directories: [thirdparty_inc],
  override_options: ['warning_level=0'],
  cpp_args: ['-w'],
  pic: true,
)

engine_lib = library(
  'engine',
  engine_src,
  dependencies: [engine_deps],
  link_whole: [imgui_lib],
  include_directories: [thirdparty_inc],
  install: true,
  install_dir: '.',
)

engine_dep = declare_dependency(
  link_with: [engine_lib],
  dependencies: [],
  include_directories: ['src/public', thirdparty_inc],
)

subdir('assets')
install_subdir('assets', install_dir: '.')

examples = get_option('examples')
if examples == true
  executable(
    'sample',
    files(['examples/main.cpp']),
    dependencies: [engine_dep],
    install: true,
    install_dir: '.',
  )
  install_data('run.sh', install_dir : '.')
endif

gtest = dependency('gtest', main: true, required: false)
if gtest.found()
  unit_tests = executable(
    'unit_tests',
    files([
      'tests/fs_test.cpp',
      'tests/render_graph_pool_test.cpp',
      'tests/render_graph_test.cpp',
    ]),
    dependencies: [engine_dep, gtest],
    include_directories: ['src'],
  )
  test('unit', unit_tests)
endif
