# export-pic-outlet-wave

RiverCrossingで、局所PICの正のZ端から広域水面へ波を伝える試作。GPUで出口3セル×中心3 mの範囲から、基準水位付近の粒子の最高Y、平均外向き速度、対象点数を集計する。6刻みに1回、16バイトのレコードを既存の圧力フィードバックと同じフェンスで読む。圧力処理とも描画とも別のCPU待ちを設けない。

車体が水から反力を受けた後、出口の高さと外向き速度が閾値を超えた最初のサンプルを広域の波源に変換する。波はPIC境界から外側だけに広がる。既存の負のZ端の入力緩和は有効。出口の最高Yは実測粒子の上端値で、幾何水面の平均高さと一致するとは限らない。連続波と質量・運動量の保存を満たす境界交換は未実装。

Fluid ONのReleaseをビルドし、CMakeのビルドルートから起動する。

```powershell
.\Release\TankSandbox.exe --scene tracked-vehicle --map-name RiverCrossing --stage-wide-feedback --no-wide-waves
```

--no-wide-waves は描画用の車体起点の波を止め、PICから伝わる波だけを確認するために指定する。受け渡しなしの対照は --stage-wide-boundary --no-wide-waves。出力ログは [PIC OUTLET] が測定値、[PIC WAVE] が広域側への発生と到達を示す。

## 実機結果

RtFluidSurvey 6555c0c のDebugレイヤー付きテストで、入力した4粒子のうち水面帯と出口範囲を満たす2粒子から、最高Y 0.370 m、平均外向き速度0.400 m/sが得られた。既存の入口と圧力反作用のテストもPASS。

RTX 3090、Release x64、1920×1080、VSync OFF。RiverCrossingで車体起点の広域波を止め、PICの出口波だけを有効にした。発生条件は水位上昇0.012 m超、平均外向き速度0.025 m/s超、対象粒子8点以上、車体の水接触あり。85刻みで最高Y 1.166 m、外向き速度0.034 m/sを受け、Z=4.0 mに表示振幅0.04 mの波源を作った。134刻みで波の中心線はZ=6.042 mに到達。145刻み付近の画面を、出口波なしの対照と撮影比較した。表示振幅には視認性のための下限を設けている。

両条件で265刻みの渡河がPASSし、17,258粒子を全数保持した。21〜265刻みの平均では、出口波OFF / ONでフレーム間隔8.248 / 8.251 ms、流体GPU 5.142 / 5.178 ms、広域水面GPU 0.041 / 0.043 ms。各条件1回の比較値。検証アプリは終了した。

計測ログは build/fluid-on/pic-outlet-final-feedback/ と pic-outlet-control/。比較画像は pic-outlet-wave-frame/wet.png と pic-outlet-off-frame/wet.png。
