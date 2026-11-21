# DEAD CURRENT — Relay 09

Windows 11 x64向けのシングルプレイ・アリーナFPS。排水タービン棟「Tideworks」を舞台に、4体のNPCと生き残りを争う **Yard Royale** と、警備機の襲撃をしのぐ **Classic Waves** を遊べる。C++20 / Direct3D 12製。

![実行中のアリーナ](evidence/arena.png)

## すぐ遊ぶ

配布版は `DeadCurrent-win64.zip`（作業ツリーでは `dist/` 内）を**展開して** `DeadCurrent.exe` を起動する。ソースからビルドした場合は `build/Release/DeadCurrent.exe` を起動する。どちらも実行ファイルと同じフォルダーに `data/` が必要。Windows 11 x64と、Direct3D Feature Level 12_0・Shader Model 6.0に対応したGPUとドライバーを使用する。

- **YARD ROYALE**：開始位置をシャッフルして5者で自由対戦。NPC同士も戦い、復活はない。開始32秒後に青い点で示された安全域が縮み始め、範囲外ではアーマーを無視してHPが減る。105秒を過ぎると中央も危険になる。脱落後は決着まで観戦でき、順位と全員の撃破数が表示される。
- **CLASSIC WAVES**：プレイヤーを狙う警備機を4ウェーブ、計21体倒せばクリア。

どちらも決着後に **REDEPLOY** で同じモードを再戦できる。補給は近づいて取得する（シアンはアーマー、ライム色は弾薬）。NPCも補給を取りに来る。

## 操作

| 操作 | キーボード・マウス | Xbox |
|---|---|---|
| 移動 / 視点 | WASD / マウス | 左 / 右スティック |
| スプリント / ジャンプ | Shift長押し / Space | 左スティック押し込み長押し / A |
| ドッジ | 移動しながらCtrl、または同じ移動キーを素早く2回 | 移動入力中にB |
| 射撃 / ADS | 左クリック / 右長押し | RT / LT |
| リロード | R | X |
| 持ち替え | 1・2・3 / ホイール | LB・RB |
| 観戦対象の切り替え（Royale） | 左クリック / ホイール | RT / LB・RB |
| ポーズ | Esc | Menu |
| メニュー | ↑↓選択・←→変更・Enter決定・Esc復帰。クリック選択可 | 十字キー・A決定・B復帰 |

**ARC / 9** はセミオートで、Royaleでは青い飛翔弾、Wavesでは即着弾を撃つ。**MK / 41** は即着の全自動ライフル。**BREACH / 8** は1発9ペレットの近距離用で、1発ごとに射撃ボタンを押す。ドッジの再使用待ちは1.1秒で、無敵時間はない。

## 設定

タイトルまたはポーズの **CALIBRATION** で変更する。全5ページ・36項目で、`NEXT GROUP` でページを切り替える。

- **NPC SKILL**（1ページ目）：`ROOKIE` / `REGULAR`（初期値）/ `VETERAN`。両モードで反応や照準追従に反映され、攻撃力やHPは難易度では変わらない。
- **RESOLUTION / BORDERLESS**：既定は1280×720のウィンドウ表示。ウィンドウには4種のプリセットがあり、枠をドラッグして変更もできる。ボーダーレス時はモニターの解像度を使う。
- **VSYNC**（初期値はON）：OFFではDXGIの同期間隔を0にし、対応環境ではティアリングを許可する。左上のFPSはDXGIへの提示が成功したフレームの実時間あたりの数で、モニターのHzや物理更新回数ではない。切り替え直後は再計測が終わるまで `-- FPS` と表示される。

モーションブラーと被写界深度は初期状態で無効。設定は `%LOCALAPPDATA%\DeadCurrent\settings.cfg` に保存される。初期化するにはゲーム終了後に削除する。通常プレイのログは同じフォルダーの `game.log`。

## ビルドと再検証

Visual Studioの「C++によるデスクトップ開発」（x64 MSVC）、Windows SDK（DXCを含む）、CMake 3.24以上とNinjaを用意する。Visual Studioの **x64 Native Tools** 環境を使用し、以下をプロジェクト直下のPowerShellで実行する。`where.exe cl` と `where.exe dxc` でツールを確認できる。

```powershell
cmake -S . -B build -G "Ninja Multi-Config"
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
.\build\Release\DeadCurrent.exe
```

`Release` を `Debug` に変えれば、同じビルドディレクトリでDebug版もビルド・テストできる。CMakeは17個のHLSLエントリーポイントをShader Model 6.0でコンパイルし、同梱素材とともに実行ファイル隣の `data/` に配置する。ツールチェーンの準備後、通常のビルドに素材のダウンロードは不要。

配布ZIPを作り直す場合は、`build/Release/` にRelease版をビルドした後、`.\tools\package.ps1` を実行する。`dist/` にWindows版、ソース版のZIPと `SHA256.txt` が生成される。

## 資料

- [対戦ルールとNPCの判断](docs/royale.md) — [観戦](evidence/spectator.png)・[リザルト](evidence/victory.png)
- [システム構成・レンダリングの流れ](docs/architecture.md)
- [テストの再現手順・性能記録・既知の制限](docs/validation.md)
- [モデル・モーション・戦闘演出のキャプチャ](docs/model-review.md)・[アート改修の記録](docs/art-review.md)
- [素材の取得元・ライセンス](assets/LICENSES.md)
