// The export's own parts (AvExport.h): MediaWriter's files read back with the system's source reader, and ExportFrame's picture at known places.
// The whole export from the app's page: native/tests/ui/export.spec.js.
#include "ExportFrame.h"
#include "MediaWriter.h"

#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>

#include <cmath>
#include <cstdio>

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

// 440 Hz, a second at 48 kHz
std::vector<juce::int16> tone() {
    std::vector<juce::int16> pcm (48000 * 2);
    for (int i = 0; i < 48000; ++i) pcm[static_cast<size_t> (i) * 2] = pcm[static_cast<size_t> (i) * 2 + 1] = static_cast<juce::int16> (8000 * std::sin (i * 2 * juce::MathConstants<double>::pi * 440 / 48000));
    return pcm;
}

void writer (const juce::File& folder) {
#if JUCE_WINDOWS
    CoInitializeEx (nullptr, COINIT_MULTITHREADED);
    MFStartup (MF_VERSION);
    const auto pcm = tone();
    {   // MP3: two seconds of the tone
        const auto file = folder.getChildFile ("tone.mp3");
        juce::String error;
        auto w = MediaWriter::open (file, 48000, 192, std::nullopt, error);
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
        auto w = MediaWriter::open (file, 48000, 192, MediaWriter::Video { 640, 360, 30, 1'000'000 }, error);
        expect (w != nullptr, "mp4 opens: " + error);
        if (w) {
            juce::Image picture (juce::Image::ARGB, 640, 360, true);
            bool ok = true;
            for (int i = 0; i < 30 && ok; ++i) {
                picture.clear (picture.getBounds(), juce::Colour::fromHSV (static_cast<float> (i) / 30, 0.8f, 0.9f, 1.0f));
                ok = w->picture (picture) && w->audio (pcm.data() + i * 1600 * 2, 1600);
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
            auto w = MediaWriter::open (file, 48000, 192, MediaWriter::Video { 1280, 720, 30, 4'000'000, quality }, error);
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
                ok = w->picture (picture) && w->audio (pcm.data() + (i % 30) * 1600 * 2, 1600);
            }
            expect (ok && w->finish(), "mp4 with quality " + juce::String (quality) + " written: " + w->error());
            w.reset();
            sizes[quality > 0 ? 1 : 0] = file.getSize();
        }
        // How much smaller depends on the encoder: an NVIDIA one gives 46 %, Windows' software one (CI, no GPU) 64 %; an ignored quality gives equal files
        expect (sizes[1] > 0 && sizes[1] < sizes[0], "by quality, pictures that mostly stand take less than the fixed rate's file: " + juce::String (sizes[1]) + " against " + juce::String (sizes[0]) + " bytes");
    }
    {   // a picture of another size is refused
        juce::String error;
        auto w = MediaWriter::open (folder.getChildFile ("size.mp4"), 48000, 192, MediaWriter::Video { 640, 360, 30, 1'000'000 }, error);
        expect (w != nullptr && ! w->picture (juce::Image (juce::Image::ARGB, 320, 180, true)), "a picture of another size is refused");
    }
    MFShutdown();
#else
    juce::String error;
    expect (MediaWriter::open (folder.getChildFile ("x.mp3"), 48000, 192, std::nullopt, error) == nullptr && error.isNotEmpty(), "no export outside Windows, and it says so");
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
        painter.paint (picture, position, {}, 6.0, 3.0, 1.0);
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
        painter.paint (second, two, {}, 6.0, 3.0, 1.0);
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
            painter.paint (image, juce::JSON::parse (text), {}, 14.0, 7.0, 1.0);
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

} // namespace

int main (int argc, char** argv) {
    const juce::ScopedJuceInitialiser_GUI juce; // fonts and images
    const juce::TemporaryFile folder;
    folder.getFile().createDirectory();
    const juce::File fonts = argc > 1 ? juce::File (juce::String (argv[1])) : juce::File();
    writer (folder.getFile());
    frame (fonts);
    folder.getFile().deleteRecursively();
    std::printf ("%s\n", failures == 0 ? "export: all passed" : "export: failures");
    return failures == 0 ? 0 : 1;
}
