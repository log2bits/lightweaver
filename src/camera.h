#pragma once

#include <glm/glm.hpp>

class Camera {
public:
    void update(float deltaSeconds, bool lookEnabled);

    glm::mat4 viewProjection(float aspect) const;
    glm::vec3 position() const { return m_position; }

private:
    glm::vec3 forward() const;

    glm::vec3 m_position{0.0f, 0.0f, 2.0f};
    float m_yaw = 0.0f; // radians, zero looks down -z
    float m_pitch = 0.0f;
};