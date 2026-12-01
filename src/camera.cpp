#include "camera.h"
#include <SDL3/SDL.h>
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cmath>

namespace {

constexpr float kLookSpeed = 0.00125f; // radians per pixel of mouse travel
constexpr float kMoveSpeed = 3.0f;    // units per second
constexpr float kPitchLimit = 1.55f;  // just under 90 degrees

} // namespace

glm::vec3 Camera::forward() const {
    return glm::vec3(
        std::cos(m_pitch) * std::sin(m_yaw),
        std::sin(m_pitch),
        -std::cos(m_pitch) * std::cos(m_yaw)
    );
}

void Camera::update(float deltaSeconds, bool lookEnabled) {
    // polled every frame even when not looking, or the deltas pile up and we jump
    float mouseX = 0.0f;
    float mouseY = 0.0f;
    SDL_GetRelativeMouseState(&mouseX, &mouseY);

    if (lookEnabled) {
        m_yaw += mouseX * kLookSpeed;
        m_pitch = std::clamp(m_pitch - mouseY * kLookSpeed, -kPitchLimit, kPitchLimit);
    }

    const glm::vec3 ahead = forward();
    const glm::vec3 right = glm::normalize(glm::cross(ahead, glm::vec3(0.0f, 1.0f, 0.0f)));

    const bool* keys = SDL_GetKeyboardState(nullptr);
    glm::vec3 motion{0.0f};

    if (keys[SDL_SCANCODE_W]) motion += ahead;
    if (keys[SDL_SCANCODE_S]) motion -= ahead;
    if (keys[SDL_SCANCODE_D]) motion += right;
    if (keys[SDL_SCANCODE_A]) motion -= right;
    if (keys[SDL_SCANCODE_SPACE]) motion.y += 1.0f;
    if (keys[SDL_SCANCODE_LCTRL]) motion.y -= 1.0f;

    if (glm::length(motion) > 0.0f) {
        m_position += glm::normalize(motion) * kMoveSpeed * deltaSeconds;
    }
}

glm::mat4 Camera::viewProjection(float aspect) const {
    const glm::mat4 view = glm::lookAt(m_position, m_position + forward(), glm::vec3(0.0f, 1.0f, 0.0f));

    glm::mat4 proj = glm::perspective(glm::radians(60.0f), aspect, 0.1f, 100.0f);
    proj[1][1] *= -1.0f; // glm builds for opengl, vulkan's y points down

    return proj * view;
}