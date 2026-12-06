#include "PluginEditor.h"

namespace
{
    namespace Col
    {
        const juce::Colour bg     (0xff121016);
        const juce::Colour panel  (0xff1c1824);
        const juce::Colour panel2 (0xff2a2438);
        const juce::Colour accent (0xffff7a45);
        const juce::Colour violet (0xff9b6bff);
        const juce::Colour text   (0xffece8f5);
        const juce::Colour dim    (0xff8d86a0);
        const juce::Colour wave   (0xffffb86b);
        const juce::Colour waveBg (0xff241a2b);
    }

    constexpr int kRowH = 92;
    const juce::Rectangle<int> kControls (16, 80, 528, 120);
    const juce::Rectangle<int> kContent  (16, 208, 528, 350);
    const juce::Rectangle<int> kPostFx   (16, 566, 528, 100);
    const juce::Rectangle<int> kExport   (16, 674, 528, 56);

    void styleButton (juce::TextButton& b)
    {
        b.setColour (juce::TextButton::buttonColourId, Col::panel2);
        b.setColour (juce::TextButton::buttonOnColourId, Col::accent);
        b.setColour (juce::TextButton::textColourOffId, Col::text);
        b.setColour (juce::TextButton::textColourOnId, Col::bg);
    }
}

//==============================================================================
struct ArtVocalEditor::Knob
{
    Knob (juce::AudioProcessorValueTreeState& state, const juce::String& id, const juce::String& title,
          const juce::String& suffix, juce::Component& parent)
    {
        slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 74, 18);
        slider.setTextValueSuffix (suffix);
        slider.setColour (juce::Slider::rotarySliderFillColourId, Col::accent);
        slider.setColour (juce::Slider::rotarySliderOutlineColourId, Col::panel2);
        slider.setColour (juce::Slider::thumbColourId, Col::text);
        slider.setColour (juce::Slider::textBoxTextColourId, Col::text);
        slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);

        label.setText (title, juce::dontSendNotification);
        label.setJustificationType (juce::Justification::centred);
        label.setColour (juce::Label::textColourId, Col::dim);

        parent.addAndMakeVisible (slider);
        parent.addAndMakeVisible (label);

        attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, id, slider);
    }

    void setBounds (juce::Rectangle<int> r)
    {
        label.setBounds (r.removeFromTop (18));
        slider.setBounds (r);
    }

    juce::Slider slider;
    juce::Label label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

//==============================================================================
struct ArtVocalEditor::LayerRow : public juce::Component
{
    LayerRow (ArtVocalProcessor& p, std::shared_ptr<ArtVocalProcessor::LayerSet> s, int i)
        : proc (p), set (std::move (s)), index (i)
    {
        auto& layer = *set->layers[(size_t) index];

        const int bins = 512;
        peaks.assign ((size_t) bins, 0.0f);
        const int n = layer.audio.getNumSamples();
        const float* d = layer.audio.getReadPointer (0);
        for (int b = 0; b < bins; ++b)
        {
            const int s0 = (int) ((juce::int64) n * b / bins);
            const int s1 = (int) ((juce::int64) n * (b + 1) / bins);
            float m = 0.0f;
            for (int k = s0; k < s1; ++k)
                m = juce::jmax (m, std::abs (d[k]));
            peaks[(size_t) b] = m;
        }
        float mx = 0.0f;
        for (auto v : peaks) mx = juce::jmax (mx, v);
        if (mx > 0.0f)
            for (auto& v : peaks) v /= mx;

        play.setButtonText ("Play");
        play.onClick = [this] { proc.startSolo (index); };
        styleButton (play);

        mute.setButtonText ("M");
        mute.setClickingTogglesState (true);
        mute.setToggleState (layer.muted.load(), juce::dontSendNotification);
        mute.onClick = [this]
        {
            set->layers[(size_t) index]->muted.store (mute.getToggleState());
            repaint();
        };
        styleButton (mute);

        addAndMakeVisible (play);
        addAndMakeVisible (mute);
    }

    juce::Rectangle<int> waveBounds() const { return { 58, 6, getWidth() - 64, 54 }; }

    void resized() override
    {
        play.setBounds (6, 8, 44, 34);
        mute.setBounds (6, 46, 44, 34);
    }

