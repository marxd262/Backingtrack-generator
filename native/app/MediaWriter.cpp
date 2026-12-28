#include "MediaWriter.h"

void MediaWriter::toNv12 (const juce::uint8* bgra, int lineStride, int width, int height, juce::uint8* y, int yStride, juce::uint8* uv, int uvStride) {
    for (int row = 0; row < height; row += 2, bgra += 2 * lineStride, y += 2 * yStride, uv += uvStride)
        for (int x = 0; x < width; x += 2) {
            int u = 2, v = 2;
            for (int i = 0; i < 4; ++i) {
                const auto* p = bgra + (i >> 1) * lineStride + (x + (i & 1)) * 4;
                const int b = p[0], g = p[1], r = p[2];
                y[(i >> 1) * yStride + x + (i & 1)] = static_cast<juce::uint8> (((47 * r + 157 * g + 16 * b + 128) >> 8) + 16);
                u += (-26 * r - 87 * g + 112 * b + 128) >> 8;
                v += (112 * r - 102 * g - 10 * b + 128) >> 8;
            }
            uv[x] = static_cast<juce::uint8> ((u >> 2) + 128);
            uv[x + 1] = static_cast<juce::uint8> ((v >> 2) + 128);
        }
}

#if JUCE_WINDOWS

 #include <windows.h>
 #include <codecapi.h>
 #include <mfapi.h>
 #include <mferror.h>
 #include <mfidl.h>
 #include <mfreadwrite.h>
 #include <wrl/client.h>

 #include <algorithm>
 #include <cmath>
 #include <cstring>
 #include <system_error>
 #include <vector>

 #pragma comment(lib, "mfplat.lib")
 #pragma comment(lib, "mfreadwrite.lib")
 #pragma comment(lib, "mfuuid.lib")
 #pragma comment(lib, "strmiids.lib") // the CODECAPI_ GUIDs

namespace {

using Microsoft::WRL::ComPtr;

juce::String failure (const char* step, HRESULT hr) {
    return juce::String (step) + ": " + juce::String (std::system_category().message (hr)).trim() + " (0x" + juce::String::toHexString (static_cast<juce::uint32> (hr)) + ")";
}

LONGLONG hundredNs (double seconds) { return static_cast<LONGLONG> (std::llround (seconds * 10'000'000.0)); }

// COM and Media Foundation on this thread, for as long as it lives
struct System {
    HRESULT com = CoInitializeEx (nullptr, COINIT_MULTITHREADED); // RPC_E_CHANGED_MODE: COM is there already, in another mode: used as it is, not ended here
    HRESULT media = MFStartup (MF_VERSION);
    System() = default;
    System (const System&) = delete;
    ~System() {
        if (SUCCEEDED (media)) MFShutdown();
        if (SUCCEEDED (com)) CoUninitialize();
    }
};

class MfWriter final : public MediaWriter {
public:
    bool init (const juce::File& file, std::optional<Audio> a, std::optional<Video> v) {
        video = v;
        if (a) rate = a->rate;
        if (! check ("MFStartup", system.media)) return false;
        ComPtr<IMFAttributes> attributes;
        if (! check ("MFCreateAttributes", MFCreateAttributes (&attributes, 2))) return false;
        attributes->SetUINT32 (MF_READWRITE_ENABLE_HARDWARE_TRANSFORMS, ! video || video->graphicsCard); // a 4K video takes the graphics card's encoder where there is one
        attributes->SetGUID (MF_TRANSCODE_CONTAINERTYPE, ! a || a->aac ? MFTranscodeContainerType_MPEG4 : MFTranscodeContainerType_MP3);
        if (! check ("MFCreateSinkWriterFromURL", MFCreateSinkWriterFromURL (file.getFullPathName().toWideCharPointer(), nullptr, attributes.Get(), &writer))) return false;
        if (video && ! addVideo()) return false;
        if (a && ! addAudio (*a)) return false;
        return check ("BeginWriting", writer->BeginWriting());
    }

    bool audio (const juce::int16* interleaved, int frames) override {
        if (frames <= 0) return true;
        const DWORD bytes = static_cast<DWORD> (frames) * 4;
        ComPtr<IMFMediaBuffer> buffer;
        if (! check ("MFCreateMemoryBuffer", MFCreateMemoryBuffer (bytes, &buffer))) return false;
        BYTE* data = nullptr;
        if (! check ("Lock", buffer->Lock (&data, nullptr, nullptr))) return false;
        std::memcpy (data, interleaved, bytes);
        buffer->Unlock();
        buffer->SetCurrentLength (bytes);
        ComPtr<IMFSample> sample;
        if (! check ("MFCreateSample", MFCreateSample (&sample))) return false;
        sample->AddBuffer (buffer.Get());
        const LONGLONG at = hundredNs (static_cast<double> (audioFrames) / rate);
        audioFrames += frames;
        return write (audioStream, sample, at, hundredNs (static_cast<double> (audioFrames) / rate) - at);
    }

