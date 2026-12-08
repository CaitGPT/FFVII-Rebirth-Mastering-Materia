// Mastering Materia: when a Materia reaches its top level, a new level-1 copy of it is added to the inventory, as in
// the 1997 original (CaitGPT/FFVII-Modding#879).
//
// A UE4SS C++ mod for UE4SS 3.0.1 on FINAL FANTASY VII REBIRTH 1.005 (Epic or Steam). It reads the Materia records of the
// game's resident save block (found through the game's own accessor), notices a copy whose level has just reached its
// Materia's LvMax (detector.hpp), and adds the new copy (birth.hpp). Every game function it calls is found by a byte
// pattern that must match exactly once (sites.hpp); otherwise the mod stays off and says why in MasteringMateria.log.
//
// TEST ONLY (dev.txt beside the mod): a file preset.txt with lines "<copy id> <ap>" sets those copies' AP once, so a
// game test can master a Materia in one fight; a file full.txt makes the mod act as if the Materia inventory were full,
// to show the refusal. Never in a release.
#include <Windows.h>
#include <Mod/CppUserModBase.hpp>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include "detector.hpp"
#include "sites.hpp"
#include "birth.hpp"

namespace MasteringMateria
{
    // ---- Log (MasteringMateria.log beside the mod; the first 2 MB of a session) ----
    std::mutex log_mutex;
    std::filesystem::path mod_dir;
    void Log(const std::string& line)
    {
        std::lock_guard guard(log_mutex);
        static size_t written = 0;
        if (written > 2u << 20) return;
        SYSTEMTIME t;
        GetSystemTime(&t);
        char stamp[32];
        std::snprintf(stamp, sizeof(stamp), "%02d:%02d:%02d.%03dZ ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
        std::ofstream f(mod_dir / "MasteringMateria.log", std::ios::app);
        f << stamp << line << "\n";
        written += line.size() + 14;
    }

    double Now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

    // ---- Reading the save block ----
    constexpr size_t ReadSpan = MateriaRecords + size_t(MaxCopies) * MateriaSize;
    bool CopyGuarded(void* dst, const void* src, size_t n) { __try { memcpy(dst, src, n); return true; } __except (1) { return false; } }
    bool Store32(uint8_t* at, int32_t v) { __try { *reinterpret_cast<int32_t*>(at) = v; return true; } __except (1) { return false; } }

    bool ReadNow(std::vector<uint8_t>& buf, Read& r)
    {
        uint8_t* save = Sites::Save();
        if (!save) return false;
        buf.resize(ReadSpan);
        if (!CopyGuarded(buf.data(), save, ReadSpan)) return false;
        Decode(buf.data(), Now(), r);
        return true;
    }

    // ---- TEST ONLY: preset.txt sets AP on named copies (dev.txt must exist) ----
    void Preset()
    {
        const auto file = mod_dir / "preset.txt";
        if (!std::filesystem::exists(mod_dir / "dev.txt") || !std::filesystem::exists(file)) return;
        std::ifstream in(file);
        std::string line;
        uint8_t* save = Sites::Save();
        while (std::getline(in, line)) {
            std::istringstream s(line);
            int32_t copy{}, ap{};
            if (!(s >> copy >> ap) || copy < CopyBase || copy >= CopyBase + PartSize || ap < 0) continue;   // part 0 only
            if (!save) { Log("TEST preset: no save loaded"); break; }
            uint8_t* at = save + MateriaRecords + size_t(copy - CopyBase) * MateriaSize;
            int32_t id{}, old{};
            CopyGuarded(&id, at, 4);
            CopyGuarded(&old, at + ApAt, 4);
            if (id != copy) { Log("TEST preset: copy " + std::to_string(copy) + " not in the save"); continue; }
            Store32(at + ApAt, ap);
            Log("TEST preset " + std::to_string(copy) + " " + std::to_string(old) + " -> " + std::to_string(ap));
        }
        in.close();
        std::error_code ec;
        std::filesystem::rename(file, mod_dir / "preset.done", ec);
    }

    // ---- The watcher: one read every 250 ms on its own thread (about 130 KB copied; no game call but the accessor) ----
    std::atomic<bool> stop{false};
    void Watch()
    {
        std::vector<uint8_t> buf;
        static Read before, after;
        bool had = false;
        for (uint64_t n = 0; !stop; ++n) {
            std::this_thread::sleep_for(std::chrono::milliseconds(250));
            if (n % 4 == 0) {
                Preset();
                const bool full = std::filesystem::exists(mod_dir / "dev.txt") && std::filesystem::exists(mod_dir / "full.txt");
                if (full != Birth::test_full.exchange(full)) Log(std::string("TEST full.txt ") + (full ? "present" : "gone"));
            }
            if (!ReadNow(buf, after)) { if (had) { Log("save block gone (title or loading)"); Birth::Clear(); } had = false; before.valid = false; continue; }
            if (!had) {
                had = true;
                int used = 0;
                for (const auto& c : after.copies) used += c.id >= CopyBase && c.item > 0;
                Log("baseline: " + std::to_string(used) + " copies, play clock " + std::to_string(after.clock));
            } else if (before.valid) {
                const double played = double(after.clock - before.clock), waited = after.wall - before.wall;
                if (played < 0 || played > waited + 3.0)
                {
                    Log("play clock jumped " + std::to_string(played) + " s in " + std::to_string(waited) + " s: a load; new baseline");
                    Birth::Clear();
                }
                for (const auto& m : Mastered(before, after)) {
                    const MateriaRow* row = FindMateria(m.item);
                    Log("mastered copy " + std::to_string(m.copy) + " " + (row ? row->name : "?") + " level " +
                        std::to_string(m.from) + " -> " + std::to_string(m.to) + " owner " + std::to_string(m.owner) +
                        " ap " + std::to_string(after.copies[m.index].ap));
                    Birth::Queue(m, after);
                }
            }
            before = after;
        }
    }

    class Mod : public RC::CppUserModBase
    {
    public:
        Mod()
        {
            ModName = STR("MasteringMateria");
            ModVersion = STR("1.0.0");
            ModAuthors = STR("CaitGPT");
            ModDescription = STR("Mastering Materia: a mastered Materia gives birth to a new level-1 copy, as in the original");
            wchar_t path[MAX_PATH]{};
            HMODULE self{};
            GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                               reinterpret_cast<LPCWSTR>(&Log), &self);
            GetModuleFileNameW(self, path, MAX_PATH);
            mod_dir = std::filesystem::path(path).parent_path().parent_path();   // ...\MasteringMateria\dlls\main.dll
        }
        ~Mod() override { stop = true; }

        void on_unreal_init() override
        {
            Log("start: Mastering Materia 1.0.0");
            const std::string why = Sites::Check();
            Log("functions: " + Sites::Build() + (why.empty() ? "" : " - " + why));
            if (!why.empty()) return;
            Birth::Start(Log);
            if (std::filesystem::exists(mod_dir / "dev.txt")) Log("TEST ONLY: dev.txt present, preset.txt is read");
            std::thread(Watch).detach();
        }
    };
}

#define MOD_EXPORT __declspec(dllexport)
extern "C"
{
    MOD_EXPORT RC::CppUserModBase* start_mod() { return new MasteringMateria::Mod(); }
    MOD_EXPORT void uninstall_mod(RC::CppUserModBase* mod) { delete mod; }
}
