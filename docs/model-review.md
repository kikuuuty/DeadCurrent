# Tideworks / モデル・モーション・戦闘演出

## モデル改修記録

改修当時は照明・露出の設定を固定し、通常のモデルをD3D12で描画して確認した。掲載画像はゲーム内の描画をキャプチャしたもので、撮影用の高精細モデルに差し替えてはいない。

改修前の同一地点：[戦闘視点](../evidence/review/pre-model-arena.png)・[二脚機の近景](../evidence/review/pre-model-sentinel.png)。

| 対象 | ゲームからのキャプチャ |
|---|---|
| 排水棟：中空の片持ち架構、折板屋根、北側の貯圧槽と螺旋点検階段、渦巻きポンプ、東側の返送ヘッダー | [全景](../evidence/overview.png)・[戦闘時の見え方](../evidence/combat.png)・[整備台車の近景](../evidence/service-skid.png) |
| 敵：片腕に作業爪を持つ二脚の突撃機、測距ヘッドを支える三脚の狙撃機、低い装甲を持つ四脚の重装機 | [Breakwater](../evidence/sentinel.png)・[Heron](../evidence/heron.png)・[Caisson](../evidence/caisson.png) |
| 武器：短い段付きスライド、通風孔が貫通したライフル外装、二本の太いスリーブを持つ散弾銃 | [ARC / 9](../evidence/arc.png)・[MK / 41](../evidence/mk41.png)・[BREACH / 8](../evidence/breach.png) |
| 動作時：視界と手・弾倉の干渉の確認 | [ライフルADS](../evidence/mk41-ads.png)・[再装填中](../evidence/mk41-reload.png) |

**実画面から直した点**：初稿では装甲の三角面が近距離で目立ち、拳銃と散弾銃の照星が宙に浮いて見えた。装甲の制御面を細分割し、照星に台座を設けた。側廊の大きな支柱は中空の梁に変更。布の袖は硬い板の代わりに、袖口に向かって細くなり、斜めの折り目を持つ専用メッシュを使用した。

`model_shop.cpp` は型抜き・面取り・曲面の生成、`patrol_models.cpp` は敵の骨格と機体配置、`tool_models.cpp` は一人称モデルの組み立てを担当。補機のコンプレッサーのみ外部のCC0モデルで、詳細は[素材台帳](../assets/LICENSES.md)。機体の当たり判定は既存のゲーム用近似形状のままなので、細い脚や装甲の隙間とピクセル単位で一致するわけではない。

## モーションと戦闘演出

- モーションプレビュー（各4秒）：[ARC / 9](../evidence/motion-arc.webp)・[MK / 41](../evidence/motion-mk41.webp)・[BREACH / 8](../evidence/motion-breach.webp)・[警備機の横移動](../evidence/motion-patrol.webp)。
- [着弾から警備機の破壊まで](../evidence/combat-fx.webp)：金属では火花、コンクリートでは粉塵と破片が発生する。機能停止した警備機は戦闘から即座に外れるが、残骸は約1秒間残り、2回の関節破裂を経て本体が爆発する。

これらのプレビューは検証用シーンを実際のレンダラーで描画したもの。元フレームの再出力方法は[検証資料](validation.md#実gpuでの検証)を参照。
