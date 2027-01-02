# No.35 integrate-tank-fluid-engine

## 構成

- `TANK_ENABLE_FLUID` は既定OFF。ONの場合は `External/RtFluidSurvey` の `RtFluidEngine/` と `RtFluidJolt/` を直接追加する。JoltはTankが既に作成した `Jolt` ターゲットを共有する。RtPbrSurveyはTank側の既存の `External/RtPbrSurvey` を使う。
- 流体サブモジュールはNo.34の `cabd236` に固定した。初期化は `git submodule update --init External/JoltPhysics External/RtPbrSurvey External/RtFluidSurvey`。流体サブモジュールの内部まで再帰取得する必要はない。
- `cabd236` は作業機にあるローカルコミット。今回作ったworktreeの初期化にはローカルのRtFluidSurveyを利用した。別の環境からGitHub経由で流体サブモジュールを初期化するには、このコミットを含むRtFluidSurveyブランチの公開が先に必要。

既存のvcpkgとNuGet設定でCMakeを構成するときに `-DTANK_ENABLE_FLUID=ON` を指定する。JoltとGPUを使う単独検証は `FluidCouplingTests` ターゲットをビルドし、生成された実行ファイルを実行する。

## 固定刻みの接続

`TankFluidHost` の `FluidCoupling` は、ホストのD3D12 DeviceとDIRECTキューを借りて流体を計算する。1/60秒の同期版。剛体姿勢→GPU流体→力積の読み戻し→Joltへの適用→既存の `PhysicsWorld::Step` の順に実行する。読み戻しは力積と角力積の32バイト。既存の物理コアのリンク依存にD3D12や流体は増えない。

初期化とリセットの完了後は一時停止する。停止中の通常tickは処理せず、単一ステップは両方を1/60秒進める。ホストはリセット時にシーン側のJolt姿勢を初期化する。各tickの結果を同じtickで回収するので、停止後に複数の力積をまとめて適用する経路を持たない。

独立した水槽シーンと画面への粒子・水面出力はNo.36。Tankが固定しているRtPbrSurvey `41b6531` にはGPU水面入力のホストAPIがないため、画面統合時にTank側の既存機能と流体描画を含むレンダラー側の統合が必要。

ローカルの `C:/work/RtFluidSurvey` に固定コミットがある環境では、次のコマンドでGitHub公開前にも初期化できる。

```powershell
git -c protocol.file.allow=always -c submodule.External/RtFluidSurvey.url=C:/work/RtFluidSurvey submodule update --init -- External/RtFluidSurvey
```

## 実機確認

RTX 3090、VS2022 Debug x64、D3D12デバッグレイヤー有効で `FluidCouplingTests` がPASS。非ゼロの格子原点で箱を18刻み進め、X速度が −0.600000 から −0.576535 m/s、X変位が −0.176847 mになった。一時停止、単一ステップ、無効な剛体IDの拒否、両方の初期化後の初回刻み再現性を確認した。

`TankSandbox` は流体ON/OFFの両構成をビルド。既存の起動ベンチマークで両方とも8フレームの結果を出力し、終了コード0で自動終了した。流体ONのGUIでもテスト用水槽の描画はNo.36の対象。今回の実機連成は `FluidCouplingTests` で確認した。
