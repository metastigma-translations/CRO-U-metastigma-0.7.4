#include "audio/external_music.hpp"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <limits>
#include <memory>
#include <utility>
#include <vector>

#include "core/file.hpp"
#include "dr_flac.h"
#include "dr_mp3.h"
#include "minimp4.h"

#define STB_VORBIS_HEADER_ONLY
#include "stb/stb_vorbis.c"
#include <opusfile.h>

#include "ALACAudioTypes.h"
#include "ALACBitUtilities.h"
#include "ALACDecoder.h"

#ifdef CR_HAVE_FAAD2
#include <neaacdec.h>
#endif

namespace cr {
namespace {

constexpr uint32_t kMp4Alac = (uint32_t('a') << 24) | (uint32_t('l') << 16) | (uint32_t('a') << 8) | uint32_t('c');

struct Mp4Memory {
    const std::vector<uint8_t>* bytes = nullptr;
};

int readMp4Memory(int64_t offset, void* output, size_t size, void* token) {
    const auto* memory = static_cast<const Mp4Memory*>(token);
    if (!memory || !memory->bytes || offset < 0) return 1;
    const uint64_t at = uint64_t(offset);
    if (at > memory->bytes->size() || size > memory->bytes->size() - size_t(at)) return 1;
    if (size) std::memcpy(output, memory->bytes->data() + size_t(at), size);
    return 0;
}

int64_t scaledLoopFrame(int64_t loop44100, int rate) {
    if (loop44100 < 0 || rate <= 0) return -1;
    return (loop44100 * int64_t(rate) + 22050) / 44100;
}

} // namespace

struct ExternalMusic::Impl {
    enum class Kind { None, Flac, Mp3, OggVorbis, OggOpus, Mp4Aac, Mp4Alac };
    struct Sample {
        size_t offset = 0;
        uint32_t size = 0;
        int64_t firstFrame = 0;
        int64_t frames = 0;
    };

    Kind kind = Kind::None;
    int sampleRate = 0;
    int channelCount = 0;
    int64_t loopFrame = -1;
    int64_t totalFrames = 0;

    drflac* flac = nullptr;
    drmp3 mp3{};
    bool mp3Opened = false;
    std::vector<uint8_t> oggBytes;
    stb_vorbis* vorbis = nullptr;
    OggOpusFile* opus = nullptr;
    std::vector<uint8_t> mp4Bytes;
    std::vector<Sample> samples;
    size_t packet = 0;
    size_t loopPacket = std::numeric_limits<size_t>::max();

    std::vector<int16_t> pending;
    size_t pendingFrame = 0;

    std::vector<uint8_t> codecConfig;
    std::unique_ptr<ALACDecoder> alac;
    uint32_t alacFrameLength = 0;
    uint8_t alacBitDepth = 0;

#ifdef CR_HAVE_FAAD2
    NeAACDecHandle aac = nullptr;
#endif

    ~Impl() { close(); }

    void close() {
        if (flac) drflac_close(flac);
        flac = nullptr;
        if (mp3Opened) drmp3_uninit(&mp3);
        mp3Opened = false;
        if (vorbis) stb_vorbis_close(vorbis);
        vorbis = nullptr;
        if (opus) op_free(opus);
        opus = nullptr;
        oggBytes.clear();
#ifdef CR_HAVE_FAAD2
        if (aac) NeAACDecClose(aac);
        aac = nullptr;
#endif
        alac.reset();
        kind = Kind::None;
        sampleRate = channelCount = 0;
        loopFrame = -1;
        totalFrames = 0;
        mp4Bytes.clear();
        samples.clear();
        packet = 0;
        loopPacket = std::numeric_limits<size_t>::max();
        pending.clear();
        pendingFrame = 0;
        codecConfig.clear();
    }

    bool openFlac(const std::string& path, int64_t loop44100, std::string* error) {
        flac = drflac_open_file(path.c_str(), nullptr);
        if (!flac) {
            if (error) *error = "could not open FLAC";
            return false;
        }
        if (flac->channels < 1 || flac->channels > 2 || flac->sampleRate == 0) {
            if (error) *error = "FLAC must be mono or stereo with a valid sample rate";
            close();
            return false;
        }
        sampleRate = int(flac->sampleRate);
        channelCount = int(flac->channels);
        totalFrames = int64_t(flac->totalPCMFrameCount);
        loopFrame = scaledLoopFrame(loop44100, sampleRate);
        if (loopFrame >= totalFrames) loopFrame = -1;
        kind = Kind::Flac;
        return true;
    }

