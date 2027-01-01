#include "assets/model.hpp"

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

    std::printf("model loader: package offsets, short header and transform-tree cycles; %d problems\n", problems);
    return problems ? 1 : 0;
}
