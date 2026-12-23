#include "NamLibrary.h"
#include "Storage.h"

#include <btg/engine.h>

#include <algorithm>
#include <atomic>
#include <thread>
#include <utility>

namespace {

constexpr juce::int64 limit = 20000000; // a .nam larger than this is not read (FileStorage's limit)

std::optional<std::string> load (const juce::File& file) {
    if (! file.existsAsFile() || file.getSize() > limit) return std::nullopt;
    juce::FileInputStream in (file);
    if (in.failedToOpen()) return std::nullopt;
    juce::MemoryBlock bytes;
    in.readIntoMemoryBlock (bytes, limit + 1);
    if (in.getStatus().failed()) return std::nullopt;
    return std::string (static_cast<const char*> (bytes.getData()), bytes.getSize());
}

// a free file in `folder` for the name: "Name.nam", else "Name (2).nam", "Name (3).nam" ... (`self`: the file being renamed keeps its own name)
juce::File freeFile (const juce::File& folder, const juce::String& name, const juce::File& self = {}) {
    for (int n = 1;; ++n) {
        const auto f = folder.getChildFile (name + (n == 1 ? juce::String() : " (" + juce::String (n) + ")") + ".nam");
        if (! f.exists() || f == self) return f;
    }
}

// a file that is still there could not be moved: another program holds it (the usual cause); one that is gone was no permission there
juce::Result failedOn (const juce::File& file) { return juce::Result::fail (file.existsAsFile() ? "locked" : "denied"); }

juce::String groupOf (const juce::File& dir, const juce::File& root) {
    return dir == root ? juce::String() : dir.getRelativePathFrom (root).replaceCharacter ('\\', '/').replace ("/", " / ");
}

} // namespace

NamLibrary::NamLibrary (juce::File folder, bool useTrash) : root (std::move (folder)), trash (useTrash) {}

void NamLibrary::setFolder (juce::File folder) {
    root = std::move (folder);
    list.clear();
    groupNames.clear();
}

void NamLibrary::learn (const juce::Array<juce::File>& files) {
    std::vector<std::pair<juce::File, Known>> fresh;
    for (const auto& f : files) {
        const auto k = known.find (f.getFullPathName());
        if (k == known.end() || k->second.size != f.getSize() || k->second.modified != f.getLastModificationTime()) fresh.push_back ({ f, {} });
    }
    std::atomic<size_t> next { 0 };
    const auto work = [&] {
        for (size_t i; (i = next++) < fresh.size();) {
            auto& [file, k] = fresh[i];
            try {
                const auto text = load (file);
                if (! text) continue;
                Known read { file.getSize(), file.getLastModificationTime(), btg::Engine::namModelId (*text), {}, {} };
                read.arch = juce::String (btg::Engine::namSound (*text, read.sound));
                k = read;
            } catch (...) {} // out of memory: not read this time
        }
    };
    std::vector<std::thread> helpers;
    for (size_t n = std::min<size_t> (fresh.size(), std::max (1u, std::thread::hardware_concurrency() / 2)); n > 1; --n) helpers.emplace_back (work);
    work();
    for (auto& h : helpers) h.join();
    for (auto& [file, k] : fresh) {
        known.erase (file.getFullPathName());
        if (k.id == 0) continue;
        known[file.getFullPathName()] = std::move (k);
        learned = true;
    }
}

bool NamLibrary::read (const juce::File& file, NamEntry& entry) {
    learn ({ file });
    const auto at = known.find (file.getFullPathName());
    if (at == known.end()) return false;
    const auto& k = at->second;
    entry.id = k.id;
    entry.arch = k.arch;
    entry.playable = k.arch.isNotEmpty();
    entry.sound = k.sound;
    entry.file = file;
    return true;
}

