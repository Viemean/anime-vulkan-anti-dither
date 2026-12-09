#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace game_core::spirv {

  constexpr uint32_t SPV_HEADER_MAGIC                       = 0x07230203;
  constexpr uint32_t SPV_OP_NOP                             = 0;
  constexpr uint32_t SPV_WORD_NOP                           = 0x00010000u; // (1 << 16) | SPV_OP_NOP
  constexpr uint32_t SPV_OP_NAME                            = 5;
  constexpr uint32_t SPV_OP_EXT_INST                        = 12;
  constexpr uint32_t SPV_OP_ENTRY_POINT                     = 15;
  constexpr uint32_t SPV_OP_CONSTANT_TRUE                   = 41;
  constexpr uint32_t SPV_OP_CONSTANT_FALSE                  = 42;
  constexpr uint32_t SPV_OP_CONSTANT                        = 43;
  constexpr uint32_t SPV_OP_CONSTANT_COMPOSITE              = 44;
  constexpr uint32_t SPV_OP_FUNCTION                        = 54;
  constexpr uint32_t SPV_OP_FUNCTION_PARAMETER              = 55;
  constexpr uint32_t SPV_OP_FUNCTION_END                    = 56;
  constexpr uint32_t SPV_OP_FUNCTION_CALL                   = 57;
  constexpr uint32_t SPV_OP_VARIABLE                        = 59;
  constexpr uint32_t SPV_OP_LOAD                            = 61;
  constexpr uint32_t SPV_OP_STORE                           = 62;
  constexpr uint32_t SPV_OP_ACCESS_CHAIN                    = 65;
  constexpr uint32_t SPV_OP_DECORATE                        = 71;
  constexpr uint32_t SPV_OP_MEMBER_DECORATE                 = 72;
  constexpr uint32_t SPV_OP_COMPOSITE_CONSTRUCT             = 80;
  constexpr uint32_t SPV_OP_COMPOSITE_EXTRACT               = 81;
  constexpr uint32_t SPV_OP_COPY_OBJECT                     = 83;
  constexpr uint32_t SPV_OP_FMUL                            = 133;
  constexpr uint32_t SPV_OP_UMOD                            = 137;
  constexpr uint32_t SPV_OP_DOT                             = 148;
  constexpr uint32_t SPV_OP_LOGICAL_OR                      = 166;
  constexpr uint32_t SPV_OP_LOGICAL_AND                     = 167;
  constexpr uint32_t SPV_OP_LOGICAL_NOT                     = 168;
  constexpr uint32_t SPV_OP_FORDERED_LESS_THAN              = 184;
  constexpr uint32_t SPV_OP_LABEL                           = 248;
  constexpr uint32_t SPV_OP_BRANCH                          = 249;
  constexpr uint32_t SPV_OP_BRANCH_CONDITIONAL              = 250;
  constexpr uint32_t SPV_OP_KILL                            = 252;
  constexpr uint32_t SPV_OP_RETURN                          = 253;
  constexpr uint32_t SPV_OP_RETURN_VALUE                    = 254;
  constexpr uint32_t SPV_OP_TERMINATE_INVOCATION            = 4416;
  constexpr uint32_t SPV_OP_DEMOTE_TO_HELPER                = 5380;
  constexpr uint32_t SPV_OP_DEMOTE_TO_HELPER_INVOCATION     = 5380;
  constexpr uint32_t SPV_OP_DEMOTE_TO_HELPER_INVOCATION_EXT = 5380;

  constexpr uint32_t SPV_DECORATION_BUILTIN                 = 11;
  constexpr uint32_t SPV_BUILTIN_FRAG_COORD                 = 15;
  constexpr uint32_t SPV_BUILTIN_FRONT_FACING               = 17;
  constexpr uint32_t SPV_BUILTIN_SAMPLE_POSITION            = 19;

  union FloatUint {
    float f;
    uint32_t u;
  };

  enum class ShaderStage {
    Unknown,
    Vertex,
    Fragment,
    Compute,
    Other
  };

  inline bool is_discard_opcode(uint16_t opcode) {
    return opcode == SPV_OP_KILL ||
           opcode == SPV_OP_TERMINATE_INVOCATION ||
           opcode == SPV_OP_DEMOTE_TO_HELPER_INVOCATION;
  }

  inline bool is_image_sample_opcode(uint16_t opcode) {
    return (opcode >= 87 && opcode <= 107) || (opcode >= 305 && opcode <= 318) || opcode == 86;
  }

  /**
   * @brief 解析 SPIR-V 模块中的 OpEntryPoint 指令，返回着色器执行阶段。
   */
  inline ShaderStage detect_shader_stage(const uint32_t* spirv_code, size_t word_count) {
    if (!spirv_code || word_count < 5)
      return ShaderStage::Unknown;

    size_t i = 5;
    while (i < word_count) {
      uint32_t word = spirv_code[i];
      uint16_t opcode = word & 0xFFFF;
      uint16_t length = (word >> 16) & 0xFFFF;
      if (length == 0 || (i + length) > word_count)
        break;

      if (opcode == SPV_OP_ENTRY_POINT && length >= 3) {
        uint32_t exec_model = spirv_code[i + 1];
        switch (exec_model) {
          case 0: return ShaderStage::Vertex;
          case 4: return ShaderStage::Fragment;
          case 5: return ShaderStage::Compute;
          default: return ShaderStage::Other;
        }
      }

      if (opcode == SPV_OP_FUNCTION)
        break;

      i += length;
    }
    return ShaderStage::Unknown;
  }

  /**
   * @brief 判定 SPIR-V 是否由 DXVK 生成（用于 DXVK vs VKD3D-Proton 二分场景）。
   * 未命中明确签名时默认回退 true (DXVK)。
   */
  inline bool is_dxvk_vs_vkd3d(const uint32_t* spirv_code, size_t word_count) {
    if (!spirv_code || word_count < 5)
      return true;

    // Khronos registered Tool ID: VKD3D-Shader = 30017 (0x7541)
    uint16_t tool_id = static_cast<uint16_t>(spirv_code[2] >> 16);
    if (tool_id == 30017)
      return false;

    size_t i = 5;
    while (i < word_count) {
      uint32_t word = spirv_code[i];
      uint16_t opcode = word & 0xFFFF;
      uint16_t length = (word >> 16) & 0xFFFF;
      if (length == 0 || (i + length) > word_count)
        break;

      if (opcode == SPV_OP_FUNCTION)
        break;

      if (opcode == 7 /* OpString */ && length >= 3) {
        size_t max_bytes = static_cast<size_t>(length - 2) * sizeof(uint32_t);
        const char* str_ptr = reinterpret_cast<const char*>(&spirv_code[i + 2]);
        size_t str_len = 0;
        while (str_len < max_bytes && str_ptr[str_len] != '\0') str_len++;
        std::string_view str(str_ptr, str_len);
        if (str.find(".dxil") != std::string_view::npos || str.find(".dxbc") != std::string_view::npos)
          return false;
      }

      if (opcode == SPV_OP_NAME && length >= 3) {
        size_t max_bytes = static_cast<size_t>(length - 2) * sizeof(uint32_t);
        const char* str_ptr = reinterpret_cast<const char*>(&spirv_code[i + 2]);
        size_t str_len = 0;
        while (str_len < max_bytes && str_ptr[str_len] != '\0') str_len++;
        std::string_view name(str_ptr, str_len);

        if (name == "cb0" || name == "cb1" || name == "cb2" || name == "cb3" ||
            name == "icb" || name == "dp2_f32" || name == "cvt_f32_u32" ||
            name == "cb0_buf" || name == "cb1_buf" || name == "icb_buf" || name == "u_info") {
          return true;
        }

        if (name == "RootConstants" || name == "registers" || name == "demote_cond") {
          return false;
        }
      }

      i += length;
    }

    return true;
  }

  /**
   * @brief 判定 SPIR-V 是否由 DXVK 生成（用于 DXVK vs 原生 Vulkan 二分场景）。
   * 未命中明确 DXVK 签名时默认回退 false (原生 Vulkan)。
   */
  inline bool is_dxvk_vs_native_vulkan(const uint32_t* spirv_code, size_t word_count) {
    if (!spirv_code || word_count < 5)
      return false;

    uint16_t tool_id = static_cast<uint16_t>(spirv_code[2] >> 16);
    if (tool_id == 30017)
      return false;

    size_t i = 5;
    while (i < word_count) {
      uint32_t word = spirv_code[i];
      uint16_t opcode = word & 0xFFFF;
      uint16_t length = (word >> 16) & 0xFFFF;
      if (length == 0 || (i + length) > word_count)
        break;

      if (opcode == SPV_OP_FUNCTION)
        break;

      if (opcode == SPV_OP_DEMOTE_TO_HELPER_INVOCATION)
        return true;

      if (opcode == SPV_OP_NAME && length >= 3) {
        size_t max_bytes = static_cast<size_t>(length - 2) * sizeof(uint32_t);
        const char* str_ptr = reinterpret_cast<const char*>(&spirv_code[i + 2]);
        size_t str_len = 0;
        while (str_len < max_bytes && str_ptr[str_len] != '\0') str_len++;
        std::string_view name(str_ptr, str_len);

        if (name == "cb0" || name == "cb1" || name == "cb2" || name == "cb3" ||
            name == "icb" || name == "icb_buf" || name == "dp2_f32" || name == "cvt_f32_u32" ||
            name == "cb0_buf" || name == "cb1_buf" || name == "u_info") {
          return true;
        }
      }

      i += length;
    }

    return false;
  }

} // namespace game_core::spirv
