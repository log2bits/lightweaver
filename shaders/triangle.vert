#version 450

layout(push_constant) uniform Push {
    mat4 viewProjection;
} push;

// equilateral, circumradius 0.5, centroid on the origin so it spins nicely later
const vec3 positions[3] = vec3[](
    vec3(0.0, 0.5, 0.0),
    vec3(0.4330127, -0.25, 0.0),
    vec3(-0.4330127, -0.25, 0.0)
);

const vec3 colors[3] = vec3[](
    vec3(1.0, 0.0, 0.0),
    vec3(0.0, 1.0, 0.0),
    vec3(0.0, 0.0, 1.0)
);

layout(location = 0) out vec3 fragColor;

void main() {
    gl_Position = push.viewProjection * vec4(positions[gl_VertexIndex], 1.0);
    fragColor = colors[gl_VertexIndex];
}