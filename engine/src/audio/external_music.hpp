#pragma once

#include <cstdint>
#include <memory>
#include <string>

namespace cr {

// Optional user-supplied music from music/bgmNN.flac, .wav, .aiff, .m4a, .mp3, .ogg or .opus.
// Decodes to interleaved signed 16-bit PCM; loopSample is in 44.1 kHz source frames
// (the original Android game's loop table), or -1 for a one-shot track.
class ExternalMusic {
public:
    ExternalMusic();
    ~ExternalMusic();
    ExternalMusic(ExternalMusic&&) noexcept;
    ExternalMusic& operator=(ExternalMusic&&) noexcept;
    ExternalMusic(const ExternalMusic&) = delete;
    ExternalMusic& operator=(const ExternalMusic&) = delete;

    bool open(const std::string& path, int64_t loopSample, std::string* error = nullptr);
    int readFrames(int16_t* output, int maxFrames);
    int rate() const;
    int channels() const;
    bool opened() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace cr