    bool openMp3(const std::string& path, int64_t loop44100, std::string* error) {
        if (!drmp3_init_file(&mp3, path.c_str(), nullptr)) {
            if (error) *error = "could not open MP3";
            return false;
        }
        mp3Opened = true;
        if (mp3.channels < 1 || mp3.channels > 2 || mp3.sampleRate == 0) {
            if (error) *error = "MP3 must be mono or stereo with a valid sample rate";
            close();
            return false;
        }
        sampleRate = int(mp3.sampleRate);
        channelCount = int(mp3.channels);
        totalFrames = mp3.totalPCMFrameCount == DRMP3_UINT64_MAX
            ? 0 : int64_t(mp3.totalPCMFrameCount);
        loopFrame = scaledLoopFrame(loop44100, sampleRate);
        if (totalFrames > 0 && loopFrame >= totalFrames) loopFrame = -1;
        kind = Kind::Mp3;
        return true;
    }

    bool openVorbis(const std::string& path, int64_t loop44100, std::string* error) {
        if (!readFile(path, oggBytes) || oggBytes.empty() ||
            oggBytes.size() > size_t(std::numeric_limits<int>::max())) {
            if (error) *error = "could not read Ogg Vorbis file";
            return false;
        }
        int decodeError = 0;
        vorbis = stb_vorbis_open_memory(oggBytes.data(), int(oggBytes.size()),
                                        &decodeError, nullptr);
        if (!vorbis) {
            if (error) *error = "not a supported Ogg Vorbis stream (stb_vorbis error " +
                                std::to_string(decodeError) + ")";
            return false;
        }
        const stb_vorbis_info info = stb_vorbis_get_info(vorbis);
        const unsigned int frames = stb_vorbis_stream_length_in_samples(vorbis);
        if (info.channels < 1 || info.channels > 2 || info.sample_rate == 0 || frames == 0) {
            if (error) *error = "Ogg Vorbis must be mono or stereo with a known duration";
            close();
            return false;
        }
        sampleRate = int(info.sample_rate);
        channelCount = int(info.channels);
        totalFrames = int64_t(frames);
        loopFrame = scaledLoopFrame(loop44100, sampleRate);
        if (loopFrame >= totalFrames) loopFrame = -1;
        kind = Kind::OggVorbis;
        return true;
    }

    bool openOpus(const std::string& path, int64_t loop44100, std::string* error) {
        if (!readFile(path, oggBytes) || oggBytes.empty()) {
            if (error) *error = "could not read Ogg Opus file";
            return false;
        }
        int openError = 0;
        opus = op_open_memory(oggBytes.data(), oggBytes.size(), &openError);
        if (!opus) {
            if (error) *error = "not a supported Ogg Opus stream (opusfile error " +
                                std::to_string(openError) + ")";
            return false;
        }
        // Apply the standard Opus R128 track gain in addition to OpusHead
        // output_gain. opusfile defaults to header gain only, which can make
        // tagged tracks sound much quieter than players honoring R128_TRACK_GAIN.
        // If the tag is absent, opusfile falls back to the OpusHead gain.
        if (op_set_gain_offset(opus, OP_TRACK_GAIN, 0) != 0) {
            if (error) *error = "could not configure Opus track gain";
            close();
            return false;
        }
        // opusfile always outputs at 48 kHz; op_read_stereo also downmixes
        // multichannel links and keeps a stable interleaved stereo output.
        sampleRate = 48000;
        channelCount = 2;
        const ogg_int64_t frames = op_pcm_total(opus, -1);
        if (frames < 0) {
            if (error) *error = "could not determine Ogg Opus duration";
            close();
            return false;
        }
        totalFrames = int64_t(frames);
        loopFrame = scaledLoopFrame(loop44100, sampleRate);
        if (loopFrame >= totalFrames) loopFrame = -1;
        kind = Kind::OggOpus;
        return true;
    }

