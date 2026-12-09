#pragma once

#include "../../core/spirv_utils.h"

#include "hi3_dxvk.h"

namespace hi3_layer {

  using namespace game_core::spirv;

  /**
   * @brief 《崩坏3》（Honkai Impact 3rd / BH3）着色器分发入口
   */
  /**
   * @brief 《崩坏3》(HI3rd) 着色器反虚化分发入口。
   *
   * @param spirv_code 欲处理的 SPIR-V 32 位字数组指针。
   * @param word_count 字节码包含的 32 位字数量。
   */
  inline void process_spirv_anti_dither(uint32_t* spirv_code, size_t word_count) {
    auto stage = detect_shader_stage(spirv_code, word_count);
    if (stage == ShaderStage::Fragment) {
      hi3_dxvk::process_spirv_anti_dither(spirv_code, word_count);
    } else if (stage == ShaderStage::Vertex) {
      hi3_dxvk::process_vertex_shader(spirv_code, word_count);
    }
  }

} // namespace hi3_layer
