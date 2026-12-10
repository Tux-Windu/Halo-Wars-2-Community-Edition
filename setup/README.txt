HALO WARS 2 CE

THE HOST
1. Run the setup. Type your name, choose 1. For friends over the internet, type your
   public IP when it asks, to get your join code.
2. Copy everything in "Game files" into your Halo Wars 2 folder. Replace when asked.
3. For friends over the internet, forward these ports on your router to your computer,
   once: TCP 13600, UDP 13600-13615 and UDP 3075. If your computer has a firewall, open
   them in it too. "README for hosts.txt" explains more.
4. Every time you host, start the server before the game. Open your Halo Wars 2 folder,
   right click in it, choose Open in Terminal, and paste:

       Linux:    python3 hw2server.py
       Windows:  py hw2server.py

   Leave that window open while you play.
5. Start the game. Friends on your home network find your server by themselves; send
   friends over the internet your join code.
6. Invite your friends from the game's menu.

FRIENDS
1. Run the setup. Type your name. On the host's home network: choose 2 and pick their
   server. Over the internet: choose 3 and type the host's join code.
2. Copy everything in "Game files" into your Halo Wars 2 folder. Replace when asked.
3. Start the game once the host's server and game are running, and accept the invite.
   Friends don't run the server or forward any ports.

To run the setup on Windows, double click setup-windows.bat. On Linux, open a terminal in
this folder and type: bash setup-linux.sh

The setup also asks if you own the DLC: the Season Pass and Awakening the Nightmare, which
the Complete and Ultimate Editions have. Type y and all of it is unlocked in the game. Run the
setup again any time to change your answers, then copy "Game files" over again.

The game also needs Microsoft's runtime files beside it. If "Game files" doesn't have them,
the setup on Windows copies them from your Windows, and the setup on Linux says where to get them.

On Linux, start the game with Proton (GE-Proton).

Something wrong? Send the host uwpshim.log from your Halo Wars 2 folder.
