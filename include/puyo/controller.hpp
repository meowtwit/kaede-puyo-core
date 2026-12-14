// 操作列生成（Python の puyo/controller.py と同じ仕様）。
//
// 組ぷよの状態は軸ぷよの位置 (x, y) と子ぷよの向き r。出現は軸 (3, 12)・r=0。移動中は 14 段目まで入れる。
// キー: L/R（左右）、A/B（右/左回転。壁蹴り・床蹴りあり）、Q（クイックターン）。最後に真下へ落とす。
// 14 段目に残っているぷよのマスは通れない。盤面の形（高さと 14 段目）だけで決まるので、それをキーに結果を使い回す。
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "field.hpp"

namespace puyo {

struct Operation {
    Move move;
    std::string keys;
    int frames;
};

// 操作に関係する盤面の形: 各列の高さ（1〜13 段目）と、14 段目に残っているぷよ
struct Shape {
    std::array<int, WIDTH> h{};
    uint8_t top = 0;  // bit (x-1): x 列目の 14 段目が埋まっている
};

Shape shape_of(const Field& f);
// 置ける場所ごとの最短の操作（all_moves() の順、置けない場所は含まない）
std::vector<Operation> plan_operations(const Shape& s);
// 置ける場所のビット集合（bit i = all_moves()[i]）
uint32_t reachable_mask(const Shape& s);
// 軸ぷよが入れる最も高い段（通は 14。PPT2 は 13 で、軸を 14 段目に上げる経路・置き方は届かない）
void set_max_axis_row(int row);
int max_axis_row();
// frame_exact.py と同じキー列の時間。操作終了まで（出現待ち・設置処理を含まない）。
// quick_turn は 3F、同じボタンの間だけ 1F 離す。低い盤面は経路探索を省く。
std::array<int, 22> measured_operation_frames(const Field& field, bool quick_drop = false);
uint32_t reachable_mask_slow(const Field& f);
// 12 段目以上にぷよのある列が無ければどこでも置ける（reachable_mask(Shape) の先頭の判定と同じ）
inline uint32_t reachable_mask(const Field& f) {
    if ((f.occupied() & Bits::rect(12, 13)).empty()) return (1u << 22) - 1;
    return reachable_mask_slow(f);
}
// all_moves() での添字（無効な手なら -1）。all_moves の順（x 昇順、rot 昇順、壁の外に出る手を除く）
inline int move_index(Move m) {
    static constexpr int8_t T[WIDTH + 2][4] = {{-1, -1, -1, -1}, {0, 1, 2, -1},    {3, 4, 5, 6},     {7, 8, 9, 10},
                                               {11, 12, 13, 14}, {15, 16, 17, 18}, {19, -1, 20, 21}, {-1, -1, -1, -1}};
    if (m.x < 1 || m.x > WIDTH || m.rot < 0 || m.rot > 3) return -1;
    return T[m.x][m.rot];
}

}  // namespace puyo
