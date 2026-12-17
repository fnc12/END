// GeneralsX @feature fnc12 08/12/2026 The width of the terrain's textures from what the device can afford
// (Core/GameEngine/Include/Common/TerrainTextureSize.h).
#include <catch2/catch_all.hpp>

#include <cstdint>

#include "Common/TerrainTextureSize.h"

namespace {
    constexpr int fullWidth = 8192;

    constexpr std::uint64_t megabyte = 1024 * 1024;

    TerrainTextureDevice
    makeDevice(TerrainTextureProcess terrainTextureProcess, int maxTextureSize, std::uint64_t availableTextureMemory) {
        TerrainTextureDevice terrainTextureDevice;
        terrainTextureDevice.process = terrainTextureProcess;
        terrainTextureDevice.maxTextureSize = maxTextureSize;
        terrainTextureDevice.availableTextureMemory = availableTextureMemory;
        return terrainTextureDevice;
    }
}

TEST_CASE("TerrainTextureSize: the worst case of each step") {
    const TerrainTextureSize terrainTextureSize(fullWidth);
    CHECK(terrainTextureSize.smallestWidth() == 2048);
    CHECK(terrainTextureSize.worstCaseBytes(8192) == 512 * megabyte);
    CHECK(terrainTextureSize.worstCaseBytes(4096) == 128 * megabyte);
    CHECK(terrainTextureSize.worstCaseBytes(2048) == 32 * megabyte);
}

TEST_CASE("TerrainTextureSize: a 64-bit desktop with a big GPU keeps the full HD atlas") {
    const TerrainTextureSize terrainTextureSize(fullWidth);
    CHECK(terrainTextureSize.choose(makeDevice(TerrainTextureProcess::Desktop64Bit, 16384, 8192 * megabyte), 0) ==
          8192);
    // Nothing known about the device: no reason to make it smaller.
    CHECK(terrainTextureSize.choose(makeDevice(TerrainTextureProcess::Desktop64Bit, 0, 0), 0) == 8192);
    // Exactly enough free memory: four times the worst case.
    CHECK(terrainTextureSize.choose(makeDevice(TerrainTextureProcess::Desktop64Bit, 8192, 2048 * megabyte), 0) == 8192);
}

TEST_CASE("TerrainTextureSize: a 32-bit process gets a smaller atlas") {
    const TerrainTextureSize terrainTextureSize(fullWidth);
    CHECK(terrainTextureSize.processBudget(TerrainTextureProcess::Desktop32Bit) == 128 * megabyte);
    CHECK(terrainTextureSize.choose(makeDevice(TerrainTextureProcess::Desktop32Bit, 16384, 8192 * megabyte), 0) ==
          4096);
    CHECK(terrainTextureSize.choose(makeDevice(TerrainTextureProcess::Desktop32Bit, 0, 0), 0) == 4096);
    // A 32-bit process on a device with little free texture memory goes down further.
    CHECK(terrainTextureSize.choose(makeDevice(TerrainTextureProcess::Desktop32Bit, 16384, 256 * megabyte), 0) == 2048);
}

TEST_CASE("TerrainTextureSize: a phone or a tablet gets a smaller atlas") {
    const TerrainTextureSize terrainTextureSize(fullWidth);
    CHECK(terrainTextureSize.choose(makeDevice(TerrainTextureProcess::Mobile, 16384, 0), 0) == 4096);
}

TEST_CASE("TerrainTextureSize: the free texture memory halves the width until the worst case fits a quarter of it") {
    const TerrainTextureSize terrainTextureSize(fullWidth);
    CHECK(terrainTextureSize.choose(makeDevice(TerrainTextureProcess::Desktop64Bit, 16384, 2047 * megabyte), 0) ==
          4096);
    CHECK(terrainTextureSize.choose(makeDevice(TerrainTextureProcess::Desktop64Bit, 16384, 512 * megabyte), 0) == 4096);
    CHECK(terrainTextureSize.choose(makeDevice(TerrainTextureProcess::Desktop64Bit, 16384, 511 * megabyte), 0) == 2048);
    // Never below EA's own atlas, however little memory there is.
    CHECK(terrainTextureSize.choose(makeDevice(TerrainTextureProcess::Desktop64Bit, 16384, 16 * megabyte), 0) == 2048);
}

TEST_CASE("TerrainTextureSize: never wider than the GPU's largest texture") {
    const TerrainTextureSize terrainTextureSize(fullWidth);
    CHECK(terrainTextureSize.choose(makeDevice(TerrainTextureProcess::Desktop64Bit, 4096, 8192 * megabyte), 0) == 4096);
    CHECK(terrainTextureSize.choose(makeDevice(TerrainTextureProcess::Desktop64Bit, 6000, 0), 0) == 4096);
    CHECK(terrainTextureSize.choose(makeDevice(TerrainTextureProcess::Desktop64Bit, 2048, 0), 0) == 2048);
}

TEST_CASE("TerrainTextureSize: Options.ini TerrainTextureMaxSize is used instead of the budget") {
    const TerrainTextureSize terrainTextureSize(fullWidth);
    const TerrainTextureDevice bigDesktop = makeDevice(TerrainTextureProcess::Desktop64Bit, 16384, 8192 * megabyte);
    CHECK(terrainTextureSize.choose(bigDesktop, 4096) == 4096);
    CHECK(terrainTextureSize.choose(bigDesktop, 2048) == 2048);
    CHECK(terrainTextureSize.choose(bigDesktop, 8192) == 8192);
    // Other values go down to the next step, and stay between EA's atlas and the full one.
    CHECK(terrainTextureSize.choose(bigDesktop, 5000) == 4096);
    CHECK(terrainTextureSize.choose(bigDesktop, 100000) == 8192);
    CHECK(terrainTextureSize.choose(bigDesktop, 1024) == 2048);
    CHECK(terrainTextureSize.choose(bigDesktop, 1) == 2048);
    // It may ask a 32-bit process for the full atlas (a test, or a player who knows his machine) ...
    CHECK(terrainTextureSize.choose(makeDevice(TerrainTextureProcess::Desktop32Bit, 16384, 0), 8192) == 8192);
    // ... but never for more than the GPU can make.
    CHECK(terrainTextureSize.choose(makeDevice(TerrainTextureProcess::Desktop64Bit, 4096, 0), 8192) == 4096);
}
