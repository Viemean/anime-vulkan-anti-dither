project('wuwa_vulkan_layer', 'cpp',
  version : '1.0.0',
  license : 'MIT',
  meson_version : '>= 1.1.0',
  default_options : [
    'warning_level=2',
    'cpp_std=c++20',
    'b_ndebug=if-release',
    'b_lto=true',
    'buildtype=release'
  ])

vulkan_headers_dep = dependency('vulkan-headers', required : false)
if not vulkan_headers_dep.found()
  vulkan_headers_dep = dependency('VulkanHeaders', fallback : ['vulkan-headers', 'vulkan_headers_dep'])
endif

layer_cpp_args = ['-fvisibility=hidden']
if not get_option('logging')
  layer_cpp_args += ['-DDISABLE_LOGGING']
endif

# 核心驱动基础静态库 (单次编译，被动态库与各单测复用)
game_core_lib = static_library('game_core',
  'src/game_registry.cpp',
  'src/core/config.cpp',
  'src/core/logger.cpp',
  dependencies : [vulkan_headers_dep],
  cpp_args : layer_cpp_args
)

wuwa_layer_lib = shared_library('wuwa_antidither_layer',
  'src/layer.cpp',
  link_with : [game_core_lib],
  dependencies : [vulkan_headers_dep],
  cpp_args : layer_cpp_args,
  link_args : ['-Wl,-Bsymbolic', '-static-libstdc++', '-static-libgcc'],
  install : true
)

test_common_args = ['-O2', '-UNDEBUG']

wuwa_anti_dither_test = executable('wuwa_anti_dither_test',
  'test/test_wuwa_anti_dither.cpp',
  link_with : [game_core_lib],
  dependencies : [vulkan_headers_dep],
  cpp_args : test_common_args
)
test('wuwa_anti_dither_test', wuwa_anti_dither_test)

nte_anti_dither_test = executable('nte_anti_dither_test',
  'test/test_nte_anti_dither.cpp',
  link_with : [game_core_lib],
  dependencies : [vulkan_headers_dep],
  cpp_args : test_common_args
)
test('nte_anti_dither_test', nte_anti_dither_test)

memory_patcher_test = executable('memory_patcher_test',
  'test/test_memory_patcher.cpp',
  link_with : [game_core_lib],
  dependencies : [vulkan_headers_dep],
  cpp_args : test_common_args
)
test('memory_patcher_test', memory_patcher_test)

hsr_anti_dither_test = executable('hsr_anti_dither_test',
  'test/test_hsr_anti_dither.cpp',
  link_with : [game_core_lib],
  dependencies : [vulkan_headers_dep],
  cpp_args : test_common_args
)
test('hsr_anti_dither_test', hsr_anti_dither_test)

genshin_anti_dither_test = executable('genshin_anti_dither_test',
  'test/test_genshin_anti_dither.cpp',
  link_with : [game_core_lib],
  dependencies : [vulkan_headers_dep],
  cpp_args : test_common_args
)
test('genshin_anti_dither_test', genshin_anti_dither_test)

zzz_anti_dither_test = executable('zzz_anti_dither_test',
  'test/test_zzz_anti_dither.cpp',
  link_with : [game_core_lib],
  dependencies : [vulkan_headers_dep],
  cpp_args : test_common_args
)
test('zzz_anti_dither_test', zzz_anti_dither_test)

azur_promilia_anti_dither_test = executable('azur_promilia_anti_dither_test',
  'test/test_azur_promilia_anti_dither.cpp',
  link_with : [game_core_lib],
  dependencies : [vulkan_headers_dep],
  cpp_args : test_common_args
)
test('azur_promilia_anti_dither_test', azur_promilia_anti_dither_test)

hi3_anti_dither_test = executable('hi3_anti_dither_test',
  'test/test_hi3_anti_dither.cpp',
  link_with : [game_core_lib],
  dependencies : [vulkan_headers_dep],
  cpp_args : test_common_args
)
test('hi3_anti_dither_test', hi3_anti_dither_test)

zmd_anti_dither_test = executable('zmd_anti_dither_test',
  'test/test_zmd_anti_dither.cpp',
  link_with : [game_core_lib],
  dependencies : [vulkan_headers_dep],
  cpp_args : test_common_args
)
test('zmd_anti_dither_test', zmd_anti_dither_test)

gf2_anti_dither_test = executable('gf2_anti_dither_test',
  'test/test_gf2_anti_dither.cpp',
  link_with : [game_core_lib],
  dependencies : [vulkan_headers_dep],
  cpp_args : test_common_args
)
test('gf2_anti_dither_test', gf2_anti_dither_test)

tof_anti_dither_test = executable('tof_anti_dither_test',
  'test/test_tof_anti_dither.cpp',
  link_with : [game_core_lib],
  dependencies : [vulkan_headers_dep],
  cpp_args : test_common_args
)
test('tof_anti_dither_test', tof_anti_dither_test)

dna_anti_dither_test = executable('dna_anti_dither_test',
  'test/test_dna_anti_dither.cpp',
  link_with : [game_core_lib],
  dependencies : [vulkan_headers_dep],
  cpp_args : test_common_args
)
test('dna_anti_dither_test', dna_anti_dither_test)

star_anti_dither_test = executable('star_anti_dither_test',
  'test/test_star_anti_dither.cpp',
  link_with : [game_core_lib],
  dependencies : [vulkan_headers_dep],
  cpp_args : test_common_args
)
test('star_anti_dither_test', star_anti_dither_test)

mihoyo_fps_unlock_test = executable('mihoyo_fps_unlock_test',
  'test/test_mihoyo_fps_unlock.cpp',
  link_with : [game_core_lib],
  dependencies : [vulkan_headers_dep],
  cpp_args : test_common_args
)
test('mihoyo_fps_unlock_test', mihoyo_fps_unlock_test)

game_registry_test = executable('game_registry_test',
  'test/test_game_registry.cpp',
  link_with : [game_core_lib],
  dependencies : [vulkan_headers_dep],
  cpp_args : test_common_args
)
test('game_registry_test', game_registry_test)

silver_palace_anti_dither_test = executable('silver_palace_anti_dither_test',
  'test/test_silver_palace_anti_dither.cpp',
  link_with : [game_core_lib],
  dependencies : [vulkan_headers_dep],
  cpp_args : test_common_args
)
test('silver_palace_anti_dither_test', silver_palace_anti_dither_test)

layer_dispatch_test = executable('layer_dispatch_test',
  'test/test_layer_dispatch.cpp',
  'src/layer.cpp',
  link_with : [game_core_lib],
  dependencies : [vulkan_headers_dep],
  cpp_args : test_common_args
)
test('layer_dispatch_test', layer_dispatch_test)

