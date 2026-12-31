// The export's own parts (AvExport.h): MediaWriter's files read back with the system's source reader, and ExportFrame's picture at known places.
// The whole export from the app's page: native/tests/ui/export.spec.js.
#include "ExportFrame.h"
#include "MediaWriter.h"
#include "SongSound.h"

#include <btg/pack.h>

#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>

#include <array>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>

#if JUCE_WINDOWS
 #include <windows.h>
 #include <mfapi.h>
 #include <mfidl.h>
 #include <mfreadwrite.h>
 #include <wrl/client.h>
 #pragma comment(lib, "mfplat.lib")
 #pragma comment(lib, "mfreadwrite.lib")
 #pragma comment(lib, "mfuuid.lib")
#endif

namespace {

int failures = 0;
void expect (bool ok, const juce::String& what) {
    if (! ok) {
        ++failures;
        std::printf ("FAIL %s\n", what.toRawUTF8());
    }
}

#if JUCE_WINDOWS
struct Read { double seconds = 0; GUID audio {}, video {}; UINT32 width = 0, height = 0; bool ok = false; };

// what the system's source reader says of a file: its length, the subtypes of its first audio and video streams, the video's size
Read readBack (const juce::File& file) {
    using Microsoft::WRL::ComPtr;
    Read r;
    ComPtr<IMFSourceReader> reader;
    if (FAILED (MFCreateSourceReaderFromURL (file.getFullPathName().toWideCharPointer(), nullptr, &reader))) return r;
    PROPVARIANT duration;
    PropVariantInit (&duration);
    if (SUCCEEDED (reader->GetPresentationAttribute (static_cast<DWORD> (MF_SOURCE_READER_MEDIASOURCE), MF_PD_DURATION, &duration))) r.seconds = static_cast<double> (duration.uhVal.QuadPart) / 1e7;
    PropVariantClear (&duration);
    ComPtr<IMFMediaType> type;
    if (SUCCEEDED (reader->GetNativeMediaType (static_cast<DWORD> (MF_SOURCE_READER_FIRST_AUDIO_STREAM), 0, &type))) type->GetGUID (MF_MT_SUBTYPE, &r.audio);
    type.Reset();
    if (SUCCEEDED (reader->GetNativeMediaType (static_cast<DWORD> (MF_SOURCE_READER_FIRST_VIDEO_STREAM), 0, &type))) {
        type->GetGUID (MF_MT_SUBTYPE, &r.video);
        MFGetAttributeSize (type.Get(), MF_MT_FRAME_SIZE, &r.width, &r.height);
    }
    r.ok = true;
    return r;
}
#endif

#if JUCE_WINDOWS
struct Packet {
    LONGLONG time;
    bool key;
    std::vector<BYTE> bytes;
    bool operator== (const Packet&) const = default;
};
// the encoded pictures or the encoded sound of a file
std::vector<Packet> encoded (const juce::File& file, bool sound) {
    using Microsoft::WRL::ComPtr;
    std::vector<Packet> out;
    ComPtr<IMFSourceReader> reader;
    if (FAILED (MFCreateSourceReaderFromURL (file.getFullPathName().toWideCharPointer(), nullptr, &reader))) return out;
    for (;;) {
        DWORD flags = 0;
        LONGLONG time = 0;
        ComPtr<IMFSample> sample;
        if (FAILED (reader->ReadSample (static_cast<DWORD> (sound ? MF_SOURCE_READER_FIRST_AUDIO_STREAM : MF_SOURCE_READER_FIRST_VIDEO_STREAM), 0, nullptr, &flags, &time, &sample))
            || (flags & MF_SOURCE_READERF_ENDOFSTREAM) != 0) return out;
        if (sample == nullptr) continue;
        ComPtr<IMFMediaBuffer> buffer;
        BYTE* data = nullptr;
        DWORD bytes = 0;
        if (FAILED (sample->ConvertToContiguousBuffer (&buffer)) || FAILED (buffer->Lock (&data, nullptr, &bytes))) return out;
        out.push_back ({ time, MFGetAttributeUINT32 (sample.Get(), MFSampleExtension_CleanPoint, 0) != 0, { data, data + bytes } });
        buffer->Unlock();
    }
}
#endif

// 440 Hz, a second at 48 kHz
std::vector<juce::int16> tone() {
    std::vector<juce::int16> pcm (48000 * 2);
    for (int i = 0; i < 48000; ++i) pcm[static_cast<size_t> (i) * 2] = pcm[static_cast<size_t> (i) * 2 + 1] = static_cast<juce::int16> (8000 * std::sin (i * 2 * juce::MathConstants<double>::pi * 440 / 48000));
    return pcm;
}

#if JUCE_WINDOWS
// an image as the video's next picture
bool put (MediaWriter& w, const juce::Image& image) {
    const juce::Image::BitmapData pixels (image, juce::Image::BitmapData::readOnly);
    w.change (pixels.data, pixels.lineStride, image.getBounds());
    return w.picture();
}
#endif

// The video's own colours (NV12) of one pixel and of two by two: what Windows' converter gives, by which the export's pictures went before (measured
// on 65536 random colours and 2^20 random pixels, each equal)
void colours() {
    const auto of = [] (std::array<juce::uint32, 4> argb) { // left and right above, left and right below
        juce::uint8 pixels[16], y[4], uv[2];
        for (int i = 0; i < 4; ++i)
            for (int k = 0; k < 4; ++k) pixels[i * 4 + k] = static_cast<juce::uint8> (argb[static_cast<size_t> (i)] >> (8 * k));
        MediaWriter::toNv12 (pixels, 8, 2, 2, y, 2, uv, 2);
        return std::array<int, 6> { y[0], y[1], y[2], y[3], uv[0], uv[1] };
    };
    const auto is = [&] (juce::uint32 argb, int y, int u, int v) {
        const auto c = of ({ argb, argb, argb, argb });
        expect (c == std::array<int, 6> { y, y, y, y, u, v }, "colour " + juce::String::toHexString (static_cast<int> (argb)) + " is " + juce::String (c[0]) + " " + juce::String (c[4]) + " " + juce::String (c[5]));
    };
    is (0xff000000, 16, 128, 128);
    is (0xffffffff, 235, 127, 128);
    is (0xffe9e9e6, 216, 126, 128); // the panel, as in the files before
    is (0xffc88b63, 144, 104, 156);
    const auto mixed = of ({ 0xffff0000, 0xff00ff00, 0xff0000ff, 0xffffffff });
    expect (mixed == std::array<int, 6> { 63, 172, 32, 235, 128, 128 }, "the colour of two by two is the mean of the four, not " + juce::String (mixed[4]) + " " + juce::String (mixed[5]));
}

void writer (const juce::File& folder) {
#if JUCE_WINDOWS
    CoInitializeEx (nullptr, COINIT_MULTITHREADED);
    MFStartup (MF_VERSION);
    const auto pcm = tone();
    {   // MP3: two seconds of the tone
        const auto file = folder.getChildFile ("tone.mp3");
        juce::String error;
        auto w = MediaWriter::open (file, MediaWriter::Audio { 48000, 192, false }, std::nullopt, error);
        expect (w != nullptr, "mp3 opens: " + error);
        if (w) {
            expect (w->audio (pcm.data(), 48000) && w->audio (pcm.data(), 48000) && w->finish(), "mp3 written: " + w->error());
            w.reset();
            const auto r = readBack (file);
            expect (r.ok && r.audio == MFAudioFormat_MP3, "the mp3 reads back as MP3");
            expect (std::abs (r.seconds - 2.0) < 0.1, "the mp3 is 2 s long, not " + juce::String (r.seconds));
        }
    }
    {   // MP4: a second of 640 x 360 at 30 pictures a second, a picture per frame and the audio after it
        const auto file = folder.getChildFile ("tone.mp4");
        juce::String error;
        auto w = MediaWriter::open (file, MediaWriter::Audio { 48000 }, MediaWriter::Video { 640, 360, 30, 1'000'000 }, error);
        expect (w != nullptr, "mp4 opens: " + error);
        if (w) {
            juce::Image picture (juce::Image::ARGB, 640, 360, true);
            bool ok = true;
            for (int i = 0; i < 30 && ok; ++i) {
                picture.clear (picture.getBounds(), juce::Colour::fromHSV (static_cast<float> (i) / 30, 0.8f, 0.9f, 1.0f));
                ok = put (*w, picture) && w->audio (pcm.data() + i * 1600 * 2, 1600);
            }
            expect (ok && w->finish(), "mp4 written: " + w->error());
            w.reset();
            const auto r = readBack (file);
            expect (r.ok && r.video == MFVideoFormat_H264 && r.audio == MFAudioFormat_AAC, "the mp4 reads back as H.264 and AAC");
            expect (r.width == 640 && r.height == 360, "the video is 640 x 360, not " + juce::String (r.width) + " x " + juce::String (r.height));
            expect (std::abs (r.seconds - 1.0) < 0.1, "the mp4 is 1 s long, not " + juce::String (r.seconds));
        }
    }
    {   // by quality: three seconds of pictures that mostly stand (the export's) take less than at the fixed rate (the song: a quarter)
        juce::int64 sizes[2] {};
        for (const int quality : { 0, 70 }) {
            const auto file = folder.getChildFile ("still-" + juce::String (quality) + ".mp4");
            juce::String error;
            auto w = MediaWriter::open (file, MediaWriter::Audio { 48000 }, MediaWriter::Video { 1280, 720, 30, 4'000'000, quality }, error);
            expect (w != nullptr, "mp4 opens with quality " + juce::String (quality) + ": " + error);
            if (! w) continue;
            juce::Image picture (juce::Image::ARGB, 1280, 720, true);
            bool ok = true;
            for (int i = 0; i < 90 && ok; ++i) { // the rest stands; a playhead moves and a bar fills, as in the export's pictures
                juce::Graphics g (picture);
                g.fillAll (juce::Colour (0xffe9e9e6));
                g.setColour (juce::Colour (0xff2a2a2a));
                for (int k = 0; k < 40; ++k) g.drawText ("Am7 Dm7 G F E7", 30 * (k % 4) * 10, 18 * k, 300, 18, juce::Justification::left);
                g.setColour (juce::Colour (0xffe3465e));
                g.fillRect (100, 600, 10 * i, 60);
                g.fillRect (12 * i, 0, 4, 720);
                ok = put (*w, picture) && w->audio (pcm.data() + (i % 30) * 1600 * 2, 1600);
            }
            expect (ok && w->finish(), "mp4 with quality " + juce::String (quality) + " written: " + w->error());
            w.reset();
            sizes[quality > 0 ? 1 : 0] = file.getSize();
        }
        // How much smaller depends on the encoder: an NVIDIA one gives 46 %, Windows' software one (CI, no GPU) 64 %; an ignored quality gives equal files
        expect (sizes[1] > 0 && sizes[1] < sizes[0], "by quality, pictures that mostly stand take less than the fixed rate's file: " + juce::String (sizes[1]) + " against " + juce::String (sizes[0]) + " bytes");
    }
    // an MP4 put together from files of its own for the sound and for two halves of the pictures: the same encoded pictures and sound, in their time. Windows'
    // own encoder makes B pictures, and its files begin a picture late.
    for (const bool card : { true, false }) {
        const auto name = [&] (const char* n) { return folder.getChildFile (n); };
        juce::String error;
        const auto part = [&] (const char* file, std::optional<MediaWriter::Audio> audio, int pictures) { // each second half a second bright, half a second dark
            auto w = MediaWriter::open (name (file), audio, pictures > 0 ? std::optional (MediaWriter::Video { 640, 360, 30, 1'000'000, 70, card }) : std::nullopt, error);
            expect (w != nullptr, juce::String (file) + " opens: " + error);
            if (w == nullptr) return;
            juce::Image picture (juce::Image::ARGB, 640, 360, true);
            bool ok = true;
            for (int i = 0; i < pictures && ok; ++i) {
                picture.clear (picture.getBounds(), i % 30 < 15 ? juce::Colours::white : juce::Colours::black);
                ok = put (*w, picture);
            }
            for (int i = 0; audio && i < 6 && ok; ++i) ok = w->audio (pcm.data(), 48000);
            expect (ok && w->finish(), juce::String (file) + " written: " + w->error());
        };
        part ("sound.mp4", MediaWriter::Audio { 48000 }, 0);
        part ("first.mp4", std::nullopt, 120); // four seconds: a key picture's distance
        part ("second.mp4", std::nullopt, 60);
        expect (MediaWriter::join ({ name ("first.mp4"), name ("second.mp4") }, name ("sound.mp4"), name ("joined.mp4"), error), "joined: " + error);
        const auto r = readBack (name ("joined.mp4"));
        expect (r.ok && r.video == MFVideoFormat_H264 && r.audio == MFAudioFormat_AAC && r.width == 640, "the joined file holds the pictures and the sound");
        expect (std::abs (r.seconds - 6.0) < 0.1, "the joined file is 6 s long, not " + juce::String (r.seconds));
        for (const bool sound : { false, true }) {
            auto want = encoded (name (sound ? "sound.mp4" : "first.mp4"), sound), more = sound ? std::vector<Packet> {} : encoded (name ("second.mp4"), false);
            for (auto& p : more) want.push_back ({ p.time + 40'000'000, p.key, std::move (p.bytes) });
            expect (want.size() >= 180 && encoded (name ("joined.mp4"), sound) == want, juce::String ("the joined file's ") + (sound ? "sound" : "pictures") + " are those of the parts, each at its time" + (card ? "" : " (Windows' encoder)"));
        }
        expect (! MediaWriter::join ({ name ("not there.mp4") }, name ("sound.mp4"), name ("none.mp4"), error) && error.isNotEmpty(), "a part that is missing is an error");
    }
    MFShutdown();
#else
    juce::String error;
    expect (MediaWriter::open (folder.getChildFile ("x.mp3"), MediaWriter::Audio { 48000, 192, false }, std::nullopt, error) == nullptr && error.isNotEmpty(), "no export outside Windows, and it says so");
#endif
}

// A frame of a 4-bar song in 4/4 at 120 bpm (8 s, no tail), at beat 6 (bar 2, its middle): Am, Dm, Am, E; the chip of bar 2 is half pink.
void frame (const juce::File& fonts) {
    ExportFrame::Song song;
    song.title = juce::String::fromUTF8 ("Funk-Rock \xc2\xb7 Am \xc2\xb7 120 bpm"); // UTF-8 bytes: a narrow literal would read them as two Latin-1 characters ("Â·")
    song.scale = "Tonleiter: A Moll-Pentatonik";
    song.barWord = "Takt";
    song.inWord = "in";
    song.parts = { { 1, 2, "Strophe 1" }, { 3, 4, "Refrain 1" } };
    song.barStarts = { 0, 4, 8, 12, 16 };
    song.bpm = 120;
    song.seconds = 8;
    song.peaks.assign (ExportFrame::columns, 0.5f);
    const auto position = juce::JSON::parse (R"({"bar":1,"beat":6,"name":"Dm","nextName":"Am","countdown":2,
        "progressions":[[{"name":"Am","degree":"i","role":"later"},{"name":"Dm","degree":"iv","role":"now"},{"name":"Am","degree":"i","role":"next"},{"name":"E","degree":"V","role":"later"}]],"playing":0,"upcoming":null,
        "fretboard":[{"string":0,"fret":5,"pc":9,"name":"A","degree":"1","scale":true,"current":true,"next":true,"root":false,"third":false,"seventh":false}]})");
    // two progressions, the second (3 bars) sounds and the first is next after it: three chips, and the letters "B" on the left and "> A" on the right
    const auto two = juce::JSON::parse (R"({"bar":1,"beat":6,"name":"Dm","nextName":"Am","countdown":2,
        "progressions":[[{"name":"Am","degree":"i","role":"later"},{"name":"Dm","degree":"iv","role":"later"},{"name":"Am","degree":"i","role":"later"},{"name":"E","degree":"V","role":"later"}],
                        [{"name":"Am","degree":"i","role":"later"},{"name":"Dm","degree":"iv","role":"now"},{"name":"E","degree":"V","role":"next"}]],"playing":1,"upcoming":0,
        "fretboard":[]})");
    for (const int height : { 1080, 2160 }) {
        const int width = height * 16 / 9;
        const float k = static_cast<float> (height) / 1080;
        const ExportFrame painter (width, height, song, ExportFrame::loadFonts (fonts), position);
        juce::Image picture (juce::Image::ARGB, width, height, true);
        painter.paint (picture, { position, {}, 6.0, 3.0, 1.0 });
        const auto at = [&] (float x, float y) { return picture.getPixelAt (juce::roundToInt (x * k), juce::roundToInt (y * k)); };
        const juce::String size = " at " + juce::String (height) + "p";
        // the pixels of a design rectangle that are not the panel's colour: where something is drawn
        const auto drawn = [&] (const juce::Image& image, int xa, int xb, int ya, int yb) {
            int n = 0;
            for (int y = juce::roundToInt (static_cast<float> (ya) * k); y < juce::roundToInt (static_cast<float> (yb) * k); ++y)
                for (int x = juce::roundToInt (static_cast<float> (xa) * k); x < juce::roundToInt (static_cast<float> (xb) * k); ++x)
                    if (image.getPixelAt (x, y) != juce::Colour (0xffe9e9e6)) ++n;
            return n;
        };
        expect (drawn (picture, 80, 200, 646, 692) == 0 && drawn (picture, 1160, 1280, 646, 692) == 0, "one progression: no letters above the chips" + size);
        juce::Image second (juce::Image::ARGB, width, height, true);
        painter.paint (second, { two, {}, 6.0, 3.0, 1.0 });
        // to look at the pictures: with BTG_EXPORT_FRAMES naming a folder that exists they are written there as PNG (the test program draws off-screen)
        if (const juce::File dump (juce::SystemStats::getEnvironmentVariable ("BTG_EXPORT_FRAMES", {})); dump.isDirectory()) {
            const auto write = [&] (const juce::String& name, const juce::Image& image) {
                juce::FileOutputStream out (dump.getChildFile (name + juce::String (height) + ".png"));
                if (out.openedOk()) { out.setPosition (0); out.truncate(); juce::PNGImageFormat().writeImageToStream (image, out); }
            };
            write ("video-eine-folge-", picture);
            write ("video-zwei-folgen-", second);
        }
        const auto atTwo = [&] (float x, float y) { return second.getPixelAt (juce::roundToInt (x * k), juce::roundToInt (y * k)); };
        // the sounding progression has three bars: three chips (80 to 370, 400 to 690, 720 to 1010), no fourth one where A's would stand (1040 to 1330)
        expect (atTwo (100, 705) == juce::Colour (0xfff4f4f1) && atTwo (420, 705) == juce::Colour (0xffe3465e) && atTwo (760, 705) == juce::Colour (0xfff4f4f1),
               "as many chips as the sounding progression has bars" + size);
        expect (atTwo (1100, 705) == juce::Colour (0xffe9e9e6), "no chip of the progression that does not sound" + size);
        expect (drawn (second, 80, 200, 646, 692) > 0 && drawn (second, 1160, 1280, 646, 692) > 0, "two progressions: the letter of the sounding one and of the next one are drawn" + size);
        // the song's last chord: the next one would be its first again, but the video ends there. Nothing of it is announced: the picture is the one without a next chord
        const auto lastChord = [&] (const char* note, const char* next) {
            juce::Image image (juce::Image::ARGB, width, height, true);
            const auto text = juce::String (R"({"bar":3,"beat":14,"name":"E","span":{"from":12,"to":16},"playing":0,
                "progressions":[[{"name":"Am","degree":"i","role":"ROLE"},{"name":"Dm","degree":"iv","role":"later"},{"name":"Am","degree":"i","role":"later"}],[{"name":"E","degree":"V","role":"later"}]],
                "fretboard":[{"string":0,"fret":5,"pc":9,"name":"A","degree":"4","scale":true,"current":false,"next":NOTE,"root":false,"third":false,"seventh":false}],NEXT})")
                .replace ("NOTE", note).replace ("ROLE", juce::String (note) == "true" ? "next" : "later").replace ("NEXT", next);
            painter.paint (image, { juce::JSON::parse (text), {}, 14.0, 7.0, 1.0 });
            return image;
        };
        const auto announced = lastChord ("true", R"("nextName":"Am","countdown":2,"upcoming":1)"), silent = lastChord ("false", R"("nextName":null,"countdown":null,"upcoming":null)");
        int differ = 0;
        for (int y = 0; y < height; y += 2)
            for (int x = 0; x < width; x += 2) differ += announced.getPixelAt (x, y) != silent.getPixelAt (x, y);
        expect (differ == 0, "nothing after the song's last chord is announced, not " + juce::String (differ) + " pixels" + size);
        // the second chip: four chips and three gaps of 30 in 1200 from x 80, so x 387.5 to 665, y 700 to 820: pink up to its middle (526), pink-soft after it
        expect (at (420, 705) == juce::Colour (0xffe3465e), "the bar's first half of the chip is pink" + size);
        expect (at (620, 705) == juce::Colour (0xfff8d6dc), "the bar's second half of the chip is pink-soft, not " + at (620, 705).toDisplayString (true) + size);
        expect (at (100, 705) == juce::Colour (0xfff4f4f1), "a chip that does not play is light" + size);
        // the waveform: played up to 3 of 8 s (x 80 + 1760 * 3 / 8 = 740) in teal, grey after it, the playhead pink
        expect (at (500, 935) == juce::Colour (0xff18a2a6), "the played waveform is teal" + size);
        expect (at (1500, 935) != juce::Colour (0xff18a2a6), "the waveform not played yet is not teal" + size);
        expect (at (740, 935) == juce::Colour (0xffe3465e), "the playhead is pink" + size);
        // the note on the high e at fret 5 (x 150 + 1690 * 4.5 / 15 = 657, y 262): its left half pink (now), its right half teal (next)
        expect (at (657 - 15, 262) == juce::Colour (0xffe3465e), "a tone of now and next is pink on its left" + size);
        expect (at (657 + 15, 262).getHue() > 0.4f, "a tone of now and next is teal on its right" + size);
    }
}