    bool openMp4(const std::string& path, int64_t loop44100, std::string* error) {
        if (!readFile(path, mp4Bytes) || mp4Bytes.size() < 16) {
            if (error) *error = "could not read M4A";
            return false;
        }

        Mp4Memory memory{&mp4Bytes};
        MP4D_demux_t demux{};
        if (!MP4D_open(&demux, readMp4Memory, &memory, int64_t(mp4Bytes.size()))) {
            MP4D_close(&demux);
            if (error) *error = "invalid or unsupported MP4/M4A container";
            return false;
        }

        int audioTrack = -1;
        for (unsigned i = 0; i < demux.track_count; ++i) {
            const MP4D_track_t& track = demux.track[i];
#if MP4D_INFO_SUPPORTED
            if (track.handler_type != MP4D_HANDLER_TYPE_SOUN) continue;
#endif
            if (track.sample_entry == kMp4Alac ||
                track.object_type_indication == MP4_OBJECT_TYPE_AUDIO_ISO_IEC_14496_3 ||
                track.object_type_indication == MP4_OBJECT_TYPE_AUDIO_ISO_IEC_13818_7_MAIN_PROFILE ||
                track.object_type_indication == MP4_OBJECT_TYPE_AUDIO_ISO_IEC_13818_7_LC_PROFILE ||
                track.object_type_indication == MP4_OBJECT_TYPE_AUDIO_ISO_IEC_13818_7_SSR_PROFILE) {
                audioTrack = int(i);
                break;
            }
        }
        if (audioTrack < 0) {
            MP4D_close(&demux);
            if (error) *error = "M4A contains neither AAC nor ALAC audio";
            return false;
        }

        const MP4D_track_t& track = demux.track[audioTrack];
        const uint32_t sampleEntry = track.sample_entry;
        const unsigned trackSamples = track.sample_count;
#if MP4D_INFO_SUPPORTED
        sampleRate = int(track.SampleDescription.audio.samplerate_hz);
        channelCount = int(track.SampleDescription.audio.channelcount);
        const uint32_t timescale = track.timescale ? track.timescale : uint32_t(sampleRate);
#else
        sampleRate = 0;
        channelCount = 0;
        const uint32_t timescale = 0;
#endif
        if (sampleRate <= 0 || channelCount < 1 || channelCount > 2 ||
            !track.dsi || track.dsi_bytes == 0 || trackSamples == 0 || timescale == 0) {
            MP4D_close(&demux);
            if (error) *error = "M4A audio track has incomplete codec information";
            return false;
        }
        codecConfig.assign(track.dsi, track.dsi + track.dsi_bytes);
        samples.reserve(trackSamples);
        int64_t cursor = 0;
        for (unsigned i = 0; i < trackSamples; ++i) {
            unsigned bytes = 0, dts = 0, pts = 0, duration = 0;
            int sync = 0;
            const MP4D_file_offset_t offset = MP4D_frame_offset(&demux, unsigned(audioTrack), i,
                                                                &bytes, &dts, &pts, &duration, &sync);
            (void)dts; (void)pts; (void)sync;
            if (bytes == 0 || offset > mp4Bytes.size() || bytes > mp4Bytes.size() - size_t(offset)) {
                MP4D_close(&demux);
                if (error) *error = "M4A sample index points outside the file";
                return false;
            }
            int64_t frames = int64_t(duration) * sampleRate / timescale;
            if (frames <= 0) frames = sampleEntry == kMp4Alac ? 4096 : 1024;
            samples.push_back({size_t(offset), bytes, cursor, frames});
            cursor += frames;
        }
        MP4D_close(&demux);
        totalFrames = cursor;
        loopFrame = scaledLoopFrame(loop44100, sampleRate);
        if (loopFrame >= totalFrames) loopFrame = -1;
        if (loopFrame >= 0) {
            for (size_t i = 0; i < samples.size(); ++i) {
                if (samples[i].firstFrame + samples[i].frames > loopFrame) {
                    loopPacket = i;
                    break;
                }
            }
        }

        if (sampleEntry == kMp4Alac) {
            alac = std::make_unique<ALACDecoder>();
            if (alac->Init(codecConfig.data(), uint32_t(codecConfig.size())) != 0) {
                if (error) *error = "ALAC decoder rejected the M4A codec cookie";
                close();
                return false;
            }
            alacFrameLength = alac->mConfig.frameLength;
            alacBitDepth = alac->mConfig.bitDepth;
            if (!alacFrameLength || (alacBitDepth != 16 && alacBitDepth != 20 &&
                                     alacBitDepth != 24 && alacBitDepth != 32)) {
                if (error) *error = "unsupported ALAC bit depth or frame length";
                close();
                return false;
            }
            kind = Kind::Mp4Alac;
            return true;
        }

#ifdef CR_HAVE_FAAD2
        if (!openAac()) {
            if (error) *error = "FAAD2 could not initialise the M4A AAC track";
            close();
            return false;
        }
        kind = Kind::Mp4Aac;
        return true;
#else
        if (error) *error = "M4A AAC requires the project's FAAD2 decoder";
        close();
        return false;
#endif
    }

#ifdef CR_HAVE_FAAD2
    bool openAac() {
        if (aac) NeAACDecClose(aac);
        aac = NeAACDecOpen();
        if (!aac) return false;
        NeAACDecConfigurationPtr config = NeAACDecGetCurrentConfiguration(aac);
        if (!config) return false;
        config->outputFormat = FAAD_FMT_16BIT;
        NeAACDecSetConfiguration(aac, config);
        unsigned long rate = 0;
        unsigned char channels = 0;
        if (NeAACDecInit2(aac, codecConfig.data(), (unsigned long)codecConfig.size(), &rate, &channels) < 0)
            return false;
        sampleRate = int(rate);
        channelCount = int(channels);
        return sampleRate > 0 && channelCount >= 1 && channelCount <= 2;
    }

