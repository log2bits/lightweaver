#pragma once

#include "vk_context.h"
#include "vk_swapchain.h"
#include "vk_renderer.h"
#include "window.h"
#include "camera.h"

union SDL_Event;

class Application {
public:
    Application();
    ~Application() = default;

    Application(const Application&) = delete;
    Application& operator=(const Application&) = delete;
    Application(Application&&) = delete;
    Application& operator=(Application&&) = delete;

    void run();

private:
    void handleEvent(const SDL_Event& event);
    void updateWindowTitle(float deltaSeconds);

    Window m_window;
    VulkanContext m_context;
    VulkanSwapchain m_swapchain;
    VulkanRenderer m_renderer;
    Camera m_camera;

    bool m_mouseCaptured = false;
    bool m_running = false;
    bool m_minimized = false;

    float m_titleTimer = 0.0f;
    uint32_t m_framesSinceTitle = 0;
};
