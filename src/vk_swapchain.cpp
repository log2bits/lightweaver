#include "vk_swapchain.h"
#include <algorithm>
#include <format>
#include <string>
#include "fatal.h"
#include "log.h"

namespace {

// preference order. fifo is last because it is the only mode the spec guarantees
vk::PresentModeKHR choosePresentMode(const std::vector<vk::PresentModeKHR>& available) {
    constexpr vk::PresentModeKHR preferred[] = {
        vk::PresentModeKHR::eImmediate,
        vk::PresentModeKHR::eMailbox,
        vk::PresentModeKHR::eFifo,
    };

    for (const vk::PresentModeKHR mode : preferred) {
        if (std::find(available.begin(), available.end(), mode) != available.end()) {
            return mode;
        }
    }

    return vk::PresentModeKHR::eFifo;
}

} // namespace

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

    vk::Extent2D newExtent = capabilities.currentExtent;
    if (newExtent.width == UINT32_MAX) { // pick a size
        newExtent = m_window.pixelSize();
        newExtent.width = std::clamp(newExtent.width, capabilities.minImageExtent.width, capabilities.maxImageExtent.width);
        newExtent.height = std::clamp(newExtent.height, capabilities.minImageExtent.height, capabilities.maxImageExtent.height);
    }

    // no swapchain is fine, the render loop just skips frames until there is one
    if (newExtent.width == 0 || newExtent.height == 0) {
        logInfo("window has zero size, skipping swapchain creation");
        return;
    }
    m_extent = newExtent;

    const std::vector<vk::PresentModeKHR> availableModes = m_context.physicalDevice().getSurfacePresentModesKHR(*m_context.surface());
    const vk::PresentModeKHR presentMode = choosePresentMode(availableModes);

    logInfo(std::format("swapchain: {} x {}, {} images, {}", m_extent.width, m_extent.height, imageCount, vk::to_string(presentMode)));

    const auto swapchainInfo = vk::SwapchainCreateInfoKHR()
        .setSurface(*m_context.surface())
        .setMinImageCount(imageCount)
        .setImageFormat(m_format)
        .setImageColorSpace(vk::ColorSpaceKHR::eSrgbNonlinear)
        .setImageExtent(m_extent)
        .setImageArrayLayers(1)
        .setImageUsage(vk::ImageUsageFlagBits::eColorAttachment)
        .setImageSharingMode(vk::SharingMode::eExclusive)
        .setPreTransform(capabilities.currentTransform)
        .setCompositeAlpha(vk::CompositeAlphaFlagBitsKHR::eOpaque)
        .setPresentMode(presentMode)
        .setClipped(vk::True);

    m_swapchain = vk::raii::SwapchainKHR(m_context.device(), swapchainInfo);
    m_images = m_swapchain.getImages();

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

    m_depth = AllocatedImage(m_context, newExtent, vk::Format::eD32Sfloat, vk::ImageUsageFlagBits::eDepthStencilAttachment);
}

void VulkanSwapchain::recreate() {
    m_context.device().waitIdle();
    destroy();
    create();
}

void VulkanSwapchain::destroy() noexcept {
    m_depth = {};
    m_imageViews.clear();
    m_swapchain = nullptr;
    m_images.clear();
    m_extent = vk::Extent2D{};
}

VulkanSwapchain::~VulkanSwapchain() {
    destroy();
}
