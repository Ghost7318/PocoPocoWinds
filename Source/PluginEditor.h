#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"

// 可愛くシンプルな画面: パステル基調 + 丸みのあるボタン。
// メーカー名は画面に表示しません。
class PocoLookAndFeel : public juce::LookAndFeel_V4
{
public:
    PocoLookAndFeel();
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&,
                               bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
};

class PocoPocoWindsAudioProcessorEditor : public juce::AudioProcessorEditor,
                                          private juce::Timer
{
public:
    explicit PocoPocoWindsAudioProcessorEditor (PocoPocoWindsAudioProcessor&);
    ~PocoPocoWindsAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void refreshStatus();
    void openLibraryChooser();

    PocoPocoWindsAudioProcessor& processorRef;
    PocoLookAndFeel lookAndFeel;

    juce::Label titleLabel;        // "PocoPoco Winds"
    juce::TextButton loadButton { "ライブラリをひらく" };
    juce::Label libraryLabel;      // ライブラリ名 / サンプル数
    std::array<std::unique_ptr<juce::TextButton>, 8> instrumentButtons;
    juce::Label articulationLabel; // 現在の奏法
    juce::Slider volumeSlider;
    juce::Label volumeLabel { {}, "おんりょう" };
    juce::Label hintLabel;         // キースイッチの案内
    std::unique_ptr<juce::FileChooser> chooser;
    juce::String lastStatus;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PocoPocoWindsAudioProcessorEditor)
};
