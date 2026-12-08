// Mastering Materia: which Materia copies were just mastered, from two reads of the save block's Materia records.
// No UE4SS or Windows dependency, so native/test/detector_test.cpp checks it offline on real save files.
//
// A copy counts as mastered between two reads when it is the same copy (same record, same copy id, same item) in both,
// its Materia can give birth (levels by AP, LvMax > 1: materia_data.hpp), and its level went from below LvMax to LvMax.
// A save load replaces the whole block, so a read is only compared with the one before it when the play-time clock
// moved forward by no more than the wall time between the reads (plus slack); otherwise the new read becomes the
// baseline and nothing is reported. A load of a later save of the same game, where a copy is already mastered, is
// therefore never mistaken for a mastery.
#pragma once

#include <array>
#include <cstdint>
#include <cstring>
#include <vector>

#include "materia_data.hpp"

namespace MasteringMateria
{
    // ---- Save block layout (FFVII-Modding materia_memory.py / loadout_save.py; Materia Loadouts snapshot.hpp) ----
    constexpr size_t MateriaRecords = 0xBFA58, MateriaSize = 32, LevelAt = 0x10, OwnerAt = 0x11, ApAt = 8, ItemAt = 4;
    constexpr int32_t CopyBase = 600000, MaxCopies = 4096, PartSize = 1024, PartStride = 10000000;
    // The table is 4 parts of 1024 records (the game's init writes the part into +0x14). Record i's copy id, when used,
    // is part * 10,000,000 + 600000 + slot; a free record holds -1 (static RE notes, 2026-12-06).
    constexpr int32_t ExpectedId(int i) { return (i / PartSize) * PartStride + CopyBase + i % PartSize; }
    constexpr uint8_t NoOwner = 0x10;
    constexpr size_t PlayClockAt = 0x3C20;   // whole seconds of play, int64 (save files: file 0x3C30, e.g. 139140 in 01168da42a25)

    struct Copy { int32_t id; int32_t item; int32_t ap; uint8_t level; uint8_t owner; };

    struct Read
    {
        std::array<Copy, MaxCopies> copies{};
        int64_t clock{};     // play-time seconds from the save block
        double wall{};       // our own monotonic seconds when read
        bool valid{};
    };

    inline int32_t I32(const uint8_t* b, size_t at) { int32_t v; std::memcpy(&v, b + at, 4); return v; }

    // Fills r from a copy of the save block's first (MateriaRecords + 4096 * 32) bytes.
    inline void Decode(const uint8_t* block, double wall, Read& r)
    {
        for (int i = 0; i < MaxCopies; ++i) {
            const uint8_t* at = block + MateriaRecords + size_t(i) * MateriaSize;
            r.copies[i] = {I32(at, 0), I32(at, ItemAt), I32(at, ApAt), at[LevelAt], at[OwnerAt]};
        }
        std::memcpy(&r.clock, block + PlayClockAt, sizeof(int64_t));
        r.wall = wall;
        r.valid = true;
    }

    struct Mastery { int index; int32_t copy; int32_t item; uint8_t from; uint8_t to; uint8_t owner; };

    // Copies mastered between before and after; empty when the reads aren't comparable (see the file comment).
    // slack: seconds the play clock may run ahead of our wall clock between reads.
    inline std::vector<Mastery> Mastered(const Read& before, const Read& after, double slack = 3.0)
    {
        std::vector<Mastery> out;
        if (!before.valid || !after.valid) return out;
        const double played = double(after.clock - before.clock), waited = after.wall - before.wall;
        if (played < 0 || played > waited + slack) return out;   // a load (or an unreadable clock)
        for (int i = 0; i < MaxCopies; ++i) {
            const Copy& a = before.copies[i];
            const Copy& b = after.copies[i];
            if (b.id != ExpectedId(i) || a.id != b.id || a.item != b.item) continue;
            const MateriaRow* row = FindMateria(b.item);
            if (!row || !row->eligible) continue;
            if (a.level < row->lv_max && b.level >= row->lv_max)
                out.push_back({i, b.id, b.item, a.level, b.level, b.owner});
        }
        return out;
    }

    // The record a new copy would go into: the game's own add is preferred (it picks the slot itself); this is only for
    // checks and the offline test. A record of part 0 is free when its id isn't its expected id.
    inline int FirstFree(const Read& r)
    {
        for (int i = 0; i < PartSize; ++i) if (r.copies[i].id != ExpectedId(i)) return i;
        return -1;
    }

    // How many copies of an item the player holds (the game caps each Materia at Item.MaxCount, 99).
    inline int CountOf(const Read& r, int32_t item)
    {
        int n = 0;
        for (int i = 0; i < MaxCopies; ++i) if (r.copies[i].id == ExpectedId(i) && r.copies[i].item == item) ++n;
        return n;
    }
}
