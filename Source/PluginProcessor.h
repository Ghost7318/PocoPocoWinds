#pragma once
#include <JuceHeader.h>
#include "LibraryLoader.h"

class PocoPocoWindsAudioProcessor : public juce::AudioProcessor
{
public:
    PocoPocoWindsAudioProcessor();
    ~PocoPocoWindsAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "PocoPoco Winds"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.3; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- UI / ホスト連携 -------------------------------------------------
    juce::AudioParameterFloat* volumeParam = nullptr;

    // ライブラリを読み込む（UIスレッドから呼ぶ）。成功したら true。
    bool loadLibraryFile (const juce::File& f, juce::String& errorOut);
    juce::String getLibraryName() const;
    int getSampleCount() const;
    bool hasLibrary() const;

    // 楽器（画面ボタン用）。0..7 = PocoCore の標準順
    void setSelectedInstrument (int index);
    int getSelectedInstrument() const { return selectedInstrument.load(); }
    juce::String getCurrentArticulation() const;
    juce::StringArray getAvailableInstruments() const;

private:
    struct Voice
    {
        bool active = false;
        bool noteOffReceived = false;
        const PocoSample* sample = nullptr;
        double pos = 0.0;          // ソースフレーム単位の再生位置
        double increment = 1.0;    // 1出力サンプルあたりの進行フレーム数
        float gain = 0.0f;         // ベロシティ由来
        int attackCounter = 0;     // アタック用カウンタ（出力サンプル）
        int releaseCounter = -1;   // -1=リリースしていない
        int midiNote = -1;
    };

    void handleNoteOn (int channel, int note, float velocity);
    void handleNoteOff (int note);
    const PocoSample* findSample (const juce::String& instrument, const juce::String& articulation, int note) const;
    void renderVoices (juce::AudioBuffer<float>& buffer, int start, int numSamples);

    std::shared_ptr<const PocoLibrary> library; // 読み込み時に差し替える（コピーオン差し替え）
    juce::CriticalSection libraryLock;
    std::atomic<int> selectedInstrument { 0 };
    juce::String currentArticulation { "ロングトーン" }; // メッセージスレッドのみで変更
    std::array<Voice, 32> voices;
    double currentSampleRate = 44100.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PocoPocoWindsAudioProcessor)
};
