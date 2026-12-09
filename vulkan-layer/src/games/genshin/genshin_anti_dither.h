#pragma once

#include "../../core/spirv_utils.h"

#include "genshin_dxvk.h"

namespace genshin_layer {

  using namespace game_core::spirv;

  /**
   * @brief 原神着色器分发入口
   */
  /**
   * @brief 《原神》(Genshin Impact) 着色器反虚化分发入口。
   *
   * @param spirv_code 欲处理的 SPIR-V 32 位字数组指针。
   * @param word_count 字节码包含的 32 位字数量。
   */
  inline void process_spirv_anti_dither(uint32_t* spirv_code, size_t word_count) {
    auto stage = detect_shader_stage(spirv_code, word_count);
    if (stage == ShaderStage::Fragment) {
      genshin_dxvk::process_spirv_anti_dither(spirv_code, word_count);
    } else if (stage == ShaderStage::Vertex) {
      genshin_dxvk::process_vertex_shader(spirv_code, word_count);
    }
  }

} // namespace genshin_layer
