#include "audio/external_music.hpp"

#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace {

using Bytes = std::vector<uint8_t>;

void fourCC(Bytes& out, const char* text) {
    out.insert(out.end(), text, text + 4);
}

void le16(Bytes& out, uint16_t value) {
    out.push_back(uint8_t(value));
    out.push_back(uint8_t(value >> 8));
}

void le32(Bytes& out, uint32_t value) {
    for (unsigned i = 0; i < 4; ++i) out.push_back(uint8_t(value >> (i * 8)));
}

void be16(Bytes& out, uint16_t value) {
    out.push_back(uint8_t(value >> 8));
    out.push_back(uint8_t(value));
}

void be32(Bytes& out, uint32_t value) {
    for (int i = 3; i >= 0; --i) out.push_back(uint8_t(value >> (i * 8)));
}

void chunk(Bytes& out, const char* id, const Bytes& payload, bool littleSize) {
    fourCC(out, id);
    if (littleSize) le32(out, uint32_t(payload.size()));
    else be32(out, uint32_t(payload.size()));
    out.insert(out.end(), payload.begin(), payload.end());
    if (payload.size() & 1u) out.push_back(0);
}

Bytes makeWave(int format, int channels, int bits, const Bytes& samples) {
    const uint32_t align = uint32_t(channels * ((bits + 7) / 8));
    Bytes fmt;
    le16(fmt, uint16_t(format));
    le16(fmt, uint16_t(channels));
    le32(fmt, 44100);
    le32(fmt, 44100 * align);
    le16(fmt, uint16_t(align));
    le16(fmt, uint16_t(bits));

    Bytes body;
    fourCC(body, "WAVE");
    chunk(body, "fmt ", fmt, true);
    chunk(body, "data", samples, true);

    Bytes out;
    fourCC(out, "RIFF");
    le32(out, uint32_t(body.size()));
    out.insert(out.end(), body.begin(), body.end());
    return out;
}

void extended44100(Bytes& out) {
    // 44100 as an 80-bit IEEE extended value: exponent 0x400e, mantissa 0xac44000000000000.
    be16(out, 0x400e);
    const uint64_t mantissa = 0xac44000000000000ull;
    for (int i = 7; i >= 0; --i) out.push_back(uint8_t(mantissa >> (i * 8)));
}

Bytes makeAiff(bool littleEndian, const Bytes& samples) {
    Bytes comm;
    be16(comm, 2);  // channels
    be32(comm, 2);  // frames
    be16(comm, 16); // sample size
    extended44100(comm);
    if (littleEndian) {
        fourCC(comm, "sowt");
        comm.push_back(0); // empty Pascal compression name
    }

    Bytes sound;
    be32(sound, 0); // offset
    be32(sound, 0); // block size
    sound.insert(sound.end(), samples.begin(), samples.end());

    Bytes body;
    fourCC(body, littleEndian ? "AIFC" : "AIFF");
    chunk(body, "COMM", comm, false);
    chunk(body, "SSND", sound, false);

    Bytes out;
    fourCC(out, "FORM");
    be32(out, uint32_t(body.size()));
    out.insert(out.end(), body.begin(), body.end());
    return out;
}

bool writeFile(const std::filesystem::path& path, const Bytes& bytes) {
    std::ofstream file(path, std::ios::binary);
    if (!file) return false;
    file.write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
    return bool(file);
}

bool check(const char* label, const std::filesystem::path& path,
           const Bytes& fileBytes, const std::vector<int16_t>& expected,
           int channels, int sampleRate = 44100) {
    if (!writeFile(path, fileBytes)) {
        std::cerr << label << ": could not write fixture\n";
        return false;
    }

    cr::ExternalMusic music;
    std::string error;
    if (!music.open(path.string(), -1, &error)) {
        std::cerr << label << ": open failed: " << error << "\n";
        return false;
    }
    if (music.rate() != sampleRate || music.channels() != channels) {
        std::cerr << label << ": wrong format metadata (" << music.rate()
                  << " Hz, " << music.channels() << " channels)\n";
        return false;
    }

    std::vector<int16_t> decoded(expected.size() + size_t(channels) * 2);
    const int frames = music.readFrames(decoded.data(), int(decoded.size() / size_t(channels)));
    if (frames != int(expected.size() / size_t(channels))) {
        std::cerr << label << ": expected " << expected.size() / size_t(channels)
                  << " frames, got " << frames << "\n";
        return false;
    }
    for (size_t i = 0; i < expected.size(); ++i) {
        if (decoded[i] != expected[i]) {
            std::cerr << label << ": PCM mismatch at sample " << i
                      << " (expected " << expected[i] << ", got " << decoded[i] << ")\n";
            return false;
        }
    }
    if (music.readFrames(decoded.data(), 2) != 0) {
        std::cerr << label << ": one-shot file did not stop at EOF\n";
        return false;
    }
    return true;
}

