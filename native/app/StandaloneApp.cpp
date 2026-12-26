// The app's own application class (JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP, app/CMakeLists.txt): JUCE's StandaloneFilterApp
// (juce_audio_plugin_client_Standalone.cpp) with two changes. The place of its settings file (the audio device's setup, the processor's state, the
// window's place) is the storage's folder (FileStorage::settingsFile), so that BTG_STORAGE_DIR moves it with everything else. And the window comes
// back in its size too, maximised if it was (JUCE's own keeps its corner only); it always fits on the screen.
#include "Storage.h"

#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_gui_extra/juce_gui_extra.h>

#if JucePlugin_Build_Standalone

#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>

namespace {

// shortcut: JUCE's branch for a system without a display (a holder without a window), its kiosk mode and its mobile branches are left out,
// upgrade: when the app is built for such a system or a plugin format needs them.
class App final : public juce::JUCEApplication {
public:
    const juce::String getApplicationName() override { return JucePlugin_Name; }
    const juce::String getApplicationVersion() override { return JucePlugin_VersionString; }
    bool moreThanOneInstanceAllowed() override { return true; }
    void anotherInstanceStarted (const juce::String&) override {}

    void initialise (const juce::String&) override {
        // shortcut: the old file's place is JUCE's on Windows only (macOS kept it under ~/Library/Application Support, Linux under ~/.config),
        // upgrade: when the app is built for macOS or Linux.
        const auto old = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("Backingtrack Generator/Backingtrack Generator.settings");
        const auto file = FileStorage::settingsFile (FileStorage::defaultFolder(), juce::SystemStats::getEnvironmentVariable ("BTG_STORAGE_DIR", {}).isNotEmpty(), old);
        // the holder owns the file and saves it when the window deletes it, after the window wrote its place
        auto holder = std::make_unique<juce::StandalonePluginHolder> (new juce::PropertiesFile (file, juce::PropertiesFile::Options {}), true);
        window = std::make_unique<juce::StandaloneFilterWindow> (getApplicationName(), juce::LookAndFeel::getDefaultLookAndFeel().findColour (juce::ResizableWindow::backgroundColourId),
                                                                 std::move (holder));
        const auto state = window->pluginHolder->settings->getValue (windowState);
        const bool maximised = state.startsWith ("fs "); // only once it shows: a window maximised before forgets the size it goes back to
        window->restoreWindowStateFromString (maximised ? state.substring (3) : state);
        if (const auto* display = juce::Desktop::getInstance().getDisplays().getDisplayForRect (window->getBounds())) // the screen may be another one than last time
            window->setBounds (window->getBounds().constrainedWithin (display->userBounds.getLargestIntegerWithin()));
        window->setVisible (true);
        if (maximised) window->setFullScreen (true);
    }

    void shutdown() override {
        if (window != nullptr) window->pluginHolder->settings->setValue (windowState, window->getWindowStateAsString());
        window = nullptr;
    }

    void systemRequestedQuit() override {
        window->pluginHolder->savePluginState();
        if (juce::ModalComponentManager::getInstance()->cancelAllModalComponents())
            juce::Timer::callAfterDelay (100, [] { if (auto* app = juce::JUCEApplicationBase::getInstance()) app->systemRequestedQuit(); });
        else
            quit();
    }

private:
    static constexpr const char* windowState = "windowState";
    std::unique_ptr<juce::StandaloneFilterWindow> window;
};

} // namespace

START_JUCE_APPLICATION (App)

#endif
