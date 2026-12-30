#include "ge_vulkan_gpu_timer.hpp"

#include "ge_vulkan_driver.hpp"

#include "../source/Irrlicht/os.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>

namespace GE
{
// ----------------------------------------------------------------------------
GEVulkanGPUTimer::GEVulkanGPUTimer(GEVulkanDriver* vk)
{
    m_recording = NULL;
    m_device = vk->getDevice();
    m_valid_mask = 0;
    m_period = 0.0;
    m_times.fill(-1.0f);
    m_log = getenv("MK_GPU_TIMES") != NULL;
    m_log_sum.fill(0.0);
    m_log_longest = 0.0f;
    m_log_frames = 0;
    m_log_start = getMonoTimeMs();

#if defined(TILED_GPU)
    // Some drivers of phones have problems with timestamps, and nothing there
    // needs the times
    if (!m_log)
        return;
#endif

    uint32_t count = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(vk->getPhysicalDevice(), &count,
        NULL);
    std::vector<VkQueueFamilyProperties> families(count);
    vkGetPhysicalDeviceQueueFamilyProperties(vk->getPhysicalDevice(), &count,
        families.data());
    const uint32_t bits = vk->getGraphicsFamily() < count ?
        families[vk->getGraphicsFamily()].timestampValidBits : 0;
    m_period = vk->getPhysicalDeviceProperties().limits.timestampPeriod *
        0.000001;
    bool supported = bits > 0 && m_period > 0.0;
#if !defined(__APPLE__) || defined(DLOPEN_MOLTENVK)
    supported = supported && vkCreateQueryPool && vkDestroyQueryPool &&
        vkCmdResetQueryPool && vkCmdWriteTimestamp && vkGetQueryPoolResults;
#endif
    if (!supported)
    {
        if (m_log)
            os::Printer::log("This Vulkan driver has no timestamps for "
                "MK_GPU_TIMES", ELL_WARNING);
        return;
    }
    m_valid_mask = bits >= 64 ? ~(uint64_t)0 : ((uint64_t)1 << bits) - 1;

    VkQueryPoolCreateInfo pool_info = {};
    pool_info.sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO;
    pool_info.queryType = VK_QUERY_TYPE_TIMESTAMP;
    pool_info.queryCount = MAX_QUERIES;
    for (unsigned i = 0; i < GEVulkanDriver::getMaxFrameInFlight(); i++)
    {
        Frame frame;
        if (vkCreateQueryPool(m_device, &pool_info, NULL, &frame.m_pool) !=
            VK_SUCCESS)
        {
            for (Frame& f : m_frames)
                vkDestroyQueryPool(m_device, f.m_pool, NULL);
            m_frames.clear();
            return;
        }
        frame.m_passes.reserve(MAX_QUERIES);
        m_frames.push_back(frame);
    }
}   // GEVulkanGPUTimer

// ----------------------------------------------------------------------------
GEVulkanGPUTimer::~GEVulkanGPUTimer()
{
    for (Frame& frame : m_frames)
        vkDestroyQueryPool(m_device, frame.m_pool, NULL);
}   // ~GEVulkanGPUTimer

// ----------------------------------------------------------------------------
void GEVulkanGPUTimer::readFrame(unsigned frame)
{
    if (frame >= m_frames.size())
        return;
    std::vector<GEGPUPass>& passes = m_frames[frame].m_passes;
    if (passes.size() < 2)
        return;

    std::array<uint64_t, MAX_QUERIES> times;
    const VkResult result = vkGetQueryPoolResults(m_device,
        m_frames[frame].m_pool, 0, (uint32_t)passes.size(),
        passes.size() * sizeof(uint64_t), times.data(), sizeof(uint64_t),
        VK_QUERY_RESULT_64_BIT);
    if (result == VK_SUCCESS)
    {
        auto get_time = [&](size_t from, size_t to)->float
        {
            return (float)(((times[to] - times[from]) & m_valid_mask) *
                m_period);
        };
        const float whole = get_time(0, passes.size() - 1);
        // A timestamp can jump, e.g. when the GPU was asleep
        if (whole < 10000.0f)
        {
            m_times.fill(0.0f);
            for (size_t i = 0; i + 1 < passes.size(); i++)
                m_times[passes[i]] += get_time(i, i + 1);
            // The rest is the time between beginFrame and the first pass
            m_times[GGP_FRAME] = whole;
            if (!getGEConfig()->m_gpu_pass_times && !m_log)
                std::fill(m_times.begin() + GGP_FRAME + 1, m_times.end(), -1.0f);
            if (m_log)
                logTimes();
        }
    }
    // Never read it twice, e.g. if the next frame is not drawn
    passes.clear();
}   // readFrame

// ----------------------------------------------------------------------------
void GEVulkanGPUTimer::beginFrame(VkCommandBuffer cmd, unsigned frame)
{
    if (frame >= m_frames.size())
        return;
    m_recording = &m_frames[frame];
    m_recording->m_passes.clear();
    vkCmdResetQueryPool(cmd, m_recording->m_pool, 0, MAX_QUERIES);
    // The end of the pipeline is reached when the frame before is finished, so
    // the time spent on that one is not counted twice
    vkCmdWriteTimestamp(cmd, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,
        m_recording->m_pool, 0);
    m_recording->m_passes.push_back(GGP_FRAME);
}   // beginFrame

// ----------------------------------------------------------------------------
void GEVulkanGPUTimer::beginPass(VkCommandBuffer cmd, GEGPUPass pass)
{
    // One query is kept for the end of the frame
    if (!m_recording || (!getGEConfig()->m_gpu_pass_times && !m_log) ||
        m_recording->m_passes.size() + 1 >= MAX_QUERIES)
        return;
    vkCmdWriteTimestamp(cmd, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,
        m_recording->m_pool, (uint32_t)m_recording->m_passes.size());
    m_recording->m_passes.push_back(pass);
}   // beginPass

// ----------------------------------------------------------------------------
void GEVulkanGPUTimer::endFrame(VkCommandBuffer cmd)
{
    if (!m_recording)
        return;
    vkCmdWriteTimestamp(cmd, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,
        m_recording->m_pool, (uint32_t)m_recording->m_passes.size());
    m_recording->m_passes.push_back(GGP_FRAME);
    m_recording = NULL;
}   // endFrame

// ----------------------------------------------------------------------------
void GEVulkanGPUTimer::logTimes()
{
    static const std::array<const char*, GGP_COUNT> names =
    {{
        "frame", "shadow", "depth", "solid", "ao", "lighting", "transparent",
        "mask", "effects", "2d"
    }};
    for (unsigned i = 0; i < GGP_COUNT; i++)
        m_log_sum[i] += m_times[i];
    m_log_longest = std::max(m_log_longest, m_times[GGP_FRAME]);
    m_log_frames++;
    const uint64_t now = getMonoTimeMs();
    if (now - m_log_start < 5000)
        return;

    std::string line;
    char buf[64];
    for (unsigned i = 0; i < GGP_COUNT; i++)
    {
        snprintf(buf, sizeof(buf), "%s %.2f, ", names[i],
            m_log_sum[i] / m_log_frames);
        line += buf;
    }
    snprintf(buf, sizeof(buf), "longest %.2f, frames %u", m_log_longest,
        m_log_frames);
    line += buf;
    // IrrDriver leaves out what is less important than a warning
    os::Printer::log("GPU times in ms", line.c_str(), ELL_WARNING);

    m_log_sum.fill(0.0);
    m_log_longest = 0.0f;
    m_log_frames = 0;
    m_log_start = now;
}   // logTimes

}