    void paint (juce::Graphics& g) override
    {
        auto& layer = *set->layers[(size_t) index];
        const bool muted = layer.muted.load();
        const auto wb = waveBounds();

        g.setColour (Col::waveBg);
        g.fillRoundedRectangle (wb.toFloat(), 6.0f);

        g.setColour (muted ? Col::dim.withAlpha (0.45f) : Col::wave);
        const int W = wb.getWidth();
        const float mid = (float) wb.getCentreY();
        const float halfH = (float) wb.getHeight() * 0.5f - 3.0f;
        for (int x = 0; x < W; ++x)
        {
            const float pk = peaks[(size_t) (x * (int) peaks.size() / juce::jmax (1, W))];
            const float h = juce::jmax (1.0f, pk * halfH);
            g.fillRect ((float) (wb.getX() + x), mid - h, 1.0f, h * 2.0f);
        }

        if (proc.playing.load())
        {
            const int solo = proc.soloIndex.load();
            const bool active = solo >= 0 ? solo == index : ! muted;
            const int len = layer.audio.getNumSamples();
            if (active && len > 0)
            {
                const float f = (float) proc.playPos.load() / (float) len;
                if (f >= 0.0f && f <= 1.0f)
                {
                    g.setColour (Col::text);
                    g.fillRect ((float) wb.getX() + f * (float) W, (float) wb.getY(), 2.0f, (float) wb.getHeight());
                }
            }
        }

        g.setColour (muted ? Col::dim : Col::text);
        g.setFont (juce::FontOptions (14.0f));
        g.drawText (layer.name, 58, 62, getWidth() - 64, 22, juce::Justification::centredLeft);
    }

    ArtVocalProcessor& proc;
    std::shared_ptr<ArtVocalProcessor::LayerSet> set;
    int index;
    std::vector<float> peaks;
    juce::TextButton play, mute;
};

//==============================================================================
struct ArtVocalEditor::StemsButton : public juce::Component
{
    explicit StemsButton (ArtVocalProcessor& p) : proc (p)
    {
        setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (1.5f);
        juce::Path outline;
        outline.addRoundedRectangle (r, 8.0f);
        juce::Path dashed;
        const float dl[] = { 6.0f, 4.0f };
        juce::PathStrokeType (1.5f).createDashedStroke (dashed, outline, dl, 2);
        g.setColour (Col::accent);
        g.fillPath (dashed);

        g.setColour (Col::text);
        g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
        g.drawText ("Drag Stems", getLocalBounds(), juce::Justification::centred);
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragging || e.getDistanceFromDragStart() < 6)
            return;

        dragging = true;
        auto files = proc.exportStems();
        if (files.isEmpty())
        {
            dragging = false;
            return;
        }

        juce::Component::SafePointer<StemsButton> safe (this);
        juce::DragAndDropContainer::performExternalDragDropOfFiles (files, false, this, [safe]
        {
            if (safe != nullptr)
                safe->dragging = false;
        });
    }

    void mouseUp (const juce::MouseEvent&) override { dragging = false; }

    ArtVocalProcessor& proc;
    bool dragging = false;
};

//==============================================================================
ArtVocalEditor::ArtVocalEditor (ArtVocalProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    styleButton (playAll);
    styleButton (loadBtn);
    playAll.onClick = [this]
    {
        if (proc.playing.load() && proc.soloIndex.load() < 0)
            proc.stopPlayback();
        else
            proc.startPlayAll();
    };
    loadBtn.onClick = [this] { openFileChooser(); };
    addAndMakeVisible (playAll);
    addAndMakeVisible (loadBtn);

    keyBox.addItemList ({ "Auto", "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, 1);
    scaleBox.addItemList ({ "Major", "Minor" }, 1);
    for (auto* c : { &keyBox, &scaleBox })
    {
        c->setColour (juce::ComboBox::backgroundColourId, Col::panel2);
        c->setColour (juce::ComboBox::textColourId, Col::text);
        c->setColour (juce::ComboBox::outlineColourId, Col::violet);
        addAndMakeVisible (*c);
    }
    keyLabel.setColour (juce::Label::textColourId, Col::dim);
    keyLabel.setFont (juce::FontOptions (12.5f));
    keyLabel.setJustificationType (juce::Justification::topLeft);
    addAndMakeVisible (keyLabel);

    keyAttach   = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "key", keyBox);
    scaleAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "scale", scaleBox);
    // a attachment atualiza o parametro antes do onChange; mudar a tonalidade re-renderiza as harmonias
    formantBtn.setColour (juce::ToggleButton::textColourId, Col::text);
    formantBtn.setColour (juce::ToggleButton::tickColourId, Col::accent);
    addAndMakeVisible (formantBtn);
    formantAttach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "formant", formantBtn);
    formantBtn.onClick = [this] { proc.reloadCurrent(); };

    keyBox.onChange   = [this] { proc.reloadCurrent(); };
    scaleBox.onChange = [this] { proc.reloadCurrent(); };

    gainK   = std::make_unique<Knob> (proc.apvts, "gain",   "Gain",       " dB", *this);
    loCutK  = std::make_unique<Knob> (proc.apvts, "locut",  "Lo-Cut",     " Hz", *this);
    brightK = std::make_unique<Knob> (proc.apvts, "bright", "Brightness", " dB", *this);
    reverbK = std::make_unique<Knob> (proc.apvts, "reverb", "Reverb",     "",    *this);

    stems = std::make_unique<StemsButton> (proc);
    addAndMakeVisible (*stems);

    viewport.setViewedComponent (&rowsHolder, false);
    viewport.setScrollBarsShown (true, false);
    addChildComponent (viewport);

    rebuildRows();
    setSize (560, 746); // por ultimo: dispara resized(), que usa todos os componentes acima
    startTimerHz (30);
}

