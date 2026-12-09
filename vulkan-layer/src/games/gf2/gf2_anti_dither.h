#pragma once

#include "../../core/spirv_utils.h"

#include "gf2_dxvk.h"

namespace gf2_layer {

  using namespace game_core::spirv;

  /**
   * @brief 《少女前线2：追放》（GF2: Exilium）着色器分发入口
   */
  /**
   * @brief 《少女前线2：追放》(GF2) 着色器反虚化分发入口。
   *
   * @param spirv_code 欲处理的 SPIR-V 32 位字数组指针。
   * @param word_count 字节码包含的 32 位字数量。
   */
  inline void process_spirv_anti_dither(uint32_t* spirv_code, size_t word_count) {
    auto stage = detect_shader_stage(spirv_code, word_count);
    if (stage == ShaderStage::Fragment) {
      gf2_dxvk::process_spirv_anti_dither(spirv_code, word_count);
    }
  }

} // namespace gf2_layer
