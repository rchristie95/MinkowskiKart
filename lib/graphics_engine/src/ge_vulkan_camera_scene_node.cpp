#include "ge_material_manager.hpp"
#include "ge_vulkan_camera_scene_node.hpp"

#include "ge_main.hpp"
#include "ge_vulkan_driver.hpp"
#include "ge_vulkan_fbo_texture.hpp"
#include "ge_vulkan_scene_manager.hpp"

namespace GE
{
// ----------------------------------------------------------------------------
GEVulkanCameraSceneNode::GEVulkanCameraSceneNode(irr::scene::ISceneNode* parent,
                                                 irr::scene::ISceneManager* mgr,
                                                 irr::s32 id,
                                           const irr::core::vector3df& position,
                                             const irr::core::vector3df& lookat)
                       : CCameraSceneNode(parent, mgr, id, position, lookat)
{
    memset(&m_ubo_data, 0, sizeof(m_ubo_data));
    m_warp_bubbles.fill(0.0f);
    static_cast<GEVulkanSceneManager*>(SceneManager)->addDrawCall(this);
}   // GEVulkanCameraSceneNode

// ----------------------------------------------------------------------------
GEVulkanCameraSceneNode::~GEVulkanCameraSceneNode()
{
    static_cast<GEVulkanSceneManager*>(SceneManager)->removeDrawCall(this);
}   // ~GEVulkanCameraSceneNode

// ----------------------------------------------------------------------------
void GEVulkanCameraSceneNode::render()
{
    irr::scene::CCameraSceneNode::render();

    m_ubo_data.m_view_matrix = ViewArea.getTransform(irr::video::ETS_VIEW);
    m_ubo_data.m_projection_matrix = ViewArea.getTransform(irr::video::ETS_PROJECTION);
    // https://matthewwellings.com/blog/the-new-vulkan-coordinate-system/
    // Vulkan clip space has inverted Y and half Z
    irr::core::matrix4 clip;
    clip[5] = -1.0f;
    clip[10] = 0.5f;
    clip[14] = 0.5f;
    m_ubo_data.m_projection_matrix = clip * m_ubo_data.m_projection_matrix;
    GEVulkanDriver* vk = getVKDriver();
    if (!vk->getRTTTexture() || vk->getRTTTexture()->useSwapChainOutput())
    {
        m_ubo_data.m_projection_matrix = vk->getPreRotationMatrix() *
            m_ubo_data.m_projection_matrix;
    }

    irr::core::matrix4 mat;
    ViewArea.getTransform(irr::video::ETS_VIEW).getInverse(mat);
    m_ubo_data.m_inverse_view_matrix = mat;

    m_ubo_data.m_projection_matrix.getInverse(mat);
    m_ubo_data.m_inverse_projection_matrix = mat;

    mat = m_ubo_data.m_projection_matrix * m_ubo_data.m_view_matrix;

    // Note: m_previous_pv_matrix is updated once per frame via
    // updatePreviousPVMatrix() (render() can run several times per frame,
    // which would collapse the previous matrix onto the current one and
    // break reprojection-based motion blur).
    m_ubo_data.m_projection_view_matrix = mat;

    m_ubo_data.m_projection_view_matrix.getInverse(
        m_ubo_data.m_inverse_projection_view_matrix);

    VkViewport vp = {};
    float scale = getGEConfig()->m_render_scale;
    if (vk->getSeparateRTTTexture())
        scale = 1.0f;
    vp.x = m_viewport.UpperLeftCorner.X * scale;
    vp.y = m_viewport.UpperLeftCorner.Y * scale;
    vp.width = m_viewport.getWidth() * scale;
    vp.height = m_viewport.getHeight() * scale;
    vk->getRotatedViewport(&vp, true/*handle_rtt*/);

    m_ubo_data.m_viewport.UpperLeftCorner.X = vp.x;
    m_ubo_data.m_viewport.UpperLeftCorner.Y = vp.y;
    m_ubo_data.m_viewport.LowerRightCorner.X = vp.width;
    m_ubo_data.m_viewport.LowerRightCorner.Y = vp.height;

    if (!vk->getRTTTexture() || vk->getRTTTexture()->useSwapChainOutput())
    {
        vp.x = vp.y = 0.0f;
        vp.width = vk->getCurrentRenderTargetSize().Width;
        vp.height = vk->getCurrentRenderTargetSize().Height;
        vk->getRotatedViewport(&vp, true/*handle_rtt*/);
        m_ubo_data.m_screensize.UpperLeftCorner.X = vp.width;
        m_ubo_data.m_screensize.UpperLeftCorner.Y = vp.height;
        m_ubo_data.m_screensize.LowerRightCorner.X = GEMaterialManager::getWetness();
        m_ubo_data.m_screensize.LowerRightCorner.Y =
            1.0f - GEMaterialManager::getSkyBrightness();
    }
    else
    {
        m_ubo_data.m_screensize.UpperLeftCorner.X = vk->getRTTTexture()->getSize().Width;
        m_ubo_data.m_screensize.UpperLeftCorner.Y = vk->getRTTTexture()->getSize().Height;
        m_ubo_data.m_screensize.LowerRightCorner.X = GEMaterialManager::getWetness();
        m_ubo_data.m_screensize.LowerRightCorner.Y =
            1.0f - GEMaterialManager::getSkyBrightness();
    }
    projectWarpBubbles(m_ubo_data.m_view_matrix, m_ubo_data.m_projection_matrix,
        m_ubo_data.m_viewport, m_warp_bubbles.data(),
        m_ubo_data.m_warp_bubbles);
}   // render

// ----------------------------------------------------------------------------
/** Where the warp bubbles are on the screen, for spacetime_effects.frag.
 *  \param vp Its lower right corner is the size of the viewport.
 *  \param bubbles Positions and radius of MAX_WARP_BUBBLES bubbles.
 *  \param out Positions on the screen in pixels, radius and distance. */
void GEVulkanCameraSceneNode::projectWarpBubbles(
    const irr::core::matrix4& view_matrix, const irr::core::matrix4& p,
    const irr::core::rectf& vp, const float* bubbles, float* out)
{
    std::fill(out, out + MAX_WARP_BUBBLES * 4, 0.0f);
    const float width = vp.LowerRightCorner.X;
    const float height = vp.LowerRightCorner.Y;
    // Also right if the screen is rotated
    const float focal_length = 0.5f * std::max(
        width * std::max(fabsf(p[0]), fabsf(p[4])),
        height * std::max(fabsf(p[1]), fabsf(p[5])));
    for (unsigned i = 0; i < MAX_WARP_BUBBLES; i++)
    {
        const float* bubble = &bubbles[i * 4];
        const float radius = bubble[3];
        if (radius <= 0.0f)
            continue;
        irr::core::vector3df view(bubble[0], bubble[1], bubble[2]);
        view_matrix.transformVect(view);
        // The approximation in the shader needs some distance
        if (view.Z < radius)
            continue;
        float clip[4];
        p.transformVect(clip, view);
        out[0] = vp.UpperLeftCorner.X + (clip[0] / clip[3] * 0.5f + 0.5f) *
            width;
        out[1] = vp.UpperLeftCorner.Y + (clip[1] / clip[3] * 0.5f + 0.5f) *
            height;
        out[2] = radius * focal_length / view.Z;
        out[3] = view.Z;
        out += 4;
    }
}   // projectWarpBubbles

// ----------------------------------------------------------------------------
irr::core::matrix4 GEVulkanCameraSceneNode::getPVM() const
{
    // Use the original unedited matrix for culling
    return ViewArea.getTransform(irr::video::ETS_PROJECTION) *
        ViewArea.getTransform(irr::video::ETS_VIEW);
}   // getPVM

}
