# No.38 implement-water-terrain-interaction

## ゲームマップの設定

`TankSandbox` の Top Menu で `RiverCrossing` を選び、`Start Tracked Vehicle` を押す。Fluid ON の VS2022 構成を使う。プレイヤーは西岸から始まり、斜面、河床、東岸を横断する。岩は直進路の両側に配置した。

`Assets/Map/RiverCrossing/Manifest.json` の任意フィールド `water` に水域を定義する。すべての距離はメートルで、`origin` と `surfaceY` は世界座標。

| 設定 | 検証値 |
| --- | --- |
| 原点 | −8, 0, −4 |
| XYZセル数 | 64 × 16 × 32 |
| 格子間隔 | 0.25 m |
| 初期水位 | Y=1.15 m |
| 平らな河床の水深 | 0.65 m |

Joltとレンダラーは同じglTFの `Hit` と `Visual` を使う。入場時、固定の `Hit` 三角形からXZ格子点ごとの最上面を求め、初期粒子と高さ場をGPUにアップロードする。GPUは高さ場から固体セルと閉じた面を求め、粒子と斜面の衝突も処理する。車体は既存のJolt剛体と操作を使い、流体側は当たり判定の高さ・ローカル姿勢と、シャーシの幅・長さを使って箱で近似する。予測した箱が格子内に収まる間は圧力反作用を車体に渡す。移動境界を使えない刻みでは固定地形で水を進める。各刻みでJoltは1回だけ更新する。

水はFLIP混合率0.8、ゲームの1/60秒に対して流体6サブステップ。画面空間で水面を再構成してDeferredで合成する。粒子の描画用データは同じD3D12キュー上で渡し、CPUには通常の連成に使う圧力力積だけを戻す。撮影付き検証では最終時点の粒子を読み戻す。停止中はゲームと水をともに止め、マップをリセットすると水も作り直す。

## 今回の範囲

- 1マップにつき軸に平行な水域1つ。全XZ格子点で地形を読み取れることが必要。川底、斜面、水底につながる岩を扱う。洞窟や張り出しの下を通る水は、高さ場1枚では表現できない。
- 流体に連成する動体はプレイヤー車体1台。動くゲートや破壊可能な地形は今回の境界から外した。
- 圧力反作用の並進・角加速度は暫定で2 m/s²、1 rad/s²に制限。粒子保持は有限かつ格子内の個数で確認する。幾何体積、圧力の絶対値、長時間の安定性、実ゲーム全体のGPU負荷は別途計測する。
- Fluid OFFは同じマニフェストを読み込み、乾いた地形として動作する。通常マップは `water` を省略できる。

## 再現コマンド

`TankSandbox.exe` の作業ディレクトリは通常のアプリ起動時と同じビルドルートを使う。

```powershell
.\Debug\TankSandbox.exe --scene tracked-vehicle --map-name RiverCrossing --stage-water-crossing --capture-after-frames 265 --quit-after-capture --water-validate -LogToFile river-crossing.log
```

`--stage-water-crossing` は検証用の前進入力を与える。通常プレイはTop Menuから開始する。実機の終了コードと `[STAGE WATER]` の結果、D3D12ログを確認する。

## 実機検証

RTX 3090、VS2022 Debug x64。Fluid ONとOFFのビルド、両構成の `TankMap.Manifest`、既存の `FluidCouplingTests` がPASS。RtFluidSurvey `0b279fa` のGPU高さ場では固体224セル、斜面を貫通した粒子0件。固定斜面、移動境界、双方向連成の回帰テストもPASS。

- Fluid ONで265刻み（4.42秒）走行。西岸X=−10.0 mから東岸X=10.881 mに到達。固定境界111刻み、車体連成154刻み、50 N以上の反作用145刻み。反作用を検出した後に固定境界へ戻った刻みは54。
- 適用した反力のピークは8,000 Nで暫定上限に到達した。全17,258粒子が有限かつ格子内。初期水位1.150 mに対し終了時の最高粒子は3.837 mで、粗い格子の飛散表現と圧力の校正に課題が残る。
- 初期比較では移動用の箱が大きすぎて着底荷重が減り、シャーシ幅・長さに合わせた後も元の反作用上限では河床で停止した。シャーシ寸法とゲーム側の低い反作用上限を組み合わせて完走した。
- Fluid OFFで `RiverCrossing` と既存 `TestStage#01` を起動・撮影。D3D12のエラーおよび破損メッセージは0件。検証で起動したアプリは終了。

完走のスクリーンショットとログは `build/fluid-on/terrain-validation/river-final.png` と `river-final.log`。Fluid OFFの同一地形は `build/fluid-off/terrain-validation/river-fluid-off.png`。
