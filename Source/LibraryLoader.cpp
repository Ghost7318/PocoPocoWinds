#include "LibraryLoader.h"

namespace
{
// 表記ゆれ吸収: 候補キーのうち最初に存在したものを返す
juce::var getAny (const juce::DynamicObject* obj, std::initializer_list<const char*> keys)
{
    if (obj == nullptr) return {};
    for (auto* k : keys)
        if (obj->hasProperty (k)) return obj->getProperty (k);
    return {};
}
juce::String getStr (const juce::DynamicObject* obj, std::initializer_list<const char*> keys)
{
    auto v = getAny (obj, keys);
    return v.isString() ? v.toString() : juce::String();
}
double getNum (const juce::DynamicObject* obj, std::initializer_list<const char*> keys, double def = 0.0)
{
    auto v = getAny (obj, keys);
    if (v.isDouble() || v.isInt() || v.isInt64()) return (double) v;
    if (v.isString()) return v.toString().getDoubleValue();
    return def;
}
} // namespace

PocoLibrary loadPocoLibrary (const juce::File& file, juce::String& errorOut)
{
    PocoLibrary lib;
    errorOut.clear();

    auto stream = file.createInputStream();
    if (stream == nullptr) { errorOut = "ファイルを開けませんでした"; return lib; }

    juce::ZipFile zip (stream.get(), false);
    // library.json を探す（ルート直下が正式。念のため名前一致でも探す）
    int jsonIndex = -1;
    for (int i = 0; i < zip.getNumEntries(); ++i)
    {
        auto name = zip.getEntry (i)->filename;
        if (name.equalsIgnoreCase ("library.json") || name.endsWithIgnoreCase ("/library.json"))
        { jsonIndex = i; break; }
    }
    if (jsonIndex < 0) { errorOut = "library.json が見つかりません（.pocowinds 形式ではない可能性があります）"; return lib; }

    std::unique_ptr<juce::InputStream> jsonStream (zip.createStreamForEntry (jsonIndex));
    if (jsonStream == nullptr) { errorOut = "library.json を読めませんでした"; return lib; }
    auto jsonText = jsonStream->readEntireStreamAsString();
    auto rootVar = juce::JSON::parse (jsonText);
    auto* root = rootVar.getDynamicObject();
    if (root == nullptr) { errorOut = "library.json の解析に失敗しました"; return lib; }

    lib.name = getStr (root, { "name", "libraryName", "title" });
    if (lib.name.isEmpty()) lib.name = file.getFileNameWithoutExtension();

    // ---- キースイッチ割り当て表 -------------------------------------------
    // 正式形式: トップレベルの配列 keyswitches: [{ articulation, midiNote, note }, ...]
    // 割り当てはライブラリ依存（使用奏法のみ・C0=12から連番）なので必ずここを読む。
    auto ksVar = getAny (root, { "keyswitches", "keySwitches", "keyswitchMap" });
    if (auto* ksArr = ksVar.getArray())
    {
        for (auto& item : *ksArr)
        {
            if (auto* o = item.getDynamicObject())
            {
                auto art = getStr (o, { "articulation", "name", "technique" });
                int midi = (int) getNum (o, { "midiNote", "midi", "noteNumber" }, -1);
                if (midi < 0)
                {
                    auto noteName = getStr (o, { "note", "key" });
                    midi = poco::noteNameToMidi (noteName.toStdString());
                }
                if (art.isNotEmpty() && midi >= 0) lib.keyswitches[art] = midi;
            }
        }
    }
    else if (auto* ksObj = ksVar.getDynamicObject()) // マップ形式への保険
    {
        for (auto& prop : ksObj->getProperties())
        {
            int midi = -1;
            if (prop.value.isInt() || prop.value.isDouble()) midi = (int) prop.value;
            else if (prop.value.isString()) midi = poco::noteNameToMidi (prop.value.toString().toStdString());
            if (midi >= 0) lib.keyswitches[prop.name.toString()] = midi;
        }
    }
    if (lib.keyswitches.empty()) // 表が無い場合のみ既定値を使う
        for (auto& kv : poco::defaultKeyswitches()) lib.keyswitches[kv.first] = kv.second;

    // ---- サンプル一覧 -------------------------------------------------------
    auto samplesVar = getAny (root, { "samples", "sampleList", "items" });
    auto* samplesArr = samplesVar.getArray();
    if (samplesArr == nullptr) { errorOut = "library.json に samples がありません"; return lib; }

    juce::AudioFormatManager formatManager;
    formatManager.registerBasicFormats();

    for (auto& item : *samplesArr)
    {
        auto* o = item.getDynamicObject();
        if (o == nullptr) continue;

        PocoSample s;
        s.instrument   = getStr (o, { "instrument", "instrumentName", "part" });
        s.player       = getStr (o, { "player", "playerName", "performer" });
        s.articulation = getStr (o, { "articulation", "technique", "playingStyle" });
        s.sourceName   = getStr (o, { "sourceName", "name" });
        s.sampleRate   = getNum (o, { "sampleRate" }, 44100.0);
        s.duration     = getNum (o, { "duration" }, 0.0);

        // 実音: midiNote が正式。無ければ note（音名）から変換する。
        int midi = (int) getNum (o, { "midiNote", "midi", "rootMidi", "noteNumber" }, -1);
        if (midi < 0)
        {
            auto noteName = getStr (o, { "note", "rootNote", "concertPitch", "pitch" });
            midi = poco::noteNameToMidi (noteName.toStdString());
        }
        s.rootMidi = midi;

        // ループ: { enabled, start, end }（start/end は切り取り後WAV先頭基準の相対秒）
        auto loopVar = getAny (o, { "loop" });
        if (auto* lo = loopVar.getDynamicObject())
        {
            auto en = getAny (lo, { "enabled" });
            s.loopEnabled = en.isBool() ? (bool) en : false;
            s.loopStart = getNum (lo, { "start", "loopStart" }, 0.0);
            s.loopEnd   = getNum (lo, { "end", "loopEnd" }, 0.0);
        }

        // WAV 本体を ZIP から取り出してデコード
        auto filePath = getStr (o, { "file", "fileName", "filename", "path", "audioFile" });
        int entryIndex = -1;
        for (int i = 0; i < zip.getNumEntries(); ++i)
            if (zip.getEntry (i)->filename.equalsIgnoreCase (filePath)) { entryIndex = i; break; }
        if (entryIndex < 0) continue; // 音声が無いサンプルは飛ばす

        std::unique_ptr<juce::InputStream> wavStream (zip.createStreamForEntry (entryIndex));
        if (wavStream == nullptr) continue;
        std::unique_ptr<juce::AudioFormatReader> reader (formatManager.createReaderFor (wavStream.get()));
        if (reader == nullptr) continue;
        wavStream.release(); // reader が所有する
        s.sampleRate = reader->sampleRate;
        s.audio.setSize ((int) reader->numChannels, (int) reader->lengthInSamples);
        reader->read (&s.audio, 0, (int) reader->lengthInSamples, 0, true, true);
        if (s.duration <= 0.0 && reader->sampleRate > 0)
            s.duration = (double) reader->lengthInSamples / reader->sampleRate;

        if (s.rootMidi >= 0 && s.audio.getNumSamples() > 0)
            lib.samples.push_back (std::move (s));
    }

    if (lib.samples.empty()) { errorOut = "読み込めるサンプルがありませんでした"; return lib; }
    lib.loaded = true;
    return lib;
}