// The position of a song of four bars at a beat, as Session::position gives it: Am, Dm (its second half G), Am, E, each tone in another part.
juce::var positionAt (double beats) {
    const int beat = juce::jmin (15, static_cast<int> (beats + 1e-6)), bar = beat / 4;
    const int chord = bar < 2 ? bar + (beat >= 6 ? 1 : 0) : bar + 1; // the split bar's G from beat 6
    const char* names[] { "Am", "Dm", "G", "Am", "E", "Am" };
    const int starts[] { 0, 4, 6, 8, 12, 16 };
    juce::String notes, chips;
    for (int string = 0; string < 6; ++string)
        for (int fret = string % 3; fret <= 15; fret += 3) {
            const int kind = (fret + string * 5) % 12;
            const auto says = [&] (const char* key, bool yes) { return ",\"" + juce::String (key) + (yes ? "\":true" : "\":false"); };
            notes << (notes.isEmpty() ? "" : ",") << "{\"string\":" << string << ",\"fret\":" << fret << ",\"name\":\"" << "CDEFGAB"[kind % 7] << "\",\"degree\":\"" << kind % 7 + 1 << "\""
                  << says ("scale", kind % 4 != 1) << says ("current", (kind + chord) % 3 == 0) << says ("next", (kind + chord + 1) % 5 < 2) << says ("root", kind % 5 == 0) << says ("third", kind % 5 == 1)
                  << says ("seventh", kind % 5 == 2) << "}";
        }
    for (int i = 0; i < 4; ++i)
        chips << (i == 0 ? "" : ",") << "{\"name\":\"" << (i == 1 ? "Dm G" : names[i == 0 ? 0 : i + 1]) << "\",\"degree\":\"iv\",\"role\":\"" << (i == bar ? "now" : i == (bar + 1) % 4 ? "next" : "later") << "\"}";
    return juce::JSON::parse ("{\"bar\":" + juce::String (bar) + ",\"beat\":" + juce::String (beat) + ",\"name\":\"" + names[chord] + "\",\"nextName\":\"" + names[chord + 1] + "\",\"countdown\":"
                              + juce::String (starts[chord + 1] - beat) + ",\"span\":{\"from\":" + juce::String (starts[chord]) + ",\"to\":" + juce::String (starts[chord + 1]) + "},\"progressions\":[[" + chips
                              + "],[{\"name\":\"C\",\"degree\":\"III\",\"role\":\"later\"}]],\"playing\":0,\"upcoming\":" + (bar == 3 ? "1" : "null") + ",\"fretboard\":[" + notes + "]}");
}

