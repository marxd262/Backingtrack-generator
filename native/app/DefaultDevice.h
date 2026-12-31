#pragma once

#include <juce_audio_devices/juce_audio_devices.h>

// Keeps the sound on the system's default output for as long as nobody chose a device by hand ("Options"): headphones plugged in, or a first device where
// there was none. JUCE's manager opens the default at the start and after that only leaves a device that is gone. Message thread.
class DefaultDevice final : private juce::ChangeListener {
public:
    explicit DefaultDevice (juce::AudioDeviceManager& of) : manager (of) { manager.addChangeListener (this); }
    ~DefaultDevice() override { manager.removeChangeListener (this); }

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override {
        auto* type = manager.getCurrentDeviceTypeObject();
        if (type == nullptr || manager.createStateXml() != nullptr) return; // a state: what was chosen by hand
        const auto wanted = type->getDeviceNames()[type->getDefaultDeviceIndex (false)];
        if (wanted == tried) return; // once for each new default: one that cannot be opened would be tried without end
        tried = wanted;
        const auto before = manager.getAudioDeviceSetup();
        const bool open = manager.getCurrentAudioDevice() != nullptr;
        if (wanted.isEmpty() || (open && wanted == before.outputDeviceName)) return;
        auto setup = before;
        setup.outputDeviceName = wanted;
        setup.sampleRate = 0; // the new device's own
        setup.bufferSize = 0;
        if (manager.setAudioDeviceSetup (setup, false).isNotEmpty() && open) manager.setAudioDeviceSetup (before, false);
    }

    juce::AudioDeviceManager& manager;
    juce::String tried;
};
