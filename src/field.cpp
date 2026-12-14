#include "puyo/field.hpp"

#include "puyo/controller.hpp"

#include <algorithm>
#include <stdexcept>

namespace puyo {

namespace {

const int CHAIN_BONUS[] = {0, 8, 16, 32, 64, 96, 128, 160, 192, 224, 256, 288, 320, 352, 384, 416, 448, 480, 512};
const int COLOR_BONUS[] = {0, 0, 3, 6, 12, 24};

int chain_bonus(int chain) { return CHAIN_BONUS[(chain < 19 ? chain : 19) - 1]; }
int connection_bonus(int n) {
    if (n <= 4) return 0;
    if (n >= 11) return 10;
    return n - 3;  // 5→2, 6→3, ..., 10→7
}

const Bits VISIBLE = Bits::rect(1, VISIBLE_HEIGHT);

}  // namespace

Color color_from_char(char c) {
    switch (c) {
        case '.': return EMPTY;
        case 'R': case 'r': return RED;
        case 'G': case 'g': return GREEN;
        case 'B': case 'b': return BLUE;
        case 'Y': case 'y': return YELLOW;
        case 'O': case 'o': return OJAMA;
    }
    throw std::invalid_argument(std::string("bad color char: ") + c);
}

char color_to_char(Color c) {
    switch (c) {
        case EMPTY: return '.';
        case OJAMA: return 'O';
        case RED: return 'R';
        case GREEN: return 'G';
        case BLUE: return 'B';
        case YELLOW: return 'Y';
    }
    return '?';
}

const std::vector<Move>& all_moves() {
    static const std::vector<Move> moves = [] {
        std::vector<Move> v;
        for (int x = 1; x <= WIDTH; ++x)
            for (int r = 0; r < 4; ++r) {
                Move m{static_cast<int8_t>(x), static_cast<int8_t>(r)};
                if (m.child_x() >= 1 && m.child_x() <= WIDTH) v.push_back(m);
            }
        return v;
    }();
    return moves;
}

const std::vector<Move>& double_moves() {
    static const std::vector<Move> moves = [] {
        std::vector<Move> v;
        for (Move m : all_moves())
            if (m.rot <= 1) v.push_back(m);
        return v;
    }();
    return moves;
}

Field Field::from_cols(const std::vector<std::string>& cols) {
    if (cols.size() != WIDTH) throw std::invalid_argument("need 6 columns");
    Field f;
    for (int x = 1; x <= WIDTH; ++x) {
        const std::string& s = cols[x - 1];
        if (static_cast<int>(s.size()) > TOP_ROW) throw std::invalid_argument("column too tall");
        bool gap = false;
        for (int i = 0; i < static_cast<int>(s.size()); ++i) {
            Color c = color_from_char(s[i]);
            if (c == EMPTY) {  // "." は 14 段目の下の空きだけ
                gap = true;
                continue;
            }
            if (gap && i != TOP_ROW - 1) throw std::invalid_argument("empty inside column");
            Bits b = Bits::bit(x, i + 1);
            if (c & 1) f.p_[0] = f.p_[0] | b;
            if (c & 2) f.p_[1] = f.p_[1] | b;
            if (c & 4) f.p_[2] = f.p_[2] | b;
        }
    }
    return f;
}

std::vector<std::string> Field::to_cols() const {
    std::vector<std::string> out(WIDTH);
    for (int x = 1; x <= WIDTH; ++x) {
        int h = height(x);
        for (int y = 1; y <= h; ++y) out[x - 1].push_back(color_to_char(get(x, y)));
        if (top(x)) {
            out[x - 1].resize(HEIGHT, '.');
            out[x - 1].push_back(color_to_char(get(x, TOP_ROW)));
        }
    }
    return out;
}

Bits Field::plane(Color c) const {
    Bits r = (c & 1) ? p_[0] : Bits::rect(1, 15).andnot(p_[0]);
    r = r & ((c & 2) ? p_[1] : Bits::rect(1, 15).andnot(p_[1]));
    r = r & ((c & 4) ? p_[2] : Bits::rect(1, 15).andnot(p_[2]));
    return c == EMPTY ? Bits() : r;
}

Color Field::get(int x, int y) const {
    int c = (p_[0].test(x, y) ? 1 : 0) | (p_[1].test(x, y) ? 2 : 0) | (p_[2].test(x, y) ? 4 : 0);
    return static_cast<Color>(c);
}

void Field::drop(int x, Color c) {
    int h = height(x);
    int y = h + 1;
    if (h >= HEIGHT) {
        if (top(x)) return;  // 14 段目も埋まっていれば消える
        y = TOP_ROW;
    }
    Bits b = Bits::bit(x, y);
    if (c & 1) p_[0] = p_[0] | b;
    if (c & 2) p_[1] = p_[1] | b;
    if (c & 4) p_[2] = p_[2] | b;
}

void Field::drop_n(int x, Color c, int k) {
    const int h = height(x);
    const int fill = std::min(k, HEIGHT - h);  // 13 段目まで積める数
    uint32_t lane = fill > 0 ? (((1u << fill) - 1) << (h + 1)) : 0;
    if (k > fill && !top(x)) lane |= 1u << TOP_ROW;  // あふれたら 14 段目へ（埋まっていれば消える）
    if (!lane) return;
    uint16_t ln[8] = {};
    ln[x] = static_cast<uint16_t>(lane);
    put(Bits::from_lanes(ln), c);
}

bool Field::is_reachable(Move m) const {
    int i = move_index(m);
    return i >= 0 && ((reachable_mask(*this) >> i) & 1);
}

int Field::place(const Pair& pair, Move m) {
    if (m.rot == 2) {
        drop(m.x, pair.child);
        drop(m.x, pair.axis);
        return 0;
    }
    if (m.rot == 0) {
        drop(m.x, pair.axis);
        drop(m.x, pair.child);
        return 0;
    }
    int ha = height(m.x), hc = height(m.child_x());
    drop(m.x, pair.axis);
    drop(m.child_x(), pair.child);
    return ha > hc ? ha - hc : hc - ha;
}

bool Field::connects4(int x, int y) const {
    if (y < 1 || y > VISIBLE_HEIGHT) return false;
    Color c = get(x, y);
    if (!is_normal(c)) return false;
    // 連結が 4 個以上 ⇔ 3 歩以内に 4 個以上（4 個以上の連結は、このマスを含む 4 個の連結な部分を持ち、その 4 個は 3 歩以内）
    const Bits p = plane(c) & VISIBLE;
    Bits s = Bits::bit(x, y);
    s = (s | s.neighbors()) & p;
    s = (s | s.neighbors()) & p;
    s = (s | s.neighbors()) & p;
    return s.popcount() >= 4;
}

void Field::remove_and_fall(Bits erase) {
#if defined(PUYO_BMI2)
    // 64bit の PEXT/PDEP で半分（4 列）ずつ落とす（書籍 3.3.3）。1〜13 段目のうち消えないマス（空きを含む）を詰め、
    // 列 x の 1〜(13 − 消えた数) 段目へ置き直す。空きは常に積みの上にあるので、列ごとに詰めたのと同じ結果。14 段目はそのまま
    constexpr uint64_t RL = 0x3FFE3FFE3FFE0000ull, RH = 0x00003FFE3FFE3FFEull;  // 1〜13 段目（壁のレーン 0・7 を除く）
    constexpr uint64_t R14 = 0x4000400040004000ull;
    const uint64_t el = erase.lo(), eh = erase.hi();
    const uint64_t kl = RL & ~el, kh = RH & ~eh;
    uint64_t dl = 0, dh = 0;
    for (int i = 0; i < 4; ++i) {
        dl |= ((0x3FFEull >> std::popcount((el >> (16 * i)) & 0x3FFEull)) & 0x3FFEull) << (16 * i);
        dh |= ((0x3FFEull >> std::popcount((eh >> (16 * i)) & 0x3FFEull)) & 0x3FFEull) << (16 * i);
    }
    dl &= RL;
    dh &= RH;
    for (int i = 0; i < 3; ++i) {
        const uint64_t l = p_[i].lo(), h = p_[i].hi();
        p_[i] = Bits::from_u64(_pdep_u64(_pext_u64(l, kl), dl) | (l & R14), _pdep_u64(_pext_u64(h, kh), dh) | (h & R14));
    }
#else
    uint16_t occ[8], er[8], lanes[3][8];
    occupied().to_lanes(occ);
    erase.to_lanes(er);
    for (int i = 0; i < 3; ++i) p_[i].to_lanes(lanes[i]);
    for (int x = 1; x <= WIDTH; ++x) {
        if (!er[x]) continue;
        // 1〜13 段目だけを詰める。14 段目のぷよは落ちずにその場に残る
        uint32_t keep = occ[x] & ~er[x] & 0x3FFEu;
        for (int i = 0; i < 3; ++i)
            lanes[i][x] = static_cast<uint16_t>((pext16(lanes[i][x], keep) << 1) | (lanes[i][x] & 0x4000u));
    }
    for (int i = 0; i < 3; ++i) p_[i] = Bits::from_lanes(lanes[i]);
#endif
}

namespace {

// 盤面の 1 段分: 消えるぷよ（色ぷよ＋巻き込まれるおじゃま）を e に、得点を score に足す。消えなければ false
inline bool chain_step(const Bits p[3], int chain_no, Bits& e, int& score) {
    const Bits c2 = p[2] & VISIBLE;
    const Bits pr = c2.andnot(p[1]).andnot(p[0]), pg = (c2 & p[0]).andnot(p[1]);
    const Bits pb = (c2 & p[1]).andnot(p[0]), py = c2 & p[1] & p[0];
    const Bits2 q1(pr, pg), q2(pb, py);
    const Bits2 s1 = vanishing_seed(q1), s2 = vanishing_seed(q2);
    if ((s1 | s2).empty()) return false;
    const Bits2 v1 = (s1 | s1.neighbors()) & q1, v2 = (s2 | s2.neighbors()) & q2;
    const Bits vs[4] = {v1.first(), v1.second(), v2.first(), v2.second()};
    const Bits all = vs[0] | vs[1] | vs[2] | vs[3];
    int colors = 0, n_normal = 0, conn = 0;
    for (Bits v : vs) {
        if (v.empty()) continue;
        ++colors;
        int n = v.popcount();
        n_normal += n;
        if (n < 8) {  // 8 個未満なら連結は 1 つだけ
            conn += connection_bonus(n);
            continue;
        }
        for (Bits rest = v; !rest.empty();) {
            Bits g = rest.lowest().expand(rest);
            conn += connection_bonus(g.popcount());
            rest = rest.andnot(g);
        }
    }
    int bonus = chain_bonus(chain_no) + conn + COLOR_BONUS[colors];
    score += 10 * n_normal * (bonus > 1 ? bonus : 1);
    const Bits ojama = (p[0] & VISIBLE).andnot(p[1]).andnot(p[2]);
    e = all | (all.neighbors() & ojama);
    return true;
}

}  // namespace

ChainResult Field::resolve_chain(int* step_scores, int max_steps) {
    if (!step_scores) return resolve_chain_from(0);
    // 段ごとの得点を記録する版（対テトの 10/04 追加）。得点・連鎖数・ring は resolve_chain_from(0) と同じ
    ChainResult result;
    Bits e;
    int prev = 0;
    while (chain_step(p_, result.chains + 1, e, result.score)) {
        ++result.chains;
        if (result.chains <= max_steps) step_scores[result.chains - 1] = result.score - prev;
        prev = result.score;
        result.ring = (result.ring << 16) | static_cast<uint64_t>(e.popcount());
        remove_and_fall(e);
    }
    return result;
}

ChainResult Field::resolve_chain_first(Bits g) {
    const int n = g.popcount();
    const int bonus = connection_bonus(n);  // 1 連鎖目の連鎖ボーナス 0・1 色の色ボーナス 0
    ChainResult r;
    r.chains = 1;
    r.score = 10 * n * (bonus > 1 ? bonus : 1);
    const Bits ojama = (p_[0] & VISIBLE).andnot(p_[1]).andnot(p_[2]);
    const Bits e1 = g | (g.neighbors() & ojama);
    remove_and_fall(e1);
    const ChainResult rest = resolve_chain_from(1);
    r.ring = ring_cat(static_cast<uint64_t>(e1.popcount()), rest.ring, rest.chains);
    r.chains += rest.chains;
    r.score += rest.score;
    return r;
}

bool Field::chain_once(int chain_no, int& score, int* erased) {
    Bits e;
    if (!chain_step(p_, chain_no, e, score)) return false;
    if (erased) *erased = e.popcount();
    remove_and_fall(e);
    return true;
}

bool Field::chain_once_bits(int chain_no, int& score, Bits& e) {  // v6（11/17）
    e = Bits();
    if (!chain_step(p_, chain_no, e, score)) return false;
    remove_and_fall(e);
    return true;
}

ChainResult Field::resolve_chain_from(int start_chains) {
    ChainResult result;
    result.chains = start_chains;
    Bits e;
    while (chain_step(p_, result.chains + 1, e, result.score)) {
        ++result.chains;
        result.ring = (result.ring << 16) | static_cast<uint64_t>(e.popcount());
        remove_and_fall(e);
    }
    result.chains -= start_chains;
    return result;
}

ChainResult Field::resolve_chain_track(Bits& erased) {
    // 列ごとに、今の k 段目（1 始まり）のぷよが連鎖の前に何段目にいたか（1〜13 段目。14 段目は動かず消えない）
    int8_t orig[WIDTH + 1][14];
    int n[WIDTH + 1];
    {
        uint16_t occ[8];
        occupied().to_lanes(occ);
        for (int x = 1; x <= WIDTH; ++x) {
            n[x] = 0;
            for (int y = 1; y <= 13; ++y)
                if ((occ[x] >> y) & 1) orig[x][n[x]++] = static_cast<int8_t>(y);
        }
    }
    erased = Bits();
    ChainResult result;
    while (true) {
        Bits pr = plane(RED) & VISIBLE, pg = plane(GREEN) & VISIBLE;
        Bits pb = plane(BLUE) & VISIBLE, py = plane(YELLOW) & VISIBLE;
        Bits2 v1 = vanishing(Bits2(pr, pg));
        Bits2 v2 = vanishing(Bits2(pb, py));
        Bits vs[4] = {v1.first(), v1.second(), v2.first(), v2.second()};
        Bits all = vs[0] | vs[1] | vs[2] | vs[3];
        if (all.empty()) return result;

        ++result.chains;
        int colors = 0, n_normal = 0, conn = 0;
        for (Bits v : vs) {
            if (v.empty()) continue;
            ++colors;
            int k = v.popcount();
            n_normal += k;
            if (k < 8) {
                conn += connection_bonus(k);
                continue;
            }
            for (Bits rest = v; !rest.empty();) {
                Bits g = rest.lowest().expand(rest);
                conn += connection_bonus(g.popcount());
                rest = rest.andnot(g);
            }
        }
        int bonus = chain_bonus(result.chains) + conn + COLOR_BONUS[colors];
        result.score += 10 * n_normal * (bonus > 1 ? bonus : 1);

        Bits ojama = all.neighbors() & plane(OJAMA) & VISIBLE;
        const Bits e = all | ojama;
        for (int x = 1; x <= WIDTH; ++x) {  // 消えるぷよを列の並びから抜く（落下で順序は変わらない）
            int m = 0;
            for (int k = 0; k < n[x]; ++k) {
                if (e.test(x, k + 1)) {
                    if (orig[x][k] > 0) erased = erased | Bits::bit(x, orig[x][k]);
                } else {
                    orig[x][m++] = orig[x][k];
                }
            }
            n[x] = m;
        }
        remove_and_fall(e);
    }
}

SimResult simulate(const Field& f, const Pair& pair, Move m) {
    SimResult r{f, {}, 0};
    r.tear = r.field.place(pair, m);
    // 置いたぷよが 4 つ以上つながらなければ連鎖は起きない（Python 版と同じ判定）
    int x = m.x, cx = m.child_x();
    bool fires;
    if (x == cx) {
        int h = r.field.height(x);
        fires = r.field.connects4(x, h) || r.field.connects4(x, h - 1);
    } else {
        fires = r.field.connects4(x, r.field.height(x)) || r.field.connects4(cx, r.field.height(cx));
    }
    if (fires) r.chain = r.field.resolve_chain();
    return r;
}

std::vector<Move> legal_moves(const Field& f, const Pair& pair) {
    std::vector<Move> out;
    const uint32_t mask = reachable_mask(f);
    for (Move m : moves_for(pair))
        if ((mask >> move_index(m)) & 1) out.push_back(m);
    return out;
}

}  // namespace puyo
