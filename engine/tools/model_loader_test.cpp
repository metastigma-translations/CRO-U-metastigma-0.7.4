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
    auto check = [&](bool failed, const std::string& what) {
        if (failed) {
            std::fprintf(stderr, "model-loader: FAIL %s\\n", what.c_str());
            ++problems;
        }
    };
    std::string error;
    cr::GltfExportStats exported;
    if (!cr::exportGlb(model, model.actions, path, &error, &exported)) {
        std::fprintf(stderr, "model-loader: GLB export failed: %s\n", error.c_str());
        return 1;
    }
    check(exported.meshes != 1, "GLB export mesh count");
    check(exported.triangles != 1, "GLB export triangle count");
    check(exported.animations != 1, "GLB export animation count");
    check(exported.channels < 1, "GLB export has no animation channels");
    check(exported.bytes < 32, "GLB export is unexpectedly small");

    cr::Model replacement = model;
    cr::GltfImportStats imported;
    error.clear();
    if (!cr::applyGltfReplacement(replacement, path, &error, &imported)) {
        std::fprintf(stderr, "model-loader: GLB round-trip import failed: %s\n", error.c_str());
        std::filesystem::remove(path, ec);
        return problems + 1;
    }
    check(imported.meshes != 1, "GLB import mesh count");
    check(imported.vertices != 3, "GLB import vertex count");
    check(imported.triangles != 1, "GLB import triangle count");
    check(imported.unmatchedJoints != 0, "GLB import has unmatched skeleton joints");
    check(replacement.meshes.size() != 1, "replacement mesh vector size");
    if (replacement.meshes.size() == 1) {
        const auto dumpMesh = [](const char* label, const cr::Mesh& value) {
            std::fprintf(stderr, "model-loader: %s skinned=%d attach=%d positions=%zu bind=%zu\\n",
                         label, int(value.skinned), value.attachNode, value.positions.size(), value.bindPositions.size());
            std::fprintf(stderr, "model-loader: %s boneNodes", label);
            for (int v : value.boneNodes) std::fprintf(stderr, " %d", v);
            std::fprintf(stderr, "\\nmodel-loader: %s influenceCount", label);
            for (uint8_t v : value.influenceCount) std::fprintf(stderr, " %u", unsigned(v));
            std::fprintf(stderr, "\\nmodel-loader: %s influenceBone", label);
            for (uint8_t v : value.influenceBone) std::fprintf(stderr, " %u", unsigned(v));
            std::fprintf(stderr, "\\nmodel-loader: %s influenceWeight", label);
            for (float v : value.influenceWeight) std::fprintf(stderr, " %.6f", double(v));
            std::fprintf(stderr, "\\n");
        };
        dumpMesh("source", model.meshes.front());
        dumpMesh("replacement", replacement.meshes.front());
        const cr::Mesh& mesh = replacement.meshes.front();
        check(mesh.indices != std::vector<uint32_t>({0, 1, 2}), "triangle indices not preserved");
        check(mesh.positions.size() != 9, "replacement position count");
        check(mesh.bindPositions.size() != 9, "replacement bind-position count");
        check(mesh.uvs != model.meshes.front().uvs, "UVs not preserved");
        check(mesh.colors != model.meshes.front().colors || !mesh.hasColors, "vertex colours not preserved");
        check(mesh.attachNode != 0, "mesh attachment node not preserved");
        check(!mesh.skinned, "skinned flag not preserved");
        check(mesh.boneNodes != std::vector<int>({0, 1}), "bone node mapping not preserved");
        check(mesh.influenceCount != model.meshes.front().influenceCount, "influence counts not preserved");
        check(mesh.influenceBone != model.meshes.front().influenceBone, "influence bone slots not preserved");
        check(mesh.influenceWeight.size() != model.meshes.front().influenceWeight.size(), "influence weight array size not preserved");
        if (mesh.influenceWeight.size() == model.meshes.front().influenceWeight.size()) {
            int mismatches = 0;
            for (size_t i = 0; i < mesh.influenceWeight.size(); ++i)
                mismatches += std::fabs(mesh.influenceWeight[i] - model.meshes.front().influenceWeight[i]) > 1e-5f;
            check(mismatches != 0, "influence weights differ at " + std::to_string(mismatches) + " slots");
        }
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
        check(sourcePoints.size() != replacementPoints.size(),
              "skinned vertex count differs at frame " + std::to_string(time));
        if (sourcePoints.size() == replacementPoints.size()) {
            int mismatches = 0;
            float worst = 0.0f;
            size_t worstIndex = 0;
            for (size_t i = 0; i < sourcePoints.size(); ++i) {
                const float delta = std::fabs(sourcePoints[i] - replacementPoints[i]);
                if (!std::isfinite(sourcePoints[i]) || !std::isfinite(replacementPoints[i]) || delta > 1e-4f)
                    ++mismatches;
                if (std::isfinite(delta) && delta > worst) worst = delta, worstIndex = i;
            }
            check(mismatches != 0, "skinned positions differ at frame " + std::to_string(time) +
                  " (" + std::to_string(mismatches) + " components; worst index " +
                  std::to_string(worstIndex) + ", delta " + std::to_string(worst) + ")");
        }
    }

    // The exported node hierarchy must still be the two-node repaired tree, not a cycle.
    check(replacement.skeleton.nodes.size() != 2, "replacement skeleton node count");
    if (replacement.skeleton.nodes.size() == 2) {
        check(replacement.skeleton.nodes[0].parent != 1, "node 0 parent not preserved");
        check(replacement.skeleton.nodes[1].parent != -1, "node 1 parent not preserved");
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
