#include <vulkan/vulkan.h>
#include <vulkan/vk_layer.h>

#include "../src/game_profile.h"
#include "../src/logger.h"

#include <cassert>
#include <cstring>
#include <iostream>
#include <vector>

extern "C" {
  VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL vkGetInstanceProcAddr(VkInstance instance, const char* pName);
  VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL vkGetDeviceProcAddr(VkDevice device, const char* pName);
}

namespace {

  struct FakeDispatchObject {
    void* dispatch_key;
  };

  FakeDispatchObject g_inst_obj{&g_inst_obj};
  FakeDispatchObject g_phys_obj{&g_phys_obj};
  FakeDispatchObject g_dev1_obj{&g_dev1_obj};
  FakeDispatchObject g_dev2_obj{&g_dev2_obj};

  int g_draw1_calls = 0;
  int g_draw2_calls = 0;
  int g_create_device_seq = 0;

  const VkGraphicsPipelineCreateInfo* g_last_pipeline_infos = nullptr;
  const void* g_last_stage_pnext = nullptr;
  const void* g_last_mod_pnext = nullptr;

  VKAPI_ATTR void VKAPI_CALL mock_draw_1(VkCommandBuffer, uint32_t, uint32_t, uint32_t, int32_t, uint32_t) {
    g_draw1_calls++;
  }

  VKAPI_ATTR void VKAPI_CALL mock_draw_2(VkCommandBuffer, uint32_t, uint32_t, uint32_t, int32_t, uint32_t) {
    g_draw2_calls++;
  }

  VKAPI_ATTR void VKAPI_CALL mock_destroy_device(VkDevice, const VkAllocationCallbacks*) {}

  VKAPI_ATTR void VKAPI_CALL mock_destroy_instance(VkInstance, const VkAllocationCallbacks*) {}

  VKAPI_ATTR VkResult VKAPI_CALL mock_create_graphics_pipelines(
      VkDevice, VkPipelineCache, uint32_t createInfoCount,
      const VkGraphicsPipelineCreateInfo* pCreateInfos,
      const VkAllocationCallbacks*, VkPipeline* pPipelines) {
    g_last_pipeline_infos = pCreateInfos;
    g_last_stage_pnext = nullptr;
    g_last_mod_pnext = nullptr;
    if (createInfoCount > 0 && pCreateInfos && pCreateInfos[0].stageCount > 0 && pCreateInfos[0].pStages) {
      g_last_stage_pnext = pCreateInfos[0].pStages[0].pNext;
      const auto* head = static_cast<const VkBaseInStructure*>(g_last_stage_pnext);
      if (head && head->sType == VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO) {
        g_last_mod_pnext = reinterpret_cast<const VkShaderModuleCreateInfo*>(head)->pNext;
      }
    }
    if (pPipelines && createInfoCount > 0) {
      pPipelines[0] = VK_NULL_HANDLE;
    }
    return VK_SUCCESS;
  }

  VKAPI_ATTR VkResult VKAPI_CALL mock_create_compute_pipelines(
      VkDevice, VkPipelineCache, uint32_t, const VkComputePipelineCreateInfo*,
      const VkAllocationCallbacks*, VkPipeline*) {
    return VK_SUCCESS;
  }

  VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL mock_get_device_proc_addr(VkDevice device, const char* pName) {
    if (std::strcmp(pName, "vkDestroyDevice") == 0)
      return reinterpret_cast<PFN_vkVoidFunction>(mock_destroy_device);
    if (std::strcmp(pName, "vkCreateGraphicsPipelines") == 0)
      return reinterpret_cast<PFN_vkVoidFunction>(mock_create_graphics_pipelines);
    if (std::strcmp(pName, "vkCreateComputePipelines") == 0)
      return reinterpret_cast<PFN_vkVoidFunction>(mock_create_compute_pipelines);
    if (std::strcmp(pName, "vkCmdDrawIndexed") == 0) {
      if (device == reinterpret_cast<VkDevice>(&g_dev1_obj))
        return reinterpret_cast<PFN_vkVoidFunction>(mock_draw_1);
      return reinterpret_cast<PFN_vkVoidFunction>(mock_draw_2);
    }
    return nullptr;
  }

  VKAPI_ATTR VkResult VKAPI_CALL mock_create_device(
      VkPhysicalDevice, const VkDeviceCreateInfo*, const VkAllocationCallbacks*, VkDevice* pDevice) {
    g_create_device_seq++;
    *pDevice = reinterpret_cast<VkDevice>(g_create_device_seq == 1 ? &g_dev1_obj : &g_dev2_obj);
    return VK_SUCCESS;
  }

