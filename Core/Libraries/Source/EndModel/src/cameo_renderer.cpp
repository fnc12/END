#include "end_model/cameo_renderer.h"

#include "end_model/model_loader.h"
#include "recording_model_files.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <memory>

namespace end_model {

    namespace {
        // Each picture is drawn this many times larger on each side, then averaged down (anti-aliasing).
        constexpr std::uint32_t supersampling = 4;
        constexpr float pi = 3.14159265358979f;
        constexpr float farAway = std::numeric_limits<float>::max();

        struct Vector3 {
            float x = 0;
            float y = 0;
            float z = 0;
        };

        Vector3 operator+(Vector3 a, Vector3 b) {
            return {a.x + b.x, a.y + b.y, a.z + b.z};
        }

        Vector3 operator-(Vector3 a, Vector3 b) {
            return {a.x - b.x, a.y - b.y, a.z - b.z};
        }

        Vector3 operator*(Vector3 a, float s) {
            return {a.x * s, a.y * s, a.z * s};
        }

        float dot(Vector3 a, Vector3 b) {
            return a.x * b.x + a.y * b.y + a.z * b.z;
        }

        Vector3 cross(Vector3 a, Vector3 b) {
            return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
        }

        Vector3 normalized(Vector3 a) {
            const float length = std::sqrt(dot(a, a));
            return length > 1e-12f ? a * (1.0f / length) : Vector3{0, 0, 1};
        }

        Vector3 transformPoint(const Matrix4& m, const float* p) {
            return {m[0] * p[0] + m[4] * p[1] + m[8] * p[2] + m[12],
                    m[1] * p[0] + m[5] * p[1] + m[9] * p[2] + m[13],
                    m[2] * p[0] + m[6] * p[1] + m[10] * p[2] + m[14]};
        }

        Vector3 transformDirection(const Matrix4& m, const float* d) {
            return {m[0] * d[0] + m[4] * d[1] + m[8] * d[2],
                    m[1] * d[0] + m[5] * d[1] + m[9] * d[2],
                    m[2] * d[0] + m[6] * d[1] + m[10] * d[2]};
        }

        struct Color {
            float r = 0;
            float g = 0;
            float b = 0;
            float a = 1;
        };

        Color mix(Color a, Color b, float t) {
            return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t, a.a + (b.a - a.a) * t};
        }

        // A triangle of the scene in model space with what it is drawn with.
        struct SceneVertex {
            Vector3 position;
            Vector3 normal;
            float u = 0;
            float v = 0;
        };

        struct SceneTriangle {
            std::array<SceneVertex, 3> sceneVertices;
            const Image* texture = nullptr;
            W3dBlend blend = W3dBlend::opaque;
            int houseColor = 0;
        };

        // The camera: where it stands, its axes, and how a direction maps onto the picture. A point's
        // "slope" is its sideways and upward distance divided by its depth along `forward`; the picture
        // shows slopes around `center` at `scale` pixels per unit of slope.
        struct Camera {
            Vector3 eye;
            Vector3 right;
            Vector3 up;
            Vector3 forward;
            float centerX = 0;
            float centerY = 0;
            float scale = 1;
            float panX = 0;  // pixels
            float panY = 0;
            float width = 0;
            float height = 0;

            float depthOf(Vector3 p) const {
                return dot(p - this->eye, this->forward);
            }

            // Picture position (x to the right, y down, in pixels) and depth.
            Vector3 project(Vector3 p) const {
                const Vector3 relative = p - this->eye;
                const float depth = dot(relative, this->forward);
                const float slopeX = dot(relative, this->right) / depth;
                const float slopeY = dot(relative, this->up) / depth;
                return {this->width * 0.5f + (slopeX - this->centerX) * this->scale + this->panX,
                        this->height * 0.5f - (slopeY - this->centerY) * this->scale - this->panY,
                        depth};
            }

            // The direction through a picture position, with a depth of 1 along `forward`.
            Vector3 rayThrough(float x, float y) const {
                const float slopeX = (x - this->width * 0.5f - this->panX) / this->scale + this->centerX;
                const float slopeY = -(y - this->height * 0.5f + this->panY) / this->scale + this->centerY;
                return this->forward + this->right * slopeX + this->up * slopeY;
            }
        };

