#include "vk_renderer.h"
#include "vk_renderer.h"

#include "camera.h"
#include "fatal.h"

VulkanRenderer::VulkanRenderer(const VulkanContext& context, VulkanSwapchain& swapchain)
    : m_context(context), m_swapchain(swapchain),
      m_trianglePipeline(context.device(), "triangle.vert.spv", "triangle.frag.spv", swapchain.format(), sizeof(TrianglePush)) {
    create();
}

VulkanRenderer::~VulkanRenderer() {
    // throwing out of a destructor terminates, and there is nothing to recover to anyway
    try {
        m_context.device().waitIdle();
    } catch (...) {
    }
}

void VulkanRenderer::create() {
    const auto poolInfo = vk::CommandPoolCreateInfo()
        .setFlags(vk::CommandPoolCreateFlagBits::eResetCommandBuffer)
        .setQueueFamilyIndex(m_context.graphicsFamily());

    m_commandPool = vk::raii::CommandPool(m_context.device(), poolInfo);

    const auto commandBufferInfo = vk::CommandBufferAllocateInfo()
        .setCommandPool(*m_commandPool)
        .setLevel(vk::CommandBufferLevel::ePrimary)
        .setCommandBufferCount(kFramesInFlight);

    m_commandBuffers = m_context.device().allocateCommandBuffers(commandBufferInfo);

    const auto semaphoreInfo = vk::SemaphoreCreateInfo();

    const auto fenceInfo = vk::FenceCreateInfo()
        .setFlags(vk::FenceCreateFlagBits::eSignaled); // starts signaled or frame zero hangs

    m_imageAvailable.reserve(kFramesInFlight);
    m_inFlight.reserve(kFramesInFlight);

    for (uint32_t i = 0; i < kFramesInFlight; i++) {
        m_imageAvailable.emplace_back(m_context.device(), semaphoreInfo);
        m_inFlight.emplace_back(m_context.device(), fenceInfo);
    }

    createPresentSemaphores();
}

void VulkanRenderer::createPresentSemaphores() {
    // one per swapchain image, not per frame slot, since present waits per image
    const auto semaphoreInfo = vk::SemaphoreCreateInfo();

    m_renderFinished.clear();
    m_renderFinished.reserve(m_swapchain.images().size());

    for (size_t i = 0; i < m_swapchain.images().size(); i++) {
        m_renderFinished.emplace_back(m_context.device(), semaphoreInfo);
    }
}

void VulkanRenderer::recreateSwapchain() {
    m_swapchain.recreate(); // waits for idle, so the old semaphores are safe to drop
    createPresentSemaphores();
    m_frameIndex = 0;
}

void VulkanRenderer::recordCommands(const vk::raii::CommandBuffer& cmd, uint32_t imageIndex, const Camera& camera) const {
    const vk::Extent2D extent = m_swapchain.extent();
    const vk::Image swapchainImage = m_swapchain.images()[imageIndex];

    const auto wholeImage = vk::ImageSubresourceRange()
        .setAspectMask(vk::ImageAspectFlagBits::eColor)
        .setLevelCount(1)
        .setLayerCount(1);

    cmd.reset();
    cmd.begin(vk::CommandBufferBeginInfo().setFlags(vk::CommandBufferUsageFlagBits::eOneTimeSubmit));

    const auto toColorAttachment = vk::ImageMemoryBarrier2()
        // src stage has to match where imageAvailable is waited or this races the acquire
        .setSrcStageMask(vk::PipelineStageFlagBits2::eColorAttachmentOutput)
        .setDstStageMask(vk::PipelineStageFlagBits2::eColorAttachmentOutput)
        .setDstAccessMask(vk::AccessFlagBits2::eColorAttachmentWrite)
        .setOldLayout(vk::ImageLayout::eUndefined) // throws the old pixels away
        .setNewLayout(vk::ImageLayout::eColorAttachmentOptimal)
        .setSrcQueueFamilyIndex(vk::QueueFamilyIgnored)
        .setDstQueueFamilyIndex(vk::QueueFamilyIgnored)
        .setImage(swapchainImage)
        .setSubresourceRange(wholeImage);

    cmd.pipelineBarrier2(vk::DependencyInfo().setImageMemoryBarriers(toColorAttachment));

    const auto colorAttachment = vk::RenderingAttachmentInfo()
        .setImageView(*m_swapchain.views()[imageIndex])
        .setImageLayout(vk::ImageLayout::eColorAttachmentOptimal)
        .setLoadOp(vk::AttachmentLoadOp::eClear) // the clear is the load op, not a command
        .setStoreOp(vk::AttachmentStoreOp::eStore)
        .setClearValue(vk::ClearColorValue{0.0f, 0.0f, 0.0f, 1.0f});

    const auto renderingInfo = vk::RenderingInfo()
        .setRenderArea({{0, 0}, extent})
        .setLayerCount(1)
        .setColorAttachments(colorAttachment);

    cmd.beginRendering(renderingInfo);

    cmd.bindPipeline(vk::PipelineBindPoint::eGraphics, *m_trianglePipeline.pipeline());

    const float aspect = static_cast<float>(extent.width) / static_cast<float>(extent.height);
    const TrianglePush push{camera.viewProjection(aspect)};

    cmd.pushConstants<TrianglePush>(*m_trianglePipeline.layout(), vk::ShaderStageFlagBits::eVertex | vk::ShaderStageFlagBits::eFragment, 0, push);

    // dynamic state, so these go in every frame
    cmd.setViewport(0, vk::Viewport(0.0f, 0.0f, static_cast<float>(extent.width), static_cast<float>(extent.height), 0.0f, 1.0f));
    cmd.setScissor(0, vk::Rect2D({0, 0}, extent));

    cmd.draw(3, 1, 0, 0); // 3 vertices feeds gl_VertexIndex 0 to 2

    cmd.endRendering();

    const auto toPresentSrc = vk::ImageMemoryBarrier2()
        .setSrcStageMask(vk::PipelineStageFlagBits2::eColorAttachmentOutput)
        .setSrcAccessMask(vk::AccessFlagBits2::eColorAttachmentWrite)
        .setDstStageMask(vk::PipelineStageFlagBits2::eBottomOfPipe)
        .setOldLayout(vk::ImageLayout::eColorAttachmentOptimal)
        .setNewLayout(vk::ImageLayout::ePresentSrcKHR)
        .setSrcQueueFamilyIndex(vk::QueueFamilyIgnored)
        .setDstQueueFamilyIndex(vk::QueueFamilyIgnored)
        .setImage(swapchainImage)
        .setSubresourceRange(wholeImage);

    cmd.pipelineBarrier2(vk::DependencyInfo().setImageMemoryBarriers(toPresentSrc));

    cmd.end();
}

