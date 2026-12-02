// PocoCore（純粋ロジック）の単体テスト。JUCE不要で g++ だけで実行できます。
#include "../Source/PocoCore.h"
#include <cassert>
#include <iostream>

int main()
{
    using namespace poco;
    // 音名→MIDI（C4=60、♯/♭混在表記に対応）
    assert (noteNameToMidi ("C4") == 60);
    assert (noteNameToMidi ("C#4") == 61);
    assert (noteNameToMidi ("C♯4") == 61);   // U+266F
    assert (noteNameToMidi ("E♭4") == 63);   // U+266D, Eb4 = 63
    assert (noteNameToMidi ("B♭3") == 58);
    assert (noteNameToMidi ("A4") == 69);
    assert (noteNameToMidi ("C0") == 12);
    assert (noteNameToMidi ("C-1") == 0);
    assert (noteNameToMidi ("X9") == -1);
    assert (noteNameToMidi ("") == -1);
    assert (midiToNoteName (60) == "C4");
    assert (midiToNoteName (12) == "C0");

    // キースイッチ既定値
    auto ks = defaultKeyswitches();
    assert (ks["ロングトーン"] == 12);
    assert (ks["スタッカート"] == 13);
    assert (ks["Fall"] == 14);

    // 最も近いサンプル選択
    std::vector<int> roots { 60, 64, 67 };
    assert (chooseNearest (roots, 62) == 0); // 60と64の中間→先勝ちで60
    assert (chooseNearest (roots, 66) == 2);
    assert (chooseNearest ({}, 60) == -1);

    // ピッチ比: 1オクターブ上=2倍、同音・同レート=1、レート補正
    assert (std::abs (pitchRatio (60, 72, 44100, 44100) - 2.0) < 1e-9);
    assert (std::abs (pitchRatio (60, 60, 44100, 44100) - 1.0) < 1e-9);
    assert (std::abs (pitchRatio (60, 60, 48000, 44100) - 48000.0 / 44100.0) < 1e-9);

    // ワンショット判定
    assert (isOneShot ("Fall"));
    assert (isOneShot ("スタッカート"));
    assert (! isOneShot ("ロングトーン"));

    // 楽器順（8つ、チャンネル1..8対応）
    assert (instrumentOrder().size() == 8);
    assert (instrumentOrder()[0] == "フルート");
    assert (instrumentOrder()[7] == "チューバ");

    std::cout << "PocoCoreTest: ALL PASS\n";
    return 0;
}
