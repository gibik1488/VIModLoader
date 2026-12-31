#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>

namespace vp {

struct NameField { uint64_t at; uint32_t value; };

class TileName {
public:
    static constexpr int kCells = 2, kTold = 12, kMostTells = kCells + 1;
    enum Who : uint32_t { kNobody, kTheirs, kOurs };
    struct Game {
        uint64_t (*room)(uint64_t p, uint64_t near, uint64_t* from);
        bool (*home)(uint64_t field);
        bool (*label)(uint32_t label);
        bool (*tile)(uint64_t at);
    };

    void focus(Who who, uint32_t label) {
        who_ = label ? who : kNobody, label_ = label;
        fields_ = told_ = peeks_ = fixes_ = 0;
        fresh_ = false;
    }
    Who who() const { return who_; }
    void home_field(uint64_t field) { home_ = field; }

    int field(const Game& game, uint64_t cell, uint64_t tell[kMostTells]) {
        uint64_t from = 0;
        if (who_ == kNobody || cell % 4 || !game.room(cell, 0, &from)) return byte_field(game, cell, tell);
        if (told_ < kTold) list_[told_++] = {cell, get<uint32_t>(cell)};
        fields_++;
        if (who_ == kTheirs) return learn(game, cell), 0;
        return fix(game, cell, tell);
    }
    bool settled(char* out, size_t cap) {
        if (who_ == kNobody || ++peeks_ != kSettled || said_[who_ - 1]) return false;
        said_[who_ - 1] = true;
        int n = snprintf(out, cap, "movil: nombre de la casilla %s: %s, %u campos:", who_ == kTheirs ? "del juego" : "nuestra",
                         who_ == kTheirs ? (!fresh_ ? "no visto" : cells_[0].beside ? "visto al lado" : "visto") : fixes_ ? "puesto" : "sin poner", fields_);
        for (int i = 0; i < told_ && n > 0 && static_cast<size_t>(n) + 32 < cap; i++)
            n += snprintf(out + n, cap - static_cast<size_t>(n), " %lld=%u", static_cast<long long>(list_[i].at - home_), list_[i].value);
        return true;
    }

private:
    static constexpr uint32_t kSettled = 12, kMostFixes = 32;
    static constexpr uint64_t kNear = 512;
    struct Cell { uint64_t at; int64_t from_home; bool by_home, beside; uint8_t seen[2 * kNear]; bool known[2 * kNear]; };

    template <typename T> static T get(uint64_t p) { T v; memcpy(&v, reinterpret_cast<const void*>(p), sizeof v); return v; }
    template <typename T> static void put(uint64_t p, T v) { memcpy(reinterpret_cast<void*>(p), &v, sizeof v); }

    int byte_field(const Game& game, uint64_t cell, uint64_t* tell) {
        uint64_t from = 0;
        if (who_ == kNobody || !(cell % 4) || !game.room(cell & ~uint64_t{3}, 0, &from)) return 0;
        if (told_ < kTold) list_[told_++] = {cell, get<uint8_t>(cell)};
        fields_++;
        if (who_ == kTheirs) return learn(game, 0), 0;
        return fix(game, cell, tell);
    }
    void learn(const Game& game, uint64_t cell) {
        if (cell && get<uint32_t>(cell) == label_) {
            if (!fresh_ || cells_[0].beside) count_ = 0;
            add(game, cell, false);
        } else if (cell && !fresh_) {
            uint64_t from = 0;
            const uint64_t n = game.room(cell, kNear, &from);
            for (uint64_t p = (from + 3) & ~uint64_t{3}; p + 4 <= from + n; p += 4) {
                if (get<uint32_t>(p) != label_ || game.tile(p)) continue;
                if (!fresh_) count_ = 0;
                add(game, p, true);
            }
        }
        for (int i = 0; fresh_ && i < count_; i++) remember(game, cells_[i]);
    }
    void add(const Game& game, uint64_t at, bool beside) {
        fresh_ = true;
        for (int i = 0; i < count_; i++) if (cells_[i].at == at) return;
        if (count_ == kCells) return;
        Cell& c = cells_[count_++];
        c.at = at, c.from_home = static_cast<int64_t>(at - home_), c.by_home = game.home(home_), c.beside = beside;
    }
    static void remember(const Game& game, Cell& c) {
        uint64_t from = 0;
        const uint64_t n = game.room(c.at, kNear, &from);
        memset(c.known, 0, sizeof c.known);
        const uint64_t skip = from - (c.at - kNear);
        if (!n || skip + n > sizeof c.seen) return;
        memcpy(c.seen + skip, reinterpret_cast<const void*>(from), n);
        memset(c.known + skip, 1, n);
    }
    static bool still(const Game& game, uint64_t at, uint64_t cell) {
        uint64_t from = 0;
        const uint64_t off = cell - at + kNear;
        return at % 4 == 0 && off < 2 * kNear && game.room(at, 0, &from) && (at == cell || game.label(get<uint32_t>(at)));
    }
    int fix(const Game& game, uint64_t cell, uint64_t* tell) {
        if (fixes_ >= kMostFixes) return 0;
        int n = 0;
        bool cell_told = false, tell_cell = false;
        const bool home = count_ && cells_[0].by_home && game.home(home_);
        for (int i = 0; i < count_; i++) {
            Cell& c = cells_[i];
            const uint64_t moved = home_ + static_cast<uint64_t>(c.from_home);
            uint64_t from = 0;
            const bool there = home && c.by_home && moved % 4 == 0 && cell - moved + kNear < 2 * kNear && game.room(moved, 0, &from);
            if (there) c.at = moved;
            else if (!still(game, c.at, cell)) continue;
            if (get<uint32_t>(c.at) != label_) put(c.at, label_), tell[n++] = c.at, tell_cell = tell_cell || (c.beside && c.at != cell);
            const uint64_t k = cell - c.at + kNear;
            if (cell_told || (k >= kNear && k < kNear + 4) || !c.known[k]) continue;
            const uint8_t now = get<uint8_t>(cell), was = c.seen[k];
            if (now > 1 || was > 1 || now == was) continue;
            cell_told = true;
            put(cell, was), tell[n++] = cell;
        }
        if (tell_cell && !cell_told) tell[n++] = cell;
        fixes_ += n != 0;
        return n;
    }

    Who who_ = kNobody;
    uint32_t label_ = 0, fields_ = 0, peeks_ = 0, fixes_ = 0;
    int told_ = 0, count_ = 0;
    bool fresh_ = false, said_[2] = {};
    uint64_t home_ = 0;
    NameField list_[kTold] = {};
    Cell cells_[kCells] = {};
};

}
