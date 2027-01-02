# render-wide-water-surface

広域水面の第1段階。RiverCrossingで、既存の局所PIC格子（Z方向8 m）を生成せずに、Z方向20 mの川を描く。池モードは同じシェーダーで楕円形の範囲を使う。川と池の両方とも水位はY=1.15 m。

広域水面は画面の視線と水平面の交点から求める。地形や車体の深度で遮蔽し、背後の不透明面までの距離から吸収と浅瀬の透明度を近似する。川では法線パターンをZ方向へ0.65 m/sで流す。池の法線パターンは静止させる。岩や浅瀬を表示しながら、PIC用の粒子バッファ、深度フィルター、厚みテクスチャを使わずにHDRへ合成する。HDR合成で読み取る背景色のコピーだけを確保する。

## 起動

Fluid ONでTankSandboxのReleaseをビルドし、CMakeのビルドルートから実行する。通常のRiverCrossingでは従来のPICを使う。

```powershell
.\Release\TankSandbox.exe --scene tracked-vehicle --map-name RiverCrossing --stage-wide-river
.\Release\TankSandbox.exe --scene tracked-vehicle --map-name RiverCrossing --stage-wide-pond
```

今の川と池は起動時に選ぶ固定形状の試作。エディタからの形状編集、車体が起こす波、広域側の浮力と抵抗、PICとの境界接続は対象外。水深表現は画面から見える不透明面を使う近似なので、地形に基づく固定の水深データとは一致しない場合がある。

## 実機結果

RTX 3090、Release x64、1920×1080、VSync OFF。計測には起動コマンドに --stage-water-profile-dry -DisableVSync -LogToFile wide.log を加え、21〜120の100フレームを集計した。

| 条件 | 広域水面GPU 平均 | フレーム間隔 平均 / P95 | アプリのローカルGPUメモリ |
| --- | ---: | ---: | ---: |
| 水なし | — | 2.72 / 3.67 ms | 305.9 MiB |
| 広域の川 | 0.057 ms | 1.83 / 2.50 ms | 321.9 MiB |
| 広域の池 | 0.081 ms | 2.44 / 6.09 ms | 321.9 MiB |
| 従来PIC | — | 8.13 / 8.97 ms | 363.5 MiB |

広域モードはどちらもPIC更新サンプル0件。水なしに対しローカルGPUメモリは約16 MiB増えた。初期試作で確保していたPIC用の中間テクスチャを除去し、広域モードのメモリを約34 MiB減らした。フレーム間隔は各条件1回の走行値で、この差から水面追加によるフレーム全体の増減は断定しない。

車体・斜面・岩での遮蔽、格子の外まで伸びる川面、輪郭がフェードする池を撮影した。従来のPICモードでも東岸X=10.853 mまで走行し、17,258粒子を保持した。各検証アプリは終了した。

ログと画像は build/fluid-on/wide-water-final-river/、wide-water-final-pond/、wide-water-final-pic/。
