# Halo Wars 2 Community Edition

Adds Linux support, so the game plays on Linux through Proton like any other game, and keeps
Halo Wars 2's PC multiplayer alive without Microsoft. It replaces the Xbox Live services the game
needs with a server you host yourself, so friends can party up, invite and play matches with no
Microsoft account or Xbox Live.

This will also work with co-op campaign and firefight.

This is not the game. No game files are included, so you need your own copy of Halo Wars 2.

## How to use it

1. Download Halo Wars 2 CE.zip from [Releases](../../releases) and unzip it.
2. Run the setup. On Windows, double click setup-windows.bat. On Linux, open a terminal in the
   folder and type: bash setup-linux.sh
3. Type your name, then choose 1 if you're hosting, 2 to find the host on your home network, or
   3 to type the host's join code. Then say if you own the DLC (the Season Pass and Awakening
   the Nightmare, which the Complete and Ultimate Editions have). Type y and all of it is
   unlocked in the game.
4. Copy everything in the Game files folder into your Halo Wars 2 folder, the one with
   HaloWars2_WinAppDX12Final.exe in it. Replace the files when asked.
5. If you're the host, start the server every time, before the game. Open your Halo Wars 2
   folder, right click in it, choose Open in Terminal, and paste `python3 hw2server.py` on
   Linux or `py hw2server.py` on Windows. Leave that window open while you play. Friends don't
   run the server.
6. Start the game. On Linux, start it with Proton (GE Proton) like you would any other game.
   The host starts first, then invites friends from the game's menu.

Hosting for friends over the internet? Forward these ports on your router to your computer:
TCP 13600, UDP 13600-13615 and UDP 3075. If your computer has a firewall, open them there too.
The [README for hosts](docs/hosts.md) explains more.

## What you need

Your own copy of Halo Wars 2, and Windows 10 or 11, or Linux with Proton (GE Proton). The host
also needs Python 3 for the server.

## Disclaimer

Not affiliated with or endorsed by Microsoft, 343 Industries or Halo Studios. Halo and Halo Wars
are trademarks of Microsoft. This project contains no game files or assets.

## License

GPL 3.0, see [LICENSE](LICENSE). The headers in shim/include are generated from Wine's IDL files,
which are LGPL 2.1 or later.

The release zip also has Microsoft's VC++ runtime files in its Game files folder: msvcp140_app.dll,
msvcp140_1_app.dll, msvcp140_2_app.dll, msvcp140_atomic_wait_app.dll,
msvcp140_codecvt_ids_app.dll, vccorlib140_app.dll, concrt140_app.dll, vcruntime140_1_app.dll,
vcamp140_app.dll, vcomp140_app.dll, and vcruntime140_app_orig.dll, which is Microsoft's
vcruntime140_app.dll renamed. They belong to Microsoft and are under Microsoft's terms, not the
GPL. They aren't in this repository.
