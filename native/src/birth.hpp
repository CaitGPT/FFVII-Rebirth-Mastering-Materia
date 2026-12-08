// Mastering Materia: adding the new copy and showing the notice, on the game thread.
//
// The watcher thread queues a mastery (detector.hpp). The queue is served from a ProcessEvent pre-callback, only on the
// game thread (game_thread.hpp) and only at a frame-level safe point (a Blueprint ReceiveTick or a camera modifier's
// BlueprintModifyCamera, as Junon Colosseum's helper does), one birth per frame:
//   1. the record is read again: same copy, same item, still at LvMax;
//   2. MateriaFreeCount() must be above 0 and the player must hold fewer than Item.MaxCount (99) of that Materia; else
//      the game's own "Unable to obtain <Materia>." line is shown instead (the original gave no copy when full either);
//   3. the game's own AddItemByKeyCount(FName key, 1) adds the copy: the path chests, shops and rewards use;
//   4. the new record is found (one more copy of the item, level 1 unless the Game Booster makes new Materia mastered);
//   5. two lines in the game's own message log (EndMenuAPI.AddMessageLog_AnyThread, the item's own icon from
//      GetItemMessageLogIconKind): "Mastered <Materia>." then "<Materia> is born." (owner, 2026-12-06), in the game's
//      text language (lang.hpp), with the Materia's own name from the game's text table (EndMenuAPI.GetString). When no
//      copy can be added, the second line is the game's own "Unable to obtain <Materia>.". Both lines are sent one
//      after the other once the copy is in, so no line of the game's can come between them.
#pragma once

#include <Windows.h>
#include <Mod/CppUserModBase.hpp>
#include <Unreal/UObject.hpp>
#include <Unreal/UObjectGlobals.hpp>
#include <Unreal/UFunction.hpp>
#include <Unreal/FProperty.hpp>
#include <Unreal/FString.hpp>
#include <Unreal/NameTypes.hpp>
#include <Unreal/Hooks.hpp>

#include <algorithm>
#include <cstdio>
#include <atomic>
#include <deque>
#include <functional>
#include <mutex>
#include <string>
#include <vector>

#include "detector.hpp"
#include "game_thread.hpp"
#include "lang.hpp"
#include "sites.hpp"

namespace MasteringMateria::Birth
{
    using namespace RC::Unreal;
    static_assert(sizeof(FName) == 8, "the game takes an 8-byte FName key");

    inline std::function<void(const std::string&)> log;
    inline std::mutex mutex;
    inline std::deque<Mastery> queue;
    inline std::atomic<int> pending{0};
    inline std::atomic<uint64_t> births{0};
    inline std::atomic<bool> test_full{false};   // TEST ONLY (dev.txt + full.txt): act as if no Materia record were free

