#pragma once

#include <vulkan/vulkan_raii.hpp>
#include <string_view>

class GraphicsPipeline {
public:
    GraphicsPipeline(const vk::raii::Device& device, std::string_view vertexShader, std::string_view fragmentShader, vk::Format colorFormat, uint32_t pushConstantSize);

    GraphicsPipeline(const GraphicsPipeline&) = delete;
    GraphicsPipeline& operator=(const GraphicsPipeline&) = delete;
    GraphicsPipeline(GraphicsPipeline&&) = delete;
    GraphicsPipeline& operator=(GraphicsPipeline&&) = delete;

    const vk::raii::Pipeline& pipeline() const { return m_pipeline; }
    const vk::raii::PipelineLayout& layout() const { return m_layout; }

private:
    vk::raii::PipelineLayout m_layout = nullptr; // declared first so the pipeline dies first
    vk::raii::Pipeline m_pipeline = nullptr;
};
