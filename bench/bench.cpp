// 連鎖シミュレーションと「置ける手」の速さを測る。
// 盤面は meili-puyo（https://github.com/CSDotNET0211/meili-puyo）の `puyo-cli bench` と同じ作り方
// （xorshift の乱数で 256 盤面）なので、連鎖数と得点の合計をそのまま見比べられる。
#include <chrono>
#include <cstdio>
#include <string>
#include <vector>

#include "puyo/controller.hpp"
#include "puyo/field.hpp"

using namespace puyo;

static uint64_t next_random(uint64_t& s) {
    s ^= s << 13;
    s ^= s >> 7;
    s ^= s << 17;
    return s;
}

template <class F>
static double time_ns(size_t iterations, F&& body) {
    auto a = std::chrono::steady_clock::now();
    for (size_t i = 0; i < iterations; ++i) body(i);
    auto b = std::chrono::steady_clock::now();
    return std::chrono::duration<double, std::nano>(b - a).count() / static_cast<double>(iterations);
}

int main(int argc, char** argv) {
    const size_t iterations = argc > 1 ? std::stoull(argv[1]) : 5000000;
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
    const double sim_ns = time_ns(iterations, [&](size_t i) {
        Field f = boards[i & 255];
        const ChainResult c = f.resolve_chain();
        chains += static_cast<uint64_t>(c.chains);
        score += static_cast<uint64_t>(c.score);
    });
    std::printf("backend=%s iterations=%zu\n", backend_name(), iterations);
    std::printf("simulation_ns=%.2f chains=%llu checksum=%llu\n", sim_ns, static_cast<unsigned long long>(chains),
                static_cast<unsigned long long>(score));

    // 置ける手（実際の操作で届く場所）のビット集合。連鎖が済んだ後の盤面で測る
    std::vector<Field> settled = boards;
    for (Field& f : settled) f.resolve_chain();
    uint64_t legal = 0;
    const double legal_ns = time_ns(iterations, [&](size_t i) {
        legal += static_cast<uint64_t>(std::popcount(reachable_mask(settled[i & 255])));
    });
    std::printf("reachable_ns=%.2f checksum=%llu\n", legal_ns, static_cast<unsigned long long>(legal));
    return 0;
}
