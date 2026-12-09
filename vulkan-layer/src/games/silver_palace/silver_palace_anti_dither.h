#pragma once

#include "../../core/spirv_utils.h"

#include "../../logger.h"
#include "silver_palace_vkd3d.h"

#include <cstddef>
#include <cstdint>

namespace silver_palace_layer {

  using namespace game_core::spirv;

  /**
   * @brief 《白银之城》(Silver Palace) 着色器反虚化分发入口。
   *
   * @param spirv_code 欲处理的 SPIR-V 32 位字数组指针。
   * @param word_count 字节码包含的 32 位字数量。
   */
  inline void process_spirv_anti_dither(uint32_t* spirv_code, size_t word_count) {
    if (!spirv_code || word_count < 5)
      return;

    if (!game_logger::is_active())
      return;

    if (spirv_code[0] != SPV_HEADER_MAGIC)
      return;

    ShaderStage stage = detect_shader_stage(spirv_code, word_count);

    if (stage == ShaderStage::Fragment) {
      silver_palace_vkd3d::process_spirv_anti_dither(spirv_code, word_count);
    }
  }

} // namespace silver_palace_layer
