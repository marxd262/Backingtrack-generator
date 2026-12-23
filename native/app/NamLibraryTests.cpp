// Checks of the NAM collection (NamLibrary.h, docs/superpowers/specs/2026-12-18-nam-sammlung-design.md) on fresh folders in the temp directory, removed
// afterwards: reading (groups, deeper groups, a file that is no model, the order), names, a second file of a name, the same text twice, rename, move,
// remove (without the trash), a new group, a file changed under the same path, a missing folder, a file another program holds, and the move-in of the
// profiles of before. The models are NeuralAmpModelerCore's examples (BTG_NAM_EXAMPLES).
#include "NamLibrary.h"

#include <btg/engine.h>

#include <array>
#include <cmath>
#include <cstdio>

#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #ifndef WIN32_LEAN_AND_MEAN
  #define WIN32_LEAN_AND_MEAN
 #endif
 #include <windows.h>
#endif

namespace {

int failures = 0, checks = 0;
void check (bool ok, const juce::String& what) {
    ++checks;
    if (! ok) { ++failures; std::printf ("FAIL: %s\n", what.toRawUTF8()); }
}
juce::File freshFolder (const char* name) {
    return juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile (juce::String ("btg-namlib-") + name, {}, false);
}
std::string model (const char* name) { return juce::File (BTG_NAM_EXAMPLES).getChildFile (name).loadFileAsString().toStdString(); }
void put (const juce::File& f, const std::string& text) { f.getParentDirectory().createDirectory(); f.replaceWithData (text.data(), text.size()); }
juce::String names (const NamLibrary& library) {
    juce::StringArray out;
    for (const auto& e : library.entries()) out.add (e.group + ":" + e.name + (e.playable ? "" : "!"));
    return out.joinIntoString (",");
}

void reading() {
    const auto folder = freshFolder ("read");
    put (folder.getChildFile ("a.nam"), model ("A2.nam"));
    put (folder.getChildFile ("kaputt.nam"), "{");
    put (folder.getChildFile ("Bass/b.nam"), model ("wavenet.nam"));
    put (folder.getChildFile ("Bass/Fender/c.nam"), model ("lstm.nam"));
    put (folder.getChildFile ("notes.txt"), "x");
    folder.getChildFile ("Clean").createDirectory();
    NamLibrary library (folder, false);
    check (library.scan().wasOk(), "a folder reads");
    check (names (library) == ":a,:kaputt!,Bass:b,Bass / Fender:c", "entries, groups and order: " + names (library));
    check (library.groups().joinIntoString ("|") == "Bass|Bass / Fender|Clean", "groups: " + library.groups().joinIntoString ("|"));
    const auto& a = library.entries()[0];
    check (a.path == "a.nam" && a.id == btg::Engine::namModelId (model ("A2.nam")) && a.arch == "SlimmableContainer", "an entry's path, id and architecture");
    check (library.entries()[3].path == "Bass/Fender/c.nam", "a deeper entry's path");
    check (library.text (a.id) == model ("A2.nam") && ! library.text (1).has_value(), "text by id");
    folder.deleteRecursively();
}

void changes() {
    const auto folder = freshFolder ("change");
    NamLibrary library (folder, false);
    uint64_t id = 0;
    bool existed = true;
    // names: what Windows does not take becomes "_"
    const auto umlaut = juce::String::fromUTF8 ("\xc3\x9cmlaut: A/B?");
    check (NamLibrary::fileName (umlaut) == juce::String::fromUTF8 ("\xc3\x9cmlaut_ A_B_"), "a name with forbidden characters: " + NamLibrary::fileName (umlaut));
    check (NamLibrary::fileName ("CON") == "_CON" && NamLibrary::fileName ("com1") == "_com1" && NamLibrary::fileName ("Console") == "Console", "a device name as a file name");
    check (NamLibrary::fileName (" . ") == "NAM" && NamLibrary::fileName ("x. ") == "x" && NamLibrary::fileName (juce::String::repeatedString ("a", 300)).length() == 120, "empty, trailing and long names");
    check (library.add (model ("A2.nam"), juce::String::fromUTF8 ("\xc3\x9cmlaut: A/B?"), "", id, existed).wasOk() && ! existed, "add writes a new profile");
    check (folder.getChildFile (juce::String::fromUTF8 ("\xc3\x9cmlaut_ A_B_.nam")).existsAsFile() && id == btg::Engine::namModelId (model ("A2.nam")), "added under its file name, with its id");
    // the same text again: nothing is written
    check (library.add (model ("A2.nam"), "anders", "Bass", id, existed).wasOk() && existed && library.entries().size() == 1, "the same text twice is written twice");
    // a second file of a name
    check (library.add (model ("wavenet.nam"), "x", "", id, existed).wasOk() && library.add (model ("lstm.nam"), "x", "", id, existed).wasOk(), "two texts of one name are added");
    check (folder.getChildFile ("x.nam").existsAsFile() && folder.getChildFile ("x (2).nam").existsAsFile(), "the second of a name gets (2)");
    check (library.add ("{", "kaputt", "", id, existed).getErrorMessage() == "notModel" && ! folder.getChildFile ("kaputt.nam").exists(), "a text that is no model is written");
    // rename, move, remove, a new group
    check (library.rename ("x.nam", "y").wasOk() && folder.getChildFile ("y.nam").existsAsFile() && ! folder.getChildFile ("x.nam").exists(), "rename");
    check (library.rename ("y.nam", "Y").wasOk() && folder.getChildFile ("Y.nam").getLinkedTarget().getFileName() == "Y.nam"
               && juce::RangedDirectoryIterator (folder, false, "Y.nam")->getFile().getFileName() == "Y.nam", "a rename in case only does nothing");
    check (library.rename ("Y.nam", "y").wasOk(), "a rename back in case only");
    check (library.rename ("y.nam", "x (2)").wasOk() && folder.getChildFile ("x (2) (2).nam").existsAsFile(), "a rename onto a taken name gets (2)");
    check (library.addGroup ("Neu").wasOk() && folder.getChildFile ("Neu").isDirectory() && library.groups().contains ("Neu"), "a new group");
    check (library.addGroup ("Neu").getErrorMessage() == "exists", "a group of a taken name");
    check (library.move ("x (2).nam", "Neu").wasOk() && folder.getChildFile ("Neu/x (2).nam").existsAsFile(), "move into a group");
    check (library.move ("Neu/x (2).nam", "").wasOk() && folder.getChildFile ("x (2).nam").existsAsFile(), "move back up");
    check (library.remove ("x (2).nam").wasOk() && ! folder.getChildFile ("x (2).nam").exists() && library.entries().size() == 2, "remove");
    check (library.rename ("nicht da.nam", "z").getErrorMessage() == "missing" && library.remove ("../x.nam").getErrorMessage() == "missing", "a path that is no profile of the folder");
    folder.deleteRecursively();
}

void cache() {
    const auto folder = freshFolder ("cache");
    const auto f = folder.getChildFile ("a.nam");
    put (f, model ("wavenet.nam"));
    NamLibrary library (folder, false);
    library.scan();
    const auto before = library.entries().at (0).id;
    std::string changed = model ("wavenet.nam");
    changed[changed.size() - 2] = changed[changed.size() - 2] == ' ' ? '\n' : ' '; // the same size, another text
    put (f, changed);
    f.setLastModificationTime (juce::Time::getCurrentTime() + juce::RelativeTime::seconds (2));
    library.scan();
    check (library.entries().at (0).id != before && library.entries().at (0).id == btg::Engine::namModelId (changed), "a file changed under its path keeps its old id");
    folder.deleteRecursively();
}

void missing() {
    const auto folder = freshFolder ("missing");
    NamLibrary library (folder, false);
    check (library.scan().getErrorMessage() == "missing" && library.entries().empty() && ! folder.exists(), "a missing folder: no entries, the error, and it is not made");
}

void locked() {
   #if JUCE_WINDOWS
    const auto folder = freshFolder ("locked");
    put (folder.getChildFile ("a.nam"), model ("wavenet.nam"));
    NamLibrary library (folder, false);
    library.scan();
    HANDLE hold = CreateFileW (folder.getChildFile ("a.nam").getFullPathName().toWideCharPointer(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    check (hold != INVALID_HANDLE_VALUE, "the test holds a.nam");
    check (library.rename ("a.nam", "b").getErrorMessage() == "locked" && library.move ("a.nam", "G").getErrorMessage() == "locked"
               && library.remove ("a.nam").getErrorMessage() == "locked", "a held file: rename, move or remove does not say locked");
    CloseHandle (hold);
    check (folder.getChildFile ("a.nam").existsAsFile() && ! folder.getChildFile ("b.nam").exists() && ! folder.getChildFile ("G/a.nam").exists(), "a held file was changed");
    folder.deleteRecursively();
   #endif
}

void migration() {
    const auto store = freshFolder ("store"), folder = freshFolder ("migrated");
    const std::string a = model ("A2.nam"), b = model ("wavenet.nam");
    const auto idA = juce::String (static_cast<juce::int64> (btg::Engine::namModelId (a))), idB = juce::String (static_cast<juce::int64> (btg::Engine::namModelId (b)));
    put (store.getChildFile ("nam-" + idA + ".nam"), a);
    put (store.getChildFile ("nam-" + idB + ".nam"), b);
    const std::string index = ("[{\"id\":\"" + idA + "\",\"name\":\"Super Reverb\",\"kind\":\"guitar\"},{\"id\":\"" + idB + "\",\"name\":\"Bassman: 5F6A\"}]").toStdString();
    // a folder that cannot be written (a file in its place): nothing moves, the old files stay and still play
    const auto blocked = freshFolder ("blocked");
    put (blocked, "a file");
    NamLibrary stuck (blocked, false);
    const auto left = stuck.migrate (store, index);
    check (left.size() == 2 && store.getChildFile ("nam-" + idA + ".nam").existsAsFile(), "a failed move-in deletes an old file or says nothing");
    stuck.alsoRead (store, index);
    stuck.scan();
    check (names (stuck) == ":Bassman: 5F6A,:Super Reverb" && stuck.text (btg::Engine::namModelId (a)) == a, "old profiles that did not move do not play: " + names (stuck));
    check (stuck.rename (stuck.entries()[0].path, "x").getErrorMessage() == "missing", "an old profile outside the folder is renamed");
    blocked.deleteFile();
    // the move-in
    NamLibrary library (folder, false);
    check (library.migrate (store, index).empty(), "the move-in leaves profiles behind");
    library.scan();
    check (folder.getChildFile ("Super Reverb.nam").existsAsFile() && folder.getChildFile ("Bassman_ 5F6A.nam").existsAsFile(), "the profiles are not in the folder under their names");
    check (! store.getChildFile ("nam-" + idA + ".nam").exists() && ! store.getChildFile ("nam-" + idB + ".nam").exists(), "the old files stay");
    check (library.entries().size() == 2 && library.migrate (store, index).empty() && library.entries().size() == 2, "a second move-in changes something");
    store.deleteRecursively();
    folder.deleteRecursively();
}

// the collection's folder is the storage folder itself (the user chose where the profiles were): the move-in keeps every profile
void migrationIntoItself() {
    const auto store = freshFolder ("itself");
    const std::string a = model ("A2.nam");
    const auto idA = juce::String (static_cast<juce::int64> (btg::Engine::namModelId (a)));
    put (store.getChildFile ("nam-" + idA + ".nam"), a);
    NamLibrary library (store, false);
    library.migrate (store, ("[{\"id\":\"" + idA + "\",\"name\":\"Super Reverb\"}]").toStdString());
    library.scan();
    check (store.getChildFile ("Super Reverb.nam").loadFileAsString().toStdString() == a || store.getChildFile ("nam-" + idA + ".nam").loadFileAsString().toStdString() == a,
           "the move-in into the storage folder itself lost the profile");
    check (library.entries().size() == 1 && library.entries()[0].name == "Super Reverb", "the profile is not in the collection under its name: " + names (library));
    store.deleteRecursively();
}

// what a reading learned (path, size, time → id, architecture) is kept across starts: a second library given it reads no file it knows
void cacheAcrossStarts() {
    const auto folder = freshFolder ("kept");
    const auto f = folder.getChildFile ("a.nam");
    put (f, model ("wavenet.nam"));
    NamLibrary first (folder, false);
    first.scan();
    check (first.takeCacheChanged() && ! (first.scan(), first.takeCacheChanged()), "the cache says it changed after a reading that learned nothing, or not after one that did");
    const auto before = first.entries().at (0).id;
    const auto when = f.getLastModificationTime();
    std::string changed = model ("wavenet.nam");
    changed[changed.size() - 2] = changed[changed.size() - 2] == ' ' ? '\n' : ' ';
    put (f, changed);
    f.setLastModificationTime (when); // the same size and time: only a cache that is used keeps the old id
    NamLibrary second (folder, false);
    second.loadCache (first.cacheText());
    second.scan();
    check (second.entries().at (0).id == before, "a second start reads a file its cache knows");
    // the sound measured is kept with it (as text, so to a millionth), and is a sound: the engine's own
    std::array<double, 3> sound {};
    btg::Engine::namSound (model ("wavenet.nam"), sound);
    const auto close = [&] (const NamEntry& e) { for (size_t i = 0; i < 3; ++i) if (std::abs (e.sound[i] - sound[i]) > 1e-6) return false; return true; };
    check (sound[1] < 0 && close (first.entries().at (0)) && close (second.entries().at (0)), "the measured sound is not the engine's, or is lost across a start");
    // a cache of before the sound was measured: the file is read again
    NamLibrary old (folder, false);
    auto rows = juce::JSON::parse (juce::String (first.cacheText()));
    for (auto& [path, v] : rows.getDynamicObject()->getProperties()) v.getArray()->removeRange (4, 3);
    old.loadCache (juce::JSON::toString (rows).toStdString());
    old.scan();
    check (old.entries().at (0).id != before, "a cache without sounds keeps the file unmeasured");
    folder.deleteRecursively();
}

} // namespace

int main() {
    reading();
    changes();
    cache();
    missing();
    locked();
    migration();
    migrationIntoItself();
    cacheAcrossStarts();
    std::printf ("namlib: %d of %d checks wrong\n", failures, checks);
    return failures == 0 ? 0 : 1;
}
