#pragma once

#include "../../src/logger.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
#include <fstream>
#include <sstream>
#include <sys/mman.h>
#include <unistd.h>
#include <unordered_map>
#include <algorithm>

namespace nte_mem {

  struct MemoryRegion {
    uintptr_t start_addr = 0;
    uintptr_t end_addr = 0;
    size_t size = 0;
    std::string permissions;
    std::string pathname;

    bool is_executable() const {
      return permissions.find('x') != std::string::npos;
    }

    bool is_readable() const {
      return permissions.find('r') != std::string::npos;
    }

    bool is_writable() const {
      return permissions.find('w') != std::string::npos;
    }
  };

  /**
   * @brief 解析 /proc/self/maps 获取当前进程内存段映射信息。
   *
   * @param filter_name 路径过滤关键字，为空时不过滤。
   * @return 匹配条件的内存区域列表。
   */
  inline std::vector<MemoryRegion> parse_process_maps(const std::string& filter_name = "") {
    std::vector<MemoryRegion> regions;
    std::ifstream maps_file("/proc/self/maps");
    if (!maps_file.is_open()) {
      game_logger::log_msg("[NTE-Addon] 无法读取 /proc/self/maps\n");
      return regions;
    }

    std::string line;
    while (std::getline(maps_file, line)) {
      if (line.empty()) continue;

      if (!filter_name.empty() && line.find(filter_name) == std::string::npos) {
        continue;
      }

      std::istringstream iss(line);
      std::string addr_range, perms, offset, dev, inode;
      if (!(iss >> addr_range >> perms >> offset >> dev >> inode)) {
        continue;
      }
      std::string pathname;
      std::getline(iss >> std::ws, pathname);

      size_t dash_pos = addr_range.find('-');
      if (dash_pos == std::string::npos) continue;

      uintptr_t start = 0, end = 0;
      try {
        start = std::stoull(addr_range.substr(0, dash_pos), nullptr, 16);
        end = std::stoull(addr_range.substr(dash_pos + 1), nullptr, 16);
      } catch (...) {
        continue;
      }

      MemoryRegion reg;
      reg.start_addr = start;
      reg.end_addr = end;
      reg.size = (end > start) ? (end - start) : 0;
      reg.permissions = perms;
      reg.pathname = pathname;

      regions.push_back(reg);
    }

    return regions;
  }

  class SignaturePattern {
  public:
    std::vector<int16_t> tokens; // -1 represents wildcard

    SignaturePattern() = default;
    explicit SignaturePattern(const std::string& pattern_str) {
      parse(pattern_str);
    }

    void parse(const std::string& str) {
      tokens.clear();
      std::istringstream iss(str);
      std::string token;
      while (iss >> token) {
        if (token == "?" || token == "??") {
          tokens.push_back(-1);
        } else {
          try {
            uint8_t byte_val = static_cast<uint8_t>(std::stoul(token, nullptr, 16));
            tokens.push_back(byte_val);
          } catch (...) {
            tokens.push_back(-1);
          }
        }
      }
    }

    bool empty() const {
      return tokens.empty();
    }

    size_t size() const {
      return tokens.size();
    }
  };

  /**
   * @brief 在指定内存范围内扫描匹配特定特征码签名。
   *
   * @param start_addr 扫描起始虚拟地址。
   * @param size 扫描字节长度。
   * @param pattern 预解析的特征码签名结构体。
   * @return 首次命中的首字节虚拟地址，未找到返回 0。
   */
  inline uintptr_t scan_memory(uintptr_t start_addr, size_t size, const SignaturePattern& pattern) {
    if (start_addr == 0 || size < pattern.size() || pattern.empty()) {
      return 0;
    }

    const uint8_t* scan_start = reinterpret_cast<const uint8_t*>(start_addr);
    size_t scan_limit = size - pattern.size();

    const int16_t first_token = pattern.tokens[0];
    const size_t pattern_len = pattern.size();

    for (size_t i = 0; i <= scan_limit; ++i) {
      if (first_token != -1 && scan_start[i] != static_cast<uint8_t>(first_token)) {
        continue;
      }

      bool match = true;
      for (size_t p = 1; p < pattern_len; ++p) {
        int16_t expected = pattern.tokens[p];
        if (expected != -1 && scan_start[i + p] != static_cast<uint8_t>(expected)) {
          match = false;
          break;
        }
      }

      if (match) {
        return start_addr + i;
      }
    }

    return 0;
  }

