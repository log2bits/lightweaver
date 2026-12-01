#include "application.h"
#include <SDL3/SDL.h>
#include <format>

Application::Application() : m_window("Lightweaver", 1280, 720), m_context(m_window), m_swapchain(m_window, m_context), m_renderer(m_context, m_swapchain) {}

void Application::run() {
    m_running = true;
    SDL_Event event;
    uint64_t lastTime = SDL_GetTicksNS();

    while (m_running) {
        if (m_minimized && SDL_WaitEvent(&event)) {
            handleEvent(event);
        }

        while (SDL_PollEvent(&event)) {
            handleEvent(event);
        }

        const uint64_t now = SDL_GetTicksNS();
        const float deltaSeconds = static_cast<float>(now - lastTime) / 1'000'000'000.0f;
        lastTime = now;

        m_camera.update(deltaSeconds, m_mouseCaptured);

        if (!m_minimized) {
            m_renderer.drawFrame(m_camera);
            updateWindowTitle(deltaSeconds);
        }
    }
}

void Application::updateWindowTitle(float deltaSeconds) {
    m_titleTimer += deltaSeconds;
    m_framesSinceTitle++;

    // averaged over half a second, the raw per frame number is unreadable
    if (m_titleTimer < 0.5f) {
        return;
    }

    const float fps = static_cast<float>(m_framesSinceTitle) / m_titleTimer;
    SDL_SetWindowTitle(m_window.handle(), std::format("Lightweaver - {:.0f} fps ({:.2f} ms)", fps, 1000.0f / fps).c_str());

    m_titleTimer = 0.0f;
    m_framesSinceTitle = 0;
}

void Application::handleEvent(const SDL_Event& event) {
    switch (event.type) {
    case SDL_EVENT_QUIT:
        m_running = false;
        break;
    case SDL_EVENT_WINDOW_MINIMIZED:
        m_minimized = true;
        break;
    case SDL_EVENT_WINDOW_RESTORED:
        m_minimized = false;
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        m_mouseCaptured = true;
        SDL_SetWindowRelativeMouseMode(m_window.handle(), true);
        break;
    case SDL_EVENT_KEY_DOWN:
        if (event.key.scancode == SDL_SCANCODE_ESCAPE) {
            m_mouseCaptured = false;
            SDL_SetWindowRelativeMouseMode(m_window.handle(), false);
        }
        break;
    default:
        break;
    }
}
