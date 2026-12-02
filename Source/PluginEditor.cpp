#include "PluginEditor.h"

namespace
{
const juce::Colour pastelPink   (0xfff6d9e8);
const juce::Colour pastelCream  (0xfffff7ee);
const juce::Colour pastelBlue   (0xffcfe8f5);
const juce::Colour pastelMint   (0xffd5f0dd);
const juce::Colour inkBrown     (0xff5b4a42);
}

PocoLookAndFeel::PocoLookAndFeel()
{
    setColour (juce::TextButton::buttonColourId, juce::Colours::white);
    setColour (juce::TextButton::buttonOnColourId, pastelPink);
    setColour (juce::TextButton::textColourOffId, inkBrown);
    setColour (juce::TextButton::textColourOnId, inkBrown);
    setColour (juce::Slider::thumbColourId, juce::Colour (0xfff2a7c3));
    setColour (juce::Slider::trackColourId, juce::Colour (0xfff8c9d8));
}

void PocoLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& button,
                                            const juce::Colour&, bool highlighted, bool down)
{
    auto bounds = button.getLocalBounds().toFloat().reduced (1.0f);
    auto base = button.getToggleState() ? pastelPink : juce::Colours::white;
    if (down) base = pastelBlue;
    else if (highlighted) base = pastelCream;
    g.setColour (base);
    g.fillRoundedRectangle (bounds, 12.0f);
    g.setColour (juce::Colour (0xffe8b7c8));
    g.drawRoundedRectangle (bounds, 12.0f, 1.5f);
}

void PocoLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h,
                                        float pos, float startAngle, float endAngle, juce::Slider& slider)
{
    LookAndFeel_V4::drawRotarySlider (g, x, y, w, h, pos, startAngle, endAngle, slider);
}

PocoPocoWindsAudioProcessorEditor::PocoPocoWindsAudioProcessorEditor (PocoPocoWindsAudioProcessor& p)
    : AudioProcessorEditor (&p), processorRef (p)
{
    setLookAndFeel (&lookAndFeel);

    titleLabel.setText ("PocoPoco Winds", juce::dontSendNotification);
    titleLabel.setFont (juce::Font (26.0f, juce::Font::bold));
    titleLabel.setColour (juce::Label::textColourId, inkBrown);
    titleLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (titleLabel);

    loadButton.onClick = [this] { openLibraryChooser(); };
    addAndMakeVisible (loadButton);

    libraryLabel.setText ("ライブラリが読み込まれていません", juce::dontSendNotification);
    libraryLabel.setColour (juce::Label::textColourId, inkBrown);
    libraryLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (libraryLabel);

    auto instruments = processorRef.getAvailableInstruments();
    for (int i = 0; i < 8; ++i)
    {
        instrumentButtons[(size_t) i] = std::make_unique<juce::TextButton> (instruments[i]);
        instrumentButtons[(size_t) i]->setClickingTogglesState (true);
        instrumentButtons[(size_t) i]->setRadioGroupId (1001);
        instrumentButtons[(size_t) i]->onClick = [this, i]
        {
            processorRef.setSelectedInstrument (i);
            refreshStatus();
        };
        addAndMakeVisible (*instrumentButtons[(size_t) i]);
    }
    instrumentButtons[0]->setToggleState (true, juce::dontSendNotification);

    articulationLabel.setColour (juce::Label::textColourId, inkBrown);
    articulationLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (articulationLabel);

    volumeSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    volumeSlider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    volumeSlider.setRange (0.0, 1.0);
    volumeSlider.setValue (processorRef.volumeParam->get());
    volumeSlider.onValueChange = [this] { processorRef.volumeParam->setValueNotifyingHost ((float) volumeSlider.getValue()); };
    addAndMakeVisible (volumeSlider);
    volumeLabel.setColour (juce::Label::textColourId, inkBrown);
    addAndMakeVisible (volumeLabel);

    hintLabel.setText ("キースイッチ: いちばん低い音域の鍵盤で奏法が切り替わります（割り当てはライブラリに従います）",
                       juce::dontSendNotification);
    hintLabel.setFont (juce::Font (12.0f));
    hintLabel.setColour (juce::Label::textColourId, inkBrown.withAlpha (0.75f));
    hintLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (hintLabel);

    setSize (560, 420);
    refreshStatus();
    startTimerHz (4); // 奏法表示などを最新に保つ
}

PocoPocoWindsAudioProcessorEditor::~PocoPocoWindsAudioProcessorEditor() { setLookAndFeel (nullptr); }

void PocoPocoWindsAudioProcessorEditor::paint (juce::Graphics& g)
{
    // パステルグラデーション背景
    juce::ColourGradient grad (pastelCream, 0.0f, 0.0f, pastelBlue, 0.0f, (float) getHeight(), false);
    grad.addColour (0.55, pastelMint);
    g.setGradientFill (grad);
    g.fillAll();
    // 上部の丸い帯
    g.setColour (pastelPink.withAlpha (0.7f));
    g.fillRoundedRectangle (getLocalBounds().reduced (10).withHeight (64).toFloat(), 18.0f);
}

void PocoPocoWindsAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (18);
    titleLabel.setBounds (area.removeFromTop (44));
    loadButton.setBounds (area.removeFromTop (38).withSizeKeepingCentre (240, 34));
    area.removeFromTop (4);
    libraryLabel.setBounds (area.removeFromTop (22));
    area.removeFromTop (10);

    // 楽器ボタン: 4列 x 2行
    auto grid = area.removeFromTop (108);
    int cellW = grid.getWidth() / 4, cellH = grid.getHeight() / 2;
    for (int i = 0; i < 8; ++i)
    {
        int col = i % 4, row = i / 4;
        instrumentButtons[(size_t) i]->setBounds (
            grid.getX() + col * cellW + 4, grid.getY() + row * cellH + 4, cellW - 8, cellH - 8);
    }
    area.removeFromTop (8);
    articulationLabel.setBounds (area.removeFromTop (26));

    auto volRow = area.removeFromTop (30);
    volumeLabel.setBounds (volRow.removeFromLeft (70));
    volumeSlider.setBounds (volRow);
    area.removeFromTop (6);
    hintLabel.setBounds (area.removeFromTop (34));
}

void PocoPocoWindsAudioProcessorEditor::openLibraryChooser()
{
    chooser = std::make_unique<juce::FileChooser> (
        "ライブラリファイル（.pocowinds）を選んでください", juce::File(), "*.pocowinds");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [this] (const juce::FileChooser& fc)
        {
            auto f = fc.getResult();
            if (f.existsAsFile())
            {
                juce::String err;
                if (processorRef.loadLibraryFile (f, err))
                    lastStatus = "よみこみました";
                else
                    lastStatus = "よみこめませんでした: " + err;
            }
            refreshStatus();
        });
}

void PocoPocoWindsAudioProcessorEditor::refreshStatus()
{
    if (processorRef.hasLibrary())
    {
        libraryLabel.setText (processorRef.getLibraryName() + "  （サンプル "
                              + juce::String (processorRef.getSampleCount()) + " こ）",
                              juce::dontSendNotification);
    }
    else if (lastStatus.isNotEmpty())
    {
        libraryLabel.setText (lastStatus, juce::dontSendNotification);
    }
    articulationLabel.setText ("いまの奏法: " + processorRef.getCurrentArticulation(),
                               juce::dontSendNotification);
    // 画面選択とボタン表示を同期
    instrumentButtons[(size_t) processorRef.getSelectedInstrument()]
        ->setToggleState (true, juce::dontSendNotification);
}

void PocoPocoWindsAudioProcessorEditor::timerCallback() { refreshStatus(); }
