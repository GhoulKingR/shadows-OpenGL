#version 330 core

layout (location=0) in vec3 aPos;
layout (location=1) in vec3 aNormal;

uniform mat4 projection;
uniform mat4 view;
uniform mat4 model;
uniform mat3 model_normal;
uniform mat4 lightProjection;
uniform mat4 lightView;

out vec3 NORMAL;
out vec4 SHADOW_POS;

void main() {
    gl_Position = projection * view * model * vec4(aPos, 1.0);
    SHADOW_POS = lightProjection * lightView * model * vec4(aPos, 1.0);
    NORMAL = normalize(aNormal * model_normal);
}
