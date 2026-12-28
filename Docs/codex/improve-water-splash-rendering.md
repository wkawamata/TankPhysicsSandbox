# No.39 improve-water-splash-rendering

## 後流の泡

RtFluidSurvey d17add0 は水面付近で車体後方の流体粒子に泡量を与える。泡は流体粒子と移動し、時間に応じて減衰する。RtPbrSurvey f3190f6 は水面の厚みと泡量を同じターゲットの別チャンネルへ蓄積し、SSFRのHDR合成で白さ、屈折、ハイライトを変える。

RTX 3090、Release x64、1920×1080、VSync OFF。RiverCrossingで車体後方の泡を撮影し、265刻みで東岸X=10.874 mまで走行して17,258粒子を保持した。検証アプリは終了した。画像は build/fluid-on/release-water-foam-wake/wet.png。

No.40の先行計測と同じ21〜265刻みの一回比較では、泡なしから泡ありでSSFRは平均0.267 msから0.274 ms、流体GPUは5.136 msから5.137 ms、フレーム間隔は8.275 msから8.567 msだった。測定ばらつきの評価と泡の個別切り替えは今後の作業。飛沫用の粒子生成・描画は未実装。
