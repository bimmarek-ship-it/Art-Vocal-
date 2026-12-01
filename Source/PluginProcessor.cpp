#include "PluginProcessor.h"
#include "PluginEditor.h"

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout ArtVocalProcessor::createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;

    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "gain", 1 }, "Gain",
                                                        NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "locut", 1 }, "Lo-Cut",
                                                        NormalisableRange<float> (20.0f, 600.0f, 1.0f, 0.4f), 80.0f));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "bright", 1 }, "Brightness",
                                                        NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "reverb", 1 }, "Reverb",
                                                        NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.25f));

    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "key", 1 }, "Key",
                                                         StringArray { "Auto", "C", "C#", "D", "D#", "E", "F",
                                                                       "F#", "G", "G#", "A", "A#", "B" }, 0));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "scale", 1 }, "Scale",
                                                         StringArray { "Major", "Minor" }, 0));

    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "formant", 1 }, "Formant Preserve", true));

    return { std::make_move_iterator (p.begin()), std::make_move_iterator (p.end()) };
}

ArtVocalProcessor::ArtVocalProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "ArtVocalState", createLayout()),
      pool (1)
{
    gainP = apvts.getRawParameterValue ("gain");
    loCutP = apvts.getRawParameterValue ("locut");
    brightP = apvts.getRawParameterValue ("bright");
    reverbP = apvts.getRawParameterValue ("reverb");
    keyP = apvts.getRawParameterValue ("key");
    scaleP = apvts.getRawParameterValue ("scale");
    formantP = apvts.getRawParameterValue ("formant");
}

void ArtVocalProcessor::reloadCurrent()
{
    if (auto set = getLayers())
    {
        const juce::File f (set->sourcePath);
        if (f.existsAsFile())
            loadVocalFile (f);
    }
}

ArtVocalProcessor::~ArtVocalProcessor() = default;

//==============================================================================
bool ArtVocalProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    const auto in = layouts.getMainInputChannelSet();
    return out == juce::AudioChannelSet::stereo() && (in == juce::AudioChannelSet::stereo() || in.isDisabled());
}

void ArtVocalProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    hostSampleRate.store (sampleRate);
    post.prepare (sampleRate, samplesPerBlock);
    mix.setSize (2, juce::jmax (1, samplesPerBlock));

    // Se a taxa de amostragem mudou, renderiza de novo a partir do arquivo original.
    if (auto set = getLayers())
    {
        if (std::abs (set->sampleRate - sampleRate) > 1.0)
        {
            const juce::File f (set->sourcePath);
            if (f.existsAsFile())
                loadVocalFile (f);
        }
    }
}

//==============================================================================
void ArtVocalProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int n = buffer.getNumSamples();
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
        buffer.clear (ch, 0, n);

    if (buffer.getNumChannels() < 2)
        return;

    if (mix.getNumSamples() < n)
        mix.setSize (2, n, false, false, true);

    mix.clear (0, n);
    juce::AudioBuffer<float> view (mix.getArrayOfWritePointers(), 2, n);

    if (playing.load())
    {
        std::shared_ptr<LayerSet> set;
        bool locked = false;
        {
            juce::SpinLock::ScopedTryLockType sl (layersLock);
            if (sl.isLocked())
            {
                locked = true;
                set = layers;
            }
        }

        if (locked)
        {
            if (set != nullptr && ! set->layers.empty())
            {
                const int len = set->layers[0]->audio.getNumSamples();
                const int pos = playPos.load();
                const int solo = soloIndex.load();
                const int todo = juce::jmax (0, juce::jmin (n, len - pos));

                if (todo > 0)
                {
                    for (size_t i = 0; i < set->layers.size(); ++i)
                    {
                        auto& layer = *set->layers[i];
                        const bool use = solo >= 0 ? (int) i == solo : ! layer.muted.load();
                        if (! use)
                            continue;

                        for (int ch = 0; ch < 2; ++ch)
                            view.addFrom (ch, 0, layer.audio, ch, pos, todo);
                    }
                }

                const int tail = (int) (hostSampleRate.load() * 2.0);
                const int newPos = pos + n;
                playPos.store (newPos);
                if (newPos >= len + tail)
                    playing.store (false);
            }
            else
            {
                playing.store (false);
            }
        }
    }

    view.applyGain (juce::Decibels::decibelsToGain (gainP->load()));

    post.setParams (loCutP->load(), brightP->load(), reverbP->load());
    post.process (view);

    for (int ch = 0; ch < 2; ++ch)
        buffer.copyFrom (ch, 0, view, ch, 0, n);
}

//==============================================================================
std::shared_ptr<ArtVocalProcessor::LayerSet> ArtVocalProcessor::getLayers() const
{
    const juce::SpinLock::ScopedLockType sl (layersLock);
    return layers;
}

void ArtVocalProcessor::startPlayAll()
{
    soloIndex.store (-1);
    playPos.store (0);
    playing.store (true);
}

void ArtVocalProcessor::startSolo (int layerIndex)
{
    soloIndex.store (layerIndex);
    playPos.store (0);
    playing.store (true);
}

void ArtVocalProcessor::stopPlayback()
{
    playing.store (false);
}

