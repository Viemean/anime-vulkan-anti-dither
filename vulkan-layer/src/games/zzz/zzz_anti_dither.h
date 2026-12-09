#pragma once

#include "../../core/spirv_utils.h"

#include "zzz_vkd3d.h"
#include "zzz_dxvk.h"
#include <string_view>

namespace zzz_layer {

  using namespace game_core::spirv;

  inline bool is_dxvk_translation_layer(const uint32_t* spirv_code, size_t word_count) {
    return game_core::spirv::is_dxvk_vs_vkd3d(spirv_code, word_count);
  }

  /**
   * @brief 判定 SPIR-V 着色器是否由 DXVK (DirectX 11) 翻译层生成。
   *
   * @param spirv_code SPIR-V 32 位字数组指针。
   * @param word_count 字节码包含的 32 位字数量。
   * @return 由 DXVK 生成返回 true；由 VKD3D-Proton 生成返回 false。
   */
  /**
   * @brief 绝区零着色器反虚化分发入口
   */
  /**
   * @brief 绝区零着色器反虚化分发入口。
   * 自动探测翻译层架构，分发至 DXVK 或 VKD3D 处理逻辑。
   *
   * @param spirv_code 欲处理的 SPIR-V 32 位字数组指针。
   * @param word_count 字节码包含的 32 位字数量。
   */
  inline void process_spirv_anti_dither(uint32_t* spirv_code, size_t word_count) {
    bool is_dxvk = is_dxvk_translation_layer(spirv_code, word_count);
    auto stage = detect_shader_stage(spirv_code, word_count);

    if (is_dxvk) {
      if (stage == ShaderStage::Fragment) {
        zzz_dxvk::process_spirv_anti_dither(spirv_code, word_count);
      } else if (stage == ShaderStage::Vertex) {
        zzz_dxvk::process_vertex_shader(spirv_code, word_count);
      }
    } else {
      if (stage == ShaderStage::Fragment) {
        zzz_vkd3d::process_fragment_shader(spirv_code, word_count);
      }
    }
  }

} // namespace zzz_layer
