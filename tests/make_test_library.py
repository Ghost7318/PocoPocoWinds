#!/usr/bin/env python3
"""テスト用 .pocowinds を編集サイトの確定仕様どおりに生成し、検証する。
仕様: ZIP(store), ルートに library.json, 音声は samples/NNN.wav。
library.json トップレベル: format/version/name/created/keyswitches/samples
samples[]: id/file/sourceName/instrument/player/note/midiNote/articulation/sampleRate/channels/duration/loop
keyswitches[]: {articulation, midiNote, note} 使用奏法のみ・C0=12から連番。
"""
import json, math, struct, sys, wave, zipfile, io, os

SR = 44100

def make_wav(freq, seconds, loop_fade=False):
    buf = io.BytesIO()
    with wave.open(buf, "wb") as w:
        w.setnchannels(2); w.setsampwidth(2); w.setframerate(SR)
        frames = bytearray()
        n = int(SR * seconds)
        for i in range(n):
            env = min(1.0, i / (SR * 0.02)) * min(1.0, (n - i) / (SR * 0.05))
            v = int(0.5 * 32767 * math.sin(2 * math.pi * freq * i / SR) * env)
            frames += struct.pack("<hh", v, v)
        w.writeframes(bytes(frames))
    return buf.getvalue()

def note_name(midi):
    names = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"]
    return names[midi % 12] + str(midi // 12 - 1)

def main(out_path):
    samples_def = [
        # instrument, player, note(midi), articulation, freq, sec, loop
        ("フルート", "テスト奏者A", 60, "ロングトーン", 261.63, 2.0, {"enabled": True, "start": 0.5, "end": 1.5}),
        ("フルート", "テスト奏者A", 69, "スタッカート", 440.00, 0.4, {"enabled": False}),
        ("トランペット1", "テスト奏者B", 55, "ロングトーン", 196.00, 2.0, {"enabled": True, "start": 0.4, "end": 1.6}),
        ("トランペット1", "テスト奏者B", 62, "Fall", 293.66, 0.8, {"enabled": False}),
    ]
    articulations_order = ["ロングトーン", "スタッカート", "Fall"]
    used = []
    for s in samples_def:
        if s[3] not in used: used.append(s[3])
    used.sort(key=lambda a: articulations_order.index(a))
    keyswitches = [{"articulation": a, "midiNote": 12 + i, "note": note_name(12 + i)}
                   for i, a in enumerate(used)]

    samples, wavs = [], []
    for i, (inst, player, midi, art, freq, sec, loop) in enumerate(samples_def):
        data = make_wav(freq, sec)
        wavs.append(data)
        samples.append({
            "id": i + 1, "file": f"samples/{i+1:03d}.wav", "sourceName": f"test{i+1}",
            "instrument": inst, "player": player,
            "note": note_name(midi), "midiNote": midi, "articulation": art,
            "sampleRate": SR, "channels": 2, "duration": round(sec, 3), "loop": loop,
        })
    manifest = {"format": "pocowinds-library", "version": 1, "name": "TestLibrary",
                "created": "2026-12-02T00:00:00.000Z", "keyswitches": keyswitches, "samples": samples}

    with zipfile.ZipFile(out_path, "w", zipfile.ZIP_STORED) as z:
        z.writestr("library.json", json.dumps(manifest, ensure_ascii=False, indent=2))
        for s, data in zip(samples, wavs):
            z.writestr(s["file"], data)

    # ---- 検証 -------------------------------------------------------------
    with zipfile.ZipFile(out_path) as z:
        assert z.testzip() is None, "CRC error"
        names = z.namelist()
        assert "library.json" in names
        m = json.loads(z.read("library.json").decode("utf-8"))
        assert m["format"] == "pocowinds-library" and m["version"] == 1
        assert set(m.keys()) == {"format", "version", "name", "created", "keyswitches", "samples"}
        assert m["keyswitches"][0] == {"articulation": "ロングトーン", "midiNote": 12, "note": "C0"}
        assert m["keyswitches"][2]["midiNote"] == 14
        for s in m["samples"]:
            assert set(s.keys()) == {"id", "file", "sourceName", "instrument", "player", "note",
                                     "midiNote", "articulation", "sampleRate", "channels", "duration", "loop"}
            assert s["file"] in names
            raw = z.read(s["file"])
            with wave.open(io.BytesIO(raw)) as w:
                dur = w.getnframes() / w.getframerate()
                assert abs(dur - s["duration"]) < 0.01, (dur, s["duration"])
                assert w.getframerate() == s["sampleRate"]
        loop_s = m["samples"][0]["loop"]
        assert loop_s["enabled"] and loop_s["start"] == 0.5 and loop_s["end"] == 1.5
        assert m["samples"][1]["loop"] == {"enabled": False}
    print(f"make_test_library: OK -> {out_path} ({os.path.getsize(out_path)} bytes)")

if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else "/tmp/TestLibrary.pocowinds")