        Color sample(const Image& image, float u, float v) {
            if (image.width == 0 || image.height == 0) {
                return {1, 1, 1, 1};
            }
            const float x = (u - std::floor(u)) * float(image.width) - 0.5f;
            const float y = (v - std::floor(v)) * float(image.height) - 0.5f;
            const float fx = std::floor(x);
            const float fy = std::floor(y);
            const float tx = x - fx;
            const float ty = y - fy;
            const auto wrap = [](long value, std::uint32_t size) {
                const long m = value % long(size);
                return std::uint32_t(m < 0 ? m + long(size) : m);
            };
            const auto texel = [&](long column, long row) {
                const std::size_t index =
                    (std::size_t(wrap(row, image.height)) * image.width + wrap(column, image.width)) * 4;
                return Color{image.rgba.at(index) / 255.0f,
                             image.rgba.at(index + 1) / 255.0f,
                             image.rgba.at(index + 2) / 255.0f,
                             image.rgba.at(index + 3) / 255.0f};
            };
            const long column = long(fx);
            const long row = long(fy);
            const Color top = mix(texel(column, row), texel(column + 1, row), tx);
            const Color bottom = mix(texel(column, row + 1), texel(column + 1, row + 1), tx);
            return mix(top, bottom, ty);
        }

        // A smooth pseudo-random value in [-1, 1] over the plane (the water's waves, the ground's grain).
        float ripple(float x, float y) {
            return 0.5f * std::sin(x * 1.7f + std::sin(y * 0.9f) * 2.0f) * std::sin(y * 1.3f + x * 0.4f) +
                   0.5f * std::sin(x * 0.6f - y * 2.3f + std::sin(x * 1.1f));
        }

        // The pixels being drawn: colour, depth, whether a model covers it, whether its shadow does.
        struct Canvas {
            std::uint32_t width = 0;
            std::uint32_t height = 0;
            std::vector<Color> colors;
            std::vector<float> depths;
            std::vector<std::uint8_t> modelCovered;
            std::vector<std::uint8_t> shadowed;

            Canvas(std::uint32_t canvasWidth, std::uint32_t canvasHeight) :
                width(canvasWidth), height(canvasHeight), colors(std::size_t(canvasWidth) * canvasHeight),
                depths(std::size_t(canvasWidth) * canvasHeight, farAway),
                modelCovered(std::size_t(canvasWidth) * canvasHeight, 0),
                shadowed(std::size_t(canvasWidth) * canvasHeight, 0) {}
        };

        // Calls `visit(x, y, weights)` for each pixel centre inside the triangle of picture positions
        // `a`, `b`, `c` (barycentric weights of a, b, c).
        template<class Visit>
        void rasterize(const Canvas& canvas, Vector3 a, Vector3 b, Vector3 c, Visit&& visit) {
            const float area = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
            if (std::fabs(area) < 1e-8f) {
                return;
            }
            const float minX = std::max(0.0f, std::floor(std::min({a.x, b.x, c.x})));
            const float maxX = std::min(float(canvas.width) - 1.0f, std::ceil(std::max({a.x, b.x, c.x})));
            const float minY = std::max(0.0f, std::floor(std::min({a.y, b.y, c.y})));
            const float maxY = std::min(float(canvas.height) - 1.0f, std::ceil(std::max({a.y, b.y, c.y})));
            for (float y = minY; y <= maxY; y += 1.0f) {
                for (float x = minX; x <= maxX; x += 1.0f) {
                    const float px = x + 0.5f;
                    const float py = y + 0.5f;
                    const float weightA = ((b.x - px) * (c.y - py) - (b.y - py) * (c.x - px)) / area;
                    const float weightB = ((c.x - px) * (a.y - py) - (c.y - py) * (a.x - px)) / area;
                    const float weightC = 1.0f - weightA - weightB;
                    if (weightA < 0 || weightB < 0 || weightC < 0) {
                        continue;
                    }
                    visit(std::uint32_t(x), std::uint32_t(y), std::array<float, 3>{weightA, weightB, weightC});
                }
            }
        }

