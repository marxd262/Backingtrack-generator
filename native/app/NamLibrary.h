#pragma once

// The NAM collection (docs/superpowers/specs/2026-12-18-nam-sammlung-design.md): a folder the user chooses; every .nam file in it or in a subfolder is a
// profile, its name the file's name, its group the subfolder ("Bass", deeper ones "Bass / Fender"). Its id is namModelId of its text, so songs that chose
// it keep it when it is renamed or moved. The shell owns the folder: it reads it, adds, renames, moves, puts into the trash and makes groups; the session
// gets the entries after every reading (setNamLibrary).

#include <juce_core/juce_core.h>

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

struct NamEntry {
    juce::String path, name, group, arch; // path: relative to the folder with "/" (an old profile not yet moved in: its full path)
    uint64_t id = 0;
    bool playable = false;
    std::array<double, 3> sound {}; // a playable one's: Engine::namSound
    juce::File file;
};

class NamLibrary {
public:
    explicit NamLibrary (juce::File folder, bool useTrash = true);
    juce::File folder() const { return root; }
    void setFolder (juce::File folder); // moves nothing
    // reads the folder; a missing one: no entries, Result::fail ("missing"), and it is not made
    juce::Result scan();
    // ungrouped first, then the groups by name, each by name (natural order, case ignored)
    const std::vector<NamEntry>& entries() const { return list; }
    juce::StringArray groups() const { return groupNames; } // empty ones too, as "A" or "A / B"
    std::optional<std::string> text (uint64_t id) const;    // the first file of the id in the last reading
    // Each change reads the folder again. Errors: "locked" (another program holds the file), "denied" (cannot write there), "missing" (no such
    // profile or group), "exists" (a group of that name), "notModel" (a text the engine cannot play).
    juce::Result add (const std::string& text, const juce::String& name, const juce::String& group, uint64_t& id, bool& existed);
    juce::Result rename (const juce::String& path, const juce::String& name);
    juce::Result move (const juce::String& path, const juce::String& group);
    juce::Result remove (const juce::String& path);
    juce::Result addGroup (const juce::String& name);
    // a name as a file name: <>:"/\|?* and control characters become "_", dots and spaces at the end go, at most 120 characters, empty: "NAM"
    static juce::String fileName (const juce::String& name);
    // The profiles of before (nam-<id>.nam in the app's storage folder, their names from nam.json) into the folder, ungrouped. An old file is deleted only
    // when its copy reads back with the same id. Gives the ids that did not move (they stay, and the next start tries again).
    std::vector<uint64_t> migrate (const juce::File& storageFolder, const std::string& namJson);
    // the old profiles that did not move are read with the folder (ungrouped, named from nam.json), so that they still play
    void alsoRead (const juce::File& storageFolder, const std::string& namJson);
    // What the readings learned (full path, size, time → id, architecture, sound), as a text to keep across starts: a known file is not read again (reading
    // one builds its model and plays through it, 0.2 to 3 s; new ones are read on several threads). takeCacheChanged: whether a reading learned something since the last call.
    std::string cacheText() const;
    void loadCache (const std::string& text);
    bool takeCacheChanged();

private:
    struct Known { juce::int64 size = 0; juce::Time modified; uint64_t id = 0; juce::String arch; std::array<double, 3> sound {}; };
    juce::File root, oldFolder;
    std::string oldIndex;
    bool trash, learned = false;
    std::vector<NamEntry> list;
    juce::StringArray groupNames;
    std::map<juce::String, Known> known; // full path → what its last reading gave
    const NamEntry* entryAt (const juce::String& path) const;
    juce::File groupFolder (const juce::String& group) const;
    void learn (const juce::Array<juce::File>& files); // reads those that are not known, or changed
    bool read (const juce::File& file, NamEntry& entry);
};
