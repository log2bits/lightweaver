#pragma once
#include "vk_pipeline.h"
#include "vk_swapchain.h"
#include <glm/glm.hpp>
#include <vector>

class Camera;

class VulkanRenderer {
    static constexpr uint32_t kFramesInFlight = 2;

public:
    VulkanRenderer(const VulkanContext&, VulkanSwapchain&);
    ~VulkanRenderer();

    VulkanRenderer(const VulkanRenderer&) = delete;
    VulkanRenderer& operator=(const VulkanRenderer&) = delete;
    VulkanRenderer(VulkanRenderer&&) = delete;
    VulkanRenderer& operator=(VulkanRenderer&&) = delete;

    void drawFrame(const Camera& camera);

private:
    struct TrianglePush {
        glm::mat4 viewProjection;
    };

    void create();
    void createPresentSemaphores();
    void recreateSwapchain();

    // drawFrame handles the syncing around the frame, this handles what gets drawn in it
    void recordCommands(const vk::raii::CommandBuffer& cmd, uint32_t imageIndex, const Camera& camera) const;

    const VulkanContext& m_context;
    VulkanSwapchain& m_swapchain;
    GraphicsPipeline m_trianglePipeline;

    vk::raii::CommandPool m_commandPool = nullptr;
    std::vector<vk::raii::CommandBuffer> m_commandBuffers; // after the pool, so they die first
    std::vector<vk::raii::Semaphore> m_imageAvailable;
    std::vector<vk::raii::Fence> m_inFlight;
    std::vector<vk::raii::Semaphore> m_renderFinished;
    uint32_t m_frameIndex = 0;
};