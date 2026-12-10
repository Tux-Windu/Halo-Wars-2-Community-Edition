# Halo Wars 2 CE for hosts

## Start the server every time you host

The server doesn't start by itself. Before you start the game, open your Halo Wars 2 folder,
right click in it, choose Open in Terminal (or Open Terminal Here), and paste this line:

      python3 hw2server.py

That's for Linux. On Windows it's:

      py hw2server.py

Leave that window open while you play, and close it when you're done. Then start the game and
invite your friends. Only the host runs the server: friends just start the game.

The server needs Python 3. Linux usually has it; on Windows, get it from python.org.

## On your home network

Nothing else to set up. Friends choose 2 in their setup and pick your server from the list.

## Over the internet

Friends choose 3 in their setup and type your join code (or your public IP). Your router has
to let them through to your computer, so open your router's settings once and forward these
ports to your computer:

      TCP 13600
      UDP 13600-13615
      UDP 3075

Your computer's address, to forward them to, is in "Address for friends.txt" in your
Halo Wars 2 folder once the server has run. If your router has UPnP switched on, the server
opens the ports by itself while it runs, and its window says so (or says it couldn't).

If your computer has a firewall, open the same ports in it too. On Windows, allow Python when
it asks. Some Linux systems have one switched on (Fedora and NixOS do).

To check: with the server running, put 13600 in canyouseeme.org. It should say Success.

To make your join code, run the setup, choose 1, and type your public IP (search "what is my
IP", it's the one with dots). Your join code changes when your public IP does. Run the setup
again (choose 1) for the new one.

## If friends still can't connect

Some internet providers share one public IP between many homes. Then nobody can connect in
to your computer, port forwarding or not. You can tell when the internet address on your
router's status page isn't the one "what is my IP" shows, or it starts with 100.64 to 100.127.
Ask your provider for a public IP of your own. Many give one free or for a small fee.

## If friends join but the squad keeps breaking

Copy "Game files" into your Halo Wars 2 folder again, with the data folder in it. Its file
data/startup/pc.winapp.game.cfg has the line that makes the squad leader's game join the
squad's relay straight away. Without it, the first friend to join ends up leading the squad on
the relay, and the two games fight over who leads it.
