# GameEditorのXZ格子比較

- 予定: Map Editorで既存格子とGPU格子を同じカメラのまま切り替え、比較画像を撮影する。
- 実装: Grid rendererにExisting / GPU gridを追加。Show Grid、Spacing、Half cellsを共有し、GPU選択時は既存の格子メッシュを除外する。シーン再構築後にカメラを復元する。方式の選択は一時的な表示設定で、マップやUndo履歴には保存しない。
- 依存: 固定版を起点にRtPbrSurveyへXZ平面を追加したコミット41b6531を参照する。このコミットはローカルにあり、他環境で取得するには先にレンダラー側の共有が必要。
- ビルド: cmake --build build --config Debug --target TankSandbox --parallel 4が成功。実行ファイルの出力先で格子用のVS/PSのCSOを確認した。
- 実機: MapEditorPreviewを開き、間隔1 m、Half cells 10でExistingとGPU gridを撮影した。切り替え前後で黄色いマーカーと地形の画面位置は一致し、どちらもXZ格子が表示された。確認プロセスの終了も確認した。
- 比較上の差: GPU格子は1.5 pxと単色を使用。既存のLine width (m)と色付き中心軸は既存格子の表示に適用される。低い角度で動かしたときのちらつきと、GPU時間の比較は未測定。