    inline std::string Narrow(const wchar_t* w)
    {
        std::string s;
        if (!w) return s;
        const int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr);
        if (n > 1) { s.resize(size_t(n - 1)); WideCharToMultiByte(CP_UTF8, 0, w, -1, s.data(), n, nullptr, nullptr); }
        return s;
    }
    inline std::wstring Wide(const char* a) { std::wstring w; while (*a) w.push_back(wchar_t(*a++)); return w; }

    inline void Queue(const Mastery& m, const Read&)
    {
        std::lock_guard guard(mutex);
        for (const auto& q : queue) if (q.copy == m.copy) return;
        queue.push_back(m);
        pending = int(queue.size());
    }
    inline void Clear()
    {
        std::lock_guard guard(mutex);
        if (!queue.empty() && log) log("queue cleared (" + std::to_string(queue.size()) + ") by a load");
        queue.clear();
        pending = 0;
    }

    // ---- Reflected calls on EndMenuAPI (parameter blocks built from reflection, as Junon Colosseum's helper does) ----
    struct Call
    {
        UFunction* fn{};
        std::vector<uint8_t> bytes;
        std::vector<FProperty*> fields;
        explicit Call(UFunction* f) : fn(f)
        {
            if (!fn) return;
            bytes.assign(fn->GetPropertiesSize(), 0);
            for (FProperty* p : fn->ForEachProperty()) {
                if (!p->HasAnyPropertyFlags(CPF_Parm)) continue;
                if (p->GetOffset_Internal() < 0 || p->GetOffset_Internal() + p->GetElementSize() > int(bytes.size())) { fn = nullptr; return; }
                p->InitializeValue_InContainer(bytes.data());
                fields.push_back(p);
            }
        }
        ~Call() { for (auto it = fields.rbegin(); it != fields.rend(); ++it) (*it)->DestroyValue_InContainer(bytes.data()); }
        FProperty* Field(const wchar_t* name, int32_t size)
        {
            for (FProperty* p : fields) if (p->GetName() == name && p->GetElementSize() == size) return p;
            return nullptr;
        }
        template <class T> T* At(const wchar_t* name) { FProperty* p = Field(name, int32_t(sizeof(T))); return p ? p->ContainerPtrToValuePtr<T>(bytes.data()) : nullptr; }
        // The only input or the return value, by size, when a parameter's name isn't known for certain.
        template <class T> T* Only(bool ret)
        {
            FProperty* hit = nullptr;
            for (FProperty* p : fields) {
                if (p->HasAnyPropertyFlags(CPF_ReturnParm) != ret || p->GetElementSize() != int32_t(sizeof(T))) continue;
                if (hit) return nullptr;
                hit = p;
            }
            return hit ? hit->ContainerPtrToValuePtr<T>(bytes.data()) : nullptr;
        }
        std::string Shape() const
        {
            std::string s;
            for (FProperty* p : fields) s += Narrow(p->GetName().c_str()) + "@" + std::to_string(p->GetOffset_Internal()) + ":" + std::to_string(p->GetElementSize()) + (p->HasAnyPropertyFlags(CPF_ReturnParm) ? "r " : " ");
            return s;
        }
    };

    inline UObject* api = nullptr;
    inline UFunction *get_string = nullptr, *icon_kind = nullptr, *add_log = nullptr;
    inline bool Resolve()
    {
        if (api && get_string && icon_kind && add_log) return true;
        api = UObjectGlobals::StaticFindObject<UObject*>(nullptr, nullptr, STR("/Script/EndGame.Default__EndMenuAPI"));
        get_string = UObjectGlobals::StaticFindObject<UFunction*>(nullptr, nullptr, STR("/Script/EndGame.EndMenuAPI:GetString"));
        icon_kind = UObjectGlobals::StaticFindObject<UFunction*>(nullptr, nullptr, STR("/Script/EndGame.EndMenuAPI:GetItemMessageLogIconKind"));
        add_log = UObjectGlobals::StaticFindObject<UFunction*>(nullptr, nullptr, STR("/Script/EndGame.EndMenuAPI:AddMessageLog_AnyThread"));
        const bool ok = api && get_string && icon_kind && add_log;
        if (ok && log) {
            log("EndMenuAPI GetString: " + Call(get_string).Shape());
            log("EndMenuAPI GetItemMessageLogIconKind: " + Call(icon_kind).Shape());
            log("EndMenuAPI AddMessageLog_AnyThread: " + Call(add_log).Shape());
        }
        return ok;
    }

    inline std::wstring GameText(const std::wstring& id)
    {
        Call c(get_string);
        auto* in = c.Only<FString>(false);
        auto* out = c.Only<FString>(true);
        if (!c.fn || !in || !out) return {};
        *in = FString(id.c_str());
        api->ProcessEvent(c.fn, c.bytes.data());
        const wchar_t* w = out->GetCharArray();
        return w ? std::wstring(w) : std::wstring();
    }
    inline int IconFor(const FName& key)
    {
        Call c(icon_kind);
        auto* in = c.Only<FName>(false);
        auto* out = c.Only<uint8_t>(true);
        if (!c.fn || !in || !out) return -1;
        *in = key;
        api->ProcessEvent(c.fn, c.bytes.data());
        return *out;
    }
    inline bool AddLog(uint8_t icon, const std::wstring& text, uint8_t option)
    {
        Call c(add_log);
        auto* i = c.At<uint8_t>(STR("Icon"));
        auto* m = c.At<FString>(STR("Message"));
        auto* e = c.At<uint8_t>(STR("Effect"));
        auto* col = c.At<uint8_t>(STR("Color"));
        auto* o = c.At<uint8_t>(STR("Option"));
        if (!c.fn || !i || !m || !e || !col || !o) return false;
        *i = icon; *m = FString(text.c_str()); *e = 0; *col = 0; *o = option;   // the game's own calls pass 0, 0, 0
        api->ProcessEvent(c.fn, c.bytes.data());
        return true;
    }
    // "Obtained <n-objects=0>." -> "Obtained Assess Materia.": the first <...=0> tag takes the item's name.
    inline std::wstring Fill(const std::wstring& pattern, const std::wstring& name)
    {
        const size_t open = pattern.find(L'<');
        const size_t close = open == std::wstring::npos ? open : pattern.find(L'>', open);
        if (close == std::wstring::npos || pattern.find(L"=0", open) > close) return pattern.empty() ? name : pattern + L" " + name;
        return pattern.substr(0, open) + name + pattern.substr(close + 1);
    }
    // The game's text language, from its own text for one key (lang.hpp).
    inline const Lang::Lines& Language()
    {
        const std::wstring probe = GameText(L"$level_sys_treasure_not_get_materia");
        const Lang::Lines& l = Lang::For(probe.c_str());
        static unsigned long long told = 0;
        const unsigned long long h = Lang::Hash(probe.c_str());
        if (h != told && log) {
            told = h;
            char hex[24];
            std::snprintf(hex, sizeof(hex), "%016llx", h);
            log(std::string("text language: ") + (l.probe == h ? l.code : "not recognised, lines in English") + " (probe " + hex + ")");
        }
        return l;
    }
    enum class Line { Mastered, Born, Refused };
    // One line of the notice. Mastered and Born are ours, in the game's language; Refused is the game's own line.
    inline void Notice(const MateriaRow& row, const FName& key, Line line)
    {
        if (!Resolve()) { if (log) log("notice: EndMenuAPI functions not found"); return; }
        const std::wstring name = GameText(L"$Item_" + Wide(row.name));
        const std::wstring shown = name.empty() ? Wide(row.name) : name;
        const Lang::Lines& lang = Language();
        const std::wstring pattern = line == Line::Mastered ? lang.mastered : line == Line::Born ? lang.born
                                                                             : GameText(L"$level_sys_treasure_not_get_materia");
        const std::wstring text = Fill(pattern, shown);
        int icon = IconFor(key);
        if (icon <= 0) icon = 9;   // EEndMenuIconKind::Materia
        const bool ok = AddLog(uint8_t(icon), text, line == Line::Refused ? 2 : 0);   // 2: EEndMenuLogOptionFlags::InventoryFull
        if (log) log(std::string("notice ") + (ok ? "shown" : "failed") + " (" + lang.code + "): icon " + std::to_string(icon) + " \"" + Narrow(text.c_str()) + "\"");
    }

    inline int32_t I32At(const uint8_t* p) { int32_t v{}; __try { memcpy(&v, p, 4); } __except (1) { v = INT32_MIN; } return v; }
    inline uint8_t U8At(const uint8_t* p) { uint8_t v{}; __try { v = *p; } __except (1) { v = 0xFF; } return v; }
    inline int Count(const uint8_t* save, int32_t item, std::vector<int>* indices = nullptr)
    {
        int n = 0;
        for (int i = 0; i < MaxCopies; ++i) {
            const uint8_t* at = save + MateriaRecords + size_t(i) * MateriaSize;
            if (I32At(at) == ExpectedId(i) && I32At(at + ItemAt) == item) { ++n; if (indices) indices->push_back(i); }
        }
        return n;
    }

    // One queued mastery, on the game thread.
    inline void Serve(const Mastery& m)
    {
        const MateriaRow* row = FindMateria(m.item);
        uint8_t* save = Sites::Save();
        if (!row || !save) { if (log) log("birth skipped: no save or unknown item"); return; }
        const uint8_t* rec = save + MateriaRecords + size_t(m.index) * MateriaSize;
        if (I32At(rec) != m.copy || I32At(rec + ItemAt) != m.item || U8At(rec + LevelAt) < row->lv_max) {
            if (log) log("birth skipped: copy " + std::to_string(m.copy) + " changed before it was served");
            return;
        }
        const FName key(Wide(row->name).c_str(), FNAME_Find);
        if (key.GetComparisonIndex() == 0) { if (log) log(std::string("birth skipped: no name ") + row->name + " in the game"); return; }
        std::vector<int> before_idx;
        const int before = Count(save, m.item, &before_idx);
        // Streamlined Progression's Max Materia Levels raises every Materia to its top level when it is switched on;
        // those are not masteries earned in play, so no copy is born while it is on.
        if (Sites::MaxMateriaLevelsOn()) {
            if (log) log("birth skipped: Max Materia Levels (Streamlined Progression) is on; copy " + std::to_string(m.copy));
            return;
        }
        // The mastery is real from here on. Both lines go out together, after the copy is added: in turn 2 (French) the
        // game's own pending lines (the level-up line, a fight reward) landed between "Mastered" and "is born" when the
        // copy was added between the two lines, so nothing of the game's runs between them now.
        const bool pretend_full = test_full.load();
        const int free = pretend_full ? 0 : Sites::FreeMateria();
        if (pretend_full && log) log("TEST full.txt: treating the Materia inventory as full");
        if (free <= 0 || before >= 99) {
            if (log) log("birth refused: free records " + std::to_string(free) + ", holding " + std::to_string(before) + " of " + row->name);
            Notice(*row, key, Line::Mastered);
            Notice(*row, key, Line::Refused);
            return;
        }
        if (!Sites::AddItem(&key, 1)) { if (log) log("birth failed: AddItemByKeyCount faulted"); Notice(*row, key, Line::Mastered); return; }
        std::vector<int> after_idx;
        const int after = Count(save, m.item, &after_idx);
        int fresh = -1;
        for (int i : after_idx) if (std::find(before_idx.begin(), before_idx.end(), i) == before_idx.end()) fresh = i;
        if (after != before + 1 || fresh < 0) {
            if (log) log("birth unverified: " + std::string(row->name) + " count " + std::to_string(before) + " -> " + std::to_string(after));
            Notice(*row, key, Line::Mastered);
            return;
        }
        const uint8_t* nrec = save + MateriaRecords + size_t(fresh) * MateriaSize;
        ++births;
        if (log) log("born: " + std::string(row->name) + " copy " + std::to_string(I32At(nrec)) + " level " +
                     std::to_string(U8At(nrec + LevelAt)) + " ap " + std::to_string(I32At(nrec + ApAt)) + " owner " +
                     std::to_string(U8At(nrec + OwnerAt)) + "; from copy " + std::to_string(m.copy) + "; " + row->name +
                     " copies " + std::to_string(before) + " -> " + std::to_string(after) + "; free records " + std::to_string(free));
        Notice(*row, key, Line::Mastered);
        Notice(*row, key, Line::Born);
    }

    // ---- The safe point (Junon Colosseum's SafePoint, reduced): ReceiveTick / BlueprintModifyCamera by name index ----
    inline uint32_t receive_tick = 0, modify_camera = 0;
    inline uint32_t NameIndex(UFunction* f) { return *reinterpret_cast<const uint32_t*>(reinterpret_cast<uintptr_t>(f) + 0x18); }
    inline ULONGLONG last_serve = 0;

    inline void Start(std::function<void(const std::string&)> l)
    {
        log = std::move(l);
        GameThread::Find(Sites::base);
        if (log) log("game thread check: " + GameThread::how);
        receive_tick = FName(STR("ReceiveTick"), FNAME_Find).GetComparisonIndex();
        modify_camera = FName(STR("BlueprintModifyCamera"), FNAME_Find).GetComparisonIndex();
        if (log) log("safe points: ReceiveTick " + std::to_string(receive_tick != 0) + ", BlueprintModifyCamera " + std::to_string(modify_camera != 0));
        Hook::RegisterProcessEventPreCallback([](UObject*, UFunction* function, void*) {
            if (pending.load(std::memory_order_relaxed) == 0 || !function) return;   // the hot path: one load
            const uint32_t n = NameIndex(function);
            if (!n || (n != receive_tick && n != modify_camera)) return;
            if (!GameThread::On()) return;
            const ULONGLONG now = GetTickCount64();
            if (now - last_serve < 16) return;   // at most one birth per frame
            Mastery m{};
            {
                std::lock_guard guard(mutex);
                if (queue.empty()) { pending = 0; return; }
                m = queue.front();
                queue.pop_front();
                pending = int(queue.size());
            }
            last_serve = now;
            try { Serve(m); } catch (...) { if (log) log("birth: exception"); }
        });
    }
}
