# PocoPoco Winds

Web編集サイトで作った音源ライブラリ（`.pocowinds` ファイル）を読み込んで鳴らす、
可愛くてシンプルな VST3 サンプラープラグインです。

- 対応楽器: フルート／クラリネット1・2／サックス／トランペット1・2／トロンボーン／チューバ
- 奏法はキースイッチで切り替え（割り当てはライブラリファイルに従います）
- 使い方は **GUIDE_ja.md**（初心者向けガイド）を先に読んでください
- ライブラリ形式の仕様は **FORMAT.md**
- ソースコード: `Source/`（JUCE / CMake、Windows・Mac 両対応）
- 自動ビルド: `.github/workflows/build.yml`（GitHub Actions）
