#pragma once
#include <JuceHeader.h>
#include "PocoCore.h"

// 1つのサンプル（編集サイトで切り取り済みのWAV＋メタ情報）
struct PocoSample
{
    juce::String instrument;    // 例: フルート
    juce::String player;        // 奏者名（空でも可）
    juce::String articulation;  // 例: ロングトーン
    juce::String sourceName;    // 元ファイル名（表示用）
    int    rootMidi = -1;       // 実音のMIDI番号（C4=60）
    double sampleRate = 44100.0;
    double duration = 0.0;      // 秒
    bool   loopEnabled = false;
    double loopStart = 0.0;     // 切り取り後WAV先頭からの相対秒
    double loopEnd = 0.0;
    juce::AudioBuffer<float> audio; // デコード済み音声（sampleRate 基準）
};

// 読み込んだライブラリ全体
struct PocoLibrary
{
    juce::String name;
    std::map<juce::String, int> keyswitches; // 奏法名 -> MIDIノート番号
    std::vector<PocoSample> samples;
    bool loaded = false;
};

// .pocowinds（ZIP形式。中に library.json と samples/*.wav）を読み込む。
// 失敗した場合は loaded=false で PocoLibrary を返し、errorOut に理由が入る。
PocoLibrary loadPocoLibrary (const juce::File& file, juce::String& errorOut);
