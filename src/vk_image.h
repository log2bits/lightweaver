#pragma once

#include <vulkan/vulkan_raii.hpp>
#include <vk_mem_alloc.h>

class VulkanContext;

// an image we allocate ourselves, plus its view
class AllocatedImage {
public:
    AllocatedImage() = default;
    AllocatedImage(const VulkanContext& context, vk::Extent2D extent, vk::Format format, vk::ImageUsageFlags usage);
    ~AllocatedImage();

    // No copying, but can move
    AllocatedImage(const AllocatedImage&) = delete;
    AllocatedImage& operator=(const AllocatedImage&) = delete;
    AllocatedImage(AllocatedImage&& other) noexcept;
    AllocatedImage& operator=(AllocatedImage&& other) noexcept;

    vk::Image image() const { return m_image; }
    const vk::raii::ImageView& view() const { return m_view; }
    vk::Format format() const { return m_format; }
    vk::Extent2D extent() const { return m_extent; }
    bool valid() const { return m_image != nullptr; }
    void swap(AllocatedImage& other) noexcept;

private:
    void release() noexcept;

    VmaAllocator m_allocator = nullptr;
    vk::Image m_image = nullptr;
    VmaAllocation m_allocation = nullptr;
    vk::raii::ImageView m_view = nullptr;
    vk::Format m_format = vk::Format::eUndefined;
    vk::Extent2D m_extent{};
};