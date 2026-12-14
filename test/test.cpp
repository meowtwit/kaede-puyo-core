// 小さな確かめ。失敗したら 1 を返す。
#include <cstdio>
#include <string>
#include <vector>

#include "puyo/controller.hpp"
#include "puyo/field.hpp"

using namespace puyo;

static int failures = 0;
#define CHECK(cond)                                                     \
    do {                                                                \
        if (!(cond)) {                                                  \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); \
            ++failures;                                                 \
        }                                                               \
    } while (0)

static uint64_t next_random(uint64_t& s) {
    s ^= s << 13;
    s ^= s >> 7;
    s ^= s << 17;
    return s;
}

int main() {
    // 4 個つながると消えて 40 点
    {
        Field f = Field::from_cols({"RRRR", "", "", "", "", ""});
        const ChainResult c = f.resolve_chain();
        CHECK(c.chains == 1);
        CHECK(c.score == 40);
        CHECK(f.is_empty());
    }
    // 3 個では消えない
    {
        Field f = Field::from_cols({"RRR", "", "", "", "", ""});
        CHECK(f.resolve_chain().chains == 0);
        CHECK(f.count() == 3);
    }
    // 2 連鎖: 赤が消えると上の緑が落ちて 4 個そろう。40 + 40 × 8 = 360
    {
        Field f = Field::from_cols({"GRRRRG", "GG", "", "", "", ""});
        const ChainResult c = f.resolve_chain();
        CHECK(c.chains == 2);
        CHECK(c.score == 360);
        CHECK(f.is_empty());
    }
    // 隣のおじゃまは一緒に消える
    {
        Field f = Field::from_cols({"RRRR", "O", "", "", "", ""});
        CHECK(f.resolve_chain().chains == 1);
        CHECK(f.is_empty());
    }
    // 13 段目のぷよは連鎖に入らない（12 段目までが見える範囲）
    {
        Field f = Field::from_cols({"OOOOOOOOOOOOR", "OOOOOOOOOOOOR", "OOOOOOOOOOOOR", "OOOOOOOOOOOOR", "", ""});
        CHECK(f.resolve_chain().chains == 0);
    }
    // 置いて連鎖
    {
        Field f = Field::from_cols({"RR", "", "", "", "", ""});
        const SimResult s = simulate(f, Pair::parse("RR"), Move{1, 0});
        CHECK(s.chain.chains == 1);
        CHECK(s.field.is_empty());
    }
    // 空の盤面はどこでも置ける（22 通り）
    CHECK(legal_moves(Field(), Pair::parse("RG")).size() == 22);
    CHECK(legal_moves(Field(), Pair::parse("RR")).size() == 11);

    // 乱数の 256 盤面 × 20,000 周の合計。別の実装（meili-puyo の bench、500 万回）と同じ値になることを確かめてある
    {
        std::vector<Field> boards;
        uint64_t r = 0x9e3779b97f4a7c15ull;
        for (int i = 0; i < 256; ++i) {
            std::vector<std::string> cols(6);
            for (int x = 0; x < 6; ++x) {
                const int h = static_cast<int>(next_random(r) % 14);
                for (int y = 0; y < h; ++y) cols[x] += "ORGBY"[next_random(r) % 5];
            }
            boards.push_back(Field::from_cols(cols));
        }
        uint64_t chains = 0, score = 0;
        for (size_t i = 0; i < 5000000; ++i) {
            Field f = boards[i & 255];
            const ChainResult c = f.resolve_chain();
            chains += static_cast<uint64_t>(c.chains);
            score += static_cast<uint64_t>(c.score);
        }
        CHECK(chains == 3945318ull);
        CHECK(score == 1354493700ull);
    }

    if (failures == 0) std::printf("all tests passed (backend=%s)\n", backend_name());
    return failures ? 1 : 0;
}