  /**
   * @brief 在指定内存范围内扫描所有匹配特定特征签名的地址。
   *
   * @param start_addr 扫描起始虚拟地址。
   * @param size 扫描字节长度。
   * @param pattern 预解析的特征码签名结构体。
   * @return 所有命中匹配的起始虚拟地址列表。
   */
  inline std::vector<uintptr_t> scan_memory_all(uintptr_t start_addr, size_t size, const SignaturePattern& pattern) {
    std::vector<uintptr_t> results;
    if (start_addr == 0 || size < pattern.size() || pattern.empty()) {
      return results;
    }

    const uint8_t* scan_start = reinterpret_cast<const uint8_t*>(start_addr);
    size_t scan_limit = size - pattern.size();
    const int16_t first_token = pattern.tokens[0];
    const size_t pattern_len = pattern.size();

    for (size_t i = 0; i <= scan_limit; ++i) {
      if (first_token != -1 && scan_start[i] != static_cast<uint8_t>(first_token)) {
        continue;
      }

      bool match = true;
      for (size_t p = 1; p < pattern_len; ++p) {
        int16_t expected = pattern.tokens[p];
        if (expected != -1 && scan_start[i + p] != static_cast<uint8_t>(expected)) {
          match = false;
          break;
        }
      }

      if (match) {
        results.push_back(start_addr + i);
      }
    }

    return results;
  }

  /**
   * @brief 在匹配模块名称的内存段中扫描匹配十六进制特征码。
   *
   * @param module_filter 模块路径过滤关键字。
   * @param pattern_str 空格分隔的十六进制字节串，支持 ?? 通配符。
   * @param executable_only 是否仅扫描具备可执行权限的段，默认为 true。
   * @return 首次命中的首字节虚拟地址，未找到返回 0。
   */
  inline uintptr_t scan_module_pattern(const std::string& module_filter,
                                       const std::string& pattern_str,
                                       bool executable_only = true) {
    SignaturePattern pattern(pattern_str);
    if (pattern.empty()) {
      game_logger::log_msg("[NTE-Addon] 特征码解析为空: %s\n", pattern_str.c_str());
      return 0;
    }

    auto regions = parse_process_maps(module_filter);
    if (regions.empty()) {
      game_logger::log_msg("[NTE-Addon] 未在进程映射中定位到目标模块: %s\n", module_filter.c_str());
      return 0;
    }

    for (const auto& reg : regions) {
      if (!reg.is_readable()) continue;
      if (executable_only && !reg.is_executable()) continue;

      uintptr_t match = scan_memory(reg.start_addr, reg.size, pattern);
      if (match != 0) {
        game_logger::log_msg("[NTE-Addon] 命中特征码: 0x%lx | 模块段: 0x%lx - 0x%lx (%s) | 权限: %s\n",
                             match, reg.start_addr, reg.end_addr, reg.pathname.c_str(), reg.permissions.c_str());
        return match;
      }
    }

    return 0;
  }

  /**
   * @brief 在指定内存范围内扫描特征码，返回首个目标字节符合预期（原始或已补丁）的地址。
   *
   * @param start_addr 扫描起始虚拟地址。
   * @param size 扫描字节长度。
   * @param pattern 预解析的特征码签名结构体。
   * @param pattern_offset 目标字节相对命中首字节的偏移。
   * @param expected_orig 预期的原始字节序列。
   * @param patched 补丁字节序列。
   * @return 校验通过的目标地址（已含 pattern_offset），未找到返回 0。
   */
  inline uintptr_t scan_memory_verified(uintptr_t start_addr,
                                        size_t size,
                                        const SignaturePattern& pattern,
                                        size_t pattern_offset,
                                        const std::vector<uint8_t>& expected_orig,
                                        const std::vector<uint8_t>& patched) {
    if (start_addr == 0 || size < pattern.size() || pattern.empty()) {
      return 0;
    }

    auto matches_bytes = [](const uint8_t* p, const std::vector<uint8_t>& bytes) {
      return !bytes.empty() && std::memcmp(p, bytes.data(), bytes.size()) == 0;
    };

    const uintptr_t end_addr = start_addr + size;
    const size_t need = std::max(expected_orig.size(), patched.size());
    uintptr_t cursor = start_addr;
    size_t remaining = size;

    while (remaining >= pattern.size()) {
      uintptr_t hit = scan_memory(cursor, remaining, pattern);
      if (hit == 0) break;

      uintptr_t target = hit + pattern_offset;
      if (target >= start_addr && target + need <= end_addr) {
        const uint8_t* p = reinterpret_cast<const uint8_t*>(target);
        if (matches_bytes(p, expected_orig) || matches_bytes(p, patched)) {
          return target;
        }
      }

      size_t advance = (hit - cursor) + 1;
      cursor += advance;
      remaining -= advance;
    }

    return 0;
  }

