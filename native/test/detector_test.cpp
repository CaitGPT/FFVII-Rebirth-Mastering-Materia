// Offline check of detector.hpp on real (decompressed) save files: detector_test <before.sav> <after.sav>
// Prints the masteries between the two saves as if they were read in one session, then runs fixed synthetic cases on
// the first file. Exit code 0 when every synthetic case passes.
#include <cstdio>
#include <fstream>
#include <iterator>
#include <vector>

#include "../src/detector.hpp"

using namespace MasteringMateria;

static bool Load(const char* path, Read& r, double wall)
{
    std::ifstream f(path, std::ios::binary);
    std::vector<uint8_t> b((std::istreambuf_iterator<char>(f)), {});
    if (b.size() < 0x10 + MateriaRecords + MaxCopies * MateriaSize) return false;
    Decode(b.data() + 0x10, wall, r);
    return true;
}

static int failures = 0;
static void Expect(bool ok, const char* what)
{
    std::printf("%s %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) ++failures;
}

int main(int argc, char** argv)
{
    if (argc < 3) { std::puts("usage: detector_test <before.sav> <after.sav>"); return 2; }
    static Read a, b;
    if (!Load(argv[1], a, 0) || !Load(argv[2], b, 0)) { std::puts("unreadable save"); return 2; }
    b.wall = double(b.clock - a.clock);   // as if read continuously
    for (const auto& m : Mastered(a, b))
        std::printf("mastered copy %d item %d %d -> %d owner %d\n", m.copy, m.item, m.from, m.to, m.owner);

    // Synthetic cases on the first save.
    static Read x, y;
    x = a; y = a;
    int assess = -1;
    for (int i = 0; i < MaxCopies; ++i) if (x.copies[i].id == ExpectedId(i) && x.copies[i].item == 12002) { assess = i; break; }
    Expect(assess >= 0, "the first save holds an Assess copy");
    if (assess < 0) return 1;
    y.wall = x.wall + 60; y.clock = x.clock + 60;
    y.copies[assess].level = 2; y.copies[assess].ap = 300;
    auto m = Mastered(x, y);
    Expect(m.size() == 1 && m[0].index == assess && m[0].from == 1 && m[0].to == 2, "Assess 1 -> 2 is one mastery");
    Expect(Mastered(y, y).empty(), "no change, no mastery");
    static Read z;
    z = y; z.clock = y.clock + 3600;   // a later save loaded: the clock jumps ahead of the wall clock
    z.wall = y.wall + 5;
    Read x2 = x; x2.wall = z.wall - 1; x2.clock = z.clock - 1;
    Expect(Mastered(x, z).empty(), "a load of a later save is not a mastery");
    Read back = y; back.clock = x.clock - 100; back.wall = y.wall + 1;
    Expect(Mastered(x, back).empty(), "the clock going back (an older save) is not a mastery");
    Read other = y; other.copies[assess].item = 12001;
    Expect(Mastered(x, other).empty(), "a different item in the record is not a mastery");
    int summon = -1;
    for (int i = 0; i < MaxCopies; ++i) if (x.copies[i].id == ExpectedId(i) && x.copies[i].item >= 14000) { summon = i; break; }
    if (summon >= 0) {
        Read s = x; s.wall = x.wall + 10; s.clock = x.clock + 10; s.copies[summon].level = 4;
        Expect(Mastered(x, s).empty(), "a summon reaching a higher level is left out");
    }
    Read heal = x; heal.wall = x.wall + 10; heal.clock = x.clock + 10;
    int h = -1;
    for (int i = 0; i < MaxCopies; ++i) if (x.copies[i].id == ExpectedId(i) && x.copies[i].item == 10001) { h = i; break; }
    if (h >= 0) {
        heal.copies[h].level = 3;
        Expect(Mastered(x, heal).empty(), "Healing 1 -> 3 (LvMax 4) is not a mastery");
        Read heal4 = heal; heal4.copies[h].level = 4; heal4.wall += 1; heal4.clock += 1;
        Expect(Mastered(heal, heal4).size() == 1, "Healing 3 -> 4 is a mastery");
    }
    Expect(FirstFree(x) > 0, "a free record exists");
    Expect(CountOf(x, 12002) >= 1, "CountOf finds Assess");
    std::printf("%d failure(s)\n", failures);
    return failures ? 1 : 0;
}