ArtVocalEditor::~ArtVocalEditor()
{
    stopTimer();
    viewport.setViewedComponent (nullptr, false);
}

//==============================================================================
void ArtVocalEditor::paint (juce::Graphics& g)
{
    g.fillAll (Col::bg);

    // Cabecalho
    g.setColour (Col::accent);
    g.setFont (juce::FontOptions (34.0f, juce::Font::bold));
    g.drawText ("ART VOCAL", 0, 10, getWidth(), 40, juce::Justification::centred);
    g.setColour (Col::dim);
    g.setFont (juce::FontOptions (14.0f));
    g.drawText ("Turn a lead vocal into a choir", 0, 48, getWidth(), 20, juce::Justification::centred);

    // Paineis
    for (auto r : { kControls, kPostFx, kExport })
    {
        g.setColour (Col::panel);
        g.fillRoundedRectangle (r.toFloat(), 10.0f);
    }

    g.setColour (Col::text);
    g.setFont (juce::FontOptions (18.0f, juce::Font::bold));
    g.drawText ("Post FX", kPostFx.getX() + 14, kPostFx.getY() + 10, 200, 22, juce::Justification::centredLeft);
    g.setColour (Col::dim);
    g.setFont (juce::FontOptions (12.5f));
    g.drawFittedText ("These effects are printed into the exported stems.",
                      kPostFx.getX() + 14, kPostFx.getY() + 36, 220, 40,
                      juce::Justification::topLeft, 3);

    g.setColour (Col::text);
    g.setFont (juce::FontOptions (18.0f, juce::Font::bold));
    g.drawText ("Export Choir", kExport.getX() + 14, kExport.getY() + 6, 220, 22, juce::Justification::centredLeft);
    g.setColour (Col::dim);
    g.setFont (juce::FontOptions (12.5f));
    g.drawText ("Drag the button onto audio tracks", kExport.getX() + 14, kExport.getY() + 28, 280, 18,
                juce::Justification::centredLeft);

    // Area de conteudo: zona de drop enquanto nao ha camadas
    if (rows.empty())
    {
        auto area = kContent.toFloat();
        juce::Path outline;
        outline.addRoundedRectangle (area.reduced (1.5f), 12.0f);
        juce::Path dashed;
        const float dl[] = { 8.0f, 6.0f };
        juce::PathStrokeType (1.5f).createDashedStroke (dashed, outline, dl, 2);

        g.setColour (dragOver ? Col::accent.withAlpha (0.12f) : Col::panel.withAlpha (0.6f));
        g.fillRoundedRectangle (area, 12.0f);
        g.setColour (dragOver ? Col::accent : Col::violet);
        g.fillPath (dashed);

        juce::String msg = "Drop your lead vocal here";
        const int st = proc.renderState.load();
        if (st == 1)
            msg = "Building choir... " + juce::String (juce::roundToInt (proc.renderProgress.load() * 100.0f)) + "%";
        else if (st == 3)
            msg = "Could not read that file";

        g.setColour (Col::text);
        g.setFont (juce::FontOptions (20.0f));
        g.drawText (msg, kContent, juce::Justification::centred);

        g.setColour (Col::dim);
        g.setFont (juce::FontOptions (12.5f));
        g.drawText ("Tip: keep your vocal under 45 seconds for faster results",
                    kContent.getX(), kContent.getBottom() - 30, kContent.getWidth(), 20,
                    juce::Justification::centred);
    }
}

