#include "assets/gltf_model.hpp"
#include "scene/pose.hpp"

#include <chrono>
#include <cmath>
#include <filesystem>
#include <utility>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {
void put16(std::vector<uint8_t>& bytes, size_t at, uint16_t value) {
    bytes[at] = uint8_t(value);
    bytes[at + 1] = uint8_t(value >> 8);
}

void put32(std::vector<uint8_t>& bytes, size_t at, uint32_t value) {
    for (int i = 0; i < 4; ++i) bytes[at + size_t(i)] = uint8_t(value >> (i * 8));
}

void putFloat(std::vector<uint8_t>& bytes, size_t at, float value) {
    uint32_t bits = 0;
    std::memcpy(&bits, &value, sizeof bits);
    put32(bytes, at, bits);
}

// A minimal MCM package containing one two-node transform tree and otherwise empty sections.
std::vector<uint8_t> transformTreePackage(uint16_t parent0, uint16_t parent1) {
    constexpr size_t modelSize = 240;
    std::vector<uint8_t> modelData(modelSize, 0);
    std::memcpy(modelData.data(), "MCM_", 4);
    size_t at = 12; // fixed MCM header

    for (int section = 0; section < 7; ++section) {
        put16(modelData, at, 0);
        at += 2;
    }
    put16(modelData, at, 1);
    at += 2;
    const size_t record = at;
    put32(modelData, at, 204); at += 4;
    put32(modelData, at, 0); at += 4;
    put32(modelData, at, 1); at += 4;
    put32(modelData, at, 0); at += 4;
    put32(modelData, at, 0); at += 4;
    put16(modelData, at, 2); at += 2;

    for (uint16_t parent : {parent0, parent1}) {
        put16(modelData, at, parent); at += 2;
        for (int axis = 0; axis < 3; ++axis)
            for (int component = 0; component < 3; ++component) {
                putFloat(modelData, at, axis == component ? 1.0f : 0.0f);
                at += 4;
            }
        for (int i = 0; i < 3; ++i) { putFloat(modelData, at, 0.0f); at += 4; }
        for (int i = 0; i < 3; ++i) { putFloat(modelData, at, 1.0f); at += 4; }
        modelData[at++] = 0;
        for (int i = 0; i < 7; ++i) { putFloat(modelData, at, 0.0f); at += 4; }
    }
    if (at != record + 204) return {};
    for (int section = 8; section < 12; ++section) {
        put16(modelData, at, 0);
        at += 2;
    }
    if (at != modelData.size()) return {};

    std::vector<uint8_t> package(24 + modelData.size(), 0);
    put32(package, 0, 24);
    put32(package, 4, uint32_t(modelData.size()));
    std::memcpy(package.data() + 24, modelData.data(), modelData.size());
    return package;
}
int exerciseGlbBridge(cr::Model& model) {
    cr::Mesh triangle;
    triangle.positions = {0, 0, 0, 1, 0, 0, 0, 1, 0};
    triangle.uvs = {0, 0, 1, 0, 0, 1};
    triangle.colors = {255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255};
    triangle.hasColors = true;
    triangle.indices = {0, 1, 2};
    triangle.posOf = {0, 1, 2};
    triangle.bindPositions = triangle.positions;
    triangle.attachNode = 0;
    triangle.skinned = true;
    triangle.boneNodes = {0, 1};
    triangle.influenceCount = {2, 2, 2};
    triangle.influenceBone = {0, 1, 0, 1, 0, 1, 0, 0, 0, 0, 0, 0};
    triangle.influenceWeight = {0.75f, 0.25f, 0.5f, 0.5f, 0.25f, 0.75f, 0, 0, 0, 0, 0, 0};
    model.meshes.push_back(std::move(triangle));

    cr::Track translation;
    translation.type = 1;
    translation.comps = 3;
    for (int frame : {0, 10}) {
        cr::Key key;
        key.time = float(frame);
        key.mode = 1;
        key.n = 1;
        key.v[0] = float(frame) * 0.2f;
        translation.keys.push_back(key);
    }
    cr::Action motion;
    motion.name = "model-loader-two-bone-motion";
    motion.duration = 10;
    motion.segments.resize(2);
    motion.segments[0].push_back(translation);
    model.actions.push_back(motion);

    std::error_code ec;
    const auto temp = std::filesystem::temp_directory_path(ec);
    if (ec) {
        std::fprintf(stderr, "model-loader: no temporary directory: %s\n", ec.message().c_str());
        return 1;
    }
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    const std::string path = (temp / ("cr-model-loader-" + std::to_string(stamp) + ".glb")).string();

    int problems = 0;
    std::string error;
    cr::GltfExportStats exported;
    if (!cr::exportGlb(model, model.actions, path, &error, &exported)) {
        std::fprintf(stderr, "model-loader: GLB export failed: %s\n", error.c_str());
        return 1;
    }
    problems += exported.meshes != 1 || exported.triangles != 1 || exported.animations != 1 ||
                exported.channels < 1 || exported.bytes < 32;

    cr::Model replacement = model;
    cr::GltfImportStats imported;
    error.clear();
    if (!cr::applyGltfReplacement(replacement, path, &error, &imported)) {
        std::fprintf(stderr, "model-loader: GLB round-trip import failed: %s\n", error.c_str());
        std::filesystem::remove(path, ec);
        return problems + 1;
    }
    problems += imported.meshes != 1 || imported.vertices != 3 || imported.triangles != 1 ||
                imported.unmatchedJoints != 0;
    problems += replacement.meshes.size() != 1;
    if (replacement.meshes.size() == 1) {
        const cr::Mesh& mesh = replacement.meshes.front();
        problems += mesh.indices != std::vector<uint32_t>({0, 1, 2});
        problems += mesh.positions.size() != 9 || mesh.bindPositions.size() != 9;
        problems += mesh.uvs != model.meshes.front().uvs;
        problems += mesh.colors != model.meshes.front().colors || !mesh.hasColors;
        problems += mesh.attachNode != 0 || !mesh.skinned;
        problems += mesh.boneNodes != std::vector<int>({0, 1});
        problems += mesh.influenceCount != model.meshes.front().influenceCount;
        problems += mesh.influenceBone != model.meshes.front().influenceBone;
        problems += mesh.influenceWeight.size() != model.meshes.front().influenceWeight.size();
        if (mesh.influenceWeight.size() == model.meshes.front().influenceWeight.size())
            for (size_t i = 0; i < mesh.influenceWeight.size(); ++i)
                problems += std::fabs(mesh.influenceWeight[i] - model.meshes.front().influenceWeight[i]) > 1e-5f;
    }

    // Compare the production skinning path before and after the GLB round trip throughout the motion.
    for (float time : {0.0f, 2.5f, 5.0f, 7.5f, 10.0f}) {
        std::vector<cr::Mat4> sourceWorld, replacementWorld;
        std::vector<float> sourcePoints, replacementPoints;
        cr::computeWorld(model.skeleton, &model.actions.front(), time, sourceWorld);
        cr::computeWorld(replacement.skeleton, &replacement.actions.front(), time, replacementWorld);
        cr::skinMesh(model, model.meshes.front(), sourceWorld, sourcePoints);
        if (!replacement.meshes.empty())
            cr::skinMesh(replacement, replacement.meshes.front(), replacementWorld, replacementPoints);
        problems += sourcePoints.size() != replacementPoints.size();
        if (sourcePoints.size() == replacementPoints.size())
            for (size_t i = 0; i < sourcePoints.size(); ++i)
                problems += !std::isfinite(replacementPoints[i]) ||
                            std::fabs(sourcePoints[i] - replacementPoints[i]) > 1e-4f;
    }

    // The exported node hierarchy must still be the two-node repaired tree, not a cycle.
    problems += replacement.skeleton.nodes.size() != 2;
    if (replacement.skeleton.nodes.size() == 2) {
        problems += replacement.skeleton.nodes[0].parent != 1;
        problems += replacement.skeleton.nodes[1].parent != -1;
    }
    std::filesystem::remove(path, ec);
    return problems;
}

} // namespace