    bool decodeAacSample(size_t index, bool keep) {
        if (!aac || index >= samples.size()) return false;
        const Sample& sample = samples[index];
        NeAACDecFrameInfo info;
        void* decoded = NeAACDecDecode(aac, &info, &mp4Bytes[sample.offset], sample.size);
        // AAC encoders may prepend a priming access unit. FAAD2 consumes it
        // successfully but emits no PCM for that packet; skip it and continue
        // with the next MP4 sample instead of treating it as a decode failure.
        if (info.error || info.bytesconsumed == 0) return false;
        if (info.samples == 0) return true;
        if (!decoded || info.channels != channelCount) return false;
        if (keep) {
            const size_t count = size_t(info.samples);
            const auto* pcm = static_cast<const int16_t*>(decoded);
            pending.assign(pcm, pcm + count);
            pendingFrame = 0;
        }
        return true;
    }
#endif

    bool decodeAlacSample(size_t index) {
        if (!alac || index >= samples.size()) return false;
        const Sample& sample = samples[index];
        std::vector<uint8_t> input(mp4Bytes.begin() + sample.offset,
                                   mp4Bytes.begin() + sample.offset + sample.size);
        input.resize(input.size() + 16, 0); // Apple's bit reader may read a padded word at the packet tail.
        const size_t bytesPerSample = alacBitDepth == 16 ? 2 : alacBitDepth == 32 ? 4 : 3;
        const size_t capacity = size_t(alacFrameLength) * size_t(channelCount) * bytesPerSample + 16;
        std::vector<uint8_t> output(capacity, 0);
        BitBuffer bits;
        BitBufferInit(&bits, input.data(), uint32_t(input.size()));
        uint32_t decodedFrames = 0;
        if (alac->Decode(&bits, output.data(), alacFrameLength, uint32_t(channelCount), &decodedFrames) != 0 ||
            decodedFrames == 0 || decodedFrames > alacFrameLength)
            return false;
        pending.resize(size_t(decodedFrames) * size_t(channelCount));
        pendingFrame = 0;
        if (alacBitDepth == 16) {
            const auto* src = reinterpret_cast<const int16_t*>(output.data());
            std::copy(src, src + pending.size(), pending.begin());
        } else if (alacBitDepth == 32) {
            const auto* src = reinterpret_cast<const int32_t*>(output.data());
            for (size_t i = 0; i < pending.size(); ++i)
                pending[i] = int16_t(std::clamp<int32_t>(src[i] >> 16, -32768, 32767));
        } else {
            for (size_t i = 0; i < pending.size(); ++i) {
                const uint8_t* p = output.data() + i * 3;
                int32_t value = int32_t(p[0]) | (int32_t(p[1]) << 8) | (int32_t(p[2]) << 16);
                if (value & 0x800000) value |= int32_t(0xff000000);
                pending[i] = int16_t(std::clamp<int32_t>(value >> 8, -32768, 32767));
            }
        }
        return true;
    }

    bool decodeNextPacket() {
        if (packet >= samples.size()) {
            if (loopPacket >= samples.size()) return false;
            packet = loopPacket;
#ifdef CR_HAVE_FAAD2
            if (kind == Kind::Mp4Aac) {
                if (!openAac()) return false;
                if (packet > 0) decodeAacSample(packet - 1, false);
            }
#endif
            if (kind == Kind::Mp4Alac) {
                alac = std::make_unique<ALACDecoder>();
                if (alac->Init(codecConfig.data(), uint32_t(codecConfig.size())) != 0) return false;
            }
        }
        const size_t index = packet++;
        if (kind == Kind::Mp4Alac) return decodeAlacSample(index);
#ifdef CR_HAVE_FAAD2
        if (kind == Kind::Mp4Aac) return decodeAacSample(index, true);
#endif
        return false;
    }

