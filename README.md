# kaede-puyo-core

ぷよぷよ（通ルール）の盤面と連鎖シミュレーションの C++ ライブラリです。ぷよぷよ AI「KAEDE」の土台の部分だけを切り出しました。

- 盤面: 128 ビット × 3 面のビットボード（1 列 16 ビット）。SSE2 / AVX2 / BMI2、それ以外の CPU 用の実装も入っています（コンパイル時に自動で選びます）
- 連鎖: 消える判定、落下（PEXT / PDEP）、得点（連鎖・連結・色のボーナス）
- 置ける手: 実際の操作（横移動・回転・壁蹴り・床蹴り・クイックターン）で届く置き場所
- 14 段目: 13 段目まで積まれた列の上に 1 個だけ残り、落ちず、消えません

探索・評価・学習・ゲームとの接続は入っていません。

## 使い方

```cpp
#include "puyo/field.hpp"
using namespace puyo;

// 列ごとの文字列（下から上へ）。R G B Y が色ぷよ、O がおじゃま
Field f = Field::from_cols({"GRRRRG", "GG", "", "", "", ""});
ChainResult c = f.resolve_chain();   // c.chains == 2, c.score == 360

// 組ぷよを置いて連鎖（元の盤面は変えない）。x は軸の列 1〜6、rot は子の向き 0 上・1 右・2 下・3 左
SimResult s = simulate(Field(), Pair::parse("RG"), Move{3, 0});

// 置ける手の一覧
std::vector<Move> moves = legal_moves(f, Pair::parse("RG"));
```

## ビルド

C++20 のコンパイラと CMake が要ります。

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/puyo_test
./build/puyo_bench
```

## 速さ

`puyo_bench` は乱数で作った 256 盤面を 500 万回解きます。盤面の作り方は [meili-puyo](https://github.com/CSDotNET0211/meili-puyo) の `puyo-cli bench` と同じにしてあるので、連鎖数と得点の合計をそのまま見比べられます（どちらも 連鎖 3,945,318・得点 1,354,493,700）。

同じ PC（Windows、ほかの計算が動いている状態）で測った値です。

| | 1 回あたり |
|---|---|
| 連鎖シミュレーション（連鎖数と得点） | 27〜35 ns |
| 置ける手のビット集合 | 約 10 ns |

1 盤面あたりの連鎖は平均 0.8 連鎖です。大連鎖 1 本の時間ではありません。

## 作りについて

ビットボードの持ち方と「4 個以上つながっている所」の求め方は、[puyoai](https://github.com/puyoai/puyoai) の FieldBits の考え方に沿っています。

## ライセンス

MIT