    void change (const juce::uint8* pixels, int lineStride, juce::Rectangle<int> place) override {
        const auto w = static_cast<size_t> (video->width), top = static_cast<size_t> (place.getY()), left = static_cast<size_t> (place.getX());
        toNv12 (pixels, lineStride, place.getWidth(), place.getHeight(), now.data() + top * w + left, video->width, now.data() + w * static_cast<size_t> (video->height) + top / 2 * w + left, video->width);
    }

    bool picture() override {
        // a buffer the encoder is done with; it takes them faster than it can use them up, and a 4K picture has 12 MB
        ComPtr<IMFSample> sample;
        HRESULT hr = S_OK;
        const auto since = juce::Time::getMillisecondCounter();
        while ((hr = buffers->AllocateSample (&sample)) == MF_E_SAMPLEALLOCATOR_EMPTY && juce::Time::getMillisecondCounter() - since < patienceMs) Sleep (1);
        ComPtr<IMFMediaBuffer> buffer;
        if (! check ("AllocateSample", hr) || ! check ("GetBufferByIndex", sample->GetBufferByIndex (0, &buffer))) return false;
        const DWORD bytes = static_cast<DWORD> (now.size());
        ComPtr<IMF2DBuffer> rows; // where its rows lie apart
        if (SUCCEEDED (buffer.As (&rows)) && ! check ("ContiguousCopyFrom", rows->ContiguousCopyFrom (now.data(), bytes))) return false;
        if (rows == nullptr) {
            BYTE* data = nullptr;
            if (! check ("Lock", buffer->Lock (&data, nullptr, nullptr))) return false;
            std::memcpy (data, now.data(), bytes);
            buffer->Unlock();
        }
        buffer->SetCurrentLength (bytes);
        const LONGLONG at = hundredNs (static_cast<double> (pictures) / video->fps);
        ++pictures;
        return write (videoStream, sample, at, hundredNs (static_cast<double> (pictures) / video->fps) - at);
    }

    bool finish() override { return check ("Finalize", writer->Finalize()); }
    juce::String error() const override { return message; }

    juce::String message;

private:
    bool check (const char* step, HRESULT hr) {
        if (SUCCEEDED (hr)) return true;
        message = failure (step, hr);
        return false;
    }

    bool write (DWORD stream, const ComPtr<IMFSample>& sample, LONGLONG at, LONGLONG duration) {
        sample->SetSampleTime (at);
        sample->SetSampleDuration (duration);
        return check ("WriteSample", writer->WriteSample (stream, sample.Get()));
    }

    bool addVideo() {
        now.assign (static_cast<size_t> (video->width) * static_cast<size_t> (video->height) * 3 / 2, 128);
        ComPtr<IMFMediaType> out, in;
        if (! check ("MFCreateMediaType", MFCreateMediaType (&out)) || ! check ("MFCreateMediaType", MFCreateMediaType (&in))) return false;
        for (auto* type : { out.Get(), in.Get() }) {
            type->SetGUID (MF_MT_MAJOR_TYPE, MFMediaType_Video);
            type->SetUINT32 (MF_MT_INTERLACE_MODE, MFVideoInterlace_Progressive);
            MFSetAttributeSize (type, MF_MT_FRAME_SIZE, static_cast<UINT32> (video->width), static_cast<UINT32> (video->height));
            MFSetAttributeRatio (type, MF_MT_FRAME_RATE, static_cast<UINT32> (video->fps), 1);
            MFSetAttributeRatio (type, MF_MT_PIXEL_ASPECT_RATIO, 1, 1);
        }
        out->SetGUID (MF_MT_SUBTYPE, MFVideoFormat_H264);
        out->SetUINT32 (MF_MT_AVG_BITRATE, static_cast<UINT32> (video->bitrate));
        out->SetUINT32 (MF_MT_MPEG2_PROFILE, eAVEncH264VProfile_High);
        in->SetGUID (MF_MT_SUBTYPE, MFVideoFormat_NV12);
        in->SetUINT32 (MF_MT_DEFAULT_STRIDE, static_cast<UINT32> (video->width)); // positive: the first row is the top one
        // the encoder's settings (the sink writer hands them to it): by quality with a key picture every keySeconds, or the fixed rate
        ComPtr<IMFAttributes> encoder;
        if (video->quality > 0) {
            if (! check ("MFCreateAttributes", MFCreateAttributes (&encoder, 3))) return false;
            encoder->SetUINT32 (CODECAPI_AVEncCommonRateControlMode, eAVEncCommonRateControlMode_Quality);
            encoder->SetUINT32 (CODECAPI_AVEncCommonQuality, static_cast<UINT32> (std::clamp (video->quality, 1, 100)));
            encoder->SetUINT32 (CODECAPI_AVEncMPVGOPSize, static_cast<UINT32> (video->fps * keySeconds));
        }
        return check ("AddStream (video)", writer->AddStream (out.Get(), &videoStream))
            && check ("SetInputMediaType (video)", writer->SetInputMediaType (videoStream, in.Get(), encoder.Get()))
            && check ("MFCreateVideoSampleAllocatorEx", MFCreateVideoSampleAllocatorEx (IID_PPV_ARGS (&buffers)))
            && check ("InitializeSampleAllocatorEx", buffers->InitializeSampleAllocatorEx (2, 16, nullptr, in.Get()));
    }