bool checkWaveLoop(const std::filesystem::path& path) {
    Bytes pcm;
    for (int16_t sample : {100, 200, 300, 400}) le16(pcm, uint16_t(sample));
    const Bytes wav = makeWave(1, 1, 16, pcm);
    if (!writeFile(path, wav)) return false;

    cr::ExternalMusic music;
    std::string error;
    if (!music.open(path.string(), 2, &error)) {
        std::cerr << "WAV loop: open failed: " << error << "\n";
        return false;
    }
    int16_t decoded[6]{};
    const int frames = music.readFrames(decoded, 6);
    const int16_t expected[6] = {100, 200, 300, 400, 300, 400};
    if (frames != 6 || std::memcmp(decoded, expected, sizeof(expected)) != 0) {
        std::cerr << "WAV loop: loop point was not applied correctly\n";
        return false;
    }
    return true;
}

} // namespace

int main() {
    const std::filesystem::path dir =
        std::filesystem::temp_directory_path() / "cr-external-music-pcm-tests";
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
    std::filesystem::create_directories(dir, ec);
    if (ec) {
        std::cerr << "Could not create temporary test directory: " << ec.message() << "\n";
        return 1;
    }

    bool ok = true;

    Bytes wav16;
    for (int16_t sample : {int16_t(0x1234), int16_t(-0x1234), int16_t(-32768), int16_t(32767), int16_t(0), int16_t(1)})
        le16(wav16, uint16_t(sample));
    ok &= check("WAV PCM16", dir / "pcm16.wav", makeWave(1, 2, 16, wav16),
                {0x1234, -0x1234, -32768, 32767, 0, 1}, 2);

    Bytes wav24;
    for (uint32_t sample : {0x7fffffu, 0x800000u, 0xffff00u}) {
        wav24.push_back(uint8_t(sample));
        wav24.push_back(uint8_t(sample >> 8));
        wav24.push_back(uint8_t(sample >> 16));
    }
    ok &= check("WAV PCM24", dir / "pcm24.wav", makeWave(1, 1, 24, wav24),
                {32767, -32768, -1}, 1);

    Bytes wavFloat;
    for (float sample : {-1.0f, -0.5f, 0.0f, 0.5f, 1.0f}) {
        uint32_t raw = 0;
        std::memcpy(&raw, &sample, sizeof(raw));
        le32(wavFloat, raw);
    }
    ok &= check("WAV float32", dir / "float.wav", makeWave(3, 1, 32, wavFloat),
                {-32768, -16384, 0, 16384, 32767}, 1);

    Bytes aiff16;
    for (int16_t sample : {int16_t(0x1234), int16_t(-0x1234), int16_t(-32768), int16_t(32767)})
        be16(aiff16, uint16_t(sample));
    ok &= check("AIFF PCM16", dir / "pcm16.aiff", makeAiff(false, aiff16),
                {0x1234, -0x1234, -32768, 32767}, 2);

    Bytes aifc16;
    for (int16_t sample : {int16_t(-1000), int16_t(1000), int16_t(-32768), int16_t(32767)})
        le16(aifc16, uint16_t(sample));
    ok &= check("AIFC sowt PCM16", dir / "pcm16.aifc", makeAiff(true, aifc16),
                {-1000, 1000, -32768, 32767}, 2);

    ok &= checkWaveLoop(dir / "loop.wav");

    std::filesystem::remove_all(dir, ec);
    if (!ok) return 1;
    std::cout << "WAV/AIFF PCM decoder tests passed\n";
    return 0;
}
