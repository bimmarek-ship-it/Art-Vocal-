#pragma once

#include "PluginProcessor.h"

class ArtVocalEditor : public juce::AudioProcessorEditor,
                       public juce::FileDragAndDropTarget,
                       private juce::Timer
{
public:
    explicit ArtVocalEditor (ArtVocalProcessor&);
    ~ArtVocalEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int x, int y) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dragOver = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { dragOver = false; repaint(); }

private:
    struct Knob;
    struct LayerRow;
    struct StemsButton;

    void timerCallback() override;
    void rebuildRows();
    void layoutRows();
    void openFileChooser();

    ArtVocalProcessor& proc;

    juce::TextButton playAll { "Play all" }, loadBtn { "Load vocal..." };
    juce::ComboBox keyBox, scaleBox;
    juce::Label keyLabel;
    juce::ToggleButton formantBtn { "Preserve formants" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> formantAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> keyAttach, scaleAttach;
    std::unique_ptr<Knob> gainK, loCutK, brightK, reverbK;
    std::unique_ptr<StemsButton> stems;

    juce::Viewport viewport;
    juce::Component rowsHolder;
    std::vector<std::unique_ptr<LayerRow>> rows;
    std::shared_ptr<ArtVocalProcessor::LayerSet> currentSet;

    std::unique_ptr<juce::FileChooser> chooser;
    int shownVersion = -1;
    bool dragOver = false;
    bool wasPlaying = false;
    bool rendererSet = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ArtVocalEditor)
};