void ArtVocalEditor::resized()
{
    if (gainK == nullptr || loCutK == nullptr || brightK == nullptr || reverbK == nullptr || stems == nullptr)
        return;

    playAll.setBounds (36, 104, 120, 44);
    gainK->setBounds ({ 190, 88, 100, 108 });
    formantBtn.setBounds (30, 160, 150, 26);
    loadBtn.setBounds (404, 88, 124, 32);
    keyBox.setBounds (404, 126, 62, 28);
    scaleBox.setBounds (470, 126, 58, 28);
    keyLabel.setBounds (404, 160, 124, 34);

    viewport.setBounds (kContent);
    layoutRows();

    const int y = kPostFx.getY() + 6;
    loCutK->setBounds ({ 280, y, 80, 92 });
    brightK->setBounds ({ 366, y, 80, 92 });
    reverbK->setBounds ({ 452, y, 80, 92 });

    stems->setBounds (kExport.getRight() - 150, kExport.getY() + 10, 136, 36);
}

//==============================================================================
void ArtVocalEditor::rebuildRows()
{
    rows.clear();
    currentSet = proc.getLayers();

    if (currentSet != nullptr)
    {
        for (size_t i = 0; i < currentSet->layers.size(); ++i)
        {
            rows.push_back (std::make_unique<LayerRow> (proc, currentSet, (int) i));
            rowsHolder.addAndMakeVisible (*rows.back());
        }
    }

    viewport.setVisible (! rows.empty());
    layoutRows();
    repaint();
}

void ArtVocalEditor::layoutRows()
{
    const int w = viewport.getMaximumVisibleWidth();
    rowsHolder.setSize (w, (int) rows.size() * kRowH);
    for (size_t i = 0; i < rows.size(); ++i)
        rows[i]->setBounds (0, (int) i * kRowH, w, kRowH);
}

void ArtVocalEditor::timerCallback()
{
    // JUCE 8 desenha com Direct2D no Windows, que em algumas DAWs deixa a janela do plugin em branco.
    // Usa o renderizador por software (GDI, indice 0), que funciona em todas.
    if (! rendererSet)
    {
        if (auto* peer = getPeer())
        {
            rendererSet = true;
            if (peer->getCurrentRenderingEngine() != 0)
                peer->setCurrentRenderingEngine (0);
            repaint();
        }
    }

    const int v = proc.layersVersion.load();
    if (v != shownVersion)
    {
        shownVersion = v;
        rebuildRows();
    }

    // tonalidade usada nas harmonias
    {
        static const char* names[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        const int dk = proc.detectedKey.load();
        const bool autoKey = keyBox.getSelectedId() == 1;
        scaleBox.setEnabled (! autoKey);
        juce::String txt;
        if (dk >= 0)
            txt = juce::String (autoKey ? "Detected: " : "Key: ") + names[dk / 2] + (dk % 2 ? " minor" : " major");
        else
            txt = autoKey ? "Key: auto-detect" : "";
        if (keyLabel.getText() != txt)
            keyLabel.setText (txt, juce::dontSendNotification);
    }

    const bool isPlaying = proc.playing.load();
    playAll.setButtonText (isPlaying && proc.soloIndex.load() < 0 ? "Stop" : "Play all");

    if (isPlaying || wasPlaying)
        for (auto& r : rows)
            r->repaint();
    wasPlaying = isPlaying;

    if (proc.renderState.load() == 1 || rows.empty())
        repaint (kContent);
}

//==============================================================================
bool ArtVocalEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files)
        if (juce::File (f).hasFileExtension ("wav;aif;aiff;flac;ogg;mp3"))
            return true;
    return false;
}

void ArtVocalEditor::filesDropped (const juce::StringArray& files, int, int)
{
    dragOver = false;
    repaint();

    for (auto& f : files)
    {
        juce::File file (f);
        if (file.existsAsFile())
        {
            proc.loadVocalFile (file);
            break;
        }
    }
}

void ArtVocalEditor::openFileChooser()
{
    chooser = std::make_unique<juce::FileChooser> ("Choose a lead vocal", juce::File(),
                                                   "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3");

    juce::Component::SafePointer<ArtVocalEditor> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [safe] (const juce::FileChooser& fc)
                          {
                              if (safe == nullptr)
                                  return;
                              auto f = fc.getResult();
                              if (f.existsAsFile())
                                  safe->proc.loadVocalFile (f);
                          });
}