  /**
   * @brief 在匹配模块名称的内存段中扫描特征码，返回首个目标字节符合预期的命中地址。
   *
   * 逐个命中校验 `命中地址 + pattern_offset` 处的字节，仅接受等于原始字节或已补丁字节的位置，
   * 避免宽松特征码的首个误命中遮蔽后续有效命中。
   *
   * @param module_filter 模块路径过滤关键字。
   * @param pattern_str 空格分隔的十六进制字节串，支持 ?? 通配符。
   * @param pattern_offset 目标字节相对命中首字节的偏移。
   * @param expected_orig 预期的原始字节序列。
   * @param patched 补丁字节序列。
   * @return 校验通过的目标地址（已含 pattern_offset），未找到返回 0。
   */
  inline uintptr_t scan_module_pattern_verified(const std::string& module_filter,
                                                const std::string& pattern_str,
                                                size_t pattern_offset,
                                                const std::vector<uint8_t>& expected_orig,
                                                const std::vector<uint8_t>& patched) {
    SignaturePattern pattern(pattern_str);
    if (pattern.empty()) {
      return 0;
    }

    for (const auto& reg : parse_process_maps(module_filter)) {
      if (!reg.is_readable() || !reg.is_executable()) continue;

      uintptr_t target = scan_memory_verified(reg.start_addr, reg.size, pattern,
                                              pattern_offset, expected_orig, patched);
      if (target != 0) {
        return target;
      }
    }

    return 0;
  }

  /**
   * @brief 安全修改内存页保护属性并写入操作码补丁序列。
   *
   * @param target_addr 目标内存起始虚拟地址。
   * @param patch_bytes 补丁操作码缓冲区指针。
   * @param patch_size 写入字节数量。
   * @param original_bytes_backup 可选的原始字节备份容器指针。
   * @param restore_exec 写入后是否恢复可读可执行权限，默认为 true。
   * @return 写入成功返回 true；参数非法或权限修改失败返回 false。
   */
  inline bool safe_write_memory(uintptr_t target_addr,
                                const uint8_t* patch_bytes,
                                size_t patch_size,
                                std::vector<uint8_t>* original_bytes_backup = nullptr,
                                bool restore_exec = true) {
    if (target_addr == 0 || !patch_bytes || patch_size == 0) {
      return false;
    }

    long page_size = sysconf(_SC_PAGESIZE);
    if (page_size <= 0) page_size = 4096;

    uintptr_t page_start = target_addr & ~(static_cast<uintptr_t>(page_size) - 1);
    uintptr_t page_end = (target_addr + patch_size + page_size - 1) & ~(static_cast<uintptr_t>(page_size) - 1);
    size_t protect_len = page_end - page_start;

    if (mprotect(reinterpret_cast<void*>(page_start), protect_len, PROT_READ | PROT_WRITE | PROT_EXEC) != 0) {
      game_logger::log_msg("[NTE-Addon] mprotect 提权失败: 地址 0x%lx, 长度 %zu\n", page_start, protect_len);
      return false;
    }

    if (original_bytes_backup) {
      original_bytes_backup->assign(reinterpret_cast<const uint8_t*>(target_addr),
                                    reinterpret_cast<const uint8_t*>(target_addr) + patch_size);
    }

    std::memcpy(reinterpret_cast<void*>(target_addr), patch_bytes, patch_size);

    if (restore_exec) {
      __builtin___clear_cache(reinterpret_cast<char*>(target_addr),
                              reinterpret_cast<char*>(target_addr + patch_size));
      mprotect(reinterpret_cast<void*>(page_start), protect_len, PROT_READ | PROT_EXEC);
    } else {
      mprotect(reinterpret_cast<void*>(page_start), protect_len, PROT_READ | PROT_WRITE);
    }

    game_logger::log_msg("[NTE-Addon] 安全写入内存成功: 地址 0x%lx | 长度: %zu 字节\n", target_addr, patch_size);
    return true;
  }

