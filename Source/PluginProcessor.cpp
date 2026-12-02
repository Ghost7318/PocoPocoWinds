#include "PluginProcessor.h"
#include "PluginEditor.h"

PocoPocoWindsAudioProcessor::PocoPocoWindsAudioProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
    addParameter (volumeParam = new juce::AudioParameterFloat (
        juce::ParameterID { "volume", 1 }, "Volume", 0.0f, 1.0f, 0.8f));
}

void PocoPocoWindsAudioProcessor::prepareToPlay (double sampleRate, int)
{
    currentSampleRate = sampleRate;
    for (auto& v : voices) v.active = false;
}

bool PocoPocoWindsAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
        || layouts.getMainOutputChannelSet() == juce::AudioChannelSet::mono();
}

bool PocoPocoWindsAudioProcessor::loadLibraryFile (const juce::File& f, juce::String& errorOut)
{
    auto lib = std::make_shared<PocoLibrary> (loadPocoLibrary (f, errorOut));
    if (! lib->loaded) return false;
    const juce::ScopedLock sl (libraryLock);
    library = lib;
    return true;
}

juce::String PocoPocoWindsAudioProcessor::getLibraryName() const
{
    const juce::ScopedLock sl (const_cast<juce::CriticalSection&> (libraryLock));
    return library != nullptr ? library->name : juce::String();
}
int PocoPocoWindsAudioProcessor::getSampleCount() const
{
    const juce::ScopedLock sl (const_cast<juce::CriticalSection&> (libraryLock));
    return library != nullptr ? (int) library->samples.size() : 0;
}
bool PocoPocoWindsAudioProcessor::hasLibrary() const { return getSampleCount() > 0; }

void PocoPocoWindsAudioProcessor::setSelectedInstrument (int index)
{
    selectedInstrument.store (juce::jlimit (0, 7, index));
}

juce::String PocoPocoWindsAudioProcessor::getCurrentArticulation() const { return currentArticulation; }

juce::StringArray PocoPocoWindsAudioProcessor::getAvailableInstruments() const
{
    juce::StringArray out;
    for (auto& name : poco::instrumentOrder()) out.add (name);
    return out;
}

const PocoSample* PocoPocoWindsAudioProcessor::findSample (const juce::String& instrument,
                                                          const juce::String& articulation,
                                                          int note) const
{
    if (library == nullptr) return nullptr;
    // 第1候補: 楽器＋奏法が一致するものから最も近いルート音
    // 第2候補: 楽器だけ一致するもの（奏法が無ければ近い奏法で代用して鳴らす）
    for (int pass = 0; pass < 2; ++pass)
    {
        std::vector<int> roots; std::vector<const PocoSample*> cand;
        for (auto& s : library->samples)
        {
            if (s.instrument != instrument) continue;
            if (pass == 0 && s.articulation != articulation) continue;
            roots.push_back (s.rootMidi); cand.push_back (&s);
        }
        int idx = poco::chooseNearest (roots, note);
        if (idx >= 0) return cand[(size_t) idx];
    }
    return nullptr;
}

void PocoPocoWindsAudioProcessor::handleNoteOn (int channel, int note, float velocity)
{
    if (library == nullptr) return;

    // キースイッチ判定（library.json の割り当て表に従う）
    for (auto& kv : library->keyswitches)
        if (kv.second == note) { currentArticulation = kv.first; return; }

    // 楽器の決定: MIDIチャンネル 1..8 があればそれを優先、無ければ画面の選択
    juce::String instrument;
    if (channel >= 1 && channel <= 8)
        instrument = poco::instrumentOrder()[(size_t) channel - 1];
    else
        instrument = poco::instrumentOrder()[(size_t) selectedInstrument.load()];

    auto* s = findSample (instrument, currentArticulation, note);
    if (s == nullptr) return;

    for (auto& v : voices)
    {
        if (v.active) continue;
        v.active = true;
        v.noteOffReceived = false;
        v.sample = s;
        v.pos = 0.0;
        v.increment = poco::pitchRatio (s->rootMidi, note, s->sampleRate, currentSampleRate);
        v.gain = velocity;
        v.attackCounter = 0;
        v.releaseCounter = -1;
        v.midiNote = note;
        return;
    }
}

