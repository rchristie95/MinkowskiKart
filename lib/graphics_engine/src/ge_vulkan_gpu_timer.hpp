#ifndef HEADER_GE_VULKAN_GPU_TIMER_HPP
#define HEADER_GE_VULKAN_GPU_TIMER_HPP

#include "vulkan_wrapper.h"

#include "ge_main.hpp"

#include <array>
#include <cstdint>
#include <vector>

namespace GE
{
class GEVulkanDriver;

/** Measures how long the GPU needs for a frame and for its passes, with
 *  timestamps in the command buffer. They are read when the fence of the frame
 *  is signalled, so nothing ever waits for them. Without support by the driver
 *  all functions do nothing and all times stay unknown. */
class GEVulkanGPUTimer
{
private:
    /** Enough for the passes of 8 cameras. */
    static const uint32_t MAX_QUERIES = 64;

    struct Frame
    {
        VkQueryPool m_pool;
        /** The pass that starts at each timestamp, the last one is the end. */
        std::vector<GEGPUPass> m_passes;
    };

    std::vector<Frame> m_frames;

    /** The frame that is recorded now, or NULL. */
    Frame* m_recording;

    VkDevice m_device;

    /** Unused high bits of a timestamp are undefined. */
    uint64_t m_valid_mask;

    /** Milliseconds of one step of a timestamp. */
    double m_period;

    /** Times of the last finished frame in ms, or -1 if unknown. */
    std::array<float, GGP_COUNT> m_times;

    /** MK_GPU_TIMES: the averages are logged every 5 seconds. */
    bool m_log;

    std::array<double, GGP_COUNT> m_log_sum;

    float m_log_longest;

    unsigned m_log_frames;

    uint64_t m_log_start;

    // ------------------------------------------------------------------------
    void logTimes();

public:
    // ------------------------------------------------------------------------
    GEVulkanGPUTimer(GEVulkanDriver* vk);
    // ------------------------------------------------------------------------
    ~GEVulkanGPUTimer();
    // ------------------------------------------------------------------------
    /** Call it after the fence of the frame has been waited for. */
    void readFrame(unsigned frame);
    // ------------------------------------------------------------------------
    /** Call it outside of a render pass before anything is drawn. */
    void beginFrame(VkCommandBuffer cmd, unsigned frame);
    // ------------------------------------------------------------------------
    /** All commands from now on belong to this pass. */
    void beginPass(VkCommandBuffer cmd, GEGPUPass pass);
    // ------------------------------------------------------------------------
    void endFrame(VkCommandBuffer cmd);
    // ------------------------------------------------------------------------
    float getTime(GEGPUPass pass) const              { return m_times[pass]; }
};   // GEVulkanGPUTimer

}

#endif
