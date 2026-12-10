#pragma once

#include <string_view>

namespace end_editor::client {

    // GLSL 3.30 of the model preview: the Metal shader of the macOS client (ModelPreview.swift) and the HLSL of the
    // Windows client (Shaders.Preview) ported. Each vertex is moved by its bone's matrix of the current frame: the
    // core's pose (every frame's column-major 4x4 bone matrices) is a texture buffer, four texels a matrix.
    inline constexpr std::string_view previewVertexShader = R"(#version 330 core
layout(location = 0) in vec3 position;
layout(location = 1) in vec3 normal;
layout(location = 2) in vec2 uv;
layout(location = 3) in uint bone;
uniform mat4 viewProjection;
uniform samplerBuffer pose;
uniform int firstBone;
out vec3 worldNormal;
out vec2 textureUv;
void main() {
    int at = (firstBone + int(bone)) * 4;
    mat4 boneMatrix = mat4(texelFetch(pose, at), texelFetch(pose, at + 1), texelFetch(pose, at + 2), texelFetch(pose, at + 3));
    gl_Position = viewProjection * boneMatrix * vec4(position, 1.0);
    worldNormal = (boneMatrix * vec4(normal, 0.0)).xyz;
    textureUv = uv;
}
)";

    // flags: x textured, y alpha test, z lit, w player color (1 by the texture's alpha, 2 the whole part tinted). In
    // unit textures alpha marks the team color area, so it only cuts holes when the mesh's shader asks for alpha
    // testing.
    inline constexpr std::string_view previewFragmentShader = R"(#version 330 core
in vec3 worldNormal;
in vec2 textureUv;
uniform sampler2D colorTexture;
uniform vec4 lightDirection;
uniform vec4 baseColor;
uniform ivec4 flags;
uniform vec4 houseColor;
uniform vec4 tint;
out vec4 fragmentColor;
void main() {
    vec4 color = baseColor;
    if (flags.x != 0)
        color = texture(colorTexture, textureUv);
    if (flags.w == 1)
        color = vec4(mix(houseColor.rgb, color.rgb, color.a), 1.0);
    else if (flags.w == 2)
        color.rgb *= houseColor.rgb;
    if (flags.y != 0 && color.a < 0.375)
        discard;
    float light = 1.0;
    if (flags.z != 0)
        light = 0.45 + 0.55 * abs(dot(normalize(worldNormal), normalize(lightDirection.xyz)));
    fragmentColor = vec4(color.rgb * light * tint.rgb, color.a);
}
)";
}
