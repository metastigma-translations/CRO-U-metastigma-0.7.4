#include "audio/music.hpp"

#include <cstdint>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>

namespace {

void be(std::vector<uint8_t>& out, uint64_t value, unsigned bytes) {
    for (unsigned i = bytes; i > 0; --i) out.push_back(uint8_t(value >> ((i - 1) * 8)));
}

void tag(std::vector<uint8_t>& out, const char* text) {
    out.insert(out.end(), text, text + 4);
}

std::vector<uint8_t> descriptor(uint8_t kind, const std::vector<uint8_t>& body) {
    std::vector<uint8_t> out;
    out.push_back(kind);
    uint64_t length = body.size();
    uint8_t parts[4]{};
    unsigned count = 0;
    do {
        parts[count++] = uint8_t(length & 0x7f);
        length >>= 7;
    } while (length && count < 4);
    while (count) {
        const uint8_t value = parts[--count];
        out.push_back(uint8_t(value | (count ? 0x80 : 0)));
    }
    out.insert(out.end(), body.begin(), body.end());
    return out;
}

std::vector<uint8_t> makeCaf(double rate, const std::vector<uint8_t>& cookie,
                             uint64_t packetCount, const std::vector<uint64_t>& packetSizes,
                             size_t dataBytes = 4, bool unterminatedSize = false) {
    std::vector<uint8_t> file;
    tag(file, "caff");
    be(file, 1, 2);
    be(file, 0, 2);

    std::vector<uint8_t> desc;
    uint64_t rateBits = 0;
    std::memcpy(&rateBits, &rate, sizeof(rateBits));
    be(desc, rateBits, 8);
    tag(desc, "aac ");
    be(desc, 0, 4);      // format flags
    be(desc, 0, 4);      // bytes per packet (variable)
    be(desc, 1024, 4);   // frames per packet
    be(desc, 2, 4);      // channels
    be(desc, 0, 4);      // bits per channel
    tag(file, "desc");
    be(file, desc.size(), 8);
    file.insert(file.end(), desc.begin(), desc.end());

    tag(file, "kuki");
    be(file, cookie.size(), 8);
    file.insert(file.end(), cookie.begin(), cookie.end());

    std::vector<uint8_t> pakt;
    be(pakt, packetCount, 8);
    be(pakt, 1024 * packetCount, 8); // valid frames
    be(pakt, 0, 4);                  // priming
    be(pakt, 0, 4);                  // remainder
    for (uint64_t size : packetSizes) {
        uint8_t parts[10]{};
        unsigned count = 0;
        do {
            parts[count++] = uint8_t(size & 0x7f);
            size >>= 7;
        } while (size && count < 10);
        while (count) {
            const uint8_t value = parts[--count];
            pakt.push_back(uint8_t(value | (count ? 0x80 : 0)));
        }
    }
    if (unterminatedSize && !pakt.empty()) pakt.back() |= 0x80;
    tag(file, "pakt");
    be(file, pakt.size(), 8);
    file.insert(file.end(), pakt.begin(), pakt.end());

    std::vector<uint8_t> data;
    be(data, 0, 4); // edit count
    for (size_t i = 0; i < dataBytes; ++i) data.push_back(uint8_t(i + 1));
    tag(file, "data");
    be(file, data.size(), 8);
    file.insert(file.end(), data.begin(), data.end());
    return file;
}

bool rejects(const std::vector<uint8_t>& file, const char* label, int& problems) {
    cr::CafAac parsed;
    std::string error;
    if (cr::parseCafAac(file, parsed, &error)) {
        std::cerr << "accepted invalid CAF: " << label << '\n';
        ++problems;
        return false;
    }
    return true;
}

} // namespace

int main() {
    int problems = 0;
    const std::vector<uint8_t> rawAsc{0x12, 0x10}; // AAC-LC, 44.1 kHz, stereo
    const auto valid = makeCaf(44100.0, rawAsc, 1, {4});
    cr::CafAac parsed;
    std::string error;
    if (!cr::parseCafAac(valid, parsed, &error)) {
        std::cerr << "valid raw-ASC CAF rejected: " << error << '\n';
        ++problems;
    } else {
        problems += parsed.rate != 44100;
        problems += parsed.channels != 2;
        problems += parsed.config != rawAsc;
        problems += parsed.offset.size() != 1 || parsed.offset[0] != 0;
        problems += parsed.size.size() != 1 || parsed.size[0] != 4;
        problems += parsed.data.size() != 4;
    }

    // A standard nested ES_Descriptor -> DecoderConfigDescriptor -> DecoderSpecificInfo cookie.
    std::vector<uint8_t> dsi = descriptor(5, {0x12, 0x10});
    std::vector<uint8_t> decoderConfig(13, 0);
    decoderConfig.insert(decoderConfig.end(), dsi.begin(), dsi.end());
    std::vector<uint8_t> esBody{0, 1, 0};
    const auto config = descriptor(4, decoderConfig);
    esBody.insert(esBody.end(), config.begin(), config.end());
    const auto esds = descriptor(3, esBody);
    cr::CafAac nested;
    if (!cr::parseCafAac(makeCaf(44100.0, esds, 1, {4}), nested, &error) || nested.config != rawAsc) {
        std::cerr << "valid nested ESDS cookie rejected or misread: " << error << '\n';
        ++problems;
    }

    rejects(makeCaf(0.0, rawAsc, 1, {4}), "zero sample rate", problems);
    rejects(makeCaf(384001.0, rawAsc, 1, {4}), "sample rate above supported limit", problems);
    rejects(makeCaf(44100.0, rawAsc, 1, {0}), "zero-sized packet", problems);
    rejects(makeCaf(44100.0, rawAsc, 1, {4}, 4, true), "unterminated packet-size varint", problems);
    rejects(makeCaf(44100.0, std::vector<uint8_t>(6, 0x80), 1, {4}), "unterminated ESDS descriptor length", problems);
    rejects(makeCaf(44100.0, rawAsc, 1, {5}), "packet extends past data", problems);
    rejects(makeCaf(44100.0, rawAsc, 2, {4}), "truncated packet-size table", problems);

    // More than four nested ES descriptors must not recurse indefinitely or expose a partial ASC.
    std::vector<uint8_t> tooDeep = dsi;
    tooDeep = descriptor(5, tooDeep);
    for (int i = 0; i < 5; ++i) {
        std::vector<uint8_t> body{0, 1, 0};
        body.insert(body.end(), tooDeep.begin(), tooDeep.end());
        tooDeep = descriptor(3, body);
    }
    rejects(makeCaf(44100.0, tooDeep, 1, {4}), "over-nested ESDS cookie", problems);

    std::cout << "CAF parser regression: " << (problems ? "FAIL" : "PASS")
              << " (" << problems << " problems)\n";
    return problems ? 1 : 0;
}