// The same picture. Direct2D, which draws JUCE's images on Windows, draws one picture twice with a pixel in some thousand pictures a few shades off: so much is let pass
bool samePicture (const juce::Image& a, const juce::Image& b) {
    const juce::Image::BitmapData x (a, juce::Image::BitmapData::readOnly), y (b, juce::Image::BitmapData::readOnly);
    int off = 0;
    for (int row = 0; row < a.getHeight(); ++row) {
        const auto *p = x.getLinePointer (row), *q = y.getLinePointer (row);
        const int bytes = a.getWidth() * 4;
        if (std::memcmp (p, q, static_cast<size_t> (bytes)) == 0) continue;
        for (int i = 0; i < bytes; ++i) {
            if (std::abs (p[i] - q[i]) > 16) return false;
            off += p[i] != q[i];
        }
    }
    return off <= 12; // four pixels of three colours
}

// The song's pictures one after the other: the rectangles that changed, put over the picture before, make the picture drawn anew
void drawnOn (const juce::File& fonts) {
    ExportFrame::Song song;
    song.title = "Rock";
    song.scale = "Tonleiter: A Moll-Pentatonik";
    song.barWord = "Takt";
    song.inWord = "in";
    song.parts = { { 1, 1, "Strophe 1" }, { 2, 2, "Refrain 1" }, { 3, 4, "Bridge" } };
    song.barStarts = { 0, 4, 8, 12, 16 };
    song.bpm = 120;
    song.seconds = 9; // a second of tail
    for (int i = 0; i < ExportFrame::columns; ++i) song.peaks.push_back (0.1f + 0.8f * static_cast<float> (i * 37 % 100) / 100);
    for (const int height : { 720, 1440 }) { // no whole multiples of the design's size: the edges between pixels too
        const int width = height * 16 / 9;
        const ExportFrame painter (width, height, song, ExportFrame::loadFonts (fonts), positionAt (0));
        juce::Image canvas = ExportFrame::canvasOf (width, height), anew (juce::Image::ARGB, width, height, true);
        juce::Image picture (juce::Image::ARGB, width, height, true, juce::SoftwareImageType()); // made of the pieces alone
        PictureStrip strip (width, height);
        std::vector<ExportFrame::Moment> moments;
        double area = 0;
        size_t handed = 0;
        int wrong = 0;
        const auto handOut = [&] {
            strip.handOut (
                [&] (const juce::uint8* pixels, int stride, juce::Rectangle<int> r) {
                    juce::Image::BitmapData to (picture, juce::Image::BitmapData::readWrite);
                    for (int y = 0; y < r.getHeight(); ++y) std::memcpy (to.getPixelPointer (r.getX(), r.getY() + y), pixels + y * stride, static_cast<size_t> (r.getWidth()) * 4);
                    area += static_cast<double> (r.getWidth()) * r.getHeight() / (static_cast<double> (width) * height);
                },
                [&] {
                    painter.paint (anew, moments[handed++]);
                    wrong += ! samePicture (picture, anew);
                    return true;
                });
        };
        juce::var before;
        double changedAt = -1;
        for (double seconds = 0; seconds < song.seconds; seconds += 1.0 / 30) {
            const double beats = juce::jmin (seconds * 2, 16 - 1e-6);
            const auto now = positionAt (beats);
            if (! moments.empty() && now["name"] != moments.back().now["name"]) {
                before = moments.back().now;
                changedAt = seconds;
            }
            const ExportFrame::Moment moment { now, before, beats, seconds, changedAt < 0 ? 1.0 : seconds - changedAt };
            const auto changed = painter.paint (canvas, moment, moments.empty() ? nullptr : &moments.back());
            if (! strip.add (canvas, changed)) {
                handOut();
                expect (strip.add (canvas, changed), "one picture fits an empty strip");
            }
            moments.push_back (moment);
        }
        handOut();
        expect (handed == moments.size(), "each picture is handed out");
        const auto count = static_cast<double> (moments.size());
        const juce::String size = " of " + juce::String (moments.size()) + " at " + juce::String (height) + "p";
        auto silent = song;
        silent.peaks.clear();
        ExportFrame later (width, height, silent, ExportFrame::loadFonts (fonts), positionAt (0));
        later.setPeaks (song.peaks);
        painter.paint (anew, moments[100]);
        later.paint (canvas, moments[100]);
        expect (samePicture (canvas, anew), "a frame that gets its waveform later draws the same picture at " + juce::String (height) + "p");
        expect (wrong == 0, "a picture made from the one before is the one drawn anew, not in " + juce::String (wrong) + size);
        expect (area / count < 0.15, "a picture draws only what changes, not " + juce::String (100 * area / count, 1) + " % of it" + size);
    }
}

