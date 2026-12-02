#pragma once
// PocoCore.h - JUCEに依存しない純粋なロジック（単体テスト対象）
// 音名→MIDI変換、キースイッチ既定値、最も近いサンプルの選択、ピッチ比の計算。
#include <cmath>
#include <string>
#include <vector>
#include <map>
#include <algorithm>

namespace poco
{
// 音名文字列 ("C4", "C#4", "Eb3", "F♯5" など) を MIDI ノート番号に変換する。
// 規約: C4 = 60（編集サイトと同じ）。変換できなければ -1。
inline int noteNameToMidi (const std::string& nameIn)
{
    std::string s;
    for (char c : nameIn) if (c != ' ' && c != '\t') s += c;
    // 全角・音楽記号を半角へ寄せる
    std::string t;
    for (size_t i = 0; i < s.size();)
    {
        if (i + 2 < s.size() && (unsigned char)s[i] == 0xE2 && (unsigned char)s[i+1] == 0x99 && (unsigned char)s[i+2] == 0xAF) { t += '#'; i += 3; }       // ♯
        else if (i + 2 < s.size() && (unsigned char)s[i] == 0xE2 && (unsigned char)s[i+1] == 0x99 && (unsigned char)s[i+2] == 0xAD) { t += 'b'; i += 3; } // ♭
        else { t += s[i]; i += 1; }
    }
    if (t.empty()) return -1;
    int base = -1;
    size_t idx = 0;
    switch (t[0])
    {
        case 'C': case 'c': base = 0; break;
        case 'D': case 'd': base = 2; break;
        case 'E': case 'e': base = 4; break;
        case 'F': case 'f': base = 5; break;
        case 'G': case 'g': base = 7; break;
        case 'A': case 'a': base = 9; break;
        case 'B': case 'b': base = 11; break;
        default: return -1;
    }
    idx = 1;
    if (idx < t.size() && t[idx] == '#') { base += 1; idx++; }
    else if (idx < t.size() && t[idx] == 'b') { base -= 1; idx++; }
    // 残りはオクターブ（負数も可: "C-1"）
    std::string octStr = t.substr(idx);
    if (octStr.empty()) return -1;
    try
    {
        size_t used = 0;
        int oct = std::stoi(octStr, &used);
        if (used == 0) return -1;
        return (oct + 1) * 12 + base;
    }
    catch (...) { return -1; }
}

// MIDI番号を音名に（表示用）。C4=60 規約。
inline std::string midiToNoteName (int midi)
{
    static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    if (midi < 0) return "?";
    return std::string(names[midi % 12]) + std::to_string(midi / 12 - 1);
}

// 奏法名の正規化（表記ゆれ吸収用に、前後空白除去のみ行う）
inline std::string trim (const std::string& s)
{
    size_t a = 0; while (a < s.size() && (s[a] == ' ' || s[a] == '\t' || s[a] == '\n' || s[a] == '\r')) a++;
    size_t b = s.size(); while (b > a && (s[b-1] == ' ' || s[b-1] == '\t' || s[b-1] == '\n' || s[b-1] == '\r')) b--;
    return s.substr(a, b - a);
}

// キースイッチ既定値（library.json に割り当て表が無い場合）
// C0=12 ロングトーン / C#0=13 スタッカート / D0=14 Fall
inline std::map<std::string,int> defaultKeyswitches()
{
    return { { "ロングトーン", 12 }, { "スタッカート", 13 }, { "Fall", 14 }, { "fall", 14 }, { "フォール", 14 } };
}

// 楽器の標準順（MIDIチャンネル 1..8 と画面ボタンの順）
inline const std::vector<std::string>& instrumentOrder()
{
    static const std::vector<std::string> v = {
        "フルート", "クラリネット1", "クラリネット2", "サックス",
        "トランペット1", "トランペット2", "トロンボーン", "チューバ"
    };
    return v;
}

// 候補（ルート音の配列）から目標音に最も近いもののインデックスを返す。空なら -1。
inline int chooseNearest (const std::vector<int>& roots, int target)
{
    int best = -1, bestDist = 1 << 30;
    for (int i = 0; i < (int)roots.size(); i++)
    {
        int d = std::abs(roots[i] - target);
        if (d < bestDist) { bestDist = d; best = i; }
    }
    return best;
}

// ピッチシフト比（再生速度倍率）。サンプルレート差も補正する。
inline double pitchRatio (int rootMidi, int targetMidi, double sourceRate, double outputRate)
{
    double semitones = (double)(targetMidi - rootMidi);
    double r = std::pow(2.0, semitones / 12.0);
    if (sourceRate > 0 && outputRate > 0) r *= sourceRate / outputRate;
    return r;
}

// ワンショット奏法かどうか（Fall とスタッカートはノートオフを無視して最後まで鳴らす）
inline bool isOneShot (const std::string& articulation)
{
    return articulation == "Fall" || articulation == "fall" || articulation == "フォール"
        || articulation == "スタッカート" || articulation == "staccato";
}
} // namespace poco