  VKAPI_ATTR VkResult VKAPI_CALL mock_create_instance(
      const VkInstanceCreateInfo*, const VkAllocationCallbacks*, VkInstance* pInstance) {
    *pInstance = reinterpret_cast<VkInstance>(&g_inst_obj);
    return VK_SUCCESS;
  }

  VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL mock_get_instance_proc_addr(VkInstance, const char* pName) {
    if (std::strcmp(pName, "vkCreateInstance") == 0)
      return reinterpret_cast<PFN_vkVoidFunction>(mock_create_instance);
    if (std::strcmp(pName, "vkDestroyInstance") == 0)
      return reinterpret_cast<PFN_vkVoidFunction>(mock_destroy_instance);
    if (std::strcmp(pName, "vkCreateDevice") == 0)
      return reinterpret_cast<PFN_vkVoidFunction>(mock_create_device);
    return nullptr;
  }

  bool skip_index_999(uint32_t index_count, uint32_t, int32_t) {
    return index_count == 999;
  }

} // namespace

int main() {
  std::cout << "Running layer_dispatch unit tests...\n";

  // 初始化 mock Instance 与两个 mock Device
  VkLayerInstanceLink inst_link{};
  inst_link.pfnNextGetInstanceProcAddr = mock_get_instance_proc_addr;

  VkLayerInstanceCreateInfo inst_layer_info{};
  inst_layer_info.sType = VK_STRUCTURE_TYPE_LOADER_INSTANCE_CREATE_INFO;
  inst_layer_info.function = VK_LAYER_LINK_INFO;
  inst_layer_info.u.pLayerInfo = &inst_link;

  VkInstanceCreateInfo inst_ci{};
  inst_ci.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
  inst_ci.pNext = &inst_layer_info;

  auto fpCreateInstance = reinterpret_cast<PFN_vkCreateInstance>(
      vkGetInstanceProcAddr(VK_NULL_HANDLE, "vkCreateInstance"));
  assert(fpCreateInstance != nullptr);

  VkInstance instance = VK_NULL_HANDLE;
  assert(fpCreateInstance(&inst_ci, nullptr, &instance) == VK_SUCCESS);

  auto fpCreateDevice = reinterpret_cast<PFN_vkCreateDevice>(
      vkGetInstanceProcAddr(instance, "vkCreateDevice"));
  assert(fpCreateDevice != nullptr);

  auto create_mock_device = [&]() -> VkDevice {
    VkLayerDeviceLink dev_link{};
    dev_link.pfnNextGetInstanceProcAddr = mock_get_instance_proc_addr;
    dev_link.pfnNextGetDeviceProcAddr = mock_get_device_proc_addr;

    VkLayerDeviceCreateInfo dev_layer_info{};
    dev_layer_info.sType = VK_STRUCTURE_TYPE_LOADER_DEVICE_CREATE_INFO;
    dev_layer_info.function = VK_LAYER_LINK_INFO;
    dev_layer_info.u.pLayerInfo = &dev_link;

    VkDeviceCreateInfo dev_ci{};
    dev_ci.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
    dev_ci.pNext = &dev_layer_info;

    VkDevice dev = VK_NULL_HANDLE;
    assert(fpCreateDevice(reinterpret_cast<VkPhysicalDevice>(&g_phys_obj), &dev_ci, nullptr, &dev) == VK_SUCCESS);
    return dev;
  };

  VkDevice dev1 = create_mock_device();
  VkDevice dev2 = create_mock_device();

  // 1. 未设置绘制过滤函数时，vkCmdDrawIndexed 直接透传下游指针，不挂钩子
  game_core::g_active_skip_draw_indexed = nullptr;
  auto pfn_draw_dev1 = reinterpret_cast<PFN_vkCmdDrawIndexed>(vkGetDeviceProcAddr(dev1, "vkCmdDrawIndexed"));
  auto pfn_draw_dev2 = reinterpret_cast<PFN_vkCmdDrawIndexed>(vkGetDeviceProcAddr(dev2, "vkCmdDrawIndexed"));
  assert(pfn_draw_dev1 == mock_draw_1);
  assert(pfn_draw_dev2 == mock_draw_2);

  // 2. vkCreateComputePipelines 已移除钩子，直接透传下游
  auto pfn_compute = reinterpret_cast<PFN_vkCreateComputePipelines>(
      vkGetDeviceProcAddr(dev1, "vkCreateComputePipelines"));
  assert(pfn_compute == mock_create_compute_pipelines);

  // 3. 设置绘制过滤函数后，挂钩子并按命令缓冲区所属设备正确分发
  game_core::g_active_skip_draw_indexed = skip_index_999;
  auto pfn_hooked = reinterpret_cast<PFN_vkCmdDrawIndexed>(vkGetDeviceProcAddr(dev1, "vkCmdDrawIndexed"));
  assert(pfn_hooked != mock_draw_1);

  FakeDispatchObject cmd1{g_dev1_obj.dispatch_key};
  FakeDispatchObject cmd2{g_dev2_obj.dispatch_key};
  pfn_hooked(reinterpret_cast<VkCommandBuffer>(&cmd1), 999, 1, 0, 0, 0); // 过滤
  pfn_hooked(reinterpret_cast<VkCommandBuffer>(&cmd1), 100, 1, 0, 0, 0); // 放行至 dev1
  pfn_hooked(reinterpret_cast<VkCommandBuffer>(&cmd2), 200, 1, 0, 0, 0); // 放行至 dev2
  assert(g_draw1_calls == 1);
  assert(g_draw2_calls == 1);

  // 4. 销毁 dev1 后快速路径刷新为 dev2，调用 cmd2 仍正常
  auto fpDestroyDevice = reinterpret_cast<PFN_vkDestroyDevice>(vkGetDeviceProcAddr(dev1, "vkDestroyDevice"));
  fpDestroyDevice(dev1, nullptr);
  pfn_hooked(reinterpret_cast<VkCommandBuffer>(&cmd2), 300, 1, 0, 0, 0);
  assert(g_draw2_calls == 2);

  // 5. vkCreateGraphicsPipelines: 无内联模块时零拷贝直通；链首内联模块时保留后续 pNext
  game_core::g_enabled = true;
  auto fpCreateGfx = reinterpret_cast<PFN_vkCreateGraphicsPipelines>(
      vkGetDeviceProcAddr(dev2, "vkCreateGraphicsPipelines"));
  assert(fpCreateGfx != nullptr);

  VkPipelineShaderStageCreateInfo plain_stage{};
  plain_stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
  plain_stage.stage = VK_SHADER_STAGE_FRAGMENT_BIT;
  VkGraphicsPipelineCreateInfo plain_ci{};
  plain_ci.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
  plain_ci.stageCount = 1;
  plain_ci.pStages = &plain_stage;
  VkPipeline pipe = VK_NULL_HANDLE;
  assert(fpCreateGfx(dev2, VK_NULL_HANDLE, 1, &plain_ci, nullptr, &pipe) == VK_SUCCESS);
  assert(g_last_pipeline_infos == &plain_ci);

  VkPipelineShaderStageRequiredSubgroupSizeCreateInfo extra{};
  extra.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_REQUIRED_SUBGROUP_SIZE_CREATE_INFO;
  std::vector<uint32_t> dummy_spv = { 0x07230203, 0x00010300, 0, 10, 0 };
  VkShaderModuleCreateInfo inline_mod{};
  inline_mod.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
  inline_mod.pNext = &extra;
  inline_mod.codeSize = dummy_spv.size() * sizeof(uint32_t);
  inline_mod.pCode = dummy_spv.data();

  VkPipelineShaderStageCreateInfo inline_stage{};
  inline_stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
  inline_stage.pNext = &inline_mod;
  inline_stage.stage = VK_SHADER_STAGE_FRAGMENT_BIT;
  VkGraphicsPipelineCreateInfo inline_ci{};
  inline_ci.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
  inline_ci.stageCount = 1;
  inline_ci.pStages = &inline_stage;
  assert(fpCreateGfx(dev2, VK_NULL_HANDLE, 1, &inline_ci, nullptr, &pipe) == VK_SUCCESS);
  assert(g_last_pipeline_infos != &inline_ci);
  assert(g_last_stage_pnext != &inline_mod);
  assert(g_last_mod_pnext == &extra);

  fpDestroyDevice(dev2, nullptr);
  auto fpDestroyInstance = reinterpret_cast<PFN_vkDestroyInstance>(
      vkGetInstanceProcAddr(instance, "vkDestroyInstance"));
  fpDestroyInstance(instance, nullptr);

  game_core::g_active_skip_draw_indexed = nullptr;
  std::cout << "All layer_dispatch unit tests PASSED.\n";
  return 0;
}
