#pragma once

#include <string_view>

namespace end_editor::client {

    // GLSL 3.30 of the map view: the Metal shaders of the macOS client (MapView.swift) and the HLSL of the Windows
    // client (Render/Shaders.cs) ported. Matrices are glm's, column-major, multiplying column vectors.

    // The ground: 56-byte vertices (position, normal, base, blend and extra uv, blend and extra weights).
    inline constexpr std::string_view terrainVertexShader = R"(#version 330 core
layout(location = 0) in vec3 position;
layout(location = 1) in vec3 normal;
layout(location = 2) in vec2 uv;
layout(location = 3) in vec2 blendUv;
layout(location = 4) in vec2 extraUv;
layout(location = 5) in vec2 alpha;
uniform mat4 viewProjection;
out vec3 world;
out vec3 worldNormal;
out vec2 baseUv;
out vec2 blendTextureUv;
out vec2 extraTextureUv;
out vec2 weights;
void main() {
    gl_Position = viewProjection * vec4(position, 1.0);
    world = position;
    worldNormal = normal;
    baseUv = uv;
    blendTextureUv = blendUv;
    extraTextureUv = extraUv;
    weights = alpha;
}
)";

    inline constexpr std::string_view terrainFragmentShader = R"(#version 330 core
in vec3 world;
in vec3 worldNormal;
in vec2 baseUv;
in vec2 blendTextureUv;
in vec2 extraTextureUv;
in vec2 weights;
uniform sampler2D colorTexture;
uniform vec4 terrainToLight;
uniform vec4 terrainAmbient;
uniform vec4 terrainDiffuse;
uniform vec4 playable;
out vec4 fragmentColor;
void main() {
    vec3 color = texture(colorTexture, baseUv).rgb;
    color = mix(color, texture(colorTexture, blendTextureUv).rgb, weights.x);
    color = mix(color, texture(colorTexture, extraTextureUv).rgb, weights.y);
    float light = max(dot(normalize(worldNormal), terrainToLight.xyz), 0.0);
    color *= terrainAmbient.rgb + terrainDiffuse.rgb * light;
    // Outside the playable area, as WorldBuilder shades the border.
    if (world.x < playable.x || world.y < playable.y || world.x > playable.z || world.y > playable.w)
        color *= 0.55;
    fragmentColor = vec4(color, 1.0);
}
)";

    // The passability overlay: the impassable cells (the terrain's own triangles) in flat translucent red.
    inline constexpr std::string_view impassableFragmentShader = R"(#version 330 core
out vec4 fragmentColor;
void main() {
    fragmentColor = vec4(1.0, 0.1, 0.05, 0.45);
}
)";

    // Models, instanced: 36-byte vertices (position, normal, uv, bone) and per instance its transform (four
    // columns), its owner's color and its template's ColorTint.
    inline constexpr std::string_view modelVertexShader = R"(#version 330 core
layout(location = 0) in vec3 position;
layout(location = 1) in vec3 normal;
layout(location = 2) in vec2 uv;
layout(location = 3) in vec4 column0;
layout(location = 4) in vec4 column1;
layout(location = 5) in vec4 column2;
layout(location = 6) in vec4 column3;
layout(location = 7) in vec4 color;
layout(location = 8) in vec4 tint;
uniform mat4 viewProjection;
out vec3 worldNormal;
out vec2 textureUv;
out vec4 playerColor;
out vec4 colorTint;
void main() {
    mat4 transform = mat4(column0, column1, column2, column3);
    gl_Position = viewProjection * transform * vec4(position, 1.0);
    worldNormal = (transform * vec4(normal, 0.0)).xyz;
    textureUv = uv;
    playerColor = color;
    colorTint = tint;
}
)";

    // flags: x textured, y alpha test, z lit, w player color (1 by the texture's alpha, 2 the whole part tinted).
    inline constexpr std::string_view modelFragmentShader = R"(#version 330 core
in vec3 worldNormal;
in vec2 textureUv;
in vec4 playerColor;
in vec4 colorTint;
uniform sampler2D colorTexture;
uniform ivec4 flags;
uniform vec4 baseColor;
uniform vec4 objectToLight;
uniform vec4 objectAmbient;
uniform vec4 objectDiffuse;
out vec4 fragmentColor;
void main() {
    vec4 color = baseColor;
    if (flags.x != 0)
        color = texture(colorTexture, textureUv);
    if (flags.w == 1)
        color = vec4(mix(playerColor.rgb, color.rgb, color.a), 1.0);
    else if (flags.w == 2)
        color.rgb *= playerColor.rgb;
    if (flags.y != 0 && color.a < 0.375)
        discard;
    if (flags.z != 0) {
        float light = abs(dot(normalize(worldNormal), objectToLight.xyz));
        color.rgb *= objectAmbient.rgb + objectDiffuse.rgb * light;
    }
    // ColorTint multiplies the lit color, as the game's scene does.
    color.rgb *= colorTint.rgb;
    fragmentColor = color;
}
)";

    // Water: flat see-through surfaces, float x y z vertices.
    inline constexpr std::string_view waterVertexShader = R"(#version 330 core
layout(location = 0) in vec3 position;
uniform mat4 viewProjection;
uniform float repeatSize;
out vec2 textureUv;
void main() {
    gl_Position = viewProjection * vec4(position, 1.0);
    textureUv = position.xy / repeatSize;
}
)";

    inline constexpr std::string_view waterFragmentShader = R"(#version 330 core
in vec2 textureUv;
uniform sampler2D colorTexture;
uniform ivec4 flags;
uniform vec4 water;
uniform vec4 terrainAmbient;
uniform vec4 terrainDiffuse;
out vec4 fragmentColor;
void main() {
    vec3 color = flags.x != 0 ? texture(colorTexture, textureUv).rgb : vec3(0.25, 0.4, 0.6);
    color *= water.rgb * (terrainAmbient.rgb + terrainDiffuse.rgb);
    fragmentColor = vec4(color, water.a);
}
)";

    // Lines and flat triangles in one color (links, boxes, brushes, polygon triggers); in clip space with an
    // identity matrix.
    inline constexpr std::string_view lineVertexShader = R"(#version 330 core
layout(location = 0) in vec3 position;
uniform mat4 viewProjection;
void main() {
    gl_Position = viewProjection * vec4(position, 1.0);
}
)";

    inline constexpr std::string_view lineFragmentShader = R"(#version 330 core
uniform vec4 baseColor;
out vec4 fragmentColor;
void main() {
    fragmentColor = baseColor;
}
)";
}
