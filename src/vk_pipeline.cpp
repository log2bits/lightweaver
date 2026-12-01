#include "vk_pipeline.h"
#include "vk_shader.h"

GraphicsPipeline::GraphicsPipeline(const vk::raii::Device& device, std::string_view vertexShader, std::string_view fragmentShader, vk::Format colorFormat, uint32_t pushConstantSize) {
    // only needed while the pipeline is being built
    const vk::raii::ShaderModule vertexModule = loadShader(device, vertexShader);
    const vk::raii::ShaderModule fragmentModule = loadShader(device, fragmentShader);

    const vk::PipelineShaderStageCreateInfo shaderStages[] = {
        vk::PipelineShaderStageCreateInfo()
            .setStage(vk::ShaderStageFlagBits::eVertex)
            .setModule(*vertexModule)
            .setPName("main"),
        vk::PipelineShaderStageCreateInfo()
            .setStage(vk::ShaderStageFlagBits::eFragment)
            .setModule(*fragmentModule)
            .setPName("main"),
    };

    // empty, the vertex shader makes its vertices up from gl_VertexIndex
    const auto noVertexBuffers = vk::PipelineVertexInputStateCreateInfo();

    const auto triangleList = vk::PipelineInputAssemblyStateCreateInfo()
        .setTopology(vk::PrimitiveTopology::eTriangleList);

    // counts still needed even though the values are dynamic
    const auto oneViewport = vk::PipelineViewportStateCreateInfo()
        .setViewportCount(1)
        .setScissorCount(1);

    const auto rasterization = vk::PipelineRasterizationStateCreateInfo()
        .setPolygonMode(vk::PolygonMode::eFill)
        .setCullMode(vk::CullModeFlagBits::eNone)
        .setFrontFace(vk::FrontFace::eCounterClockwise)
        .setLineWidth(1.0f); // has to be 1.0 unless wideLines is enabled, even for fills

    const auto noMultisampling = vk::PipelineMultisampleStateCreateInfo()
        .setRasterizationSamples(vk::SampleCountFlagBits::e1);

    const auto writeAllChannels = vk::PipelineColorBlendAttachmentState()
        .setBlendEnable(vk::False)
        // defaults to 0, which silently throws the fragment output away
        .setColorWriteMask(vk::ColorComponentFlagBits::eR | vk::ColorComponentFlagBits::eG | vk::ColorComponentFlagBits::eB | vk::ColorComponentFlagBits::eA);

    const auto noBlending = vk::PipelineColorBlendStateCreateInfo()
        .setAttachments(writeAllChannels);

    // dynamic so resizing does not rebuild the pipeline
    const vk::DynamicState dynamicStates[] = {vk::DynamicState::eViewport, vk::DynamicState::eScissor};

    const auto dynamicViewportAndScissor = vk::PipelineDynamicStateCreateInfo()
        .setDynamicStates(dynamicStates);

    const auto pushRange = vk::PushConstantRange()
        .setStageFlags(vk::ShaderStageFlagBits::eVertex | vk::ShaderStageFlagBits::eFragment)
        .setSize(pushConstantSize);

    m_layout = vk::raii::PipelineLayout(device, vk::PipelineLayoutCreateInfo()
        .setPushConstantRanges(pushRange));

    // no render pass under dynamic rendering, so the formats go in the pNext chain
    const auto attachmentFormats = vk::PipelineRenderingCreateInfo()
        .setColorAttachmentFormats(colorFormat);

    const auto pipelineInfo = vk::GraphicsPipelineCreateInfo()
        .setStages(shaderStages)
        .setPVertexInputState(&noVertexBuffers)
        .setPInputAssemblyState(&triangleList)
        .setPViewportState(&oneViewport)
        .setPRasterizationState(&rasterization)
        .setPMultisampleState(&noMultisampling)
        .setPColorBlendState(&noBlending)
        .setPDynamicState(&dynamicViewportAndScissor)
        .setLayout(*m_layout);

    const vk::StructureChain chain{pipelineInfo, attachmentFormats};

    // nullptr is the pipeline cache
    m_pipeline = device.createGraphicsPipeline(nullptr, chain.get<vk::GraphicsPipelineCreateInfo>());
}