        class Scene {
          public:
            Scene(const CameoRequest& cameoRequest, const ModelFiles& modelFiles, CameoPicture& cameoPicture) :
                cameoRequest(cameoRequest) {
                ModelLoader modelLoader(modelFiles);
                for (const auto& cameoModel: cameoRequest.cameoModels) {
                    auto loadedModel = std::make_unique<LoadedModel>(
                        modelLoader.load(cameoModel.name,
                                         ModelLoader::Hiding{"", cameoRequest.hiddenSubObjects},
                                         false));
                    for (const auto& warning: loadedModel->warnings) {
                        cameoPicture.warnings.push_back(cameoModel.name + ": " + warning);
                    }
                    if (!loadedModel->error.empty()) {
                        cameoPicture.warnings.push_back(cameoModel.name + ": " + loadedModel->error);
                        continue;
                    }
                    this->addModel(*loadedModel, cameoModel.offset, cameoModel.scale);
                    this->loadedModels.push_back(std::move(loadedModel));
                }
            }

            bool empty() const {
                return this->sceneTriangles.empty();
            }

            Camera frame(std::uint32_t width, std::uint32_t height) const {
                // What is under the water or the ground is not seen, so it is not framed either.
                const bool plane = this->cameoRequest.cameoBackground != CameoBackground::none;
                const auto seen = [&](Vector3 p) {
                    if (plane) {
                        p.z = std::max(p.z, this->cameoRequest.groundHeight);
                    }
                    return p;
                };
                Vector3 low{farAway, farAway, farAway};
                Vector3 high{-farAway, -farAway, -farAway};
                this->forEachPoint([&](Vector3 point) {
                    const Vector3 p = seen(point);
                    low = {std::min(low.x, p.x), std::min(low.y, p.y), std::min(low.z, p.z)};
                    high = {std::max(high.x, p.x), std::max(high.y, p.y), std::max(high.z, p.z)};
                });
                const Vector3 middle = (low + high) * 0.5f;
                const float radius = std::max(1.0f, std::sqrt(dot(high - low, high - low)) * 0.5f);
                const float yaw = this->cameoRequest.yaw * pi / 180.0f;
                const float pitch = std::clamp(this->cameoRequest.pitch, -89.0f, 89.0f) * pi / 180.0f;
                const Vector3 towardsCamera{std::cos(pitch) * std::cos(yaw),
                                            std::cos(pitch) * std::sin(yaw),
                                            std::sin(pitch)};

                Camera camera;
                // Far enough for a mild perspective, like the game's long lens.
                camera.eye = middle + towardsCamera * (radius * 4.0f);
                camera.forward = towardsCamera * -1.0f;
                camera.right = normalized(cross(camera.forward, Vector3{0, 0, 1}));
                camera.up = cross(camera.right, camera.forward);
                camera.width = float(width);
                camera.height = float(height);

                float lowX = farAway;
                float highX = -farAway;
                float lowY = farAway;
                float highY = -farAway;
                this->forEachPoint([&](Vector3 point) {
                    const Vector3 relative = seen(point) - camera.eye;
                    const float depth = dot(relative, camera.forward);
                    const float slopeX = dot(relative, camera.right) / depth;
                    const float slopeY = dot(relative, camera.up) / depth;
                    lowX = std::min(lowX, slopeX);
                    highX = std::max(highX, slopeX);
                    lowY = std::min(lowY, slopeY);
                    highY = std::max(highY, slopeY);
                });
                constexpr float margin = 0.9f;  // at zoom 1 the model fills 90 % of the tighter side
                const float spanX = std::max(highX - lowX, 1e-6f);
                const float spanY = std::max(highY - lowY, 1e-6f);
                camera.scale = std::min(float(width) * margin / spanX, float(height) * margin / spanY) *
                               std::max(this->cameoRequest.zoom, 0.01f);
                camera.centerX = (lowX + highX) * 0.5f;
                camera.centerY = (lowY + highY) * 0.5f;
                camera.panX = this->cameoRequest.pan.at(0) * float(width);
                camera.panY = this->cameoRequest.pan.at(1) * float(height);
                return camera;
            }

