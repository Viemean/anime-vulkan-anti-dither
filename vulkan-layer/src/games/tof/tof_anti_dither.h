#pragma once

#include "../../core/spirv_utils.h"

#include "../../logger.h"
#include "tof_dxvk.h"
#include "tof_vkd3d.h"

#include <cstddef>
#include <cstdint>
#include <vector>
#include <string>
#include <string_view>

namespace tof_layer {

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
   * @brief 《幻塔》(TOF) 着色器反虚化分发入口。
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
    bool is_dxvk = is_dxvk_translation_layer(spirv_code, word_count);

    if (stage == ShaderStage::Fragment) {
      if (is_dxvk) {
        tof_dxvk::process_spirv_anti_dither(spirv_code, word_count);
      } else {
        tof_vkd3d::process_spirv_anti_dither(spirv_code, word_count);
      }
    } else if (stage == ShaderStage::Vertex && game_logger::g_dump_enabled) {
      game_logger::dump_shader_bundle(spirv_code, word_count,
                                      spirv_code, word_count,
                                      shader_hash, 0, 0,
                                      false, false);
      const char* backend = is_dxvk ? "DXVK" : "VKD3D";
      game_logger::log_msg("[反虚化驱动层-TOF-%s] 捕获顶点着色器(VS): 0x%08x | 字长: %zu DW\n",
                           backend, shader_hash, word_count);
    }
  }

} // namespace tof_layer