    bool addAudio (const Audio& a) {
        ComPtr<IMFMediaType> out, in;
        if (! check ("MFCreateMediaType", MFCreateMediaType (&out)) || ! check ("MFCreateMediaType", MFCreateMediaType (&in))) return false;
        for (auto* type : { out.Get(), in.Get() }) {
            type->SetGUID (MF_MT_MAJOR_TYPE, MFMediaType_Audio);
            type->SetUINT32 (MF_MT_AUDIO_NUM_CHANNELS, 2);
            type->SetUINT32 (MF_MT_AUDIO_SAMPLES_PER_SECOND, static_cast<UINT32> (rate));
        }
        out->SetGUID (MF_MT_SUBTYPE, a.aac ? MFAudioFormat_AAC : MFAudioFormat_MP3);
        out->SetUINT32 (MF_MT_AUDIO_AVG_BYTES_PER_SECOND, static_cast<UINT32> (a.kbps * 1000 / 8));
        if (a.aac) {
            out->SetUINT32 (MF_MT_AUDIO_BITS_PER_SAMPLE, 16);
            out->SetUINT32 (MF_MT_AAC_PAYLOAD_TYPE, 0);
            out->SetUINT32 (MF_MT_AAC_AUDIO_PROFILE_LEVEL_INDICATION, 0x29);
        }
        in->SetGUID (MF_MT_SUBTYPE, MFAudioFormat_PCM);
        in->SetUINT32 (MF_MT_AUDIO_BITS_PER_SAMPLE, 16);
        in->SetUINT32 (MF_MT_AUDIO_BLOCK_ALIGNMENT, 4);
        in->SetUINT32 (MF_MT_AUDIO_AVG_BYTES_PER_SECOND, static_cast<UINT32> (rate * 4));
        return check ("AddStream (audio)", writer->AddStream (out.Get(), &audioStream))
            && check ("SetInputMediaType (audio)", writer->SetInputMediaType (audioStream, in.Get(), nullptr));
    }

    static constexpr juce::uint32 patienceMs = 20000; // an encoder that gives no buffer back for so long is dead (its graphics card was reset)
    System system; // before what lives in it
    ComPtr<IMFSinkWriter> writer;
    ComPtr<IMFVideoSampleAllocatorEx> buffers;
    DWORD audioStream = 0, videoStream = 0;
    int rate = 48000;
    std::optional<Video> video;
    std::vector<juce::uint8> now; // the picture as it stands, NV12
    juce::int64 audioFrames = 0, pictures = 0;
};

} // namespace

std::unique_ptr<MediaWriter> MediaWriter::open (const juce::File& file, std::optional<Audio> audio, std::optional<Video> video, juce::String& error) {
    auto writer = std::make_unique<MfWriter>();
    if (writer->init (file, audio, video)) return writer;
    error = writer->message;
    return nullptr;
}

