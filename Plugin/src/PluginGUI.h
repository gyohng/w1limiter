#pragma once

#include <JuceHeader.h>
#include "PluginDSP.h"
#include "wcomponent.h"

class AudioProcessorEditorCleanupChildren : public AudioProcessorEditor, public Timer {
public:
    explicit AudioProcessorEditorCleanupChildren(AudioProcessor &dsp) noexcept
        : AudioProcessorEditor(dsp) {}

    ~AudioProcessorEditorCleanupChildren() override {
        deleteAllChildren();
    }
};

class PluginGUI : public AudioProcessorEditorCleanupChildren, public AudioParameterBool::Listener {
public:
    explicit PluginGUI(PluginDSP &);
    ~PluginGUI() override;

    void paint(juce::Graphics &) override;
    void resized() override;
    void parameterValueChanged(int parameterIndex, float newValue) override;
    void parameterGestureChanged(int parameterIndex, bool gestureIsStarting) override;

protected:
    void paintBackground(juce::Graphics &g);
    void timerCallback() override;
    void visibilityChanged() override;

private:
    PluginDSP &dsp;
    Image backgroundCache;
    int frameCounter = 0;
    bool showCount = false;

    std::unique_ptr<ToggleButton> adaptToggle;
    std::unique_ptr<WComponent> wdisplay, scaledParent;
    double wdisplayMax = 0.0;
    double verticalZoom = 1.0;

    String limiterVersionString;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginGUI)
};