void VulkanRenderer::drawFrame(const Camera& camera) {
    // minimized leaves us with no swapchain, so keep retrying
    if (!m_swapchain.valid()) {
        recreateSwapchain();
        return;
    }

    const vk::raii::Device& device = m_context.device();
    const vk::raii::Fence& inFlight = m_inFlight[m_frameIndex];

    if (device.waitForFences(*inFlight, vk::True, UINT64_MAX) != vk::Result::eSuccess) {
        fatal("timed out waiting on an in-flight fence");
    }

    // the index comes back now, the semaphore signals later
    const auto [acquireResult, imageIndex] = m_swapchain.swapchain().acquireNextImage(UINT64_MAX, *m_imageAvailable[m_frameIndex]);

    if (acquireResult == vk::Result::eErrorOutOfDateKHR) {
        recreateSwapchain();
        return;
    }

    device.resetFences(*inFlight); // after the acquire, so an early return cannot strand it

    const vk::raii::CommandBuffer& cmd = m_commandBuffers[m_frameIndex];
    recordCommands(cmd, imageIndex, camera);

    const auto waitForImage = vk::SemaphoreSubmitInfo()
        .setSemaphore(*m_imageAvailable[m_frameIndex])
        // colour output rather than top of pipe, so vertex work can start early
        .setStageMask(vk::PipelineStageFlagBits2::eColorAttachmentOutput);

    const auto signalRenderDone = vk::SemaphoreSubmitInfo()
        .setSemaphore(*m_renderFinished[imageIndex])
        .setStageMask(vk::PipelineStageFlagBits2::eAllCommands);

    const auto commandBufferInfo = vk::CommandBufferSubmitInfo()
        .setCommandBuffer(*cmd);

    const auto submitInfo = vk::SubmitInfo2()
        .setWaitSemaphoreInfos(waitForImage)
        .setCommandBufferInfos(commandBufferInfo)
        .setSignalSemaphoreInfos(signalRenderDone);

    m_context.graphicsQueue().submit2(submitInfo, *inFlight);

    const vk::Semaphore renderFinished = *m_renderFinished[imageIndex];
    const vk::SwapchainKHR swapchain = *m_swapchain.swapchain();

    const auto presentInfo = vk::PresentInfoKHR()
        .setWaitSemaphores(renderFinished)
        .setSwapchains(swapchain)
        .setImageIndices(imageIndex);

    // suboptimal is a success code, so checking for errors alone would miss it
    const vk::Result presentResult = m_context.graphicsQueue().presentKHR(presentInfo);
    if (presentResult == vk::Result::eErrorOutOfDateKHR || presentResult == vk::Result::eSuboptimalKHR) {
        recreateSwapchain();
        return;
    }

    m_frameIndex = (m_frameIndex + 1) % kFramesInFlight;
}