    int read(int16_t* output, int maxFrames) {
        if (!output || maxFrames <= 0) return 0;
        if (kind == Kind::Flac) {
            drflac_uint64 frames = drflac_read_pcm_frames_s16(flac, drflac_uint64(maxFrames), output);
            if (frames == 0 && loopFrame >= 0 && drflac_seek_to_pcm_frame(flac, drflac_uint64(loopFrame)))
                frames = drflac_read_pcm_frames_s16(flac, drflac_uint64(maxFrames), output);
            return int(frames);
        }
        if (kind == Kind::Mp3) {
            int total = 0;
            while (total < maxFrames) {
                const drmp3_uint64 frames = drmp3_read_pcm_frames_s16(
                    &mp3, drmp3_uint64(maxFrames - total),
                    output + size_t(total) * size_t(channelCount));
                if (frames > 0) {
                    total += int(frames);
                    continue;
                }
                if (loopFrame < 0 || !drmp3_seek_to_pcm_frame(&mp3, drmp3_uint64(loopFrame))) break;
            }
            return total;
        }
        if (kind == Kind::OggVorbis) {
            int total = 0;
            while (total < maxFrames) {
                const int frames = stb_vorbis_get_samples_short_interleaved(
                    vorbis, channelCount,
                    output + size_t(total) * size_t(channelCount),
                    (maxFrames - total) * channelCount);
                if (frames > 0) {
                    total += frames;
                    continue;
                }
                if (loopFrame < 0 || !stb_vorbis_seek(vorbis, unsigned(loopFrame))) break;
            }
            return total;
        }
        if (kind == Kind::OggOpus) {
            int total = 0;
            while (total < maxFrames) {
                const int frames = op_read_stereo(
                    opus, output + size_t(total) * 2, (maxFrames - total) * 2);
                if (frames > 0) {
                    total += frames;
                    continue;
                }
                if (frames < 0 || loopFrame < 0 || op_pcm_seek(opus, ogg_int64_t(loopFrame)) != 0) break;
            }
            return total;
        }
        int total = 0;
        while (total < maxFrames) {
            const size_t availableSamples = pending.size() - pendingFrame * size_t(channelCount);
            if (availableSamples == 0) {
                pending.clear();
                pendingFrame = 0;
                if (!decodeNextPacket()) return total;
                continue;
            }
            const size_t availableFrames = availableSamples / size_t(channelCount);
            const int take = int(std::min<size_t>(availableFrames, size_t(maxFrames - total)));
            const size_t samplesToCopy = size_t(take) * size_t(channelCount);
            std::copy(pending.data() + pendingFrame * size_t(channelCount),
                      pending.data() + pendingFrame * size_t(channelCount) + samplesToCopy,
                      output + size_t(total) * size_t(channelCount));
            pendingFrame += size_t(take);
            total += take;
        }
        return total;
    }
};

ExternalMusic::ExternalMusic() : impl_(std::make_unique<Impl>()) {}
ExternalMusic::~ExternalMusic() = default;
ExternalMusic::ExternalMusic(ExternalMusic&&) noexcept = default;
ExternalMusic& ExternalMusic::operator=(ExternalMusic&&) noexcept = default;

bool ExternalMusic::open(const std::string& path, int64_t loopSample, std::string* error) {
    if (!impl_) impl_ = std::make_unique<Impl>();
    impl_->close();
    if (path.size() >= 5 && path.compare(path.size() - 5, 5, ".flac") == 0) {
        if (impl_->openFlac(path, loopSample, error)) return true;
        return false;
    }
    if (path.size() >= 4 && path.compare(path.size() - 4, 4, ".m4a") == 0) {
        if (impl_->openMp4(path, loopSample, error)) return true;
        return false;
    }
    if (path.size() >= 4 && path.compare(path.size() - 4, 4, ".mp3") == 0) {
        if (impl_->openMp3(path, loopSample, error)) return true;
        return false;
    }
    if (path.size() >= 4 && path.compare(path.size() - 4, 4, ".ogg") == 0) {
        if (impl_->openVorbis(path, loopSample, error)) return true;
        return false;
    }
    if (path.size() >= 5 && path.compare(path.size() - 5, 5, ".opus") == 0) {
        if (impl_->openOpus(path, loopSample, error)) return true;
        return false;
    }
    if (error) *error = "external music must be .flac, .m4a, .mp3, .ogg or .opus";
    return false;
}

int ExternalMusic::readFrames(int16_t* output, int maxFrames) {
    return impl_ ? impl_->read(output, maxFrames) : 0;
}
int ExternalMusic::rate() const { return impl_ ? impl_->sampleRate : 0; }
int ExternalMusic::channels() const { return impl_ ? impl_->channelCount : 0; }
bool ExternalMusic::opened() const { return impl_ && impl_->kind != Impl::Kind::None; }

} // namespace cr