juce::Result NamLibrary::scan() {
    list.clear();
    groupNames.clear();
    juce::Result result = juce::Result::ok();
    if (root.isDirectory()) {
        for (const auto& dir : root.findChildFiles (juce::File::findDirectories, true)) groupNames.add (groupOf (dir, root));
        groupNames.sortNatural();
        const auto files = root.findChildFiles (juce::File::findFiles, true, "*.nam");
        learn (files);
        for (const auto& file : files) {
            NamEntry e;
            if (! read (file, e)) continue;
            e.path = file.getRelativePathFrom (root).replaceCharacter ('\\', '/');
            e.name = file.getFileNameWithoutExtension();
            e.group = groupOf (file.getParentDirectory(), root);
            list.push_back (std::move (e));
        }
    } else result = juce::Result::fail ("missing");
    // the old profiles that did not move in: ungrouped, named from nam.json, their full path
    if (oldFolder != juce::File()) {
        const auto index = juce::JSON::parse (juce::String::fromUTF8 (oldIndex.data(), static_cast<int> (oldIndex.size())));
        for (const auto& item : *index.getArray()) {
            const auto file = oldFolder.getChildFile ("nam-" + item["id"].toString() + ".nam");
            NamEntry e;
            if (! item["id"].isString() || ! file.existsAsFile() || ! read (file, e)) continue;
            e.path = file.getFullPathName();
            e.name = item["name"].toString().isNotEmpty() ? item["name"].toString() : "NAM " + item["id"].toString();
            list.push_back (std::move (e));
        }
    }
    std::stable_sort (list.begin(), list.end(), [] (const NamEntry& a, const NamEntry& b) {
        if (a.group != b.group) return a.group.isEmpty() || (! b.group.isEmpty() && a.group.compareNatural (b.group) < 0);
        return a.name.compareNatural (b.name) < 0;
    });
    return result;
}

std::optional<std::string> NamLibrary::text (uint64_t id) const {
    for (const auto& e : list)
        if (e.id == id) return load (e.file);
    return std::nullopt;
}

const NamEntry* NamLibrary::entryAt (const juce::String& path) const {
    for (const auto& e : list)
        if (e.path == path && e.file.isAChildOf (root)) return &e; // an old profile outside the folder is not changed here
    return nullptr;
}

juce::File NamLibrary::groupFolder (const juce::String& group) const {
    auto dir = root;
    for (const auto& part : juce::StringArray::fromTokens (group, "/", ""))
        if (part.trim().isNotEmpty()) dir = dir.getChildFile (fileName (part.trim()));
    return dir;
}

juce::String NamLibrary::fileName (const juce::String& name) {
    juce::String out;
    for (const auto c : name) out += (c < 32 || juce::String ("<>:\"/\\|?*").containsChar (c)) ? juce::juce_wchar ('_') : c;
    out = out.substring (0, 120);
    while (out.endsWithChar ('.') || out.endsWithChar (' ')) out = out.dropLastCharacters (1);
    out = out.trimStart();
    if (FileStorage::deviceName (out)) return "_" + out; // con.nam: Windows before 11 opens the device
    return out.isEmpty() ? juce::String ("NAM") : out;
}

juce::Result NamLibrary::add (const std::string& text, const juce::String& name, const juce::String& group, uint64_t& id, bool& existed) {
    id = btg::Engine::namModelId (text);
    existed = false;
    if (btg::Engine::namArchitecture (text).empty()) return juce::Result::fail ("notModel");
    scan();
    if (std::any_of (list.begin(), list.end(), [&] (const NamEntry& e) { return e.id == id && e.file.isAChildOf (root); })) {
        existed = true;
        return juce::Result::ok();
    }
    const auto dir = groupFolder (group);
    if (! dir.createDirectory().wasOk()) return juce::Result::fail ("denied");
    const auto file = freeFile (dir, fileName (name));
    if (! file.replaceWithData (text.data(), text.size())) return juce::Result::fail ("denied");
    scan();
    return juce::Result::ok();
}

juce::Result NamLibrary::rename (const juce::String& path, const juce::String& name) {
    scan();
    const NamEntry* e = entryAt (path);
    if (e == nullptr) return juce::Result::fail ("missing");
    const auto from = e->file, to = freeFile (from.getParentDirectory(), fileName (name), from);
    // compared as text: File's == ignores case on Windows, so a rename in case only would do nothing
    if (to.getFullPathName() != from.getFullPathName() && ! from.moveFileTo (to)) return failedOn (from);
    scan();
    return juce::Result::ok();
}

