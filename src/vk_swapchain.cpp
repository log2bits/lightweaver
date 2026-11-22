#include "vk_swapchain.h"
#include <algorithm>
#include <format>
#include <string>
#include "fatal.h"
#include "log.h"

VulkanSwapchain::VulkanSwapchain(const Window& window, const VulkanContext& context) : m_window(window), m_context(context) {
    create();
}

void VulkanSwapchain::create() {
    const vk::SurfaceCapabilitiesKHR capabilities = m_context.physicalDevice().getSurfaceCapabilitiesKHR(*m_context.surface());

    uint32_t imageCount = std::max(3u, capabilities.minImageCount);
    if (capabilities.maxImageCount > 0) {
        imageCount = std::min(imageCount, capabilities.maxImageCount);
    }

    const std::vector<vk::SurfaceFormatKHR> availableFormats = m_context.physicalDevice().getSurfaceFormatsKHR(*m_context.surface());

    bool formatSupported = false;
    for (const vk::SurfaceFormatKHR& surfaceFormat : availableFormats) {
        if (surfaceFormat.format == m_format && surfaceFormat.colorSpace == vk::ColorSpaceKHR::eSrgbNonlinear) {
            formatSupported = true;
            break;
        }
    }

    if (!formatSupported) {
        std::string message = "VK_FORMAT_B8G8R8A8_SRGB / SRGB_NONLINEAR not supported. Available:\n";
        for (const vk::SurfaceFormatKHR& surfaceFormat : availableFormats) {
            message += std::format("  {} / {}\n", vk::to_string(surfaceFormat.format), vk::to_string(surfaceFormat.colorSpace));
        }
        fatal(message);
    }

    vk::Extent2D extent = capabilities.currentExtent;
    if (extent.width == UINT32_MAX) {
        extent = m_window.pixelSize();
        extent.width = std::clamp(extent.width, capabilities.minImageExtent.width, capabilities.maxImageExtent.width);
        extent.height = std::clamp(extent.height, capabilities.minImageExtent.height, capabilities.maxImageExtent.height);
    }

    // no swapchain is fine, the render loop just skips frames until there is one
    if (extent.width == 0 || extent.height == 0) {
        logInfo("window has zero size, skipping swapchain creation");
        return;
    }
    logInfo(std::format("swapchain: {} x {}, {} images", extent.width, extent.height, imageCount));

    const auto swapchainInfo = vk::SwapchainCreateInfoKHR()
        .setSurface(*m_context.surface())
        .setMinImageCount(imageCount)
        .setImageFormat(m_format)
        .setImageColorSpace(vk::ColorSpaceKHR::eSrgbNonlinear)
        .setImageExtent(extent)
        .setImageArrayLayers(1)
        .setImageUsage(vk::ImageUsageFlagBits::eColorAttachment)
        .setImageSharingMode(vk::SharingMode::eExclusive)
        .setPreTransform(capabilities.currentTransform)
        .setCompositeAlpha(vk::CompositeAlphaFlagBitsKHR::eOpaque)
        .setPresentMode(vk::PresentModeKHR::eFifo)
        .setClipped(vk::True);

    m_swapchain = vk::raii::SwapchainKHR(m_context.device(), swapchainInfo);

    m_images = m_swapchain.getImages();
    m_extent = extent;

    // mip and layer bases default to zero, so only the counts need setting
    const auto colorRange = vk::ImageSubresourceRange()
        .setAspectMask(vk::ImageAspectFlagBits::eColor)
        .setLevelCount(1)
        .setLayerCount(1);

    m_imageViews.reserve(m_images.size());
    for (const vk::Image& image : m_images) {
        const auto viewInfo = vk::ImageViewCreateInfo()
            .setImage(image)
            .setViewType(vk::ImageViewType::e2D)
            .setFormat(m_format)
            .setSubresourceRange(colorRange);

        m_imageViews.emplace_back(m_context.device(), viewInfo);
    }

    const auto depthImageInfo = vk::ImageCreateInfo()
        .setImageType(vk::ImageType::e2D)
        .setFormat(m_depthFormat)
        .setExtent({extent.width, extent.height, 1})
        .setMipLevels(1)
        .setArrayLayers(1)
        .setSamples(vk::SampleCountFlagBits::e1)
        .setTiling(vk::ImageTiling::eOptimal)
        .setUsage(vk::ImageUsageFlagBits::eDepthStencilAttachment)
        .setInitialLayout(vk::ImageLayout::eUndefined);

    const VmaAllocationCreateInfo depthAllocInfo{
        .flags = VMA_ALLOCATION_CREATE_DEDICATED_MEMORY_BIT,
        .usage = VMA_MEMORY_USAGE_AUTO,
    };

    const VkImageCreateInfo& cDepthImageInfo = depthImageInfo; // VMA is C, so hand it the C version
    VkImage depthImage = VK_NULL_HANDLE;

    const VkResult depthResult = vmaCreateImage(m_context.allocator(), &cDepthImageInfo, &depthAllocInfo, &depthImage, &m_depthAllocation, nullptr);
    if (depthResult != VK_SUCCESS) {
        fatal(std::format("vmaCreateImage failed: {}", vk::to_string(static_cast<vk::Result>(depthResult))));
    }

    m_depthImage = depthImage;

    const auto depthRange = vk::ImageSubresourceRange()
        .setAspectMask(vk::ImageAspectFlagBits::eDepth)
        .setLevelCount(1)
        .setLayerCount(1);

    const auto depthViewInfo = vk::ImageViewCreateInfo()
        .setImage(m_depthImage)
        .setViewType(vk::ImageViewType::e2D)
        .setFormat(m_depthFormat)
        .setSubresourceRange(depthRange);

    m_depthView = vk::raii::ImageView(m_context.device(), depthViewInfo);
}

void VulkanSwapchain::recreate() {
    m_context.device().waitIdle();
    destroy();
    create();
}

void VulkanSwapchain::destroy() noexcept {
    m_depthView = nullptr; // explicit, the depth image below is not raii

    if (m_depthImage) {
        vmaDestroyImage(m_context.allocator(), m_depthImage, m_depthAllocation);
        m_depthImage = nullptr;
        m_depthAllocation = nullptr;
    }

    m_imageViews.clear();
    m_swapchain = nullptr;
    m_images.clear();
    m_extent = vk::Extent2D{};
}

VulkanSwapchain::~VulkanSwapchain() {
    destroy();
}
