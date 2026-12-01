#pragma once

#include "Common.h"
#include "PostFX.h"
#include "ChoirEngine.h"
#include <atomic>
#include <memory>
#include <vector>

class ArtVocalProcessor : public juce::AudioProcessor
{
public:
    struct Layer
    {
        juce::String name;
        juce::AudioBuffer<float> audio;       // estereo, imutavel depois de pronto
        std::atomic<bool> muted { false };
    };

    struct LayerSet
    {
        juce::String sourceName, sourcePath;
        double sampleRate = 44100.0;
        std::vector<std::unique_ptr<Layer>> layers;
    };

    ArtVocalProcessor();
    ~ArtVocalProcessor() override;

    //==============================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Art Vocal"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==============================================================================
    // Chamado pela interface (thread de mensagens)
    void loadVocalFile (const juce::File& file);
    void reloadCurrent();              // re-renderiza o arquivo atual (ex.: mudou terça maior/menor)
    std::shared_ptr<LayerSet> getLayers() const;
    void startPlayAll();
    void startSolo (int layerIndex);
    void stopPlayback();
    juce::StringArray exportStems();   // grava WAVs 24-bit numa pasta temporaria e devolve os caminhos

    juce::AudioProcessorValueTreeState apvts;

    // Estado lido pela interface
    std::atomic<int> layersVersion { 0 };
    std::atomic<int> renderState { 0 };        // 0 vazio, 1 renderizando, 2 pronto, 3 erro
    std::atomic<float> renderProgress { 0.0f };
    std::atomic<bool> playing { false };
    std::atomic<int> playPos { 0 };
    std::atomic<int> soloIndex { -1 };
    std::atomic<int> detectedKey { -1 };       // root * 2 + (minor ? 1 : 0); -1 = nenhuma

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void renderFile (const juce::File& file);

    mutable juce::SpinLock layersLock;
    std::shared_ptr<LayerSet> layers;

    std::atomic<double> hostSampleRate { 44100.0 };
    std::atomic<float>* gainP = nullptr;
    std::atomic<float>* loCutP = nullptr;
    std::atomic<float>* brightP = nullptr;
    std::atomic<float>* reverbP = nullptr;
    std::atomic<float>* keyP = nullptr;
    std::atomic<float>* scaleP = nullptr;
    std::atomic<float>* formantP = nullptr;

    PostFX post;
    juce::AudioBuffer<float> mix;

    juce::ThreadPool pool; // declarado por ultimo: e destruido primeiro

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ArtVocalProcessor)
};