            float radius() const {
                Vector3 low{farAway, farAway, farAway};
                Vector3 high{-farAway, -farAway, -farAway};
                this->forEachPoint([&](Vector3 p) {
                    low = {std::min(low.x, p.x), std::min(low.y, p.y), std::min(low.z, p.z)};
                    high = {std::max(high.x, p.x), std::max(high.y, p.y), std::max(high.z, p.z)};
                });
                return std::max(1.0f, std::sqrt(dot(high - low, high - low)) * 0.5f);
            }

            const std::vector<SceneTriangle>& triangles() const {
                return this->sceneTriangles;
            }

          private:
            template<class Visit>
            void forEachPoint(Visit&& visit) const {
                for (const auto& sceneTriangle: this->sceneTriangles) {
                    for (const auto& sceneVertex: sceneTriangle.sceneVertices) {
                        visit(sceneVertex.position);
                    }
                }
            }

            void addModel(const LoadedModel& loadedModel, const std::array<float, 3>& offset, float scale) {
                const auto bones = poseHierarchy(loadedModel.hierarchy, nullptr, 0);
                const Vector3 shift{offset.at(0), offset.at(1), offset.at(2)};
                for (const auto& part: loadedModel.parts) {
                    // Hidden parts (damage states, muzzle flashes), and glows and shadows drawn over others.
                    if (part.hidden || part.blend == W3dBlend::additive || part.blend == W3dBlend::multiply) {
                        continue;
                    }
                    const Image* texture = nullptr;
                    if (!part.texture.empty()) {
                        const auto found = loadedModel.textures.find(part.texture);
                        if (found != loadedModel.textures.end()) {
                            texture = &found->second;
                        }
                    }
                    for (std::size_t index = 0; index + 2 < part.indices.size(); index += 3) {
                        SceneTriangle sceneTriangle;
                        sceneTriangle.texture = texture;
                        sceneTriangle.blend = part.blend;
                        sceneTriangle.houseColor = part.houseColor;
                        for (std::size_t corner = 0; corner < 3; ++corner) {
                            const auto& modelVertex = part.vertices.at(part.indices.at(index + corner));
                            const auto& bone = bones.at(std::min<std::size_t>(modelVertex.bone, bones.size() - 1));
                            auto& sceneVertex = sceneTriangle.sceneVertices.at(corner);
                            sceneVertex.position = transformPoint(bone, modelVertex.position) * scale + shift;
                            sceneVertex.normal = normalized(transformDirection(bone, modelVertex.normal));
                            sceneVertex.u = modelVertex.uv[0];
                            sceneVertex.v = modelVertex.uv[1];
                        }
                        this->sceneTriangles.push_back(sceneTriangle);
                    }
                }
            }

            const CameoRequest& cameoRequest;
            std::vector<std::unique_ptr<LoadedModel>> loadedModels;  // the textures the triangles point at
            std::vector<SceneTriangle> sceneTriangles;
        };

        class Painter {
          public:
            Painter(const CameoRequest& cameoRequest, const Camera& camera, float sceneRadius, Canvas& canvas) :
                cameoRequest(cameoRequest), camera(camera), sceneRadius(sceneRadius), canvas(canvas) {
                // The sun: from the viewer's upper left and a little behind the viewer, so the side the
                // camera sees is lit and the shadow falls behind and to the right, as in the game's cameos.
                const Vector3 towardsViewer = normalized(Vector3{-camera.forward.x, -camera.forward.y, 0.0f});
                this->sunDirection = normalized(camera.right * -0.6f + towardsViewer * 0.5f + Vector3{0, 0, 1.1f});
                this->houseColor = Color{cameoRequest.houseColor.at(0) / 255.0f,
                                         cameoRequest.houseColor.at(1) / 255.0f,
                                         cameoRequest.houseColor.at(2) / 255.0f,
                                         1.0f};
            }

