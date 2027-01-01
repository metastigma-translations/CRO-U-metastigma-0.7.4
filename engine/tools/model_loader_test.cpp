#include "assets/model.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {
void put32(std::vector<uint8_t>& bytes, size_t at, uint32_t value) {
    for (int i = 0; i < 4; ++i) bytes[at + size_t(i)] = uint8_t(value >> (i * 8));
}
}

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

    std::printf("model loader: package offset bounds and short header; %d problems\n", problems);
    return problems ? 1 : 0;
}