//==============================================================================
void ArtVocalProcessor::loadVocalFile (const juce::File& file)
{
    stopPlayback();
    renderState.store (1);
    renderProgress.store (0.0f);
    pool.addJob ([this, file] { renderFile (file); });
}

void ArtVocalProcessor::renderFile (const juce::File& file)
{
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();

    std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (file));
    if (reader == nullptr || reader->lengthInSamples <= 0)
    {
        renderState.store (3);
        return;
    }

    const double srcSR = reader->sampleRate;
    const int n = (int) juce::jmin<juce::int64> (reader->lengthInSamples, (juce::int64) (srcSR * 60.0));
    const int numCh = (int) reader->numChannels;

    juce::AudioBuffer<float> in (numCh, n);
    reader->read (&in, 0, n, 0, true, true);

    // mistura para mono
    std::vector<float> mono ((size_t) n, 0.0f);
    for (int ch = 0; ch < numCh; ++ch)
    {
        const float* d = in.getReadPointer (ch);
        for (int i = 0; i < n; ++i)
            mono[(size_t) i] += d[i] / (float) numCh;
    }

    // trabalha na taxa do host para tocar na velocidade certa
    double sr = hostSampleRate.load();
    if (sr <= 0.0)
        sr = srcSR;
    if (std::abs (sr - srcSR) > 1.0)
        mono = ChoirEngine::resample (mono, srcSR / sr);

    auto set = std::make_shared<LayerSet>();
    set->sourceName = file.getFileNameWithoutExtension();
    set->sourcePath = file.getFullPathName();
    set->sampleRate = sr;

    // deteccao de nota e de tonalidade (Auto) para as harmonias diatonicas
    const auto track = Dsp::trackPitch (mono, sr);
    Dsp::Key key;
    const int keyChoice = juce::roundToInt (keyP->load());
    if (keyChoice <= 0)
    {
        key = Dsp::detectKey (track);
    }
    else
    {
        key.root = keyChoice - 1;
        key.minor = scaleP->load() > 0.5f;
    }
    detectedKey.store (key.root * 2 + (key.minor ? 1 : 0));
    renderProgress.store (0.05f);

    // envelope espectral do original, para preservar formantes nas vozes transpostas
    Dsp::Envelope envelope;
    const bool useFormants = formantP->load() > 0.5f;
    if (useFormants)
        envelope = Dsp::computeEnvelope (mono, sr);
    renderProgress.store (0.1f);

    const auto voices = ChoirEngine::defaultVoices();
    for (size_t v = 0; v < voices.size(); ++v)
    {
        auto layer = std::make_unique<Layer>();
        layer->name = voices[v].name;
        layer->audio = ChoirEngine::renderVoice (mono, sr, voices[v], track, key,
                                                  useFormants ? &envelope : nullptr);
        set->layers.push_back (std::move (layer));
        renderProgress.store (0.1f + 0.9f * (float) (v + 1) / (float) voices.size());
    }

    {
        const juce::SpinLock::ScopedLockType sl (layersLock);
        layers = set;
    }

    layersVersion.fetch_add (1);
    renderState.store (2);
}

//==============================================================================
juce::StringArray ArtVocalProcessor::exportStems()
{
    juce::StringArray result;
    auto set = getLayers();
    if (set == nullptr || set->layers.empty())
        return result;

    const double sr = set->sampleRate;
    const float loCut = loCutP->load(), bright = brightP->load(), reverb = reverbP->load();

    auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory)
                   .getChildFile ("ArtVocal_Stems_" + juce::String (juce::Time::currentTimeMillis()));
    dir.createDirectory();

    juce::WavAudioFormat wav;

    for (auto& layerPtr : set->layers)
    {
        const int len = layerPtr->audio.getNumSamples();
        const int tail = reverb > 0.01f ? (int) (sr * 2.0) : 0;

        juce::AudioBuffer<float> b (2, len + tail);
        b.clear();
        for (int ch = 0; ch < 2; ++ch)
            b.copyFrom (ch, 0, layerPtr->audio, ch, 0, len);

        PostFX fx;
        fx.prepare (sr, b.getNumSamples());
        fx.setParams (loCut, bright, reverb);
        fx.process (b);

        const auto safeName = juce::File::createLegalFileName (set->sourceName + "_" + layerPtr->name);
        auto file = dir.getChildFile (safeName + ".wav");

        std::unique_ptr<juce::FileOutputStream> os (file.createOutputStream());
        if (os == nullptr)
            continue;

        std::unique_ptr<juce::AudioFormatWriter> writer (
            wav.createWriterFor (os.get(), sr, 2, 24, juce::StringPairArray(), 0));
        if (writer == nullptr)
            continue;

        os.release(); // o writer passa a ser dono do stream
        writer->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
        writer.reset();

        result.add (file.getFullPathName());
    }

    return result;
}

//==============================================================================
juce::AudioProcessorEditor* ArtVocalProcessor::createEditor()
{
    return new ArtVocalEditor (*this);
}

void ArtVocalProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    if (auto set = getLayers())
        state.setProperty ("sourceFile", set->sourcePath, nullptr);

    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void ArtVocalProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));

            const juce::File f (apvts.state.getProperty ("sourceFile").toString());
            if (f.existsAsFile())
                loadVocalFile (f);
        }
    }
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ArtVocalProcessor();
}
