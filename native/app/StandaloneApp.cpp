// The app's own application class (JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP, app/CMakeLists.txt): JUCE's StandaloneFilterApp
// (juce_audio_plugin_client_Standalone.cpp) with five changes. The place of its settings file (the audio device's setup, the processor's state, the
// window's place) is the storage's folder (FileStorage::settingsFile), so that BTG_STORAGE_DIR moves it with everything else. The window comes
// back in its size too, maximised if it was (JUCE's own keeps its corner only); it always fits on the screen. Maximised, its
// content stays clear of the screen's bars on every side (freeArea). It asks before it closes on a running export. And the sound follows the
// system's default device (DefaultDevice.h).
#include "DefaultDevice.h"
#include "PluginProcessor.h"
#include "Storage.h"

#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_gui_extra/juce_gui_extra.h>

#if JucePlugin_Build_Standalone

#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>

#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
 #include <commctrl.h>
#endif

namespace {

#if JUCE_WINDOWS
// JUCE lays a maximised window's content out from the screen's edge (WM_NCCALCSIZE in juce_Windowing_windows.cpp, still so in 9.0.8): under a bar at the
// top or the left, and as far off the screen on the other side. Here it is the part of the window on the area the bars leave free.
// shortcut: set once, on the native window the app opens with, upgrade: when something changes the window's style later (JUCE then makes a new one).
LRESULT CALLBACK freeArea (HWND window, UINT message, WPARAM wParam, LPARAM lParam, UINT_PTR, DWORD_PTR) {
    if (message == WM_NCCALCSIZE && IsZoomed (window)) {
        auto& area = *reinterpret_cast<RECT*> (lParam);
        MONITORINFO screen {};
        screen.cbSize = sizeof (screen);
        RECT free {};
        if (GetMonitorInfoW (MonitorFromRect (&area, MONITOR_DEFAULTTONEAREST), &screen) && IntersectRect (&free, &area, &screen.rcWork)) {
            area = free;
            return 0;
        }
    }
    return DefSubclassProc (window, message, wParam, lParam);
}
#endif

class Window final : public juce::StandaloneFilterWindow {
public:
    using StandaloneFilterWindow::StandaloneFilterWindow;

    void closeButtonPressed() override {
        const auto* processor = dynamic_cast<BackingtrackProcessor*> (pluginHolder->processor.get());
        if (processor == nullptr || ! processor->exportRuns) {
            StandaloneFilterWindow::closeButtonPressed();
            return;
        }
        if (asking) return;
        asking = true;
        const auto text = [processor] (const char* german, const char* english) { return juce::String::fromUTF8 (processor->english ? english : german); };
        const auto options = juce::MessageBoxOptions()
                                 .withIconType (juce::MessageBoxIconType::QuestionIcon)
                                 .withTitle (text ("Ein Export läuft noch", "An export is still running"))
                                 .withMessage (text ("Beim Beenden wird er abgebrochen, die Datei entsteht nicht.", "Quitting stops it, and the file is not made."))
                                 .withButton (text ("Beenden", "Quit"), 1)
                                 .withButton (juce::MessageBoxButtonOptions (text ("Weiter exportieren", "Keep exporting"), 0).withRole (juce::MessageBoxButtonRole::cancel).withPreferredAction())
                                 .withAssociatedComponent (this);
        juce::NativeMessageBox::showForOptionsAsync (options, [window = SafePointer<Window> (this)] (int result) {
            if (window == nullptr) return;
            window->asking = false;
            if (result == 1) window->StandaloneFilterWindow::closeButtonPressed();
        });
    }

private:
    bool asking = false;
};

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
        window = std::make_unique<Window> (getApplicationName(), juce::LookAndFeel::getDefaultLookAndFeel().findColour (juce::ResizableWindow::backgroundColourId), std::move (holder));
        device = std::make_unique<DefaultDevice> (window->pluginHolder->deviceManager);
        window->setTitleBarButtonsRequired (juce::DocumentWindow::allButtons, false); // JUCE's own has no maximise button; before it shows: JUCE makes the native window anew for it
        const auto state = window->pluginHolder->settings->getValue (windowState);
        const bool maximised = state.startsWith ("fs "); // only once it shows: a window maximised before forgets the size it goes back to
        window->restoreWindowStateFromString (maximised ? state.substring (3) : state);
        if (const auto* display = juce::Desktop::getInstance().getDisplays().getDisplayForRect (window->getBounds())) // the screen may be another one than last time
            window->setBounds (window->getBounds().constrainedWithin (display->userBounds.getLargestIntegerWithin()));
       #if JUCE_WINDOWS
        SetWindowSubclass (static_cast<HWND> (window->getWindowHandle()), freeArea, 1, 0);
       #endif
        window->setVisible (true);
        if (maximised) window->setFullScreen (true);
    }

    void shutdown() override {
        if (window != nullptr) window->pluginHolder->settings->setValue (windowState, window->getWindowStateAsString());
        device = nullptr;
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
    std::unique_ptr<Window> window;
    std::unique_ptr<DefaultDevice> device;
};

} // namespace

START_JUCE_APPLICATION (App)

#endif