void PocoPocoWindsAudioProcessor::handleNoteOff (int note)
{
    for (auto& v : voices)
    {
        if (! v.active || v.midiNote != note || v.sample == nullptr) continue;
        if (poco::isOneShot (v.sample->articulation.toStdString())) continue; // Fall/スタッカートは最後まで
        if (v.releaseCounter < 0) v.releaseCounter = 0;
        v.noteOffReceived = true;
    }
}

void PocoPocoWindsAudioProcessor::renderVoices (juce::AudioBuffer<float>& buffer, int start, int numSamples)
{
    const float master = volumeParam->get();
    const int attackSamples = juce::jmax (1, (int) (0.005 * currentSampleRate));   // 5ms
    const int releaseSamples = juce::jmax (1, (int) (0.12 * currentSampleRate));   // 120ms

    for (auto& v : voices)
    {
        if (! v.active || v.sample == nullptr) continue;
        const auto& audio = v.sample->audio;
        const int srcFrames = audio.getNumSamples();
        const int srcCh = audio.getNumChannels();
        const double loopStartF = v.sample->loopStart * v.sample->sampleRate;
        const double loopEndF = v.sample->loopEnd * v.sample->sampleRate;
        const bool useLoop = v.sample->loopEnabled && loopEndF > loopStartF + 1.0
                             && ! poco::isOneShot (v.sample->articulation.toStdString());

        for (int i = 0; i < numSamples; ++i)
        {
            // ループ / 終端判定
            if (useLoop)
            {
                if (v.pos >= loopEndF) v.pos = loopStartF + (v.pos - loopEndF);
            }
            else if (v.pos >= srcFrames - 1)
            { v.active = false; break; }

            // 線形補間で読み出し
            int idx = (int) v.pos;
            float frac = (float) (v.pos - idx);
            float env = 1.0f;
            if (v.attackCounter < attackSamples) env *= (float) v.attackCounter / (float) attackSamples;
            if (v.releaseCounter >= 0)
            {
                env *= 1.0f - (float) v.releaseCounter / (float) releaseSamples;
                if (v.releaseCounter >= releaseSamples) { v.active = false; break; }
            }
            float g = v.gain * master * env;
            for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
            {
                int sch = juce::jmin (ch, srcCh - 1);
                float a = audio.getSample (sch, idx);
                float b = audio.getSample (sch, juce::jmin (idx + 1, srcFrames - 1));
                buffer.addSample (ch, start + i, (a + (b - a) * frac) * g);
            }
            v.pos += v.increment;
            v.attackCounter++;
            if (v.releaseCounter >= 0) v.releaseCounter++;
        }
    }
}

void PocoPocoWindsAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();
    {
        const juce::ScopedLock sl (libraryLock);
        // このブロックの間は library の差し替えを待たせる（読み込みは短時間で終わる前提）
        int lastPos = 0;
        for (auto meta : midi)
        {
            auto msg = meta.getMessage();
            int pos = meta.samplePosition;
            if (pos > lastPos) { renderVoices (buffer, lastPos, pos - lastPos); lastPos = pos; }

            if (msg.isNoteOn())       handleNoteOn (msg.getChannel(), msg.getNoteNumber(), msg.getFloatVelocity());
            else if (msg.isNoteOff()) handleNoteOff (msg.getNoteNumber());
            else if (msg.isProgramChange()) setSelectedInstrument (msg.getProgramNumber() % 8);
        }
        if (buffer.getNumSamples() > lastPos)
            renderVoices (buffer, lastPos, buffer.getNumSamples() - lastPos);
    }
}

juce::AudioProcessorEditor* PocoPocoWindsAudioProcessor::createEditor()
{
    return new PocoPocoWindsAudioProcessorEditor (*this);
}

void PocoPocoWindsAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    juce::ValueTree state ("PocoPocoWinds");
    state.setProperty ("volume", (double) volumeParam->get(), nullptr);
    state.setProperty ("instrument", selectedInstrument.load(), nullptr);
    auto xml = state.createXml();
    copyXmlToBinary (*xml, destData);
}

void PocoPocoWindsAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml != nullptr && xml->hasTagName ("PocoPocoWinds"))
    {
        auto state = juce::ValueTree::fromXml (*xml);
        volumeParam->setValueNotifyingHost ((float) state.getProperty ("volume", 0.8));
        setSelectedInstrument ((int) state.getProperty ("instrument", 0));
    }
}

// プラグインのエントリポイント
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PocoPocoWindsAudioProcessor();
}
