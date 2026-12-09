#pragma once

#include "../../core/spirv_utils.h"

#include "../../logger.h"
#include "wuwa_dxvk.h"
#include "wuwa_vkd3d.h"

#include <cstdint>
#include <vector>
#include <cstring>
#include <string_view>

namespace wuwa_layer {

  using namespace game_core::spirv;

  inline bool is_dxvk_translation_layer(const uint32_t* spirv_code, size_t word_count) {
    return game_core::spirv::is_dxvk_vs_vkd3d(spirv_code, word_count);
  }

  inline bool is_layer_active() {
    return game_logger::is_active();
  }

  /**
   * @brief 判定 SPIR-V 着色器是否由 DXVK (DirectX 11) 翻译层生成。
   *
   * @param spirv_code SPIR-V 32 位字数组指针。
   * @param word_count 字节码包含的 32 位字数量。
   * @return 由 DXVK 生成返回 true；由 VKD3D-Proton 生成返回 false。
   */
  /**
   * @brief 《鸣潮》着色器反虚化分发入口。
   * 自动探测翻译层类型并分发至 DXVK 或 VKD3D 处理逻辑。
   *
   * @param spirv_code 欲处理的 SPIR-V 32 位字数组指针。
   * @param word_count 字节码包含的 32 位字数量。
   */
  inline void process_spirv_anti_dither(uint32_t* spirv_code, size_t word_count) {
    if (!spirv_code || word_count < 5)
      return;

    if (!is_layer_active())
      return;

    if (spirv_code[0] != SPV_HEADER_MAGIC)
      return;

    if (is_dxvk_translation_layer(spirv_code, word_count)) {
      wuwa_dxvk::process_spirv_anti_dither(spirv_code, word_count);
    } else {
      wuwa_vkd3d::process_spirv_anti_dither(spirv_code, word_count);
    }
  }

} // namespace wuwa_layer
