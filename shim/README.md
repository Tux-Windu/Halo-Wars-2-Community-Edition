# uwpshim: Microsoft Store games outside the Store

A game from the Microsoft Store is a UWP app: it asks Windows for things a desktop program
never does (its package identity, a CoreWindow to draw in, its ApplicationData folders, the
Store's licences, an Xbox Live sign-in). Outside the Store - an ordinary folder on Windows, or
under Proton - nothing answers those. These three DLLs, put next to the game's .exe, do.

| folder     | DLL                    | what it is |
|------------|------------------------|------------|
| `shim/`    | `uwpshim.dll`          | the WinRT classes a Store game activates (`shim/classes.txt`) and its web requests' COM class (FreeThreadedXMLHTTP60), routed to your own server instead of Xbox Live |
| `wrapper/` | `dxgi.dll`             | makes the CoreWindow swap chain the game asks for out of a normal one, on top of the real DXGI: `dxgi_real.dll` beside it if there is one, else the system's own `dxgi.dll` (DXVK's under Proton, Microsoft's on Windows) |
| `early/`   | `vcruntime140_app.dll` | package identity: the game's own runtime is renamed `vcruntime140_app_orig.dll`, and this forwards every export to it and makes Windows' package-identity calls answer from the game's `AppxManifest.xml` before the game's first line runs. It also catches the game's requests for classes (`early/activation.c`) and hands them to `uwpshim.dll`, and keeps the game's log file, `uwpshim.log` beside the .exe |

How the game reaches `uwpshim.dll`: from inside it, not through the registry. The game's
`RoGetActivationFactory`, `RoActivateInstance`, `CoCreateInstance(Ex/FromApp)` and
`CoGetClassObject` imports are pointed at `early/activation.c`, which loads `uwpshim.dll` at the
first request and asks it first (`shim/com_activation.c`): uwpshim's own classes, then the game's
own (the InProcessServer DLLs of its AppxManifest.xml), then Windows' or Wine's as before. So the
same files work in any game folder, with no registry entries.

The game folder needs: the three DLLs; Microsoft's VC++ `_app` runtime (`msvcp140_app.dll`,
`vccorlib140_app.dll`, `concrt140_app.dll`, `vcruntime140_1_app.dll` and, renamed,
`vcruntime140_app_orig.dll`) - Microsoft's files, not in this repository: the Windows setup
copies them from the `Microsoft.VCLibs.140.00` package Windows already has; an
`xbox_live.json` (your name and the server), which the setup writes; and `store_products.txt`
(the add-ons the shim's Store answers for), whose Complete Edition lines the setup marks as
owned when you say you own the DLC.

Under Proton with DXVK (its default), the `dxgi.dll` beside the game is used by itself. Under
plain Wine, start the game with `WINEDLLOVERRIDES="dxgi=n,b"`.

`include/` holds the WinRT headers, generated with WIDL from Wine's IDL files
(LGPL-2.1-or-later).

## Building

Needs the mingw-w64 cross compiler (`x86_64-w64-mingw32-gcc` and `-g++`), make and Python 3:

    make              # -> build/uwpshim.dll, build/dxgi.dll, build/vcruntime140_app.dll
    make clean

A release zip, from the top of the repository (needs `x86_64-w64-mingw32-strip` too):

    make -C shim
    python3 tools/make-release.py   # -> dist/Halo Wars 2 CE.zip, dist/SHA256SUMS.txt

A zip built this way has no Microsoft runtime files: the Windows setup copies them from the
`Microsoft.VCLibs.140.00` package Windows already has. To put them in the zip, as the GitHub
release has them, give the folder they're in: `--runtime FOLDER`.

What it can't do yet: real Xbox Live services (the game gets a local profile and treats itself
as offline, apart from what your own server answers), controllers through the Gamepad class,
speech.