int main() {
    int problems = 0;

    // A valid package marker at offset 8.
    std::vector<uint8_t> valid(16, 0);
    put32(valid, 0, 8);
    std::memcpy(valid.data() + 8, "MCM_", 4);
    problems += !cr::isModelPackage(valid);

    // offset + 4 wraps in uint32 arithmetic; it must not be used to form a pointer.
    std::vector<uint8_t> wrapped(16, 0);
    put32(wrapped, 0, 0xfffffffcu);
    problems += cr::isModelPackage(wrapped);

    // The package table points at an MCM_ record whose declared size omits its fixed header.
    std::vector<uint8_t> shortHeader(16, 0);
    put32(shortHeader, 0, 8);
    put32(shortHeader, 4, 8);
    std::memcpy(shortHeader.data() + 8, "MCM_", 4);
    cr::Model model;
    std::string error;
    const bool loaded = cr::loadModelPackage(shortHeader, model, &error, false);
    problems += loaded || error != "model header truncated";

    // A two-node cycle must be cut into a tree for downstream GLB export.
    auto cycle = transformTreePackage(1, 0);
    cr::Model cyclic;
    error.clear();
    const bool cycleLoaded = !cycle.empty() && cr::loadModelPackage(cycle, cyclic, &error, false);
    problems += !cycleLoaded;
    if (cycleLoaded) {
        problems += cyclic.skeleton.nodes.size() != 2;
        if (cyclic.skeleton.nodes.size() == 2) {
            problems += cyclic.skeleton.nodes[0].parent != 1;
            problems += cyclic.skeleton.nodes[1].parent != -1;
            // Exercise the same export/import bridge used by crtool gltfcheck and HD replacements.
            problems += exerciseGlbBridge(cyclic);
        }
    }

    // A valid parent chain must retain both parent links exactly.
    auto chain = transformTreePackage(0xffffu, 0);
    cr::Model acyclic;
    error.clear();
    const bool chainLoaded = !chain.empty() && cr::loadModelPackage(chain, acyclic, &error, false);
    problems += !chainLoaded;
    if (chainLoaded && acyclic.skeleton.nodes.size() == 2) {
        problems += acyclic.skeleton.nodes[0].parent != -1;
        problems += acyclic.skeleton.nodes[1].parent != 0;
    } else if (chainLoaded) {
        ++problems;
    }

    std::printf("model loader/GLB bridge: package bounds, repaired hierarchy, two-bone animation round trip; %d problems\n", problems);
    return problems ? 1 : 0;
}
