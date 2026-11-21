# アセット台帳

## 外部から取得した素材

| アセット | 取得元 | ライセンス | 利用箇所 |
|---|---|---|---|
| Concrete Floor 02 (`concrete_floor_02`) | [Poly Haven](https://polyhaven.com/a/concrete_floor_02) | CC0 1.0 | コンクリート床、施設外壁・支柱・外周設備 |
| Metal Plate 02 (`metal_plate_02`) | [Poly Haven](https://polyhaven.com/a/metal_plate_02) | CC0 1.0 | 鋼板、配管、金属・塗装部品の表面ディテール |
| Belfast Sunset (Pure Sky) | [Poly Haven](https://polyhaven.com/a/belfast_sunset_puresky) | CC0 1.0 | 夕空、金属と濡れた床の環境反射。`dusk.sky` は[2K HDR原本](https://dl.polyhaven.org/file/ph-assets/HDRIs/hdr/2k/belfast_sunset_puresky_2k.hdr)（MD5 `4bb56d6163ef1c7ec762e4a7ef8ede81`）を `tools/pack-sky.py` でRGB9E5に変換したもの。 |
| Old Military Compressor | [Poly Haven](https://polyhaven.com/a/old_military_compressor) | CC0 1.0 | 前後の補機台車2台。実形状・UV・1Kの色、OpenGL形式の法線、ARMを使用。元の微小な計器ガラスのみ省略。`compressor.mesh`、`compressor.dct` と[取得記録](compressor-sources.json)。 |

[提供元のライセンス表示](https://polyhaven.com/license)で素材に対するCC0の適用を確認。
[CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/)。
Concrete Floor 02とMetal Plate 02は、Diffuse、DirectX形式の法線、ARM（AO / roughness / metallic）を使用する。[取得記録](sources.json)に原本のURLと照合値を収録。`surface.dct` はこれらを512×512に縮小し、10段のミップを収録した形式。

通常のビルド・プレイでは変換済みの同梱データを使うため、ダウンロードは不要。素材を再生成する場合だけ、Windows PowerShellで `tools/prepare-materials.ps1`（床・鋼板）、または `tools/prepare-materials.ps1 -Compressor`（補機、Pythonも必要）を実行する。どちらも原本をオンラインで取得して既存のパックと取得記録を上書きする。空の再生成には取得済みの2K HDR原本を用意し、`python tools/pack-sky.py <原本.hdr> assets/dusk.sky` を実行する。

## 本プロジェクトで生成する素材

- ステージの配置、メッシュ（箱、丸面取り箱、円筒、球）、工業設備、足場、階段、敵、武器、補給品。
- ノイズによる錆、油汚れ、ひび割れ、目地、警戒縞、発光部。空と環境光には上表のHDR素材を使用。
- パーティクル、UI図形、レイアウト、空間ラベル、アニメーション。
- 銃声・足音・通信音などのPCM。外部の録音素材は使用していない。

UIは実行時にWindowsにインストールされているフォントをGDIでラスタライズする。フォントファイルは再配布していない。
