#include "MediaWriter.h"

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

class MfWriter final : public MediaWriter {
public:
    ~MfWriter() override {
        writer.Reset();
        if (started) MFShutdown();
        if (com) CoUninitialize();
    }

    bool init (const juce::File& file, int sampleRate, int audioKbps, std::optional<Video> v) {
        rate = sampleRate;
        video = v;
        const HRESULT co = CoInitializeEx (nullptr, COINIT_MULTITHREADED);
        com = SUCCEEDED (co); // RPC_E_CHANGED_MODE: COM is there already, in another mode: used as it is, not ended here
        if (! check ("MFStartup", MFStartup (MF_VERSION))) return false;
        started = true;
        ComPtr<IMFAttributes> attributes;
        if (! check ("MFCreateAttributes", MFCreateAttributes (&attributes, 2))) return false;
        attributes->SetUINT32 (MF_READWRITE_ENABLE_HARDWARE_TRANSFORMS, TRUE); // a 4K video takes the graphics card's encoder where there is one
        attributes->SetGUID (MF_TRANSCODE_CONTAINERTYPE, video ? MFTranscodeContainerType_MPEG4 : MFTranscodeContainerType_MP3);
        if (! check ("MFCreateSinkWriterFromURL", MFCreateSinkWriterFromURL (file.getFullPathName().toWideCharPointer(), nullptr, attributes.Get(), &writer))) return false;
        if (video && ! addVideo()) return false;
        if (! addAudio (video ? 192 : audioKbps)) return false;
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
        const LONGLONG at = hundredNs (static_cast<double> (audioFrames) / rate);
        audioFrames += frames;
        return write (audioStream, buffer, at, hundredNs (static_cast<double> (audioFrames) / rate) - at);
    }

    bool picture (const juce::Image& image) override {
        if (! video || image.getWidth() != video->width || image.getHeight() != video->height) {
            message = "a picture of another size than the video's";
            return false;
        }
        const DWORD stride = static_cast<DWORD> (video->width) * 4, bytes = stride * static_cast<DWORD> (video->height);
        ComPtr<IMFMediaBuffer> buffer;
        if (! check ("MFCreateMemoryBuffer", MFCreateMemoryBuffer (bytes, &buffer))) return false;
        BYTE* data = nullptr;
        if (! check ("Lock", buffer->Lock (&data, nullptr, nullptr))) return false;
        const juce::Image::BitmapData pixels (image, juce::Image::BitmapData::readOnly);
        for (int y = 0; y < video->height; ++y) { // RGB32 is B, G, R, X per pixel as JUCE's ARGB lies in memory; a JUCE RGB image has 3 bytes a pixel
            auto* to = data + static_cast<size_t> (y) * stride;
            const auto* from = pixels.getLinePointer (y);
            if (pixels.pixelStride == 4) std::memcpy (to, from, stride);
            else
                for (int x = 0; x < video->width; ++x) {
                    std::memcpy (to + x * 4, from + x * pixels.pixelStride, 3);
                    to[x * 4 + 3] = 255;
                }
        }
        buffer->Unlock();
        buffer->SetCurrentLength (bytes);
        const LONGLONG at = hundredNs (static_cast<double> (pictures) / video->fps);
        ++pictures;
        return write (videoStream, buffer, at, hundredNs (static_cast<double> (pictures) / video->fps) - at);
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

    bool write (DWORD stream, const ComPtr<IMFMediaBuffer>& buffer, LONGLONG at, LONGLONG duration) {
        ComPtr<IMFSample> sample;
        if (! check ("MFCreateSample", MFCreateSample (&sample))) return false;
        sample->AddBuffer (buffer.Get());
        sample->SetSampleTime (at);
        sample->SetSampleDuration (duration);
        return check ("WriteSample", writer->WriteSample (stream, sample.Get()));
    }

    bool addVideo() {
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
        in->SetGUID (MF_MT_SUBTYPE, MFVideoFormat_RGB32);
        in->SetUINT32 (MF_MT_DEFAULT_STRIDE, static_cast<UINT32> (video->width * 4)); // positive: the first row is the top one
        // the encoder's settings (the sink writer hands them to it): by quality with a key picture every 4 s, or the fixed rate
        ComPtr<IMFAttributes> encoder;
        if (video->quality > 0) {
            if (! check ("MFCreateAttributes", MFCreateAttributes (&encoder, 3))) return false;
            encoder->SetUINT32 (CODECAPI_AVEncCommonRateControlMode, eAVEncCommonRateControlMode_Quality);
            encoder->SetUINT32 (CODECAPI_AVEncCommonQuality, static_cast<UINT32> (std::clamp (video->quality, 1, 100)));
            encoder->SetUINT32 (CODECAPI_AVEncMPVGOPSize, static_cast<UINT32> (video->fps * 4));
        }
        return check ("AddStream (video)", writer->AddStream (out.Get(), &videoStream))
            && check ("SetInputMediaType (video)", writer->SetInputMediaType (videoStream, in.Get(), encoder.Get()));
    }

    bool addAudio (int kbps) {
        ComPtr<IMFMediaType> out, in;
        if (! check ("MFCreateMediaType", MFCreateMediaType (&out)) || ! check ("MFCreateMediaType", MFCreateMediaType (&in))) return false;
        for (auto* type : { out.Get(), in.Get() }) {
            type->SetGUID (MF_MT_MAJOR_TYPE, MFMediaType_Audio);
            type->SetUINT32 (MF_MT_AUDIO_NUM_CHANNELS, 2);
            type->SetUINT32 (MF_MT_AUDIO_SAMPLES_PER_SECOND, static_cast<UINT32> (rate));
        }
        out->SetGUID (MF_MT_SUBTYPE, video ? MFAudioFormat_AAC : MFAudioFormat_MP3);
        out->SetUINT32 (MF_MT_AUDIO_AVG_BYTES_PER_SECOND, static_cast<UINT32> (kbps * 1000 / 8));
        if (video) {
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

    ComPtr<IMFSinkWriter> writer;
    DWORD audioStream = 0, videoStream = 0;
    int rate = 48000;
    std::optional<Video> video;
    juce::int64 audioFrames = 0, pictures = 0;
    bool com = false, started = false;
};

} // namespace

std::unique_ptr<MediaWriter> MediaWriter::open (const juce::File& file, int rate, int audioKbps, std::optional<Video> video, juce::String& error) {
    auto writer = std::make_unique<MfWriter>();
    if (writer->init (file, rate, audioKbps, video)) return writer;
    error = writer->message;
    return nullptr;
}

#else

// shortcut: Windows only (Media Foundation), upgrade: AVFoundation's AVAssetWriter on macOS, an encoder library on Linux, when the app ships there
std::unique_ptr<MediaWriter> MediaWriter::open (const juce::File&, int, int, std::optional<Video>, juce::String& error) {
    error = "the export of MP3 and MP4 is there on Windows only";
    return nullptr;
}

#endif
