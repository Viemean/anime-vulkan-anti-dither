#include "game_profile.h"
#include "logger.h"

#include "games/wuwa/wuwa_anti_dither.h"
#include "games/genshin/genshin_anti_dither.h"
#include "games/hsr/hsr_anti_dither.h"
#include "games/zzz/zzz_anti_dither.h"
#include "games/hi3/hi3_anti_dither.h"
#include "games/nte/nte_anti_dither.h"
#include "games/azur_promilia/azur_promilia_anti_dither.h"
#include "games/zmd/zmd_anti_dither.h"
#include "games/gf2/gf2_anti_dither.h"
#include "games/tof/tof_anti_dither.h"
#include "games/dna/dna_anti_dither.h"
#include "games/star/star_anti_dither.h"
#include "games/silver_palace/silver_palace_anti_dither.h"

#include "../addon/camera_patch/nte_memory_patcher.h"
#include "../addon/fps_unlock/mihoyo_fps_unlock.h"

#include <thread>
#include <chrono>
#include <mutex>
#include <memory>
#include <cstring>
#include <array>

namespace game_core {

  namespace {

    // --------------------------------------------------------------------------
    // 各游戏专有关键词表 (进程名匹配)
    // --------------------------------------------------------------------------
    const char* const kKeywordsWuWa[] = {
      "Client-Win64-Shipping", "WutheringWaves", "Wuthering Waves", "wuwa", nullptr
    };
    const char* const kKeywordsGenshin[] = {
      "GenshinImpact", "YuanShen", "Genshin Impact", "Genshin", nullptr
    };
    const char* const kKeywordsHSR[] = {
      "StarRail", "Star Rail", nullptr
    };
    const char* const kKeywordsZZZ[] = {
      "ZenlessZoneZero", "Zenless Zone Zero", nullptr
    };
    const char* const kKeywordsHI3[] = {
      "BH3", "Honkai Impact 3", "HonkaiImpact3", nullptr
    };
    const char* const kKeywordsNTE[] = {
      "HTGame", "HT-Win64", "NevernessToEverness", "HTGame-Win64-Shipping", nullptr
    };
    const char* const kKeywordsAzurPromilia[] = {
      "AzurPromilia", "Azur Promilia", "azur_promilia", "AP-Win64", "Promilia", nullptr
    };
    const char* const kKeywordsZMD[] = {
      "Endfield", "endfield", "Endfield-Win64", nullptr
    };
    const char* const kKeywordsGF2[] = {
      "GF2_Exilium", "Exilium", nullptr
    };
    const char* const kKeywordsTOF[] = {
      "QRSL", "TowerOfFantasy", "Hotta", nullptr
    };
    const char* const kKeywordsDNA[] = {
      "EM-Win64-Shipping", "EM-Win64", "DuetNightAbyss", nullptr
    };
    const char* const kKeywordsStar[] = {
      "Star", "Star-Win64", "StarGame", "星痕共鸣", nullptr
    };
    const char* const kKeywordsSilverPalace[] = {
      "SilverPalaceClient-Win64-Shipping", "SilverPalaceClient", "SilverPalace", nullptr
    };

    // --------------------------------------------------------------------------
    // 各游戏专有生命周期回调与 Mod 过滤函数
    // --------------------------------------------------------------------------
    void on_nte_device_created(VkDevice device) {
      (void)device;
      if (!game_logger::is_active()) {
        return;
      }

      // 排除启动器与辅助子进程
      std::string proc = game_core::get_clean_process_name();
      if (proc.find("Launcher") != std::string::npos ||
          proc.find("Browser") != std::string::npos ||
          proc.find("Update") != std::string::npos ||
          proc.find("ErrRep") != std::string::npos) {
        return;
      }

      static std::once_flag s_nte_mem_probe_flag;
      std::call_once(s_nte_mem_probe_flag, []() {
        std::thread([]() {
          game_logger::log_msg("[NTE-Addon] 启动相机防裁剪热补丁服务线程...\n");
          int stable_confirm_count = 0;
          for (int attempt = 1; attempt <= 30; ++attempt) {
            std::this_thread::sleep_for(std::chrono::seconds(2));

            bool ok = nte_mem::apply_anti_hide_camera_patch();
            if (ok) {
              stable_confirm_count++;
              if (stable_confirm_count >= 3) {
                game_logger::log_msg("[NTE-Addon] 相机防裁剪热补丁已确认稳定常驻 (轮次: %d)\n", attempt);
                break;
              }
            } else {
              stable_confirm_count = 0;
            }
          }
        }).detach();
      });
    }

    void on_mihoyo_device_created(VkDevice device) {
      (void)device;
      if (game_logger::is_fps_unlock_enabled()) {
        static std::once_flag s_mihoyo_fps_probe_flag;
        std::call_once(s_mihoyo_fps_probe_flag, []() {
          mihoyo_fps::start_fps_unlock_service();
        });
      }
    }