juce::Result NamLibrary::move (const juce::String& path, const juce::String& group) {
    scan();
    const NamEntry* e = entryAt (path);
    if (e == nullptr) return juce::Result::fail ("missing");
    const auto from = e->file, dir = groupFolder (group);
    if (dir == from.getParentDirectory()) return juce::Result::ok();
    const juce::FileInputStream probe (from); // a held file: say so before a folder is made for it
    if (probe.failedToOpen()) return juce::Result::fail ("locked");
    if (! dir.createDirectory().wasOk()) return juce::Result::fail ("denied");
    if (! from.moveFileTo (freeFile (dir, from.getFileNameWithoutExtension()))) return failedOn (from);
    scan();
    return juce::Result::ok();
}

juce::Result NamLibrary::remove (const juce::String& path) {
    scan();
    const NamEntry* e = entryAt (path);
    if (e == nullptr) return juce::Result::fail ("missing");
    const auto file = e->file;
    if (! (trash ? file.moveToTrash() : file.deleteFile()) || file.exists()) return failedOn (file);
    scan();
    return juce::Result::ok();
}

juce::Result NamLibrary::addGroup (const juce::String& name) {
    const auto dir = root.getChildFile (fileName (name));
    if (dir.exists()) return juce::Result::fail ("exists");
    if (! dir.createDirectory().wasOk()) return juce::Result::fail ("denied");
    scan();
    return juce::Result::ok();
}

std::vector<uint64_t> NamLibrary::migrate (const juce::File& storageFolder, const std::string& namJson) {
    std::vector<uint64_t> left;
    const auto index = juce::JSON::parse (juce::String::fromUTF8 (namJson.data(), static_cast<int> (namJson.size())));
    if (! index.isArray()) return left;
    scan();
    for (const auto& item : *index.getArray()) {
        if (! item["id"].isString()) continue;
        const auto old = storageFolder.getChildFile ("nam-" + item["id"].toString() + ".nam");
        const auto text = load (old);
        if (! text) continue; // moved before, or never stored here
        const uint64_t id = btg::Engine::namModelId (*text);
        // another file of the folder with this text (not the old one itself: the folder may be the storage folder, or hold it)
        const bool there = std::any_of (list.begin(), list.end(), [&] (const NamEntry& e) { return e.id == id && e.file.isAChildOf (root) && e.file != old; });
        bool moved = there;
        if (! there && root.createDirectory().wasOk() && ! root.existsAsFile()) {
            const auto name = item["name"].toString().isNotEmpty() ? item["name"].toString() : "NAM " + item["id"].toString();
            const auto copy = freeFile (root, fileName (name));
            if (copy.replaceWithData (text->data(), text->size())) {
                const auto back = load (copy);
                moved = back && btg::Engine::namModelId (*back) == id;
                if (! moved) copy.deleteFile();
            }
        }
        if (moved && old.deleteFile()) {
            scan();
            continue;
        }
        left.push_back (id);
    }
    return left;
}

std::string NamLibrary::cacheText() const {
    auto* out = new juce::DynamicObject();
    const juce::var all (out);
    for (const auto& e : list) { // only the files of the last reading: one that went is forgotten
        const auto k = known.find (e.file.getFullPathName());
        if (k == known.end()) continue;
        out->setProperty (k->first, juce::Array<juce::var> { k->second.size, k->second.modified.toMilliseconds(), juce::String (static_cast<juce::int64> (k->second.id)), k->second.arch,
                                                                k->second.sound[0], k->second.sound[1], k->second.sound[2] });
    }
    return juce::JSON::toString (all, true).toStdString();
}

void NamLibrary::loadCache (const std::string& text) {
    const auto all = juce::JSON::parse (juce::String::fromUTF8 (text.data(), static_cast<int> (text.size())));
    if (const auto* o = all.getDynamicObject())
        for (const auto& [path, v] : o->getProperties()) {
            if (! v.isArray() || v.size() != 7) continue; // 4: from before the sound was measured, read again
            const auto id = static_cast<uint64_t> (v[2].toString().getLargeIntValue());
            if (id != 0) known[path.toString()] = { static_cast<juce::int64> (v[0]), juce::Time (static_cast<juce::int64> (v[1])), id, v[3].toString(), { static_cast<double> (v[4]), static_cast<double> (v[5]), static_cast<double> (v[6]) } };
        }
}

bool NamLibrary::takeCacheChanged() { return std::exchange (learned, false); }

void NamLibrary::alsoRead (const juce::File& storageFolder, const std::string& namJson) {
    oldFolder = storageFolder;
    oldIndex = namJson;
}
