#pragma once

#include <vulkan/vulkan_raii.hpp>
#include <cstdint>
#include <format>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>
#include "assets.h"
#include "fatal.h"

inline vk::raii::ShaderModule loadShader(const vk::raii::Device& device, std::string_view fileName) {
    const std::string path = assetPath("shaders/" + std::string(fileName));

    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file) {
        fatal(std::format("could not open {}", path));
    }

    const std::streamoff byteCount = file.tellg();
    if (byteCount <= 0 || byteCount % 4 != 0) {
        fatal(std::format("{} is {} bytes, which is not a whole number of SPIR-V words", path, byteCount));
    }

    // SPIR-V is 32 bit words, so a uint32_t buffer keeps it aligned
    std::vector<uint32_t> words(static_cast<size_t>(byteCount) / 4);
    file.seekg(0);
    file.read(reinterpret_cast<char*>(words.data()), byteCount);

    // setCode works out the byte size itself
    return vk::raii::ShaderModule(device, vk::ShaderModuleCreateInfo().setCode(words));
}