            void paintBackground() {
                for (std::uint32_t y = 0; y < this->canvas.height; ++y) {
                    for (std::uint32_t x = 0; x < this->canvas.width; ++x) {
                        const std::size_t index = std::size_t(y) * this->canvas.width + x;
                        const Vector3 ray = this->camera.rayThrough(float(x) + 0.5f, float(y) + 0.5f);
                        if (this->cameoRequest.cameoBackground == CameoBackground::none) {
                            this->canvas.colors.at(index) = Color{0, 0, 0, 0};
                            continue;
                        }
                        const float height = this->camera.eye.z - this->cameoRequest.groundHeight;
                        if (ray.z < -1e-6f && height > 0) {
                            const float distance = height / -ray.z;  // the depth: the ray's depth is 1 per unit
                            const Vector3 point = this->camera.eye + ray * distance;
                            this->canvas.depths.at(index) = distance;
                            this->canvas.colors.at(index) = this->planeColor(point, distance);
                        } else {
                            this->canvas.colors.at(index) = this->skyColor(ray);
                        }
                    }
                }
            }

            // The models' shadow on the plane: each triangle pressed flat along the sun onto it.
            void paintShadows(const std::vector<SceneTriangle>& sceneTriangles) {
                if (this->cameoRequest.cameoBackground == CameoBackground::none || this->sunDirection.z <= 0.05f) {
                    return;
                }
                const float ground = this->cameoRequest.groundHeight;
                for (const auto& sceneTriangle: sceneTriangles) {
                    std::array<Vector3, 3> projected;
                    bool visible = true;
                    for (std::size_t corner = 0; corner < 3; ++corner) {
                        Vector3 p = sceneTriangle.sceneVertices.at(corner).position;
                        const float above = std::max(0.0f, p.z - ground);
                        p = p - this->sunDirection * (above / this->sunDirection.z);
                        p.z = ground;
                        projected.at(corner) = this->camera.project(p);
                        visible = visible && projected.at(corner).z > 0;
                    }
                    if (!visible) {
                        continue;
                    }
                    rasterize(this->canvas,
                              projected.at(0),
                              projected.at(1),
                              projected.at(2),
                              [&](std::uint32_t x, std::uint32_t y, const std::array<float, 3>&) {
                                  this->canvas.shadowed.at(std::size_t(y) * this->canvas.width + x) = 1;
                              });
                }
                for (std::size_t index = 0; index < this->canvas.colors.size(); ++index) {
                    if (this->canvas.shadowed.at(index) && this->canvas.depths.at(index) < farAway) {
                        auto& color = this->canvas.colors.at(index);
                        color = Color{color.r * 0.55f, color.g * 0.55f, color.b * 0.6f, color.a};
                    }
                }
            }

            void paintModels(const std::vector<SceneTriangle>& sceneTriangles) {
                // Opaque and alpha-tested first, then the blended ones over them.
                for (const bool blended: {false, true}) {
                    for (const auto& sceneTriangle: sceneTriangles) {
                        if ((sceneTriangle.blend == W3dBlend::alphaBlend) == blended) {
                            this->paintTriangle(sceneTriangle);
                        }
                    }
                }
            }

          private:
            Color skyColor(Vector3 ray) const {
                const float upward = std::clamp(normalized(ray).z, 0.0f, 1.0f);
                const Color horizon{0.78f, 0.80f, 0.78f, 1.0f};
                const Color zenith{0.38f, 0.52f, 0.72f, 1.0f};
                return mix(horizon, zenith, std::sqrt(upward));
            }

