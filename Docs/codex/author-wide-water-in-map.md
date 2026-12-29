# author-wide-water-in-map

広域水面の形状と流れをマップの Manifest.json に記述する。wideWater に名前付きの水面候補を保存できる。選択した1面を描画する。旧マップの water は局所PICの定義として使う。

| 項目 | 定義 |
| --- | --- |
| id | マップ内で一意の水面名 |
| shape | rectangle または ellipse |
| centerXZ | XZ方向の世界座標 |
| halfSizeXZ | 矩形の半幅または楕円の半径 |
| surfaceY | 世界座標の水位、m |
| flowZ | Z方向の流速の設定、m/s。省略時は0 |

defaultWideWater があるマップは通常起動でその面を選ぶ。--wide-water にIDを渡すと明示的に変更できる。RiverCrossingは既定値を省略し、従来の通常起動では局所PICを使う。既存の --stage-wide-river と --stage-wide-pond は river と pond を選ぶ別名。広域・局所の併用モードでは、水位が揃った局所PICの定義に重ねる。PIC側へ渡す境界位置と水位の原点は、その格子設定から取得する。

```powershell
.\Release\TankSandbox.exe --scene tracked-vehicle --map-name RiverCrossing --wide-water pond
.\Release\TankSandbox.exe --scene tracked-vehicle --map-name RiverCrossing --wide-water river --stage-wide-feedback
```

波の発生位置は水面の下にある車輪の接地点を使う。水上に浮く剛体や接地を失った車体の水接触は別の判定が必要。マップエディタの配置GUI、スプライン、任意形状の輪郭、複数水域の同時描画は対象外。

## 実機結果

RTX 3090、Release x64。マニフェストの正常な往復保存、無効な範囲、重複ID、存在しない既定IDの回帰テストがPASS。

RiverCrossingで名前指定の川・池を確認。車輪の接地が短時間途切れても入水を重複扱いしないよう、0.5秒の猶予を設けた。川と池では81刻み目に入水の波、112刻み目に走行中の波を1回ずつ検出した。

別の検証マップに、中心XZ=(0.50, 1.25) m、半径=(4.30, 7.00) m、水位1.080 m、流速0.180 m/sの池を既定値として配置。水面名の起動引数なしで描画し、ログの値がマニフェストと一致した。検証用マップはビルドディレクトリに置いた。

従来の局所PICと、広域水面・出口波の併用で渡河を確認した。併用は17,258粒子を保持し、出口波は格子Z=4.0 mからZ=6.042 mへ到達した。検証アプリは終了した。

ログと画像は build/fluid-on/authored-water-final-river/、authored-water-final-pond/、authored-water-final-default/、authored-water-final-feedback/。