  /**
   * @brief 向指定内存地址填充 NOP (0x90) 指令。
   *
   * @param target_addr 目标内存起始虚拟地址。
   * @param length 填充的字节长度。
   * @param original_bytes_backup 可选的原始字节备份容器指针。
   * @return 成功填充返回 true，否则返回 false。
   */
  inline bool safe_nop_memory(uintptr_t target_addr, size_t length, std::vector<uint8_t>* original_bytes_backup = nullptr) {
    if (target_addr == 0 || length == 0) return false;
    std::vector<uint8_t> nops(length, 0x90);
    return safe_write_memory(target_addr, nops.data(), nops.size(), original_bytes_backup, true);
  }

  struct FunctionPatchTarget {
    const char* name;
    uintptr_t rva;
  };

  /**
   * @brief 应用《异环》相机距离防模型隐藏内存补丁。
   * 定位主模块代码段并根据特征码改写遮挡分支，跳过隐藏调用。
   *
   * @return 全部补丁成功命中并写入返回 true，否则返回 false。
   */
  inline bool apply_anti_hide_camera_patch() {
    auto regions = parse_process_maps();
    uintptr_t code_start = 0;
    uintptr_t code_end = 0;
    std::string module_path;

    for (const auto& r : regions) {
      if (r.is_executable() && (r.pathname.find("HTGame") != std::string::npos ||
                                r.pathname.find(".exe") != std::string::npos ||
                                r.size >= 50 * 1024 * 1024)) {
        code_start = r.start_addr;
        code_end = r.end_addr;
        module_path = r.pathname;
        break;
      }
    }

    if (code_start == 0) {
      return false;
    }

    uintptr_t module_base = 0x140000000;
    if ((code_start & 0xFFF) == 0x000 && code_start >= 0x1000) {
      module_base = code_start - 0x1000;
    }

    // 补丁目标定义:
    // 1. CameraDistanceFadeAlpha: 将条件跳转改为 NOP，加载 1.0f 浮点常量并返回
    // 2. CameraOcclusion: 将条件跳转改为无条件跳转，跳过模型隐藏调用
    struct MemoryPatchEntry {
      const char* name;
      uintptr_t rva;
      std::vector<uint8_t> patch_bytes;
      std::vector<uint8_t> expected_orig_bytes;
      std::vector<std::string> pattern_candidates;
      size_t pattern_offset;
    };

    const MemoryPatchEntry targets[] = {
      // 1. 距离淡化分支改写
      {
        "CameraDistanceFadeAlpha::ForceOpaqueBranch",
        0x07BB8F56, // 更新后新版 RVA (旧版: 0x07BB8BC6)
        { 0x90, 0x90 },
        { 0x75, 0x0D },
        {
          "4D 85 C9 75 ?? F3 0F 10 ? ? ? ?",
          "4D 85 C9 ?? ?? F3 0F 10",
          "4D 85 ?? 75 ?? F3 0F 10"
        },
        3
      },
      // 2. 相机透明度隐藏分支改写
      {
        "CameraOcclusion::BranchGateSkipHide",
        0x07BC049C, // 更新后新版 RVA (旧版: 0x07BC010C)
        { 0xEB, 0x1A },
        { 0x77, 0x1A },
        {
          "?? ?? 4C 8B C7 48 8B CB",
          "77 ?? 4C 8B C7 48 8B CB",
          "77 1A 4C 8B C7 48 8B CB"
        },
        0
      }
    };

    // 缓存已定位的地址
    static std::unordered_map<std::string, uintptr_t> s_resolved_addrs;

    bool all_patched = true;

    for (const auto& tgt : targets) {
      uintptr_t target_addr = 0;
      auto it_resolved = s_resolved_addrs.find(tgt.name);
      if (it_resolved != s_resolved_addrs.end() && it_resolved->second != 0) {
        target_addr = it_resolved->second;
      } else {
        target_addr = module_base + tgt.rva;
      }

      bool target_valid = (target_addr >= code_start && target_addr + tgt.patch_bytes.size() <= code_end);

      // 检查是否已应用补丁
      if (target_valid) {
        bool already_patched = true;
        const uint8_t* cur_ptr = reinterpret_cast<const uint8_t*>(target_addr);
        for (size_t i = 0; i < tgt.patch_bytes.size(); ++i) {
          if (cur_ptr[i] != tgt.patch_bytes[i]) {
            already_patched = false;
            break;
          }
        }
        if (already_patched) {
          s_resolved_addrs[tgt.name] = target_addr;
          continue;
        }
      }

      // 校验目标地址原始机器码
      bool orig_matched = false;
      if (target_valid) {
        orig_matched = true;
        const uint8_t* cur_ptr = reinterpret_cast<const uint8_t*>(target_addr);
        for (size_t i = 0; i < tgt.expected_orig_bytes.size(); ++i) {
          if (cur_ptr[i] != tgt.expected_orig_bytes[i]) {
            orig_matched = false;
            break;
          }
        }
      }

      // 校验不匹配时触发特征码扫描
      if (!orig_matched) {
        game_logger::log_msg("[NTE-Addon] 目标 %s 当前地址 (0x%lx) 预期原始机器码不匹配，触发通配符级联扫描...\n",
                             tgt.name, target_addr);
        if (!tgt.pattern_candidates.empty()) {
          uintptr_t matched_addr = 0;
          for (const auto& pat : tgt.pattern_candidates) {
            matched_addr = scan_module_pattern_verified(module_path, pat, tgt.pattern_offset,
                                                        tgt.expected_orig_bytes, tgt.patch_bytes);
            if (matched_addr != 0) {
              game_logger::log_msg("[NTE-Addon] 命中候选特征码: [%s]\n", pat.c_str());
              break;
            }
          }

          if (matched_addr != 0) {
            target_addr = matched_addr;
            uintptr_t new_rva = target_addr - module_base;
            game_logger::log_msg("[NTE-Addon] 特征码扫描成功定位 %s: 新地址 0x%lx (新 RVA: 0x%lx, 偏移: +%zu)\n",
                                 tgt.name, target_addr, new_rva, tgt.pattern_offset);
            target_valid = (target_addr >= code_start && target_addr + tgt.patch_bytes.size() <= code_end);

            // 检查扫描目标地址是否已补丁
            if (target_valid) {
              bool already_patched = true;
              const uint8_t* cur_ptr = reinterpret_cast<const uint8_t*>(target_addr);
              for (size_t i = 0; i < tgt.patch_bytes.size(); ++i) {
                if (cur_ptr[i] != tgt.patch_bytes[i]) {
                  already_patched = false;
                  break;
                }
              }
              if (already_patched) {
                s_resolved_addrs[tgt.name] = target_addr;
                continue;
              }
            }
          } else {
            game_logger::log_msg("[NTE-Addon] [FAILED] 目标 %s 所有候选特征码均未命中，熔断拒绝写入\n", tgt.name);
            all_patched = false;
            continue;
          }
        } else {
          game_logger::log_msg("[NTE-Addon] [FAILED] 目标 %s 缺少特征码兜底，拒绝写入\n", tgt.name);
          all_patched = false;
          continue;
        }
      }

      if (!target_valid) {
        game_logger::log_msg("[NTE-Addon] 目标补丁 %s 最终地址 0x%lx 超出代码段 (0x%lx - 0x%lx)\n",
                             tgt.name, target_addr, code_start, code_end);
        all_patched = false;
        continue;
      }

      // 核验目标地址当前操作码是否匹配预期原始字节序列
      const uint8_t* cur_ptr = reinterpret_cast<const uint8_t*>(target_addr);
      bool bytes_verified = true;
      for (size_t i = 0; i < tgt.expected_orig_bytes.size(); ++i) {
        if (cur_ptr[i] != tgt.expected_orig_bytes[i]) {
          bytes_verified = false;
          break;
        }
      }
      if (!bytes_verified) {
        game_logger::log_msg("[NTE-Addon] [FAILED] 目标 %s 地址 0x%lx 机器码不匹配预期原始操作码，拒绝写入\n",
                             tgt.name, target_addr);
        all_patched = false;
        continue;
      }

      uint8_t preview[8] = {0};
      std::memcpy(preview, reinterpret_cast<const void*>(target_addr), sizeof(preview));

      game_logger::log_msg("[NTE-Addon] 锁定拦截点 %s (0x%lx) | 当前机器码: %02X %02X %02X %02X %02X %02X %02X %02X\n",
                           tgt.name, target_addr,
                           preview[0], preview[1], preview[2], preview[3],
                           preview[4], preview[5], preview[6], preview[7]);

      std::vector<uint8_t> backup;
      if (safe_write_memory(target_addr, tgt.patch_bytes.data(), tgt.patch_bytes.size(), &backup)) {
        game_logger::log_msg("[NTE-Addon] [SUCCESS] 已成功热补丁 %s | 写入 %zu 字节\n",
                             tgt.name, tgt.patch_bytes.size());
        s_resolved_addrs[tgt.name] = target_addr;
      } else {
        game_logger::log_msg("[NTE-Addon] [FAILED] 热补丁 %s 写入失败\n", tgt.name);
        all_patched = false;
      }
    }

    return all_patched;
  }

} // namespace nte_mem
