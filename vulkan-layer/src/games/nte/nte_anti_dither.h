#pragma once

#include "../../core/spirv_utils.h"

#include "../../logger.h"
#include "nte_vkd3d.h"

#include <cstddef>
#include <cstdint>
#include <vector>
#include <unordered_set>
#include <fstream>
#include <string>

namespace nte_layer {

  using namespace game_core::spirv;

  /**
   * @brief 《异环》(NTE) 着色器反虚化分发入口。
   * 分发着色器至 VKD3D-Proton 针对性反虚化处理。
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

    uint32_t shader_hash = game_logger::compute_spirv_hash(spirv_code, word_count);
    ShaderStage stage = detect_shader_stage(spirv_code, word_count);

    if (stage == ShaderStage::Fragment) {
          nte_vkd3d::process_spirv_anti_dither(spirv_code, word_count);
    } else if (stage == ShaderStage::Vertex && game_logger::g_dump_enabled) {
      // 抓取并导出极端仰角下的角色 Vertex Shader（用于排查 WPO 顶点坍缩导致的角色全身消失）
      game_logger::dump_shader_bundle(spirv_code, word_count,
                                      spirv_code, word_count,
                                      shader_hash, 0, 0,
                                      false, false);
      game_logger::log_msg("[反虚化驱动层-NTE-VKD3D] 捕获顶点着色器(VS): 0x%08x | 字长: %zu DW\n",
                           shader_hash, word_count);
    }
  }

  inline void process_spirv_nte(uint32_t* spirv_code, size_t word_count) {
    process_spirv_anti_dither(spirv_code, word_count);
  }

} // namespace nte_layer