            Color planeColor(Vector3 point, float distance) const {
                // The pattern's size follows the scene's, so a battleship's sea looks like a gunboat's.
                const float unit = this->sceneRadius * 0.18f;
                const float grain = ripple(point.x / unit, point.y / unit);
                // Far away the plane fades into the horizon's haze.
                const float haze =
                    std::clamp((distance - this->sceneRadius * 4.0f) / (this->sceneRadius * 14.0f), 0.0f, 1.0f);
                const Color horizon{0.62f, 0.68f, 0.70f, 1.0f};
                Color color;
                if (this->cameoRequest.cameoBackground == CameoBackground::water) {
                    const Color deep{0.10f, 0.25f, 0.34f, 1.0f};
                    const Color crest{0.20f, 0.40f, 0.48f, 1.0f};
                    color = mix(deep, crest, 0.5f + 0.5f * grain);
                    // The sun's glitter on the waves.
                    const Vector3 view = normalized(this->camera.eye - point);
                    const Vector3 waveNormal =
                        normalized(Vector3{grain * 0.12f, ripple(point.y / unit, point.x / unit) * 0.12f, 1.0f});
                    const Vector3 reflected =
                        waveNormal * (2.0f * dot(waveNormal, this->sunDirection)) - this->sunDirection;
                    const float glitter = std::pow(std::max(0.0f, dot(reflected, view)), 40.0f) * 0.6f;
                    color = Color{color.r + glitter, color.g + glitter, color.b + glitter, 1.0f};
                } else {
                    const Color earth{0.42f, 0.36f, 0.26f, 1.0f};
                    const Color sand{0.60f, 0.53f, 0.39f, 1.0f};
                    color = mix(earth, sand, 0.5f + 0.5f * grain);
                }
                return mix(color, horizon, haze);
            }

            void paintTriangle(const SceneTriangle& sceneTriangle) {
                std::array<Vector3, 3> projected;
                for (std::size_t corner = 0; corner < 3; ++corner) {
                    projected.at(corner) = this->camera.project(sceneTriangle.sceneVertices.at(corner).position);
                    if (projected.at(corner).z <= 1e-3f) {
                        return;
                    }
                }
                const auto& a = sceneTriangle.sceneVertices.at(0);
                const auto& b = sceneTriangle.sceneVertices.at(1);
                const auto& c = sceneTriangle.sceneVertices.at(2);
                rasterize(this->canvas,
                          projected.at(0),
                          projected.at(1),
                          projected.at(2),
                          [&](std::uint32_t x, std::uint32_t y, const std::array<float, 3>& weights) {
                              // Perspective-correct weights: each corner's weight over its depth.
                              const float wa = weights.at(0) / projected.at(0).z;
                              const float wb = weights.at(1) / projected.at(1).z;
                              const float wc = weights.at(2) / projected.at(2).z;
                              const float sum = wa + wb + wc;
                              const float depth = 1.0f / sum;
                              const std::size_t index = std::size_t(y) * this->canvas.width + x;
                              if (depth >= this->canvas.depths.at(index)) {
                                  return;
                              }
                              const float ka = wa / sum;
                              const float kb = wb / sum;
                              const float kc = wc / sum;
                              Color surface{0.7f, 0.7f, 0.7f, 1.0f};
                              if (sceneTriangle.texture) {
                                  surface = sample(*sceneTriangle.texture,
                                                   a.u * ka + b.u * kb + c.u * kc,
                                                   a.v * ka + b.v * kb + c.v * kc);
                              }
                              if (sceneTriangle.houseColor == 1) {
                                  // ZHC texture: where its alpha is low, the player's colour shows.
                                  surface = Color{this->houseColor.r + (surface.r - this->houseColor.r) * surface.a,
                                                  this->houseColor.g + (surface.g - this->houseColor.g) * surface.a,
                                                  this->houseColor.b + (surface.b - this->houseColor.b) * surface.a,
                                                  1.0f};
                              } else if (sceneTriangle.houseColor == 2) {
                                  // HOUSECOLOR mesh: tinted as a whole.
                                  surface = Color{surface.r * this->houseColor.r,
                                                  surface.g * this->houseColor.g,
                                                  surface.b * this->houseColor.b,
                                                  surface.a};
                              }
                              if (sceneTriangle.blend == W3dBlend::alphaTest && surface.a < 0.5f) {
                                  return;
                              }
                              const Vector3 point = a.position * ka + b.position * kb + c.position * kc;
                              Vector3 normal = normalized(a.normal * ka + b.normal * kb + c.normal * kc);
                              if (dot(normal, this->camera.eye - point) < 0) {
                                  normal = normal * -1.0f;  // the side the camera sees
                              }
                              const float light = 0.48f + 0.72f * std::max(0.0f, dot(normal, this->sunDirection));
                              Color lit{std::min(1.0f, surface.r * light),
                                        std::min(1.0f, surface.g * light),
                                        std::min(1.0f, surface.b * light),
                                        1.0f};
                              auto& target = this->canvas.colors.at(index);
                              if (sceneTriangle.blend == W3dBlend::alphaBlend) {
                                  target = mix(target, lit, surface.a);
                                  if (surface.a < 0.5f) {
                                      return;  // mostly see-through: leaves the depth and the coverage
                                  }
                              } else {
                                  target = lit;
                              }
                              this->canvas.depths.at(index) = depth;
                              this->canvas.modelCovered.at(index) = 1;
                          });
            }

