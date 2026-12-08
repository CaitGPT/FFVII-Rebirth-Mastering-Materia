"""Build the Mastering Materia release zip from the built DLL. Prints its hash and contents.

    python tools/make_release.py <version> [--installed <game folder>]

The zip holds End/Binaries/Win64/ue4ss/Mods/MasteringMateria/dlls/main.dll, the player README
(build/release/README-in-zip.txt), the licence and the changelog. With --installed, the DLL must be identical to the one
installed in that game folder (the one tested), and no test file (dev.txt) may be packed.
"""
import hashlib, pathlib, sys, zipfile

ROOT = pathlib.Path(__file__).resolve().parent.parent
version = sys.argv[1]
dll = ROOT / "build" / "native" / "Release" / "main.dll"
sha = lambda p: hashlib.sha256(pathlib.Path(p).read_bytes()).hexdigest()
if "--installed" in sys.argv:
    game = pathlib.Path(sys.argv[sys.argv.index("--installed") + 1])
    installed = game / "End/Binaries/Win64/ue4ss/Mods/MasteringMateria/dlls/main.dll"
    if sha(installed) != sha(dll):
        raise SystemExit("main.dll differs from the installed, tested file: reinstall and retest first")
    print("main.dll matches the installed file")
if f'STR("{version}")'.encode() not in (ROOT / "native/src/dllmain.cpp").read_bytes():
    raise SystemExit(f"dllmain.cpp does not say version {version}")
out = ROOT / "build" / "release" / f"MasteringMateria-v{version}.zip"
readme = (ROOT / "build/release/README-in-zip.txt").read_text(encoding="utf-8").replace("\r\n", "\n").replace("\n", "\r\n")
with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as z:
    z.write(dll, "End/Binaries/Win64/ue4ss/Mods/MasteringMateria/dlls/main.dll")
    z.writestr("README-MasteringMateria.txt", readme)
    z.write(ROOT / "LICENSE", "LICENSE-MasteringMateria.txt")
    z.write(ROOT / "CHANGELOG.md", "CHANGELOG-MasteringMateria.md")
print(out, out.stat().st_size, sha(out))
print("main.dll", sha(dll))
with zipfile.ZipFile(out) as z:
    for i in z.infolist():
        print(f"{i.file_size:>10}  {i.filename}")
