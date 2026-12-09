#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <sys/mman.h>
#include <vector>

namespace addon_mem {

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
    std::vector<int16_t> tokens; // -1 表示通配符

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
   * @brief 在指定内存范围内扫描首次匹配特征码签名的地址。
   */
  inline uintptr_t scan_memory(uintptr_t start_addr, size_t size, const SignaturePattern& pattern) {
    if (start_addr == 0 || size < pattern.size() || pattern.empty()) {
      return 0;
    }

    const uint8_t* scan_start = reinterpret_cast<const uint8_t*>(start_addr);
    const size_t scan_limit = size - pattern.size();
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
   * @brief 在指定内存范围内扫描所有匹配特征码签名的地址。
   */
  inline std::vector<uintptr_t> scan_memory_all(uintptr_t start_addr, size_t size, const SignaturePattern& pattern) {
    std::vector<uintptr_t> results;
    if (start_addr == 0 || size < pattern.size() || pattern.empty()) {
      return results;
    }

    const uint8_t* scan_start = reinterpret_cast<const uint8_t*>(start_addr);
    const size_t scan_limit = size - pattern.size();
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
   * @brief 在指定内存范围内扫描特征码，返回首个目标字节符合预期（原始或已补丁）的地址。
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
   * @brief 查询地址所在内存段的当前保护属性。
   *
   * @param addr 目标虚拟地址。
   * @return PROT_* 标志组合；未找到所属段时返回 PROT_READ | PROT_WRITE。
   */
  inline int query_page_prot(uintptr_t addr) {
    for (const auto& reg : parse_process_maps()) {
      if (addr >= reg.start_addr && addr < reg.end_addr) {
        int prot = PROT_NONE;
        if (reg.is_readable()) prot |= PROT_READ;
        if (reg.is_writable()) prot |= PROT_WRITE;
        if (reg.is_executable()) prot |= PROT_EXEC;
        return prot;
      }
    }
    return PROT_READ | PROT_WRITE;
  }

} // namespace addon_mem