// The tail is as long as the song's hall rings, but never shorter than the usual hall
void tail() {
    expect (SongSound::tailSeconds (R"({"mix/hall":{"seconds":4,"decay":1.7}})") == 4.0, "a hall of 4 s rings out");
    for (const char* usual : { "{}", R"({"mix/hall":{"seconds":0.5}})", R"({"mix/hall":{"tone":2500}})", "" })
        expect (SongSound::tailSeconds (usual) == 2.0, juce::String ("a tail of 2 s with the tuning ") + usual);
}

// The export's sound on its threads (SongSound.h): the samples one engine alone renders, to the bit; it ends when it is let go of, and says what failed
void sound (const juce::File& trackFile) {
    const auto track = juce::JSON::parse (trackFile);
    for (const char* layer : { "chords", "pad", "lead", "percussion" }) track["layers"].getDynamicObject()->setProperty (layer, true);
    track["voices"].getDynamicObject()->setProperty ("pad", juce::JSON::parse (R"({"id":"modeld","variant":"poly"})"));
    track["voices"].getDynamicObject()->setProperty ("chords", juce::JSON::parse (R"({"id":"sample","variant":"guitar"})")); // doubled below: a network for each side
    const auto model = juce::File (BTG_NAM_EXAMPLES).getChildFile ("A2.nam").loadFileAsString().toStdString(); // its network is played in stretches
    const auto id = btg::Engine::namModelId (model);
    const auto text = juce::JSON::toString (track, true).toStdString();
    const WaveRenderer::Song song { text, R"({"master":{"tape":0.25,"crackle":0.35,"echo":0.4},"bass":{"echo":0.4},"chords":{"reverb":0.8,"echo":0.7},"pad":{"reverb":0.1}})", // the knobs on the sum too, and every instrument's own share in the reverb and the echo
                                    R"({"amp/bass":{"nam":)" + std::to_string (id) + R"(},"amp/chords":{"double":1,"nam":)" + std::to_string (id) + "}}",
                                    "{\"track\":" + text + R"(,"mix":{"master":0.7,"drums":0.8,"bass":0.8,"chords":0.7,"pad":0.6,"lead":0.7,"percussion":0.5},"pan":{"chords":0.3}})", { { id, model } } };
    const btg::Engine::PackSource packs = [] (const std::string& pack) { return btg::loadPackFiles (BTG_SAMPLES, pack); };
    constexpr double rate = 48000.0, tail = 1.0;
    std::vector<float> left (SongSound::block), right (left), l (left), r (left);

    btg::Engine one;
    one.setPackSource (packs);
    one.prepare (rate);
    one.setSong (song.track, song.sound, song.tuning, song.nams);
    WaveRenderer::mixInto (one, song.state);
    btg::Transport transport;
    transport.play (0.0, one.bpm());
    const auto songFrames = static_cast<juce::int64> (one.lengthBeats() * 60.0 / one.bpm() * rate) - 1;
    {
        SongSound many (packs, song, rate, tail);
        juce::int64 at = 0, differ = 0;
        float loudest = 0.0f;
        btg::Transport::Block now;
        while (const int n = many.read (left.data(), right.data())) {
            now = at < songFrames ? transport.advance (n, rate) : btg::Transport::Block { true, now.beats + now.frames * now.beatsPerFrame, 0.0, n, now.starts };
            one.render (l.data(), r.data(), n, now);
            for (size_t i = 0; i < static_cast<size_t> (n); ++i) {
                differ += left[i] != l[i] || right[i] != r[i];
                loudest = juce::jmax (loudest, std::fabs (l[i]));
            }
            at += n;
        }
        expect (at == songFrames + static_cast<juce::int64> (tail * rate) && at == many.frames(), "the song and its tail, not " + juce::String (at) + " frames");
        expect (differ == 0 && loudest > 0.1f, "several engines give what one gives, not " + juce::String (differ) + " other samples of " + juce::String (at));
    }
    for (const int blocks : { 0, 1, 500 }) { // let go of while its threads wait and work
        SongSound many (packs, song, rate, tail);
        for (int i = 0; i < blocks; ++i) many.read (left.data(), right.data());
    }
    int failed = 0;
    for (bool whole = false; ! whole; failed += ! whole) { // a pack that cannot be read, for each thread's engine in turn
        std::atomic<int> good { failed * 5 };
        try {
            SongSound many ([&] (const std::string& pack) { return --good < 0 ? throw std::runtime_error ("no such pack") : packs (pack); }, song, rate, tail);
            while (many.read (left.data(), right.data()) > 0) {}
            whole = true;
        } catch (const std::exception& e) {
            expect (juce::String (e.what()).contains ("no such pack"), juce::String ("it says which pack is missing, not ") + e.what());
        }
    }
    expect (failed > 4, "engines on several threads read packs, not " + juce::String (failed));
}

} // namespace

int main (int argc, char** argv) {
    const juce::ScopedJuceInitialiser_GUI juce; // fonts and images
    const juce::TemporaryFile folder;
    folder.getFile().createDirectory();
    const juce::File fonts = argc > 1 ? juce::File (juce::String (argv[1])) : juce::File();
    colours();
    writer (folder.getFile());
    frame (fonts);
    drawnOn (fonts);
    tail();
    sound (juce::File (juce::String (argc > 2 ? argv[2] : "")));
    folder.getFile().deleteRecursively();
    std::printf ("%s\n", failures == 0 ? "export: all passed" : "export: failures");
    return failures == 0 ? 0 : 1;
}
