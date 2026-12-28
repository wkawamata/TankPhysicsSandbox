# No.40 profile-tank-fluid-integration の先行計測

| UID | 作業内容 | 作業難度 | 推奨モデル | わかったこと | 重要なこと | 方針の分岐 |
| --- | --- | --- | --- | --- | --- | --- |
| profile-tank-fluid-integration | ✅ No.39の比較に使うRelease基準値を取得した。 | 高 | GPT-6.2 Sol Medium | 水ありのフレーム間隔は平均8.28 ms、P95 9.01 ms。 | 1920×1080のRiverCrossingで直進1回ずつ計測した。 | 次は飛沫・泡を追加して同じ条件で再計測し、ステージ全体とメモリも測る。 |

## 条件と結果

RTX 3090、ドライバー621.24、VS2022 Release x64、1920×1080、Deferred、VSync OFF。両条件とも同じゲームマップ・カメラ追従設定・直進入力。初期化と最初の20刻みを除き、21〜265の245サンプルを集計した。描画は確定したGPUフレームIDで重複除外し、同じ番号範囲を集計した。水ありは32,768セル、17,258粒子、6サブステップ。水の反力で両条件の走行位置は異なる。

| 指標（ms） | 水なし 平均 / P95 | 水あり 平均 / P95 |
| --- | ---: | ---: |
| フレーム間隔 | 1.94 / 2.57 | 8.28 / 9.01 |
| ホストの物理・ゲームプレイ更新 | 0.32 / 0.42 | 6.33 / 6.75 |
| 流体更新のGPU区間 | — | 5.14 / 5.55 |
| CPUのGPUフェンス待ち | — | 5.30 / 5.63 |
| Joltのワールド更新 | — | 0.35 / 0.44 |
| レンダラーのGPU合計 | 0.72 / 0.85 | 0.97 / 1.04 |
| SSFR水面の描画区間 | 0.00 / 0.00 | 0.27 / 0.36 |

| 水ありの区間 | サンプル数 | 流体GPU 平均（ms） | CPUフェンス待ち 平均（ms） |
| --- | ---: | ---: | ---: |
| 入水前の固定境界 | 37 | 5.04 | 5.13 |
| 車体境界あり、圧力反作用50 N未満 | 9 | 5.01 | 5.16 |
| 圧力反作用50 N以上 | 145 | 5.24 | 5.41 |
| 離水後の固定境界 | 54 | 4.94 | 5.16 |

流体GPU区間は固定・移動境界、流体更新、連成時の圧力集約とコピーまでを含む。CPUのフェンス待ちはGPU処理と時間が重なり、ホストの更新時間にも含まれる。SSFRは既存Work Meterの粒子投影・厚み、深度フィルター、HDR合成の合計。レンダラーのGPU合計は別コマンドリストで実行した流体更新を含まない。

水ありの全245サンプルでフレーム間隔は60fps相当の16.67 ms未満だった。測定条件では流体更新が水面描画より重い。フェンス待ちと流体GPU区間の平均差は約0.17 ms。圧力投影だけの時間、VRAM、複数水域や敵を含む実ステージ、飛沫・泡追加後は未測定。計測モードは毎フレーム固定の1刻みを進めるので、VSync OFF時の進行速度を通常プレイ時の速度として扱わない。

水ありでは東岸X=10.861 mまで走行し、17,258粒子をすべて保持した。Releaseの連成回帰テストもPASS。ReleaseではD3D12デバッグキューが利用できなかったため、デバッグレイヤーの検証はNo.38のDebug実行を参照。計測と撮影で起動したプロセスは両方とも正常終了した。

## 再現

Fluid ONで `TankSandbox` をReleaseビルドし、CMakeのビルドルートから実行する。計測フラグがある場合のみ流体タイマーと走行ログを追加する。

```powershell
.\Release\TankSandbox.exe --scene tracked-vehicle --map-name RiverCrossing --stage-water-profile-dry --capture-after-frames 265 --quit-after-capture -DisableVSync -LogToFile dry.log
.\Release\TankSandbox.exe --scene tracked-vehicle --map-name RiverCrossing --stage-water-profile --capture-after-frames 265 --quit-after-capture --water-validate -DisableVSync -LogToFile wet.log
```

`[WATER PROFILE]` は画面サイズ・VSync・水あり/なし、`[WATER TICK]` は刻み・区間・X位置・フレーム間隔・物理更新・流体GPU・フェンス待ち・Jolt更新、`[WATER RENDER]` はGPUフレームID・レンダラーGPU・SSFRを出力する。時間はmsで、使用しないタイマーは `-1`。当日のログと撮影画像は `build/fluid-on/release-water-profile-uncapped/`。