bool MediaWriter::join (const std::vector<juce::File>& videos, const juce::File& audio, const juce::File& file, juce::String& error) {
    const System system;
    error = {};
    const auto check = [&error] (const char* step, HRESULT hr) {
        if (FAILED (hr)) error = failure (step, hr);
        return SUCCEEDED (hr);
    };
    // a part's one stream, sample by sample
    struct Part {
        ComPtr<IMFSourceReader> reader;
        ComPtr<IMFMediaType> type;
        ComPtr<IMFSample> sample; // the next one, none at the end
        LONGLONG at = 0, after = 0; // when it is shown; when the last one so far ends
        HRESULT open (const juce::File& f) {
            const HRESULT hr = MFCreateSourceReaderFromURL (f.getFullPathName().toWideCharPointer(), nullptr, &reader);
            return FAILED (hr) ? hr : reader->GetNativeMediaType (0, 0, &type);
        }
        HRESULT next() {
            for (;;) {
                DWORD flags = 0;
                sample.Reset();
                if (const HRESULT hr = reader->ReadSample (0, 0, nullptr, &flags, &at, &sample); FAILED (hr)) return hr;
                if ((flags & MF_SOURCE_READERF_ENDOFSTREAM) != 0) sample.Reset();
                else if (sample == nullptr) continue;
                else {
                    LONGLONG duration = 0;
                    sample->GetSampleDuration (&duration);
                    after = juce::jmax (after, at + duration); // B pictures: not in the order they are shown in
                }
                return S_OK;
            }
        }
        std::vector<UINT8> header() const { // what a decoder needs before the first picture; a file holds it once
            UINT32 size = 0;
            type->GetBlobSize (MF_MT_MPEG_SEQUENCE_HEADER, &size);
            std::vector<UINT8> bytes (size);
            type->GetBlob (MF_MT_MPEG_SEQUENCE_HEADER, bytes.data(), size, nullptr);
            return bytes;
        }
    };
    std::vector<Part> parts (videos.size());
    Part sound;
    if (! check ("MFStartup", system.media) || ! check ("the sound's part", sound.open (audio)) || ! check ("the sound's part", sound.next())) return false;
    for (size_t i = 0; i < parts.size(); ++i) {
        if (! check ("a part of the pictures", parts[i].open (videos[i]))) return false;
        if (parts[i].header() != parts[0].header()) return check ("the parts of the pictures", MF_E_INVALIDMEDIATYPE); // another encoder made it
    }

    ComPtr<IMFAttributes> attributes;
    ComPtr<IMFSinkWriter> writer;
    DWORD audioStream = 0, videoStream = 0;
    if (! check ("MFCreateAttributes", MFCreateAttributes (&attributes, 2))) return false;
    attributes->SetGUID (MF_TRANSCODE_CONTAINERTYPE, MFTranscodeContainerType_MPEG4);
    attributes->SetUINT32 (MF_SINK_WRITER_DISABLE_THROTTLING, TRUE);
    if (! check ("MFCreateSinkWriterFromURL", MFCreateSinkWriterFromURL (file.getFullPathName().toWideCharPointer(), nullptr, attributes.Get(), &writer))
        || ! check ("AddStream (video)", writer->AddStream (parts[0].type.Get(), &videoStream)) || ! check ("SetInputMediaType (video)", writer->SetInputMediaType (videoStream, parts[0].type.Get(), nullptr))
        || ! check ("AddStream (audio)", writer->AddStream (sound.type.Get(), &audioStream)) || ! check ("SetInputMediaType (audio)", writer->SetInputMediaType (audioStream, sound.type.Get(), nullptr))
        || ! check ("BeginWriting", writer->BeginWriting())) return false;

    const auto soundUpTo = [&] (LONGLONG time) {
        while (sound.sample != nullptr && sound.at <= time)
            if (! check ("WriteSample (audio)", writer->WriteSample (audioStream, sound.sample.Get())) || ! check ("ReadSample (audio)", sound.next())) return false;
        return true;
    };
    LONGLONG begin = 0; // where the part begins in the file
    for (auto& part : parts) {
        std::optional<LONGLONG> first; // Windows' own encoder, which makes B pictures, has its first picture a picture late
        while (check ("ReadSample (video)", part.next()) && part.sample != nullptr) {
            if (! first) first = part.at;
            part.sample->SetSampleTime (begin + part.at);
            if (UINT64 decoded = 0; SUCCEEDED (part.sample->GetUINT64 (MFSampleExtension_DecodeTimestamp, &decoded))) part.sample->SetUINT64 (MFSampleExtension_DecodeTimestamp, decoded + static_cast<UINT64> (begin));
            if (! soundUpTo (begin + part.at) || ! check ("WriteSample (video)", writer->WriteSample (videoStream, part.sample.Get()))) return false;
        }
        if (error.isNotEmpty()) return false;
        begin += part.after - first.value_or (0);
    }
    return soundUpTo (MAXLONGLONG) && check ("Finalize", writer->Finalize());
}

#else

// shortcut: Windows only (Media Foundation), upgrade: AVFoundation's AVAssetWriter on macOS, an encoder library on Linux, when the app ships there
std::unique_ptr<MediaWriter> MediaWriter::open (const juce::File&, std::optional<Audio>, std::optional<Video>, juce::String& error) {
    error = "the export of MP3 and MP4 is there on Windows only";
    return nullptr;
}
bool MediaWriter::join (const std::vector<juce::File>&, const juce::File&, const juce::File&, juce::String& error) {
    error = "the export of MP3 and MP4 is there on Windows only";
    return false;
}

#endif