    // --------------------------------------------------------------------------
    // 静态注册表定义
    // --------------------------------------------------------------------------
    const GameProfile kProfiles[] = {
      {
        GameId::SilverPalace,
        "Silver Palace",
        kKeywordsSilverPalace,
        silver_palace_layer::process_spirv_anti_dither,
        nullptr,
        nullptr,
        nullptr
      },
      {
        GameId::WuWa,
        "Wuthering Waves",
        kKeywordsWuWa,
        wuwa_layer::process_spirv_anti_dither,
        nullptr,
        nullptr,
        nullptr
      },
      {
        GameId::Genshin,
        "Genshin Impact",
        kKeywordsGenshin,
        genshin_layer::process_spirv_anti_dither,
        nullptr,
        on_mihoyo_device_created,
        nullptr
      },
      {
        GameId::HSR,
        "Honkai: Star Rail",
        kKeywordsHSR,
        hsr_layer::process_spirv_anti_dither,
        nullptr,
        on_mihoyo_device_created,
        nullptr
      },
      {
        GameId::ZZZ,
        "Zenless Zone Zero",
        kKeywordsZZZ,
        zzz_layer::process_spirv_anti_dither,
        nullptr,
        nullptr,
        nullptr
      },
      {
        GameId::HI3rd,
        "Honkai Impact 3rd",
        kKeywordsHI3,
        hi3_layer::process_spirv_anti_dither,
        nullptr,
        nullptr,
        nullptr
      },
      {
        GameId::NTE,
        "Neverness To Everness",
        kKeywordsNTE,
        nte_layer::process_spirv_anti_dither,
        nullptr,
        on_nte_device_created,
        nullptr
      },
      {
        GameId::AzurPromilia,
        "Azur Promilia",
        kKeywordsAzurPromilia,
        azur_promilia_layer::process_spirv_anti_dither,
        nullptr,
        nullptr,
        nullptr
      },
      {
        GameId::ZMD,
        "Arknights: Endfield",
        kKeywordsZMD,
        zmd_layer::process_spirv_anti_dither,
        nullptr,
        nullptr,
        nullptr
      },
      {
        GameId::GF2,
        "Girls' Frontline 2: Exilium",
        kKeywordsGF2,
        gf2_layer::process_spirv_anti_dither,
        nullptr,
        nullptr,
        nullptr
      },
      {
        GameId::TOF,
        "Tower of Fantasy",
        kKeywordsTOF,
        tof_layer::process_spirv_anti_dither,
        nullptr,
        nullptr,
        nullptr
      },
      {
        GameId::DNA,
        "Duet Night Abyss",
        kKeywordsDNA,
        dna_layer::process_spirv_anti_dither,
        nullptr,
        nullptr,
        nullptr
      },
      {
        GameId::Star,
        "Star",
        kKeywordsStar,
        star_layer::process_spirv_anti_dither,
        nullptr,
        nullptr,
        nullptr
      }
    };

    const GameProfile* s_active_profile = nullptr;
    GameId s_active_id = GameId::Unknown;
    static std::unique_ptr<std::once_flag> s_init_flag = std::make_unique<std::once_flag>();

  } // namespace

  void init_game_profiles(std::string_view process_name) {
    if (process_name.empty()) {
      return;
    }
    std::call_once(*s_init_flag, [&]() {
      // 提取基准文件名并移除 .exe 扩展名
      std::string_view full_name = process_name;
      size_t last_slash = full_name.find_last_of("/\\");
      std::string_view base_name = (last_slash == std::string_view::npos) ? full_name : full_name.substr(last_slash + 1);

      if (base_name.size() > 4) {
        std::string_view ext = base_name.substr(base_name.size() - 4);
        if (ext == ".exe" || ext == ".EXE") {
          base_name = base_name.substr(0, base_name.size() - 4);
        }
      }

      for (const auto& profile : kProfiles) {
        if (!profile.process_keywords)
          continue;

        for (size_t i = 0; profile.process_keywords[i] != nullptr; ++i) {
          std::string_view kw = profile.process_keywords[i];
          bool matched = false;
          if (kw.size() <= 4) {
            // 短关键字精确匹配
            matched = (base_name == kw);
          } else {
            // 长关键字子串匹配
            matched = (base_name.find(kw) != std::string_view::npos);
          }

          if (matched) {
            s_active_profile = &profile;
            s_active_id = profile.id;

            // 绑定高频指令过滤指针
            if (profile.should_skip_draw_indexed) {
              g_active_skip_draw_indexed = profile.should_skip_draw_indexed;
            }
            return;
          }
        }
      }
    });
  }

  const GameProfile* get_active_profile() {
    if (!s_active_profile && !g_initialized) {
      init_config();
    }
    return s_active_profile;
  }

  GameId get_active_game_id() {
    if (!s_active_profile && !g_initialized) {
      init_config();
    }
    return s_active_id;
  }

  bool is_game_active() {
    if (!s_active_profile && !g_initialized) {
      init_config();
    }
    return s_active_profile != nullptr;
  }

  void reset_game_profiles_for_test() {
    s_active_profile = nullptr;
    s_active_id = GameId::Unknown;
    g_active_skip_draw_indexed = nullptr;
    s_init_flag = std::make_unique<std::once_flag>();
  }

} // namespace game_core
