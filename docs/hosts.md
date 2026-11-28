# Halo Wars 2 CE - for hosts

Your server starts with your game. Friends reach it in one of two ways.

## On your home network

Nothing to set up. Friends choose 2 in their setup and pick your server from the list.

## Over the internet

Friends choose 3 in their setup and type your join code (or your public IP). Your router
has to let them through to your computer:

- If your router has UPnP switched on, your server opens the ports by itself when the game
  starts, and your join code is in "Join code.txt" in your Halo Wars 2 folder.

- If not, open your router's settings once and forward these to your computer:

      TCP 13600
      UDP 13600-13615
      UDP 3075

  The address to forward them to (your computer's) is in "Address for friends.txt" in your
  Halo Wars 2 folder. Then make your join code: run the setup, choose 1, and type your
  public IP (search "what is my IP" - the one with dots).

If your computer's firewall asks whether to allow Python or the game, allow it.

Your join code changes when your public IP does. Run the setup again (choose 1) for the new one.

## If friends still can't connect

Some internet providers share one public IP between many homes. Then nobody can connect in
to your computer, port forwarding or not. You can tell when the internet address on your
router's status page isn't the one "what is my IP" shows, or it starts with 100.64 to 100.127.
Ask your provider for a public IP of your own - many give one free or for a small fee.
