// ぷよぷよ通ルールのフィールド（Python の puyo/core.py と同じ仕様をビットボードで実装）。
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "bits.hpp"

namespace puyo {

constexpr int WIDTH = 6;
constexpr int HEIGHT = 13;          // 重力で詰まる段数（14 段目は落ちずに残る画面外）
constexpr int TOP_ROW = 14;
constexpr int VISIBLE_HEIGHT = 12;  // 連鎖判定に参加する段数

// 3 枚のビット面で表す色コード（色ぷよは bit2 が立つ）
enum Color : uint8_t { EMPTY = 0, OJAMA = 1, RED = 4, GREEN = 5, BLUE = 6, YELLOW = 7 };
constexpr std::array<Color, 4> NORMAL_COLORS = {RED, GREEN, BLUE, YELLOW};

inline bool is_normal(Color c) { return c >= RED; }
Color color_from_char(char c);  // R G B Y O .
char color_to_char(Color c);

struct Pair {
    Color axis, child;
    bool is_double() const { return axis == child; }
    static Pair parse(const std::string& s) { return {color_from_char(s.at(0)), color_from_char(s.at(1))}; }
};

// x: 軸ぷよの列 (1..6)、rot: 子ぷよの向き 0=上 1=右 2=下 3=左
struct Move {
    int8_t x = 0, rot = 0;
    int child_x() const { return x + (rot == 1 ? 1 : rot == 3 ? -1 : 0); }
    bool operator==(const Move& o) const { return x == o.x && rot == o.rot; }
};

// Python の ALL_MOVES / moves_for と同じ順序（x 昇順、rot 昇順）
const std::vector<Move>& all_moves();
const std::vector<Move>& double_moves();
inline const std::vector<Move>& moves_for(const Pair& p) { return p.is_double() ? double_moves() : all_moves(); }

struct ChainResult {
    int chains = 0;
    int score = 0;
    // 最後の 4 段の消えたぷよの数（16 bit ずつ、下位が最後の段。waste_tail 用、2026-10-04）
    uint64_t ring = 0;
};
// 段の記録 a（前）と b（後、nb 段）をつなぐ
inline uint64_t ring_cat(uint64_t a, uint64_t b, int nb) { return nb >= 4 ? b : ((a << (16 * nb)) | b); }
// 最後の k 段（k ≤ 4）で消えた数の和
inline int ring_tail(uint64_t r, int k) {
    int t = 0;
    for (int i = 0; i < k && i < 4; ++i) t += static_cast<int>((r >> (16 * i)) & 0xFFFF);
    return t;
}

class Field {
public:
    Field() = default;
    // 列ごとの文字列（下から、Python の Field.to_json() と同じ形式。14 段目は 13 文字目まで "." で埋めて 14 文字目）
    static Field from_cols(const std::vector<std::string>& cols);
    std::vector<std::string> to_cols() const;

    Bits occupied() const { return p_[0] | p_[1] | p_[2]; }
    Bits plane(Color c) const;
    Color get(int x, int y) const;
    // 1〜13 段目の高さ（14 段目は含まない）
    int height(int x) const { return std::popcount(occupied().lane(x) & 0x3FFEu); }
    bool top(int x) const { return occupied().test(x, TOP_ROW); }  // 14 段目にぷよが残っているか
    int count() const { return occupied().popcount(); }
    bool is_dead() const { return occupied().test(3, 12); }
    bool is_empty() const { return occupied().empty(); }
    bool operator==(const Field& o) const { return p_[0] == o.p_[0] && p_[1] == o.p_[1] && p_[2] == o.p_[2]; }
    uint64_t hash() const {
        uint64_t h = 0x9E3779B97F4A7C15ull;
        for (const Bits& b : p_) {
            h = (h ^ b.lo()) * 0xBF58476D1CE4E5B9ull;
            h = (h ^ b.hi()) * 0x94D049BB133111EBull;
        }
        return h ^ (h >> 31);
    }

    // 実際の操作（移動・回転・蹴り・クイックターン）でその位置まで運べるか（controller.hpp）
    bool is_reachable(Move m) const;
    // 置いて連鎖は起こさない。ちぎり段差を返す
    int place(const Pair& pair, Move m);
    void drop_n(int x, Color c, int k);  // drop(x, c) を k 回するのと同じ
    void drop(int x, Color c);  // 1 個落とす（13 段目まで埋まっていれば 14 段目へ。そこも埋まっていれば消える）
    bool connects4(int x, int y) const;
    // step_scores があれば、連鎖の段ごとの得点を先頭から max_steps 段まで書く（対テト）
    ChainResult resolve_chain(int* step_scores = nullptr, int max_steps = 0);
    // start_chains 連鎖目まで済んだ続きとして解く（連鎖ボーナスは start_chains + 1 連鎖目から）。返す chains は増えた分
    ChainResult resolve_chain_from(int start_chains);
    Bits bitplane(int i) const { return p_[i]; }
    // 1 連鎖目に消える色ぷよが g（1 色・1 つの連結）と分かっているときの resolve_chain（安定な盤面に起爆のぷよを置いた場合）。
    // 1 連鎖目の消える判定を省くだけで、結果は resolve_chain と同じ
    ChainResult resolve_chain_first(Bits g);
    // 連鎖の 1 段（chain_no 連鎖目）: 消えるものがあれば消して落とし、得点を score に足して true。無ければ何もせず false
    bool chain_once(int chain_no, int& score, int* erased = nullptr);
    // v6（11/17）: chain_once と同じ。消えたマス（消える前の位置）を e に返す
    bool chain_once_bits(int chain_no, int& score, Bits& e);
    // b のマスに色 c のぷよを置く（空きのマスであること）
    void put(Bits b, Color c) {
        if (c & 1) p_[0] = p_[0] | b;
        if (c & 2) p_[1] = p_[1] | b;
        if (c & 4) p_[2] = p_[2] | b;
    }
    // resolve_chain と同じ連鎖を起こし、消えたぷよの「連鎖の前の位置」を erased に返す（診断・使えないぷよの判定用、2026-10-03）
    ChainResult resolve_chain_track(Bits& erased);

private:
    void remove_and_fall(Bits erase);
    Bits p_[3];
};

// 非破壊で設置→連鎖。Python の simulate() と同じ
struct SimResult {
    Field field;
    ChainResult chain;
    int tear;
};
SimResult simulate(const Field& f, const Pair& pair, Move m);

std::vector<Move> legal_moves(const Field& f, const Pair& pair);

// n 個のおじゃまを決まった形で落とす（乱数を使わない）。1 回に max_drop 個まで、6 個ごとに 1 段、
// 端数は rest_mode = 1 なら 3・4・2・5・1・6 列の順に積む（窒息側に倒す）、0 なら落とさない。
// 打ち返し探索の窒息の判定（versus.cpp、counter_dead）と、組む探索の予告の降下（beam.cpp、sim_ojama）で共有する
inline void drop_ojama_fixed(Field& f, int n, int max_drop, int rest_mode) {
    n = n < max_drop ? n : max_drop;
    // 列ごとに独立なので、列ごとの個数をまとめて落とす（1 個ずつ drop するのと同じ結果）
    int k[WIDTH + 1];
    for (int x = 1; x <= WIDTH; ++x) k[x] = n / WIDTH;
    static const int order[WIDTH] = {3, 4, 2, 5, 1, 6};
    if (rest_mode == 1)
        for (int i = 0; i < n % WIDTH; ++i) ++k[order[i]];
    for (int x = 1; x <= WIDTH; ++x)
        if (k[x]) f.drop_n(x, OJAMA, k[x]);
}

}  // namespace puyo
