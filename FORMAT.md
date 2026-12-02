# .pocowinds 形式仕様（プラグインが読む形式）

編集サイト「音源ライブラリ編集」が書き出し、PocoPoco Winds プラグインが読み込む
単一ファイル形式の確定仕様です。編集サイト側の生成コードと読み戻しコードの両方から
事実確認済み（2026-12-02）。

## コンテナ
- ZIP 形式（無圧縮 store）。拡張子は `.pocowinds`。
- ルートに `library.json`、音声は `samples/001.wav` のように3桁ゼロ埋め連番で同梱。
- WAV はトリミング済み・無劣化。そのままデコードして再生する。

## library.json トップレベル
| キー | 型 | 内容 |
|---|---|---|
| `format` | string | 固定文字列 `"pocowinds-library"` |
| `version` | number | `1` |
| `name` | string | ライブラリ名（既定 `MyLibrary`） |
| `created` | string | ISO 8601 の作成日時 |
| `keyswitches` | array | キースイッチ割り当て表（下記） |
| `samples` | array | サンプル一覧（下記） |

## samples[] の各要素（12キーのみ）
| キー | 型 | 内容 |
|---|---|---|
| `id` | number | 1始まりの連番 |
| `file` | string | `"samples/001.wav"` 形式のパス |
| `sourceName` | string | 元サンプルの表示名 |
| `instrument` | string | 楽器名（フルート／クラリネット1／クラリネット2／サックス／トランペット1／トランペット2／トロンボーン／チューバ／その他） |
| `player` | string | 奏者名（未入力なら `""`） |
| `note` | string | 実音の音名＋オクターブ（例 `C4`）。表記は C, C♯, D, E♭, E, F, F♯, G, A♭, A, B♭, B と ♯♭混在 |
| `midiNote` | number | 実音のMIDI番号。`(octave+1)*12 + pitchClass`、C4=60 |
| `articulation` | string | 奏法名（ロングトーン／スタッカート／Fall＋自由追加） |
| `sampleRate` | number | サンプリングレート |
| `channels` | number | チャンネル数 |
| `duration` | number | 切り取り後の長さ（秒） |
| `loop` | object | 下記 |

### 開始・終了について（重要）
JSON に開始・終了（trimStart 等）のキーは**存在しない**。開始・終了位置は書き出し時に
WAV 自体を切り取ることで反映され、JSON に残るのは `duration` のみ。
プラグインは同梱 WAV の長さをそのまま使えばよい。

### loop
- 有効時: `{ "enabled": true, "start": <秒>, "end": <秒> }`
- 無効時: `{ "enabled": false }` のみ（start/end キー自体が無い）
- start/end は**切り取り済みWAVの先頭を0とした相対秒**。

## keyswitches[]
トップレベルの**配列**。各要素は `{ articulation, midiNote, note }` の3キー。
- 実際に使われている奏法だけが、重複なしで含まれる。
- 並びは奏法リスト順（既定: ロングトーン→スタッカート→Fall、自由追加は末尾）。
- 割り当ては先頭から `midiNote = 12 + 連番`（C0=12 起点、半音ずつ）。
  例: 1番目 `{articulation:"ロングトーン", midiNote:12, note:"C0"}`、
      2番目 `{midiNote:13, note:"C#0"}`、3番目 `{midiNote:14, note:"D0"}`。
- `note` はシャープ表記のみ。
- **ライブラリごとに割り当てが変わりうる**ため、プラグインは固定割り当てを仮定せず、
  必ずこの配列を読むこと。本プラグインはその実装になっている（配列が無い場合のみ
  C0=ロングトーン／C#0=スタッカート／D0=Fall を既定値として使う）。

## プラグイン側パーサーの柔軟性
`LibraryLoader.cpp` は上記の正式キーを第一候補としつつ、将来の表記ゆれに備えて
別名候補（camelCase / snake_case 等）も吸収します。想定スキーマは本ファイルが正です。
