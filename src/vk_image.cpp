#include "vk_image.h"
#include <format>
#include <utility>
#include "vk_context.h"
#include "fatal.h"

namespace {

// depth formats want the depth aspect, everything else we make is colour
vk::ImageAspectFlags aspectFor(vk::Format format) {
    if (format == vk::Format::eD32Sfloat || format == vk::Format::eD16Unorm) {
        return vk::ImageAspectFlagBits::eDepth;
    }
    return vk::ImageAspectFlagBits::eColor;
}

} // namespace

AllocatedImage::AllocatedImage(const VulkanContext& context, vk::Extent2D extent, vk::Format format, vk::ImageUsageFlags usage)
    : m_allocator(context.allocator()),
      m_format(format),
      m_extent(extent) {

    const auto imageInfo = vk::ImageCreateInfo()
        .setImageType(vk::ImageType::e2D)
        .setFormat(format)
        .setExtent({extent.width, extent.height, 1})
        .setMipLevels(1)
        .setArrayLayers(1)
        .setSamples(vk::SampleCountFlagBits::e1)
        .setTiling(vk::ImageTiling::eOptimal)
        .setUsage(usage)
        .setInitialLayout(vk::ImageLayout::eUndefined);

    const VmaAllocationCreateInfo allocInfo{
        .usage = VMA_MEMORY_USAGE_AUTO,
    };

    const VkImageCreateInfo& cImageInfo = imageInfo; // VMA is C, so hand it the C version
    VkImage rawImage = VK_NULL_HANDLE;

    const VkResult result = vmaCreateImage(m_allocator, &cImageInfo, &allocInfo, &rawImage, &m_allocation, nullptr);
    if (result != VK_SUCCESS) {
        fatal(std::format("vmaCreateImage failed: {}", vk::to_string(static_cast<vk::Result>(result))));
    }

    m_image = rawImage;

    const auto range = vk::ImageSubresourceRange()
        .setAspectMask(aspectFor(format))
        .setLevelCount(1)
        .setLayerCount(1);

    const auto viewInfo = vk::ImageViewCreateInfo()
        .setImage(m_image)
        .setViewType(vk::ImageViewType::e2D)
        .setFormat(format)
        .setSubresourceRange(range);

    m_view = vk::raii::ImageView(context.device(), viewInfo);
}

AllocatedImage::~AllocatedImage() {
    release();
}

AllocatedImage::AllocatedImage(AllocatedImage&& other) noexcept {
    swap(other);
}

AllocatedImage& AllocatedImage::operator=(AllocatedImage&& other) noexcept {
    swap(other);
    return *this;
}

void AllocatedImage::release() noexcept {
    m_view = nullptr; // goes first, it points at the image
    if (m_image) {
        vmaDestroyImage(m_allocator, m_image, m_allocation);
        m_image = nullptr;
        m_allocation = nullptr;
    }
}

void AllocatedImage::swap(AllocatedImage& other) noexcept {
    std::swap(m_allocator, other.m_allocator);
    std::swap(m_image, other.m_image);
    std::swap(m_allocation, other.m_allocation);
    std::swap(m_view, other.m_view);
    std::swap(m_format, other.m_format);
    std::swap(m_extent, other.m_extent);
}