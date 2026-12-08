// Mastering Materia: the game functions it calls, found in the running game by a byte pattern that matches exactly
// once in .text. No address table: displacements that differ between builds are ?? in the patterns. If any pattern
// matches nowhere or more than once, nothing is called and the mod stays off, naming the pattern in MasteringMateria.log.
// tools/check_patterns.py checks the patterns offline against game executables (Epic and Steam 1.005: one match each).
#pragma once

#include <Windows.h>
#include <cstdint>
#include <cstdio>
#include <string>

#include "scan.hpp"

namespace MasteringMateria::Sites
{
    struct Site { const char* name; const char* pattern; };

    constexpr Site Patterns[] = {
        // SaveData: the resident save block, or null while no save is loaded (xor ecx,ecx; cmp [ready],rcx; je; cmp
        // [kind],0xE; lea rax,[save]; cmovne rax,rcx; ret). Materia Loadouts uses the same function.
        {"SaveData", "33 C9 48 39 0D ?? ?? ?? ?? 74 13 83 3D ?? ?? ?? ?? 0E 48 8D 05 ?? ?? ?? ?? 48 0F 45 C1 C3 33 C0 C3"},
        // AddItemByKeyCount(const FName* key, int32 count): the game's generic item add (shops, chests and rewards end in
        // the same ItemMgrAddItem); for a Materia it writes a new copy record (level from AP 0, owner none) and fires
        // OnItemAdded. The pattern runs on into the next function to be unique.
        {"AddItemByKeyCount", "B8 28 00 00 00 E8 ?? ?? ?? ?? 48 2B E0 45 33 C0 48 83 C4 28 E9 ?? ?? ?? ?? CC CC CC B8 28 00 00 00 E8 ?? ?? ?? ?? 48 2B E0 48 8B 05"},
        // MateriaFreeCount(): free Materia records in the current part (0..1024); when it is 0 the game's add would delete
        // an unequipped Materia to make room, so Mastering Materia checks it first.
        {"MateriaFreeCount", "40 53 B8 20 00 00 00 E8 ?? ?? ?? ?? 48 2B E0 83 3D ?? ?? ?? ?? 0E 75 5F"},
        // MaxMateriaLevelsOn(): Streamlined Progression's "Max Materia Levels" switch (save option flag 7; the exe names
        // it EOptionCategory::GameBoosterMateriaLevelMax). The game's own item add reads it to give new copies the top
        // level's AP.
        {"MaxMateriaLevels", "B8 28 00 00 00 E8 ?? ?? ?? ?? 48 2B E0 E8 ?? ?? ?? ?? 48 85 C0 74 0E B2 07"},
    };
    constexpr size_t SiteCount = std::size(Patterns);
    enum SiteIndex { SaveData, AddItemByKeyCount, MateriaFreeCount, MaxMateriaLevels };

    inline uintptr_t base = 0;
    inline uintptr_t found[SiteCount]{};
    inline bool ready = false;
    inline std::string build = "unchecked";

    template <class F> F At(SiteIndex i) { return reinterpret_cast<F>(base + found[i]); }

    // The scan, guarded on its own (no objects to unwind here).
    inline uintptr_t Find(const char* pattern, int* count)
    {
        __try { return Scan::UniqueInText(base, pattern, count); } __except (1) { *count = -1; return 0; }
    }
    // Empty when every pattern matched once; otherwise why the mod stays off. `build` lists the addresses found.
    inline std::string Check()
    {
        base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
        std::string where, why;
        for (size_t i = 0; i < SiteCount; ++i) {
            int count = 0;
            const uintptr_t rva = Find(Patterns[i].pattern, &count);
            found[i] = rva;
            char line[96];
            std::snprintf(line, sizeof(line), "%s%s +0x%llx", where.empty() ? "" : ", ", Patterns[i].name, (unsigned long long)rva);
            where += line;
            if (!rva && why.empty())
                why = std::string(Patterns[i].name) + (count > 1 ? " matched more than once" : count < 0 ? " could not be scanned" : " was not found") +
                      " in this game build; Mastering Materia stays off";
        }
        ready = why.empty();
        build = where;
        return why;
    }
    inline const std::string& Build() { return build; }

    using SaveDataFn = uint8_t*(__fastcall*)();
    using AddItemFn = void(__fastcall*)(const void* key, int32_t count);
    using FreeCountFn = int32_t(__fastcall*)();
    using FlagFn = bool(__fastcall*)();
    // Game thread only.
    inline bool AddItem(const void* fname, int32_t count)
    {
        if (!ready) return false;
        __try { At<AddItemFn>(AddItemByKeyCount)(fname, count); return true; } __except (1) { return false; }
    }
    inline int32_t FreeMateria()
    {
        if (!ready) return -1;
        __try { return At<FreeCountFn>(MateriaFreeCount)(); } __except (1) { return -1; }
    }
    // True when the switch is on, or when it can't be read (then no copy is born).
    inline bool MaxMateriaLevelsOn()
    {
        if (!ready) return true;
        __try { return At<FlagFn>(MaxMateriaLevels)(); } __except (1) { return true; }
    }
    inline uint8_t* Save()
    {
        if (!ready) return nullptr;
        __try { return At<SaveDataFn>(SaveData)(); } __except (1) { return nullptr; }
    }
}