            const CameoRequest& cameoRequest;
            const Camera& camera;
            float sceneRadius;
            Canvas& canvas;
            Vector3 sunDirection;
            Color houseColor;
        };

        std::uint8_t toByte(float value) {
            return std::uint8_t(std::clamp(value, 0.0f, 1.0f) * 255.0f + 0.5f);
        }
    }

    CameoRenderer::CameoRenderer(const ModelFiles& modelFiles) : modelFiles(modelFiles) {}

    std::uint32_t CameoRenderer::version() const {
        return 1;
    }

    CameoPicture CameoRenderer::render(const CameoRequest& cameoRequest) const {
        CameoPicture cameoPicture;
        const std::uint32_t width = std::clamp<std::uint32_t>(cameoRequest.width, 1, 1024);
        const std::uint32_t height = std::clamp<std::uint32_t>(cameoRequest.height, 1, 1024);
        RecordingModelFiles recordingModelFiles(this->modelFiles);
        const Scene scene(cameoRequest, recordingModelFiles, cameoPicture);
        for (const auto& path: recordingModelFiles.paths()) {
            cameoPicture.sourcePaths.push_back(path);
        }
        if (scene.empty()) {
            cameoPicture.warnings.push_back("no model of the cameo could be drawn");
        }

        Canvas canvas(width * supersampling, height * supersampling);
        const Camera camera = scene.empty() ? Camera{} : scene.frame(canvas.width, canvas.height);
        if (!scene.empty()) {
            Painter painter(cameoRequest, camera, scene.radius(), canvas);
            painter.paintBackground();
            painter.paintShadows(scene.triangles());
            painter.paintModels(scene.triangles());
        }

        // Averaged down, with a soft darkening towards the corners as the game's cameos have.
        cameoPicture.image.width = width;
        cameoPicture.image.height = height;
        cameoPicture.image.rgba.assign(std::size_t(width) * height * 4, 0);
        for (std::uint32_t y = 0; y < height; ++y) {
            for (std::uint32_t x = 0; x < width; ++x) {
                Color sum{0, 0, 0, 0};
                bool covered = false;
                for (std::uint32_t sy = 0; sy < supersampling; ++sy) {
                    for (std::uint32_t sx = 0; sx < supersampling; ++sx) {
                        const std::size_t index =
                            std::size_t(y * supersampling + sy) * canvas.width + (x * supersampling + sx);
                        const Color& color = canvas.colors.at(index);
                        sum = Color{sum.r + color.r * color.a,
                                    sum.g + color.g * color.a,
                                    sum.b + color.b * color.a,
                                    sum.a + color.a};
                        covered = covered || canvas.modelCovered.at(index) != 0;
                    }
                }
                const float alpha = sum.a / float(supersampling * supersampling);
                const float unpremultiply = sum.a > 0 ? 1.0f / sum.a : 0.0f;
                const float dx = (float(x) + 0.5f) / float(width) - 0.5f;
                const float dy = (float(y) + 0.5f) / float(height) - 0.5f;
                const float vignette = 1.0f - 0.45f * (dx * dx + dy * dy);
                auto* pixel = &cameoPicture.image.rgba.at((std::size_t(y) * width + x) * 4);
                pixel[0] = toByte(sum.r * unpremultiply * vignette);
                pixel[1] = toByte(sum.g * unpremultiply * vignette);
                pixel[2] = toByte(sum.b * unpremultiply * vignette);
                pixel[3] = toByte(alpha);
                if (covered) {
                    ++cameoPicture.modelPixels;
                }
            }
        }
        return cameoPicture;
    }
}
