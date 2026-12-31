// DefaultDevice.h on a made-up system: its devices, which one is the default, and which cannot be opened.
#include "DefaultDevice.h"

#include <cstdio>

namespace {

struct System { juce::StringArray devices; juce::String broken; int opened = 0; }; // the first device is the default

struct Device final : juce::AudioIODevice {
    Device (System& s, const juce::String& name) : AudioIODevice (name, "Test"), system (s) {}
    juce::StringArray getOutputChannelNames() override { return { "Left", "Right" }; }
    juce::StringArray getInputChannelNames() override { return {}; }
    juce::Array<double> getAvailableSampleRates() override { return { getName() == "Interface" ? 96000.0 : 48000.0 }; }
    juce::Array<int> getAvailableBufferSizes() override { return { 480 }; }
    int getDefaultBufferSize() override { return 480; }
    juce::String open (const juce::BigInteger&, const juce::BigInteger&, double, int) override {
        ++system.opened;
        isIn = getName() != system.broken;
        return isIn ? "" : "in use";
    }
    void close() override { isIn = false; }
    bool isOpen() override { return isIn; }
    void start (juce::AudioIODeviceCallback*) override {}
    void stop() override {}
    bool isPlaying() override { return isIn; }
    juce::String getLastError() override { return {}; }
    int getCurrentBufferSizeSamples() override { return 480; }
    double getCurrentSampleRate() override { return getAvailableSampleRates()[0]; }
    int getCurrentBitDepth() override { return 32; }
    juce::BigInteger getActiveOutputChannels() const override { return 3; }
    juce::BigInteger getActiveInputChannels() const override { return 0; }
    int getOutputLatencyInSamples() override { return 0; }
    int getInputLatencyInSamples() override { return 0; }
    System& system;
    bool isIn = false;
};

struct Type final : juce::AudioIODeviceType {
    explicit Type (System& s) : AudioIODeviceType ("Test"), system (s) {}
    void scanForDevices() override {}
    juce::StringArray getDeviceNames (bool wantInputNames) const override { return wantInputNames ? juce::StringArray() : system.devices; }
    int getDefaultDeviceIndex (bool) const override { return 0; }
    int getIndexOfDevice (juce::AudioIODevice* device, bool) const override { return device != nullptr ? system.devices.indexOf (device->getName()) : -1; }
    bool hasSeparateInputsAndOutputs() const override { return true; }
    juce::AudioIODevice* createDevice (const juce::String& output, const juce::String&) override { return new Device (system, output); }
    void change() { callDeviceChangeListeners(); }
    System& system;
};

struct Manager final : juce::AudioDeviceManager {
    explicit Manager (System& s) : system (s) { initialise (0, 2, nullptr, true); }
    void createAudioDeviceTypes (juce::OwnedArray<juce::AudioIODeviceType>& list) override { list.add (type = new Type (system)); }
    juce::String now (const juce::StringArray& devices) { // the system has these devices now, its default first: the name of the one that is open
        system.devices = devices;
        type->change();
        for (int i = 0; i < 5; ++i) dispatchPendingMessages(); // a device that is opened says so too
        return name();
    }
    juce::String name() { auto* device = getCurrentAudioDevice(); return device != nullptr ? device->getName() : juce::String ("none"); }
    System& system;
    Type* type = nullptr;
};

int failures = 0;
void expect (const juce::String& got, const juce::String& wanted, const char* what) {
    if (got == wanted) return;
    ++failures;
    std::printf ("FAIL %s: %s, not %s\n", what, got.toRawUTF8(), wanted.toRawUTF8());
}

} // namespace

int main() {
    const juce::ScopedJuceInitialiser_GUI juce; // the manager's messages
    {
        System system { { "Speakers", "Headphones" }, {} };
        Manager manager (system);
        const DefaultDevice follow (manager);
        expect (manager.now ({ "Speakers", "Headphones" }), "Speakers", "the default at the start");
        expect (juce::String (system.opened), "1", "the default that is open is not opened again");
        expect (manager.now ({ "Headphones", "Speakers" }), "Headphones", "another default");
        expect (manager.now ({ "Interface", "Headphones", "Speakers" }), "Interface", "a new device that becomes the default");
        expect (juce::String (manager.getCurrentAudioDevice()->getCurrentSampleRate()), "96000", "its own rate");
        expect (manager.now ({ "Speakers", "Headphones" }), "Speakers", "the device is gone");
        system.broken = "Headphones";
        expect (manager.now ({ "Headphones", "Speakers" }), "Speakers", "a default that cannot be opened: the one before");
        const int opened = system.opened;
        expect (manager.now ({ "Headphones", "Speakers" }), "Speakers", "it stays there");
        expect (juce::String (system.opened), juce::String (opened), "a default that cannot be opened is tried once");
    }
    {
        System system;
        Manager manager (system);
        const DefaultDevice follow (manager);
        expect (manager.now ({}), "none", "no device at the start");
        expect (manager.now ({ "Headphones" }), "Headphones", "the first device");
        expect (manager.now ({}), "none", "none again");
        expect (manager.now ({ "Headphones" }), "Headphones", "the same one comes back");
    }
    {
        System system { { "Speakers", "Headphones", "Interface" }, {} };
        Manager manager (system);
        const DefaultDevice follow (manager);
        auto setup = manager.getAudioDeviceSetup();
        setup.outputDeviceName = "Interface";
        manager.setAudioDeviceSetup (setup, true);
        expect (manager.now ({ "Headphones", "Speakers", "Interface" }), "Interface", "a device chosen by hand stays");
    }
    std::printf ("%s\n", failures == 0 ? "device: all passed" : "device: failures");
    return failures == 0 ? 0 : 1;
}
