# connect-wide-water-pic-patch

RiverCrossingで広域水面と局所PICを重ねる試作。広域の川面と波を先にHDRへ描き、既存のPIC粒子から再構成した水面をその上に合成する。局所格子の水平境界から0.75 mの範囲で、PICの不透明度を下げて広域水面へつなぐ。PICの泡・飛沫と車体へ返す圧力反作用を維持する。局所水面と背景色の既存リソースを利用する。

Fluid ONのReleaseをビルドし、CMakeビルドルートから起動する。

```powershell
.\Release\TankSandbox.exe --scene tracked-vehicle --map-name RiverCrossing --stage-wide-hybrid
```

局所と広域の水位・流速の交換、スポンジ層、局所PICの距離による起動・停止は対象外。局所PICの境界は既存の閉じた箱。広域の波は車体を入力とする描画用の波で、PICの水位や車体への力には反映されない。境界で波の位相と水面の色の差が残る。

## 実機結果

RTX 3090、Release x64、1920×1080、VSync OFF。21〜145の125フレームを集計した。両モードとも泡・飛沫ON。

| 条件 | フレーム間隔 平均 / P95 | 流体GPU 平均 | 局所水面GPU 平均 | 広域水面GPU 平均 | アプリのローカルGPUメモリ |
| --- | ---: | ---: | ---: | ---: | ---: |
| 局所PIC | 8.24 / 8.95 ms | 5.14 ms | 0.225 ms | — | 363.5 MiB |
| 広域＋局所PIC | 8.18 / 9.02 ms | 5.16 ms | 0.197 ms | 0.042 ms | 363.5 MiB |

各条件1回の走行。フレーム間隔の差は測定ばらつきを含む。組み合わせモードで川面が局所格子の外まで続き、車体の後ろに局所の泡が見えることを確認。265刻みの渡河はPASSで、東岸X=10.874 mに到達し、17,258粒子を保持した。広域のみも再確認し、検証アプリはすべて終了した。

ログ・画像は build/fluid-on/wide-pic-hybrid-mid/、wide-pic-local-mid/、wide-pic-hybrid-crossing/、wide-pic-wide-regression/。
