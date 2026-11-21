# テスト手順・検証記録

## CPUテスト

[READMEの手順](../README.md#ビルドと再検証)でビルドした後、プロジェクト直下から実行する。描画・音声デバイスは不要。

```powershell
ctest --test-dir build -C Release --output-on-failure
ctest --test-dir build -C Debug --output-on-failure
```

| CTest名 | テストソース | 主な確認範囲 |
|---|---|---|
| `simulation` | `tests/simulation.cpp` | 床・壁・階段の衝突、上階への経路、ジャンプ、3武器と補給、入力だけでClassic Wavesの全4ウェーブ・21体をクリア |
| `royale` | `tests/royale.cpp` | NPC同士の交戦、飛翔弾・遮蔽・ドッジ、安全域、観戦切り替え、順位・再戦、入力だけでの勝利 |
| `fair_perception_and_strategy` | `tests/brain.cpp` | 遮蔽越しに相手の状態を知らないこと、音・被弾の匿名性、補給の記憶、計画の進行、3段階の難易度の比較 |
| `animation_contacts_and_carry` | `tests/motion.cpp` | 警備機の足の接地、武器の構え・反動、装填音の順序と持ち替えによる装填中断 |
| `impacts_and_staged_destruction` | `tests/effects.cpp` | 材質別の着弾演出、撃破判定と残骸の分離、2回の関節破裂と本体の爆発、再戦時の消去 |

保存ログ：[Classic Waves](../evidence/simulation.txt)・[Royale](../evidence/royale-tests.txt)・[知覚・戦術](../evidence/brain-tests.txt)。Royaleの保存ログでは、プレイヤーが脱落するまでにNPC同士が命中した試合は6試合中4試合。別の8試合では、プレイヤーの先行脱落後にNPC同士で332命中・24撃破、224回のドッジ、58回の補給取得を記録した。これらは保存ログの集計で、テストの固定期待値ではない。

## 実GPUでの検証

実GPUとデスクトップが必要。以下はRelease版の例。各コマンドの終了コード `0` が成功。

```powershell
$exe = '.\build\Release\DeadCurrent.exe'
$p = Start-Process $exe -ArgumentList '--smoke' -Wait -PassThru
$p.ExitCode
Get-Content .\build\Release\smoke.log

$p = Start-Process $exe -ArgumentList '--display-check' -Wait -PassThru
$p.ExitCode
Get-Content .\build\Release\display-check\game.log
```

| オプション | 検証内容・出力先（実行ファイルからの相対パス） |
|---|---|
| `--smoke` | Win32入力、合成XInput入力、設定の保存・再読込、リサイズ、VSync切り替え時のHUDとDXGIの提示数、Royaleの脱落 → 観戦 → 再戦 → 勝利を検証。`smoke.log` と `captures/` に出力する。 |
| `--display-check` | タイトルからキー入力で設定を開き、4種の解像度プリセット・ボーダーレス往復・タイトル復帰・ゲーム開始・ポーズを検証。ウィンドウの可視性も検査する。`display-check/` に `game.log`、検証用 `settings.cfg` とBMPを出力する。 |
| `--smoke --fx-preview` | スモーク検証の後、着弾と警備機破壊のプレビューを `captures/combat-fx/` に連番BMPで出力する。 |
| `--smoke --motion-preview` | スモーク検証の後、3武器の動作と警備機の横移動を `captures/motion/` に連番BMPで出力する。 |

検証モードは通常プレイの設定ファイルを使わない。`--smoke` と `--display-check` はD3D12 Debug Layerを要求する。通常プレイではDebug版、または `--debug` を指定した起動で要求する。利用にはWindowsのオプション機能「グラフィックス ツール」が必要。レイヤーが使えない場合はログに記録され、検証はレイヤーなしで続行する。

`.\tools\review-captures.ps1` は `build/Release/captures/` 直下のBMPをPNGに変換して `evidence/` に保存する。同名画像を更新したくない場合は `-Output` で別の保存先を指定する。既存のキャプチャ：[タイトル](../evidence/title.png)・[戦闘](../evidence/combat.png)・[観戦](../evidence/spectator.png)・[リザルト](../evidence/victory.png)・[1440pの設定画面](../evidence/calibration-1440p.png)。

## 現行ソースの再検証

2026-11-21に新規ビルドディレクトリで確認。MSVC 19.51.36260、Windows SDK 10.0.26100.0のDXC、Ninja Multi-Configを使用した。

- Debug / Releaseともにビルド成功。Shader Model 6.0の17エントリーポイントをコンパイルし、CTestは両構成で5件すべて合格。
- RTX 5090の実GPUでReleaseの `--smoke` と `--display-check` が終了コード `0`。D3D12 Debug Layerが有効で、Royaleの決着、VSync切り替え時のHUDとDXGIの一致、4種の解像度とボーダーレスの切り替えを確認した。
- ReleaseスモークのRoyale計測区間は1280×720・VSyncオフの約5秒。平均 **311.61 FPS**、平均フレーム時間 **3.209 ms**、P95 **4.460 ms**、GPU平均 **3.173 ms**。HUDのFPSとは別に、スモークでは区間中に処理したフレーム数を実経過時間で割っている。リサイズ・画像読み戻し・加速した勝敗試験は計測区間に含まない。

## 過去の検証記録

以下は旧版をRTX 5090の1280×720・VSyncオフ環境で短時間測定した記録。シーンと実装が版ごとに異なるため、現行版の性能値や同一条件の比較としては扱わない。

| 版・計測区間 | 平均FPS | 平均フレーム時間 | P95 | GPU平均 |
|---|---:|---:|---:|---:|
| 旧Royale版・Release ([ログ](../evidence/smoke-release.log)) | 287.84 | 3.474 ms | 6.494 ms | 1.464 ms |
| モデル改修版・第1ウェーブ、Release | 597.13 | 1.675 ms | 2.378 ms | 1.656 ms |
| 旧Tideworks版 | — | 0.442 ms | 0.684 ms | 0.424 ms |
| 初期版・第1ウェーブ、Release | 2,873.11 | 0.348 ms | 0.498 ms | 0.314 ms |
| 初期版・第1ウェーブ、Debug ([ログ](../evidence/smoke-debug.log)) | 888.41 | 1.126 ms | 1.294 ms | 0.322 ms |

- [表示モードの回帰ログ](../evidence/display-check.log)：解像度変更で `WS_VISIBLE` が消えてウィンドウが隠れる問題を修正し、設定変更後も画面が見えることを確認した。
- [VSyncの確認ログ](../evidence/vsync-check.txt)：VSyncオン → オフ → オンで、HUDのFPSをDXGIの提示数と照合した。

## 既知の制限

- **反射・影**：SSRは画面外・遮蔽面を復元できず、成立しない場合は空のテクスチャなどを使った環境反射が残る。シャドウマップは方向光用で、局所光源には個別の動的シャドウを持たせていない。オクルージョンカリングは未実装。
- **透明物と履歴**：ガラスや粒子は不透明深度を使い、透明物自身の正確なモーションベクトルはない。細い格子・高輝度の点光や急な視点移動で、ちらつきや残像が出ることがある。
- **衝突**：移動は垂直カプセルと主に軸平行のボックスで解決する。手すり・配管・装飾や機体モデルの細部に、ポリゴン単位の衝突は付けていない。
- **未検証**：物理Xboxコントローラーでの操作・振動、人による全編の通しプレイ、音の聴感評価、長時間耐久、4Kでの持続性能、他GPUでの互換性は未確認。テストは通常のDebug Layerを使い、GPU-based validationは強制しない。
