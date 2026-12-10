#!/usr/bin/env python3
"""hw2server - your own stand-in for the online services Halo Wars 2 asks for.

The game's Xbox Live (and 343 halowaypoint) web requests reach this server instead of
Microsoft's: uwpshim rewrites them (shim/net_xblroute.c) when xbox_live.json, next to the game,
has "server": "<this machine>:<port>".

It answers the Xbox Live services the game calls for Multiplayer (presence, notifications,
friends, profiles, multiplayer sessions, reputation, achievements), the list of servers the game
measures its ping to (and answers those pings, UDP port 3075), the live notifications
connection (a WebSocket: session changes pushed to everyone in the session), and the start of
343's own (Halo Waypoint): where its settings are, the settings (every 343 service the game
uses, all pointed here), the player's "Spartan token" and each party's match keys (which the
game waits for before its party is ready). Every player gets a picture (a colour of their own). It logs every
request it gets - including the ones it can't answer yet, which is what the next version is
written from.

    python3 hw2server.py [--bind 0.0.0.0] [--port 13600] [--log FILE]
        runs the server until Ctrl+C

    python3 hw2server.py --run [--port 13600] -- <game command ...>
        as a launcher's wrapper command: starts the server, runs the game, stops with it
        (friends can reach it as well: --bind 127.0.0.1 for this PC only)

Friends' address: once the router has opened the ports, the server writes the address your
friends type in their setup into "Address for friends.txt", next to it (or says there why
friends can't reach it yet).

Players: anyone who connects picks their own name (xbox_live.json). The server remembers which
player (their install's ID and key) has which name, in players.json next to it; someone else
asking for a taken name is shown with a number added. Everyone online on the server is on
everyone's friends list, which is how the game's own menus invite and join.

Hosting friends: the server asks your router to open its ports (UPnP) while it runs - TCP 13600
(web, live notifications), UDP 13600-13615 (the relay: a port per party) and UDP 3075 (pings) -
and closes them when it stops (--no-upnp to leave the router alone; forward those by hand then).

Only Python's standard library is used.
"""

import argparse
import atexit
import collections
import base64
import hashlib
import ipaddress
import json
import os
import re
import selectors
import signal
import socket
import struct
import subprocess
import sys
import threading
import time
import uuid
from datetime import datetime, timezone
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import urlsplit, parse_qs, urljoin
from urllib.request import Request, urlopen
from xml.etree import ElementTree

VERSION = "0.29"
LOG_LOCK = threading.Lock()
LOG_FILE = None


def log(*parts):
    line = "hw2server %s %s" % (datetime.now().strftime("%H:%M:%S"), " ".join(str(p) for p in parts))
    with LOG_LOCK:
        print(line, flush=True)
        if LOG_FILE:
            LOG_FILE.write(line + "\n")
            LOG_FILE.flush()


def short(text, n=600):
    text = text if isinstance(text, str) else text.decode("utf-8", "replace")
    text = text.replace("\r", "").replace("\n", " ")
    return text if len(text) <= n else text[:n] + " ...(%d more)" % (len(text) - n)


# ------------------------------------------------------------------------------------------
# who is playing. Each request carries the player's ID and their install's key (Authorization
# "XBL3.0 x=<id>;<key>") and the name they chose (X-Uwpshim-Gamertag, added by uwpshim).
# players.json remembers which ID has which name (and the key's hash, so nobody else can use that
# ID); a name another player already has is shown with a number added.
# ------------------------------------------------------------------------------------------
NAME_MAX = 15
ONLINE_FOR = 120          # seconds since a player's last request that they still count as online


class Players:
    def __init__(self):
        self.lock = threading.Lock()
        self.by_xuid = {}      # xuid -> {"name", "key", "first", "last"} (+ "seen", "rta", "presence")
        self.path = None

    def load(self, path):
        self.path = path
        try:
            with open(path, encoding="utf-8") as f:
                data = json.load(f)
            self.by_xuid = {str(x): dict(p) for x, p in data.items() if isinstance(p, dict)}
            log("players: %d known (%s)" % (len(self.by_xuid), path))
        except FileNotFoundError:
            pass
        except (OSError, ValueError) as e:
            log("players: couldn't read %s (%s) - starting a new list" % (path, e))

    def _save(self):
        if not self.path:
            return
        keep = {x: {k: p[k] for k in ("name", "key", "first", "last") if k in p} for x, p in self.by_xuid.items()}
        try:
            tmp = self.path + ".new"
            with open(tmp, "w", encoding="utf-8") as f:
                json.dump(keep, f, indent=1)
            os.replace(tmp, self.path)
        except OSError as e:
            log("players: couldn't save %s (%s)" % (self.path, e))

    def _free_name(self, name, xuid):
        taken = {p.get("name", "").lower() for x, p in self.by_xuid.items() if x != xuid}
        if name.lower() not in taken:
            return name
        n = 2
        while True:
            candidate = name[:NAME_MAX - len(str(n))] + str(n)
            if candidate.lower() not in taken:
                return candidate
            n += 1

    def check(self, xuid, key, name):
        """a request from xuid: False when the key isn't that player's (someone else's ID)"""
        if not xuid:
            return True
        name = (name or "").strip()[:NAME_MAX]
        khash = hashlib.sha256((key or "").encode()).hexdigest()
        today = datetime.now(timezone.utc).strftime("%Y-%m-%d")
        with self.lock:
            p = self.by_xuid.get(xuid)
            changed = False
            if p is not None and p.get("key") and p["key"] != khash:
                # the same ID with another key: the same player on a new install (same name) is let
                # back in; anything else is someone else using their ID
                if not name or name.lower() not in (p.get("name", "").lower(), p.get("asked", "").lower()):
                    return False
                log("players: %s came back with a new key (a new install?) - remembered" % p["name"])
                p["key"] = khash
                changed = True
            if p is None:
                p = self.by_xuid[xuid] = {"key": khash, "first": today, "name": ""}
                changed = True
            elif not p.get("key"):
                p["key"] = khash
                changed = True
            if name and name.lower() != p.get("name", "").lower() and name.lower() != p.get("asked", "").lower():
                shown = self._free_name(name, xuid)
                if shown != name:
                    log("players: %s is someone else's name here - %s is shown as %s" % (name, xuid, shown))
                elif p.get("name"):
                    log("players: %s is now called %s" % (p["name"], shown))
                else:
                    log("player joined the server: %s (ID %s)" % (shown, xuid))
                p["name"], p["asked"] = shown, name
                changed = True
            elif not p.get("name"):
                p["name"] = self._free_name("Player" + xuid[-4:], xuid)
                changed = True
            if p.get("last") != today:
                p["last"] = today
                changed = True
            if not p.get("seen") and not changed:
                log("player connected: %s" % p["name"])
            elif p.get("seen") and time.time() - p["seen"] > ONLINE_FOR:
                log("players: %s is back" % p["name"])
            p["seen"] = time.time()
            arrived = not p.get("shown_online")
            p["shown_online"] = True
            if changed:
                self._save()
        if arrived:
            presence_changed(xuid, True)
        return True

    def sweep(self):
        """the players who've just gone offline (their game closed)"""
        gone = []
        with self.lock:
            now = time.time()
            for x, p in self.by_xuid.items():
                if p.get("shown_online") and not p.get("rta") and now - p.get("seen", 0) >= ONLINE_FOR:
                    p["shown_online"] = False
                    gone.append(x)
        for x in gone:
            log("players: %s went offline" % self.gamertag(x))
            presence_changed(x, False)

    def xuid_of(self, name):
        """the ID of the player called NAME (as shown, or as they asked), or None"""
        name = (name or "").strip().lower()
        with self.lock:
            for xuid, p in self.by_xuid.items():
                if name and name in (p.get("name", "").lower(), p.get("asked", "").lower()):
                    return xuid
        return None

    def gamertag(self, xuid):
        with self.lock:
            p = self.by_xuid.get(str(xuid))
            return p["name"] if p and p.get("name") else "Player" + str(xuid)[-4:]

    def rta(self, xuid, delta):
        with self.lock:
            p = self.by_xuid.get(str(xuid))
            if p is not None:
                p["rta"] = max(0, p.get("rta", 0) + delta)
                p["seen"] = time.time()

    def set_presence(self, xuid, presence):
        with self.lock:
            p = self.by_xuid.get(str(xuid))
            if p is not None:
                p["presence"] = presence

    def online(self, xuid):
        with self.lock:
            p = self.by_xuid.get(str(xuid))
            return bool(p and (p.get("rta") or time.time() - p.get("seen", 0) < ONLINE_FOR))

    def everyone_online(self):
        with self.lock:
            now = time.time()
            return [x for x, p in self.by_xuid.items() if p.get("rta") or now - p.get("seen", 0) < ONLINE_FOR]

    def presence(self, xuid):
        with self.lock:
            p = self.by_xuid.get(str(xuid)) or {}
            return p.get("presence") or ""


PLAYERS = Players()


# ------------------------------------------------------------------------------------------
# the services: (method, compiled path pattern, handler); the path is what follows /xbl/
# ------------------------------------------------------------------------------------------
ROUTES = []


def route(method, pattern):
    def add(fn):
        ROUTES.append((method, re.compile(pattern + r"$", re.I), fn))
        return fn
    return add


class Reply:
    def __init__(self, status=200, body=b"", headers=None, ctype="application/json; charset=utf-8"):
        self.status = status
        self.body = body if isinstance(body, bytes) else json.dumps(body, separators=(",", ":")).encode()
        self.headers = dict(headers or {})
        if self.body:
            self.headers.setdefault("Content-Type", ctype)


# presence: "I'm online, playing this title" - a heartbeat; the SDK reads when to send the next
TITLE_ID = "1667928394"
TITLE_NAME = "Halo Wars 2"


@route("POST", r"userpresence/users/xuid\((\d+)\)/devices/current/titles/current")
def presence_set(req, m):
    try:
        body = json.loads(req.body or b"{}")
        rp = ((body.get("activity") or {}).get("richPresence") or {}).get("id")
        if rp:
            PLAYERS.set_presence(m.group(1), rp)
    except (ValueError, AttributeError):
        pass
    return Reply(200, b"", {"X-Heartbeat-After": "300"})


def presence_record(xuid):
    if not PLAYERS.online(xuid):
        return {"xuid": xuid, "state": "Offline"}
    title = {"id": TITLE_ID, "name": TITLE_NAME, "placement": "Full", "state": "Active", "lastModified": iso_now()}
    if PLAYERS.presence(xuid):
        title["activity"] = {"richPresence": PLAYERS.presence(xuid)}
    return {"xuid": xuid, "state": "Online", "devices": [{"type": "WindowsOneCore", "titles": [title]}]}


@route("GET", r"userpresence/users/xuid\((\d+)\)(/.*)?")
def presence_get(req, m):
    return Reply(200, presence_record(m.group(1)))


@route("POST", r"userpresence/users/batch")
def presence_batch(req, m):
    try:
        users = [str(u) for u in json.loads(req.body or b"{}").get("users", [])]
    except (ValueError, AttributeError):
        users = []
    return Reply(200, [presence_record(x) for x in users])


# push notification endpoint registration (invites etc.): accepted, nothing pushed yet
@route("POST", r"notify/system/notifications/endpoints")
def notify_endpoints(req, m):
    return Reply(200, {"endpointId": str(uuid.uuid4())})


# privacy: nobody is blocked or muted
@route("GET", r"privacy/users/xuid\((\d+)\)/people/(avoid|mute)")
def privacy_list(req, m):
    return Reply(200, {"users": []})


# friends (Social Manager): everyone else online on this server
def person(xuid):
    name = PLAYERS.gamertag(xuid)
    online = PLAYERS.online(xuid)
    text = TITLE_NAME if online else "Offline"
    return {
        "xuid": xuid, "isFavorite": False, "isFollowingCaller": True, "isFollowedByCaller": True,
        "isIdentityShared": False, "displayName": name, "realName": "", "displayPicRaw": "",
        "useAvatar": False, "showUserAsAvatar": "0", "gamertag": name, "modernGamertag": name,
        "modernGamertagSuffix": "", "uniqueModernGamertag": name, "gamerScore": "0",
        "xboxOneRep": "GoodPlayer", "presenceState": "Online" if online else "Offline",
        "presenceText": text, "presenceDevices": None, "isBroadcasting": False, "isCloaked": False,
        "isQuarantined": False, "isXbox360Gamerpic": False, "lastSeenDateTimeUtc": iso_now(),
        "suggestion": None, "recommendation": None, "titleHistory": None,
        "multiplayerSummary": {"InMultiplayerSession": 0, "InParty": 0}, "recentPlayer": None,
        "follower": None, "preferredColor": {"primaryColor": "107c10", "secondaryColor": "102b14",
                                             "tertiaryColor": "155715"},
        "presenceDetails": [{"IsBroadcasting": False, "Device": "WindowsOneCore", "PresenceText": text,
                             "State": "Active", "TitleId": TITLE_ID, "TitleType": None, "IsPrimary": True,
                             "IsGame": True, "RichPresenceText": PLAYERS.presence(xuid)}] if online else [],
        "titlePresence": {"IsCurrentlyPlaying": online, "PresenceText": text, "TitleName": TITLE_NAME,
                          "TitleId": TITLE_ID},
        "titleSummaries": None, "presenceTitleIds": [TITLE_ID] if online else [], "detail": None,
        "communityManagerTitles": None, "socialManager": None, "broadcast": [], "avatar": None,
        "linkedAccounts": [], "colorTheme": "gamerpicblur", "preferredFlag": "", "preferredPlatforms": [],
    }


@route("GET", r"privacy/users/xuid\((\d+)\)/permission/validate")
def permission_validate(req, m):
    """may this player talk to / play with that one: yes (nobody is blocked here)"""
    return Reply(200, {"isAllowed": True})


@route("POST", r"privacy/users/xuid\((\d+)\)/permission/validate")
def permission_validate_batch(req, m):
    """the same for several players and permissions at once (the game's voice chat asks this)"""
    try:
        ask = json.loads(req.body or b"{}")
    except ValueError:
        ask = {}
    perms = [p for p in (ask.get("permissions") or []) if isinstance(p, str)]
    users = [str(u.get("xuid")) for u in (ask.get("users") or []) if isinstance(u, dict) and u.get("xuid")]
    return Reply(200, {"responses": [
        {"user": {"xuid": x}, "permissions": [{"permissionRequested": p, "isAllowed": True} for p in perms]}
        for x in users]})


@route("GET", r"peoplehub/users/xuid\((\d+)\)/people/(.*)")
def peoplehub_people(req, m):
    asked = re.search(r"xuids\(([\d,\s]+)\)", m.group(2))
    if asked:
        xuids = [x.strip() for x in asked.group(1).split(",") if x.strip()]
    else:
        xuids = [x for x in PLAYERS.everyone_online() if x != m.group(1)]
    return Reply(200, {"people": [person(x) for x in xuids]})


@route("POST", r"peoplehub/users/xuid\((\d+)\)/people/batch(/.*)?")
def peoplehub_batch(req, m):
    try:
        xuids = [str(x) for x in json.loads(req.body or b"{}").get("xuids", [])]
    except (ValueError, AttributeError):
        xuids = []
    return Reply(200, {"people": [person(x) for x in xuids]})


# profiles: the settings asked for (Gamertag, GameDisplayName, ...) of each user asked for
@route("POST", r"profile/users/batch/profile/settings")
def profile_batch(req, m):
    try:
        ask = json.loads(req.body or b"{}")
    except ValueError:
        ask = {}
    users = []
    # (no body came: the asker's own profile, with the settings the game shows)
    ids = ask.get("userIds") or ([req.xuid] if req.xuid else [])
    if not ask.get("settings"):
        ask["settings"] = ["GameDisplayName", "AppDisplayName", "Gamertag", "Gamerscore", "GameDisplayPicRaw",
                           "AppDisplayPicRaw", "PreferredColor", "XboxOneRep"]
    for xuid in ids:
        xuid = str(xuid)
        tag = PLAYERS.gamertag(xuid)
        settings = []
        for name in ask.get("settings", []):
            low = name.lower()
            if "gamertag" in low or "displayname" in low:
                value = tag
            elif low == "gamerscore":
                value = "0"
            elif low == "xboxonerep":
                value = "GoodPlayer"
            elif low == "preferredcolor":
                value = ""
            elif "displaypic" in low:
                # (the game adds "&format=png&w=64&h=64"; the address is this server as the asker sees it)
                value = "http://%s/uwpshim/gamerpic?xuid=%s" % (req.headers.get("Host") or "127.0.0.1:%d" % req.server.server_address[1], xuid)
            else:
                value = ""
            settings.append({"id": name, "value": value})
        users.append({"id": xuid, "hostId": xuid, "settings": settings, "isSponsoredUser": False})
    return Reply(200, {"profileUsers": users})


# ------------------------------------------------------------------------------------------
# multiplayer sessions (lobbies, squads, matches): the Multiplayer Session Directory.
# A session is a JSON document; the game PUTs parts of it and gets the whole back. Its own
# member is "me" in what it sends; here members are numbered in the order they joined.
# ------------------------------------------------------------------------------------------
def iso_now():
    return datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%S.%f0Z")


def merge(into, part):
    """part into into, as MPSD does: objects merged key by key, null removes"""
    for k, v in part.items():
        if v is None:
            into.pop(k, None)
        elif isinstance(v, dict) and isinstance(into.get(k), dict):
            merge(into[k], v)
        else:
            into[k] = json.loads(json.dumps(v))
    return into


class Sessions:
    def __init__(self):
        self.lock = threading.Lock()
        self.docs = {}        # (scid, template, name) -> session document
        self.etags = {}
        self.handles = {}     # id -> handle

    def view(self, key):
        doc = self.docs[key]
        members = doc.get("members", {})
        idx = sorted(int(i) for i in members)
        doc["membersInfo"] = {"first": idx[0] if idx else 0, "next": doc.get("_next", 0), "count": len(idx),
                              "accepted": len(idx), "active": sum(1 for i in idx
                              if members[str(i)].get("properties", {}).get("system", {}).get("active"))}
        out = {k: v for k, v in doc.items() if not k.startswith("_")}
        return out

    def put(self, key, body, xuid):
        with self.lock:
            created = key not in self.docs
            if created:
                self.docs[key] = {"contractVersion": 107, "correlationId": str(uuid.uuid4()),
                                  "branch": str(uuid.uuid4()), "changeNumber": 0,
                                  "startTime": iso_now(), "constants": {"system": {}, "custom": {}},
                                  "properties": {"system": {}, "custom": {}}, "members": {}, "servers": {},
                                  "_next": 0}
                log("session created: %s/%s by %s" % (key[1], key[2], PLAYERS.gamertag(xuid)))
            doc = self.docs[key]
            tell = set(self.connections(doc))     # (members who leave are told too)
            if created and isinstance(body.get("constants"), dict):
                merge(doc["constants"], body["constants"])
            if isinstance(body.get("properties"), dict):
                merge(doc["properties"], body["properties"])
            if isinstance(body.get("servers"), dict):
                merge(doc["servers"], body["servers"])
            for who, part in (body.get("members") or {}).items():
                if who == "me":
                    index = next((i for i, mem in doc["members"].items()
                                  if mem["constants"]["system"].get("xuid") == xuid), None)
                else:
                    index = who
                if part is None:
                    if index is not None and index in doc["members"]:
                        gone = doc["members"].pop(index)
                        log("session %s: %s left" % (key[2], gone.get("gamertag")))
                    continue
                if index is None or index not in doc["members"]:
                    if who != "me":
                        continue
                    index = str(doc["_next"])
                    doc["_next"] += 1
                    doc["members"][index] = {"joinTime": iso_now(), "gamertag": PLAYERS.gamertag(xuid),
                                             "constants": {"system": {"xuid": xuid, "index": int(index)}, "custom": {}},
                                             "properties": {"system": {}, "custom": {}}}
                    log("session %s: %s joined as member %s" % (key[2], PLAYERS.gamertag(xuid), index))
                mem = doc["members"][index]
                if isinstance(part.get("constants"), dict):
                    merge(mem["constants"], part["constants"])
                    mem["constants"]["system"]["xuid"] = mem["constants"]["system"].get("xuid") or xuid
                if isinstance(part.get("properties"), dict):
                    merge(mem["properties"], part["properties"])
            doc["changeNumber"] = doc.get("changeNumber", 0) + 1
            tell |= set(self.connections(doc))
            change, branch = doc["changeNumber"], doc["branch"]
            if not doc["members"] and not created:
                del self.docs[key]
                log("session %s: empty, closed" % key[2])
                result = (204, None)
            else:
                self.etags[key] = change
                result = ((201 if created else 200), self.view(key))
        RTA.tap(tell, "%s~%s~%s" % key, change, branch)
        return result

    def drop_connection(self, cid, grace=None):
        """a live-notification connection went away: after `grace` seconds, its members still on it
        leave their sessions (as the real service removes players whose game is gone)"""
        def drop():
            taps = []
            with self.lock:
                for key in list(self.docs):
                    doc = self.docs[key]
                    gone = [i for i, mem in doc["members"].items()
                            if mem.get("properties", {}).get("system", {}).get("connection") == cid]
                    if not gone:
                        continue
                    for i in gone:
                        log("session %s: %s left (their game moved on)" % (key[2], doc["members"][i].get("gamertag")))
                        del doc["members"][i]
                    doc["changeNumber"] = doc.get("changeNumber", 0) + 1
                    taps.append((set(self.connections(doc)), "%s~%s~%s" % key, doc["changeNumber"], doc["branch"]))
                    if not doc["members"]:
                        del self.docs[key]
                        log("session %s: empty, closed" % key[2])
                    else:
                        self.etags[key] = doc["changeNumber"]
            for tell, resource, change, branch in taps:
                RTA.tap(tell, resource, change, branch)
        t = threading.Timer(DROP_GRACE if grace is None else grace, drop)
        t.daemon = True
        t.start()

    @staticmethod
    def connections(doc):
        """the live-notification connections of a session's members that asked for changes"""
        for mem in doc.get("members", {}).values():
            system = mem.get("properties", {}).get("system", {})
            if system.get("connection"):
                yield system["connection"]

    def get(self, key):
        with self.lock:
            return self.view(key) if key in self.docs else None

    def of_user(self, scid, xuid):
        with self.lock:
            out = []
            for (s, t, n), doc in self.docs.items():
                if s != scid:
                    continue
                for mem in doc["members"].values():
                    if mem["constants"]["system"].get("xuid") == xuid:
                        out.append({"xuid": xuid, "startTime": doc["startTime"], "status": "active",
                                    "visibility": doc["constants"]["system"].get("visibility", "open"),
                                    "myTurn": False, "keywords": doc["constants"]["system"].get("keywords", []),
                                    "accepted": len(doc["members"]),
                                    "sessionRef": {"scid": s, "templateName": t, "name": n}})
            return out


DROP_GRACE = 10.0          # seconds a player's game may be gone before they leave its sessions
SESSIONS = Sessions()
SESSION_PATH = r"sessiondirectory/serviceconfigs/([0-9a-f-]+)/sessiontemplates/([^/]+)/sessions/([^/?]+)"


# A party's games talk to each other through a relay server, whose address the party session
# carries (properties.custom: relayaddress "ip:port", relayurl, relaysda, relaylocation): 343's
# cloud put one there; without one the game writes "0.0.0.0:0", and a joining player waits for an
# address that never comes ("Joining the squad...", then "lost connection" after 30 seconds).
# This server is the relay: every party session it hands out carries the relay's address - as the
# asker reaches this server (the same host as its web requests), at that party's own relay port.
RELAY_FIELDS = ("relayaddress", "relayurl", "relaysda", "relaylocation")


def relay_ip_for(req):
    host = host_of(req) if req is not None else "127.0.0.1"
    try:
        return socket.gethostbyname(host)
    except OSError:
        return "127.0.0.1"


def our_relay_port(addr):
    """the port of ADDR ("ip:port") if it's one of this server's relay ports, else None"""
    host, sep, port = (addr or "").rpartition(":")
    if not sep or not port.isdigit():
        return None
    port = int(port)
    return port if RELAY_PORT <= port < RELAY_PORT + RELAY_PORT_COUNT else None


def with_relay(doc, key, req):
    """DOC as REQ's asker should see it: a party session's relay as this server, at the address
    the asker reaches it by.

    Empty, it's filled in. And when it's already this server's relay - one of its relay ports, at
    whatever address - it's given at the asker's address: the party's host writes back the address
    it was given (set_relay_property), and a host whose own server is "127.0.0.1" (the setup's
    "me, on this computer") would otherwise send everyone who joins to their own computer - they
    saw the squad, and could never connect to it ("RelayClient::join ip[127.0.0.1:13600]")."""
    if not doc or "party" not in (key[1] or "").lower():
        return doc
    custom = (doc.get("properties") or {}).get("custom") or {}
    addr = custom.get("relayaddress") or ""
    port = our_relay_port(addr)
    if addr and port is None and not addr.startswith("0.0.0.0") and not addr.endswith(":0"):
        return doc                                   # (another relay: left alone)
    ip = relay_ip_for(req)
    if port is None:
        port = RELAY_PORTS.port_for(doc.get("correlationId") or key[2])
    filled = dict(custom, relayaddress="%s:%d" % (ip, port), relayurl=ip,
                  relaysda=device_address(ip, port), relaylocation=QOS_LOCATION)
    props = dict(doc.get("properties") or {}, custom=filled)
    return dict(doc, properties=props)


def session_reply(status, doc, key, req=None):
    if doc is None:
        return Reply(status if status != 200 else 404, b"")
    doc = with_relay(doc, key, req)
    return Reply(status, doc, {"ETag": '"%d"' % SESSIONS.etags.get(key, 1),
                               "Content-Location": "/serviceconfigs/%s/sessionTemplates/%s/sessions/%s" % key})


@route("PUT", SESSION_PATH)
def session_put(req, m):
    try:
        body = json.loads(req.body or b"{}")
    except ValueError:
        body = {}
    key = (m.group(1), m.group(2), m.group(3))
    status, doc = SESSIONS.put(key, body, req.xuid)
    return session_reply(status, doc, key, req)


@route("GET", SESSION_PATH)
def session_get(req, m):
    key = (m.group(1), m.group(2), m.group(3))
    doc = SESSIONS.get(key)
    return session_reply(200, doc, key, req) if doc else Reply(404, b"")


@route("DELETE", SESSION_PATH + r"/members/me")
def session_leave(req, m):
    key = (m.group(1), m.group(2), m.group(3))
    SESSIONS.put(key, {"members": {"me": None}}, req.xuid)
    return Reply(204, b"")


# the sessions a user is in
@route("GET", r"sessiondirectory/serviceconfigs/([0-9a-f-]+)/sessions")
def sessions_query(req, m):
    xuid = (req.query.get("xuid") or [req.xuid])[0]
    return Reply(200, {"results": SESSIONS.of_user(m.group(1), xuid)})


# handles: "this player is in this session" (activity) and invites
# ------------------------------------------------------------------------------------------
# invites. The game's "Invite Players" window is uwpshim's: it asks /uwpshim/players who's online
# and sends the picks to /uwpshim/invite; each invited player's uwpshim asks /uwpshim/invites every
# few seconds and, when they accept, opens their game with the invite's address (as Windows does
# for an accepted Xbox invite): the game then joins through the invite handle made here.
# ------------------------------------------------------------------------------------------
PENDING_INVITES = {}        # invited xuid -> [(sender name, activation address)]
INVITES_LOCK = threading.Lock()


def queue_invite(sender, invited, scid, template, session):
    hid = str(uuid.uuid4())
    handle = {"id": hid, "type": "invite", "version": 1, "ownerXuid": str(sender), "invitedXuid": str(invited),
              "sessionRef": {"scid": scid, "templateName": template, "name": session}, "titleId": TITLE_ID,
              "inviteAttributes": {"titleId": TITLE_ID}, "createTime": iso_now(), "expiration": "9999-12-31T23:59:59.999Z"}
    with SESSIONS.lock:
        SESSIONS.handles[hid] = handle
    address = "ms-xbl-%08x://inviteHandleAccept/?invitedXuid=%s&handle=%s&senderXuid=%s" % (
        int(TITLE_ID), invited, hid, sender)
    with INVITES_LOCK:
        PENDING_INVITES.setdefault(str(invited), []).append((PLAYERS.gamertag(sender), address))
    log("invite: %s invited %s to %s" % (PLAYERS.gamertag(sender), PLAYERS.gamertag(invited), session))
    return hid


# ------------------------------------------------------------------------------------------
# 343's own services (Halo Waypoint). The game's requests for https://<host>.halowaypoint.com/...
# arrive as /hw/<host>/...; their routes here start with "@hw/<host>/".
#
# How the game finds them: an Xbox Live title storage file (hogan-service-settings.json) names
# the settings host; the settings document there lists every service by name (an "endpoint":
# authority + path), the authorities (scheme, host, port) and retry policies; then it asks for a
# "Spartan token", which goes with every request after.  Here every endpoint is pointed at this
# server (any *.halowaypoint.com name reaches it through the shim), at /hw2/<endpoint name>, so
# the log says plainly which service the game wanted.
# ------------------------------------------------------------------------------------------
SETTINGS_HOST = "settings.svc.halowaypoint.com"
WAYPOINT_HOST = "hw2.svc.halowaypoint.com"
WAYPOINT_ENDPOINTS = (
    "ContentHacs_GetCardContent", "ContentHacs_GetCardLevelManifest", "ContentHacs_GetFirefightWaveManifest",
    "ContentHacs_GetHW2SpartanRanks", "ContentHacs_GetItemByIdentity", "ContentHacs_GetLeaderContent",
    "ContentHacs_GetPackContent", "ContentHacs_GetPackage", "ContentHacs_GetPlaylistManifest",
    "ContentHacs_MessageOfTheDayCarousel", "Entitlements_GetChallengeEntitlements",
    "Entitlements_GetSandboxEntitlementById", "Packs_DeleteDeckInstanceForPlayer", "Packs_GetCardsForPlayer",
    "Packs_GetDecksForPlayer", "Packs_GetOpenedPackCountForPlayer", "Packs_GetPacksForPlayer",
    "Packs_GetStorefrontForPlayer", "Packs_PatchPackInstanceForPlayer", "Packs_PutDeckInstanceForPlayer",
    "Settings_GetSpartanToken", "Settings_PostMatchKeys", "Stats_GetBanSummary", "Stats_GetPlayerCampaignProgress",
    "Stats_GetPlayerChallenges", "Stats_GetPlayerMatchResult", "Stats_GetPlayerRatings", "Stats_GetPlayerStats",
    "Stats_GetSeasonSummaryForPlayer", "Stats_GetXpForPlayers")
SPARTAN_TOKEN_HOURS = 4
# what the game fills into an endpoint's address (only where it's known to: anything else would
# reach the server as it is, braces and all)
WAYPOINT_FILLS = {"Settings_PostMatchKeys": "/{matchId}"}


def waypoint_settings():
    """the settings document: what the game's parser reads (endpoints, authorities, retry policies,
    and a few values under "Settings")"""
    endpoints = {}
    for name in WAYPOINT_ENDPOINTS:
        endpoints[name] = {
            "AuthorityId": "settings" if name.startswith("Settings_") else "hw2",
            "Path": "/hw2/" + name + WAYPOINT_FILLS.get(name, ""), "QueryString": "", "RetryPolicyId": "once", "TopicName": "",
            "AcknowledgementTypeId": 0, "AuthenticationLifetimeExtensionSupported": False}
    return {
        "Settings": {"HandThatFeedsEntitlementId": "00000000-0000-0000-0000-000000000000",
                     "PackageOrigin": "", "CELLConfig": "", "TelemetryGameSampleRate": 0},
        "Authorities": {a: {"AuthorityId": a, "Scheme": 2, "Hostname": h, "Port": 443}   # (2: https)
                        for a, h in (("settings", SETTINGS_HOST), ("hw2", WAYPOINT_HOST))},
        "RetryPolicies": {"once": {"RetryPolicyId": "once", "TimeoutMs": 30000,
                                   "RetryOptions": {"MaxRetryCount": 0, "RetryDelayMs": 1000, "RetryGrowth": 0,
                                                    "RetryJitterMs": 0, "RetryIfNotFound": False}}},
        "Endpoints": endpoints}


@route("GET", r"titlestorage/global/scids/([0-9a-f-]+)/data/hogan-service-settings\.json,config")
def hogan_service_settings(req, m):
    return Reply(200, {"ServiceConfig": {"SettingsBaseUri": SETTINGS_HOST}})


@route("GET", r"@hw/" + re.escape(SETTINGS_HOST) + r"/settings/([^/]+)/([0-9a-fA-F-]+)")
def waypoint_settings_document(req, m):
    return Reply(200, waypoint_settings())


@route("GET", r"@hw/" + re.escape(SETTINGS_HOST) + r"/hw2/Settings_GetSpartanToken")
def spartan_token(req, m):
    """who the player is, to 343's services: a token this server recognizes again (their ID in it)"""
    if not req.xuid:
        return Reply(401, {"error": "who are you? (no player ID and no name this server knows)"})
    expires = datetime.now(timezone.utc).timestamp() + SPARTAN_TOKEN_HOURS * 3600
    token = "%s.%s" % (req.xuid, hashlib.sha256(("hw2server spartan " + req.xuid).encode()).hexdigest()[:24])
    # (the game reads Xuid and Subject from its own entry, V3Preamble and V3Token from the top, and
    #  sends "<V3Preamble><Subject>;<V3Token>" as X-343-Authorization-Spartan with every request after)
    return Reply(200, {
        "Players": [{"Xuid": int(req.xuid), "Subject": req.xuid}],
        "V3Preamble": "v3=", "V3Token": token,
        "ExpiresUtc": {"ISO8601Date": datetime.fromtimestamp(expires, timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")}})



@route("POST", r"@hw/" + re.escape(SETTINGS_HOST) + r"/hw2/Settings_PostMatchKeys(?:/([^/]*))?")
def post_match_keys(req, m):
    """the keys a party's (or match's) traffic is encrypted with: {"Keys": [{"PlayerXuid", "Key"
    (base64)}]} for the players asked about.  The game waits for its own key before its party is
    ready (state 8; 10 seconds, then it starts over).  Everyone in the same match gets the same
    key - made from the match's ID - so they can all read each other."""
    match = (m.group(1) or "").strip().lower()
    try:
        ask = json.loads(req.body or b"{}")
    except ValueError:
        ask = {}
    xuids = [str(x) for x in (ask.get("PlayerXuids") or []) if str(x).isdigit()]
    if req.xuid and req.xuid not in xuids:
        xuids.append(req.xuid)
    if not match or "{" in match:
        match = "no match id " + ",".join(sorted(xuids))
    raw = hashlib.sha256(("hw2server match key " + match).encode()).digest()[:16]   # (AES-128: the game
    #   takes 16-byte keys only - KeyStore::add_keypair quietly drops any other length, and then
    #   every packet fails to encrypt: "KeyStore::encrypt_data() Encryption failed [UNKNOWN]")
    remember_match_key(match, raw)
    key = base64.b64encode(raw).decode()
    log("match keys for %s: %s" % (match, ", ".join(PLAYERS.gamertag(x) for x in xuids) or "nobody"))
    return Reply(200, {"Keys": [{"PlayerXuid": int(x), "Key": key} for x in xuids]})


MATCH_KEYS = {}            # match id -> 16-byte key (the latest few: the relay reads packets with them)
MATCH_KEYS_LOCK = threading.Lock()


def remember_match_key(match, key):
    with MATCH_KEYS_LOCK:
        MATCH_KEYS.pop(match, None)
        MATCH_KEYS[match] = key
        while len(MATCH_KEYS) > 64:
            MATCH_KEYS.pop(next(iter(MATCH_KEYS)))


def decrypt_game_packet(data):
    """(match id, header length, plaintext) of a game's packet - AES-128-GCM with one of the match
    keys handed out: [header?] nonce(12) tag(16) ciphertext - or None"""
    with MATCH_KEYS_LOCK:
        keys = list(MATCH_KEYS.items())[::-1]
    for off in range(0, min(17, len(data) - 28 + 1)):
        nonce, tag, ct = data[off:off + 12], data[off + 12:off + 28], data[off + 28:]
        for match, key in keys:
            pt = aes_gcm_decrypt(key, nonce, ct, tag)
            if pt is not None:
                return match, off, pt
    return None


def player_colour(xuid):
    """a colour of the player's own, the same every time"""
    h = hashlib.sha256(("hw2server colour " + str(xuid)).encode()).digest()
    hue = h[0] / 255.0
    # a hue at full saturation, a bit dark (readable behind the game's white names)
    i, f = int(hue * 6), hue * 6 - int(hue * 6)
    v, p_, q, t = 0.75, 0.15, 0.75 - 0.6 * f, 0.15 + 0.6 * f
    r, g, b = [(v, t, p_), (q, v, p_), (p_, v, t), (p_, q, v), (t, p_, v), (v, p_, q)][i % 6]
    return int(r * 255), int(g * 255), int(b * 255)


def png_image(width, height, rgb):
    """a plain PNG of one colour"""
    import zlib
    row = b"\x00" + bytes(rgb) * width
    raw = zlib.compress(row * height, 9)
    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data) & 0xffffffff)
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0))
            + chunk(b"IDAT", raw) + chunk(b"IEND", b""))


def uwpshim_request(req, path):
    """the shim's own requests (plain text), and players' pictures"""
    if path == "/uwpshim/gamerpic" and req.command in ("GET", "HEAD"):
        def size(name):
            try:
                return max(1, min(1080, int(req.query.get(name, ["64"])[0])))
            except ValueError:
                return 64
        xuid = (req.query.get("xuid") or [""])[0]
        return Reply(200, png_image(size("w"), size("h"), player_colour(xuid)), ctype="image/png")
    if path == "/uwpshim/players" and req.command == "GET":
        lines = ["%s\t%s" % (x, PLAYERS.gamertag(x)) for x in PLAYERS.everyone_online() if x != req.xuid]
        return Reply(200, ("\n".join(lines) + "\n" if lines else "").encode(), ctype="text/plain; charset=utf-8")
    if path == "/uwpshim/invite" and req.command == "POST":
        parts = [l.strip() for l in req.body.decode("utf-8", "replace").split("\n")]
        if len(parts) < 4 or not all(parts[:3]):
            return Reply(400, b"scid, template, session and who\n", ctype="text/plain")
        scid, template, session = parts[:3]
        n = sum(1 for x in parts[3:] if x and queue_invite(req.xuid, x, scid, template, session))
        return Reply(200, ("ok %d\n" % n).encode(), ctype="text/plain")
    if path == "/uwpshim/invites" and req.command == "GET":
        with INVITES_LOCK:
            mine = PENDING_INVITES.pop(str(req.xuid), [])
        for who, _ in mine:
            log("invite: %s has %s's invite" % (PLAYERS.gamertag(req.xuid), who))
        text = "".join("%s\t%s\n" % (who.replace("\t", " "), address) for who, address in mine)
        return Reply(200, text.encode(), ctype="text/plain; charset=utf-8")
    return None


@route("POST", r"sessiondirectory/handles")
def handle_create(req, m):
    try:
        body = json.loads(req.body or b"{}")
    except ValueError:
        body = {}
    hid = str(uuid.uuid4())
    handle = dict(body, id=hid, ownerXuid=req.xuid, titleId="1667928394",
                  createTime=iso_now(), expiration="9999-12-31T23:59:59.999Z")
    with SESSIONS.lock:
        if body.get("type") == "activity":   # (one activity handle per player)
            for k in [k for k, h in SESSIONS.handles.items()
                      if h.get("type") == "activity" and h.get("ownerXuid") == req.xuid]:
                del SESSIONS.handles[k]
        SESSIONS.handles[hid] = handle
    if body.get("type") == "invite" and body.get("invitedXuid"):
        ref = body.get("sessionRef") or {}
        queue_invite(req.xuid, str(body["invitedXuid"]), ref.get("scid", ""), ref.get("templateName", ""),
                     ref.get("name", ""))
    return Reply(201, handle)


@route("POST", r"sessiondirectory/handles/query")
def handle_query(req, m):
    try:
        body = json.loads(req.body or b"{}")
    except ValueError:
        body = {}
    kind = body.get("type", "activity")
    owners = [str(x) for x in ((body.get("owners") or {}).get("xuids") or [])]
    results = []
    with SESSIONS.lock:
        for hid, h in list(SESSIONS.handles.items()):
            if h.get("type") != kind or (owners and str(h.get("ownerXuid")) not in owners):
                continue
            ref = h.get("sessionRef") or {}
            doc = SESSIONS.docs.get((ref.get("scid"), ref.get("templateName"), ref.get("name")))
            if doc is None:                 # (its session is gone: so is the handle)
                del SESSIONS.handles[hid]
                continue
            system = doc.get("constants", {}).get("system", {})
            props = doc.get("properties", {}).get("system", {})
            results.append(dict(h, relatedInfo={
                "visibility": system.get("visibility", "open"), "joinRestriction": props.get("joinRestriction", "followed"),
                "closed": bool(props.get("closed", False)), "maxMembersCount": system.get("maxMembersCount", 8),
                "membersCount": len(doc.get("members", {}))}))
    return Reply(200, {"results": results})


@route("GET", r"sessiondirectory/handles/([0-9a-f-]+)(/session)?")
def handle_get(req, m):
    with SESSIONS.lock:
        handle = SESSIONS.handles.get(m.group(1))
    if not handle:
        return Reply(404, b"")
    if m.group(2):
        ref = handle.get("sessionRef", {})
        key = (ref.get("scid"), ref.get("templateName"), ref.get("name"))
        doc = SESSIONS.get(key)
        return session_reply(200, doc, key, req) if doc else Reply(404, b"")
    return Reply(200, handle)


@route("PUT", r"sessiondirectory/handles/([0-9a-f-]+)/session")
def handle_session_put(req, m):
    """writing a session through one of its handles: how an accepted invite joins the lobby (the
    game's join goes to the invite's handle, not to the session's own address).  The same as a
    write to the session itself; a handle can't make a session that isn't there."""
    with SESSIONS.lock:
        handle = SESSIONS.handles.get(m.group(1))
    if not handle:
        log("   (no such handle - an old invite?)")
        return Reply(404, b"")
    ref = handle.get("sessionRef", {})
    key = (ref.get("scid"), ref.get("templateName"), ref.get("name"))
    if not SESSIONS.get(key):
        log("   (that handle's session is gone - the lobby closed?)")
        return Reply(404, b"")
    try:
        body = json.loads(req.body or b"{}")
    except ValueError:
        body = {}
    status, doc = SESSIONS.put(key, body, req.xuid)
    return session_reply(status, doc, key, req)


@route("DELETE", r"sessiondirectory/handles/([0-9a-f-]+)")
def handle_delete(req, m):
    with SESSIONS.lock:
        SESSIONS.handles.pop(m.group(1), None)
    return Reply(204, b"")


# achievements: none
@route("GET", r"achievements/users/xuid\((\d+)\)/achievements")
def achievements(req, m):
    return Reply(200, {"achievements": [], "pagingInfo": {"continuationToken": None, "totalRecords": 0}})


# the servers the game measures its ping to before hosting (it picks the best "datacenter"):
# just this one, pinged on UDP port 3075 (QosEcho answers). The squad's leader asks for a relay at
# the location it picked a few seconds after making the squad ("Allocating server ... at hw2 server")
# only when AllocateRelayWhileAlone is in its data\startup\pc.winapp.game.cfg (the kit's "Game files"
# has it). Without it, the leader waits for a second member, who can only join through that relay:
# the first friend in becomes the relay's arbiter and the two games fight over who leads the squad.
QOS_PORT = 3075
QOS_LOCATION = "HW2 server"
# Setups looking for a server on their home network ask on the same port: "HW2FIND1" (to everyone
# on the network, and to each address in turn), and a server answers "HW2HERE1 <port> <name>".
FIND_ASK, FIND_ANSWER = b"HW2FIND1", b"HW2HERE1"
SERVER_PORT = 13600              # (the web port, as started: what a setup that found it should use)


def server_name():
    """what a setup looking for servers shows: the host's name (the gamertag in xbox_live.json
    beside this file), or this computer's"""
    try:
        with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "xbox_live.json"), encoding="utf-8-sig") as f:
            tag = str(json.load(f).get("gamertag") or "").strip()
    except (OSError, ValueError, AttributeError):
        tag = ""
    name = "%s's server" % (tag or socket.gethostname() or "a")
    return re.sub(r"[\x00-\x1f]", "", name)[:40]


# ------------------------------------------------------------------------------------------
# Join codes: the server's internet address (and its port, when it isn't 13600) written as a short
# code to type instead - HW2-XXXX-XXXX. The address is made one number and written with 32 symbols
# that can't be mistaken for each other (no 0, 1, I or O), then a check symbol from the others, so
# a mistyped character is caught. It's another way of writing the address, not a secret: the
# setups (setup-linux.sh, setup-windows.bat) turn codes back into addresses the same way.
# ------------------------------------------------------------------------------------------
CODE_SYMBOLS = "23456789ABCDEFGHJKLMNPQRSTUVWXYZ"
CODE_PORT = 13600                # (a code without a port in it means this one)


def _code_check(values):
    return sum(v * (2 * k + 1) for k, v in enumerate(values)) % 32


def join_code(ip, port=CODE_PORT):
    """the join code for IP (four numbers with dots) and PORT; ValueError if IP isn't one"""
    parts = ip.strip().split(".")
    if len(parts) != 4 or not all(x.isdigit() and int(x) <= 255 for x in parts) or not 0 < port < 65536:
        raise ValueError("not an address with four numbers: %s" % ip)
    n = 0
    for x in parts:
        n = n * 256 + int(x)
    count = 7
    if port != CODE_PORT:
        n, count = n * 65536 + port, 10
    values = []
    for _ in range(count):
        n, v = divmod(n, 32)
        values.append(v)
    values.reverse()
    values.append(_code_check(values))
    text = "".join(CODE_SYMBOLS[v] for v in values)
    return "HW2-" + "-".join(text[i:i + 4] for i in range(0, len(text), 4))


def read_join_code(code):
    """the address ("ip:port") a join code stands for, or None (not a code, or mistyped)"""
    text = re.sub(r"[\s-]", "", code.upper())
    if text.startswith("HW2") and len(text) - 3 in (8, 11):
        text = text[3:]
    if len(text) not in (8, 11) or any(c not in CODE_SYMBOLS for c in text):
        return None
    values = [CODE_SYMBOLS.index(c) for c in text]
    if _code_check(values[:-1]) != values[-1]:
        return None
    n = 0
    for v in values[:-1]:
        n = n * 32 + v
    port = CODE_PORT
    if len(text) == 11:
        if n >= 1 << 48:
            return None
        n, port = divmod(n, 65536)
        if not port:
            return None
    if n >= 1 << 32:
        return None
    return "%s:%d" % (".".join(str(n >> shift & 255) for shift in (24, 16, 8, 0)), port)


def host_of(req):
    host = (req.headers.get("Host") or "127.0.0.1").strip()
    if host.startswith("["):
        return host[1:host.index("]")] if "]" in host else host
    return host.rsplit(":", 1)[0] if host.count(":") == 1 else host


def device_address(host, port, xuid=0):
    """the address in uwpshim's XboxLiveDeviceAddress snapshot format, base64"""
    try:
        ip = socket.inet_aton(socket.gethostbyname(host))
    except OSError:
        ip = socket.inet_aton("127.0.0.1")
    return base64.b64encode(b"HW2A" + bytes([1, 0]) + struct.pack(">H", port) + ip + struct.pack(">Q", xuid)).decode()


@route("GET", r"gameserverds/xplatqosservers")
def qos_servers(req, m):
    host = host_of(req)
    return Reply(200, {"qosServers": [{"serverFqdn": host, "serverSecureDeviceAddress": device_address(host, QOS_PORT),
                                       "targetLocation": QOS_LOCATION}]})


class QosEcho:
    """the game's ping: a few bytes over UDP, expected back as they were"""
    def __init__(self, bind):
        self.sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        self.sock.bind((bind, QOS_PORT))
        self.seen = set()
        self.asked = set()
        threading.Thread(target=self.run, daemon=True).start()
        log("answering pings on UDP %s:%d" % (bind, QOS_PORT))

    def run(self):
        while True:
            try:
                data, addr = self.sock.recvfrom(2048)
                if data.startswith(FIND_ASK):           # (a setup looking for servers on its network)
                    self.sock.sendto(FIND_ANSWER + (" %d %s" % (SERVER_PORT, server_name())).encode("utf-8"), addr)
                    if addr[0] not in self.asked:
                        self.asked.add(addr[0])
                        log("a setup at %s looked for servers on its network: told it about this one" % addr[0])
                    continue
                self.sock.sendto(data, addr)
            except OSError:
                continue
            if addr[0] not in self.seen:
                self.seen.add(addr[0])
                log("ping from %s answered (%d bytes)" % (addr[0], len(data)))


def start_qos(bind):
    try:
        return QosEcho(bind)
    except OSError as e:
        log("can't answer pings on UDP port %d (%s) - hosting will find no server" % (QOS_PORT, e.strerror))
        return None


# ------------------------------------------------------------------------------------------
# the match relay. When a second player joins a lobby, the host's game asks for a relay server
# (Xbox Live's game server allocation: /variants, then /sessionhosts, polling /tickets/../status)
# and every player's game then sends its match traffic to it, over UDP. The answers point at this
# server; its relay port (UDP, the same number as the web port) is where the traffic arrives.
# The game reads these answers by searching the text for "name": so the names and their order
# matter (the port is the "external" after "Relay0" after "portMappings").
# This version records what the games send to the relay, to write the relay from.
# ------------------------------------------------------------------------------------------
RELAY_PORT = 13600          # the first of the relay's ports
RELAY_PORT_COUNT = 16       # (13600-13615)


class RelayPorts:
    """Which relay port each party (or match) is given: one of its own.

    The game keeps its encryption keys by the relay's address, and has a flaw there: when it leaves
    a party it drops that address's key, then sends one last packet anyway - which leaves an empty
    key behind for the address, used instead of the next party's key until Multiplayer resets
    ("KeyStore::encrypt_data() Encryption failed [UNKNOWN]", every packet). 343's relays were each
    somewhere else, so it never showed; here, every party at one address meant that accepting an
    invite (leaving your own party for a friend's) could never connect. So every party gets a port
    of its own - of the ports no game is on, the one left longest ago - and keeps it; the relay
    listens on them all and doesn't mind which a game uses. (Still the same address: leaving a party and joining it again
    fails once, until the game's reset after that failure.)"""

    def __init__(self):
        self.lock = threading.Lock()
        self.ports = list(range(RELAY_PORT, RELAY_PORT + RELAY_PORT_COUNT))   # (then the ones the relay has)
        self.of_match = collections.OrderedDict()    # match ID -> port
        self.last = {}                               # port -> when last given out, or last had a game on it

    def usable(self, ports):
        with self.lock:
            self.ports = list(ports) or self.ports

    def in_use(self, ports, now):
        """(from the relay, all the time: the ports games are on)"""
        with self.lock:
            for port in ports:
                self.last[port] = now

    def port_for(self, match):
        match = (match or "").lower()
        with self.lock:
            port = self.of_match.get(match)
            if port not in self.ports:
                port = min(self.ports, key=lambda p: self.last.get(p, 0.0))
                self.of_match[match] = port
                while len(self.of_match) > 1024:
                    self.of_match.popitem(last=False)
            self.of_match.move_to_end(match)
            self.last[port] = time.time()
            return port


RELAY_PORTS = RelayPorts()


def port_list(ports):
    """("UDP", 13600), ("UDP", 13601) ... as "UDP 13600-13615" (for the log)"""
    out = []
    for proto, port in ports:
        if out and out[-1][0] == proto and out[-1][2] == port - 1:
            out[-1][2] = port
        else:
            out.append([proto, port, port])
    return ", ".join("%s %d" % (p, a) if a == b else "%s %d-%d" % (p, a, b) for p, a, b in out)


def match_of(body):
    """the match a relay is asked for: the match_id in its sessionCookie (the party's ID - the
    party session's correlationId), else the request's own sessionId"""
    try:
        cookie = json.loads(body.get("sessionCookie") or "{}")
    except (ValueError, TypeError):
        cookie = {}
    return (cookie.get("match_id") if isinstance(cookie, dict) else None) or body.get("sessionId") or ""
# the game's relay deployment, in data/db/lists/thunderhead.xml: its GSI set per Xbox Live sandbox
GSI_SET_NAME = "hw2_isbender_2018_02_23_13-pc"
GSI_SETS = ["ee121e0e-b961-4def-ae4c-d7f7dcc6319b", "a9d84859-4623-4a86-82f1-dc05b461c373",
            "bf3f3ac2-ed1a-42da-b193-9be28e1582de", "00000000-0000-0000-0000-000000000000"]
GAME_VARIANT = "6c4d3ad6-7a4c-4b55-a1b9-2b7a1d3d4a01"
TICKETS = {}
TICKETS_LOCK = threading.Lock()


@route("POST", r"gameserverds/titles/(\d+)/variants")
def server_variants(req, m):
    sets = [{"gsiSetId": g, "gsiSetName": GSI_SET_NAME, "gamevariantId": GAME_VARIANT, "selectionOrder": i,
             "minRequiredPlayers": 1, "maxAllowedPlayers": 12} for i, g in enumerate(GSI_SETS)]
    return Reply(200, {"variants": [{"gamevariantId": GAME_VARIANT, "name": GSI_SET_NAME, "isPublisher": True,
                                     "rank": 1, "gameVariantSchemaId": ""}],
                       "variantSchemas": [], "gsiSets": sets})


def allocation(req, ticket):
    host = host_of(req)
    with TICKETS_LOCK:
        body = TICKETS.get(ticket) or {}
    port = RELAY_PORTS.port_for(match_of(body))
    return {"ticketId": ticket, "sessionHostId": ticket, "clusterId": ticket,
            "status": "Fulfilled", "fulfillmentState": "Fulfilled", "hostName": host, "region": QOS_LOCATION,
            "secureContext": device_address(host, port), "pollIntervalMilliseconds": 1000,
            "portMappings": [{"name": "Relay0", "internal": port, "external": port}],
            "description": "the relay of your own server"}


@route("POST", r"gameserverms/titles/(\d+)/sessionhosts")
def server_allocate(req, m):
    ticket = str(uuid.uuid4())
    try:
        body = json.loads(req.body or b"{}")
    except ValueError:
        body = {}
    if not isinstance(body, dict):
        body = {}
    with TICKETS_LOCK:
        TICKETS[ticket] = body
        while len(TICKETS) > 1024:
            del TICKETS[next(iter(TICKETS))]
    reply = allocation(req, ticket)
    log("relay: %s's game asked for a relay (match %s) - it's this server, UDP port %d"
        % (PLAYERS.gamertag(req.xuid), match_of(body) or "?", reply["portMappings"][0]["external"]))
    return Reply(200, reply)


@route("GET", r"gameserverms/titles/(\d+)/tickets/([^/]+)/status")
def server_ticket(req, m):
    return Reply(200, allocation(req, m.group(2)))


# ------------------------------------------------------------------------------------------
# AES-GCM (the games' traffic is AES-128-GCM with the party's match key; Python has no AES of
# its own). Small and slow, which is fine for a relay's handful of packets a second.
# ------------------------------------------------------------------------------------------
def _aes_tables():
    sbox = [0] * 256
    p = q = 1
    while True:                                  # (the S-box, from the field's inverses)
        p = p ^ ((p << 1) & 0xff) ^ (0x1b if p & 0x80 else 0)
        q ^= q << 1; q ^= q << 2; q ^= q << 4; q &= 0xff
        if q & 0x80: q ^= 0x09
        x = q ^ (q << 1 | q >> 7) ^ (q << 2 | q >> 6) ^ (q << 3 | q >> 5) ^ (q << 4 | q >> 4)
        sbox[p] = (x ^ 0x63) & 0xff
        if p == 1: break
    sbox[0] = 0x63
    return sbox
AES_SBOX = _aes_tables()

def _xtime(a):
    return ((a << 1) ^ 0x1b) & 0xff if a & 0x80 else a << 1

def aes_expand_key(key):
    nk = len(key) // 4
    rounds = {4: 10, 6: 12, 8: 14}[nk]
    w = [list(key[4 * i:4 * i + 4]) for i in range(nk)]
    rcon = 1
    for i in range(nk, 4 * (rounds + 1)):
        t = list(w[i - 1])
        if i % nk == 0:
            t = t[1:] + t[:1]
            t = [AES_SBOX[b] for b in t]
            t[0] ^= rcon
            rcon = _xtime(rcon)
        elif nk > 6 and i % nk == 4:
            t = [AES_SBOX[b] for b in t]
        w.append([a ^ b for a, b in zip(w[i - nk], t)])
    return [sum(w[4 * r:4 * r + 4], []) for r in range(rounds + 1)]

def aes_encrypt_block(round_keys, block):
    s = [b ^ k for b, k in zip(block, round_keys[0])]
    last = len(round_keys) - 1
    for r in range(1, last + 1):
        s = [AES_SBOX[b] for b in s]
        s = [s[(i + 4 * (i % 4)) % 16] for i in range(16)]          # ShiftRows (column-major)
        if r != last:
            out = []
            for c in range(4):
                a = s[4 * c:4 * c + 4]
                t = a[0] ^ a[1] ^ a[2] ^ a[3]
                out += [a[i] ^ t ^ _xtime(a[i] ^ a[(i + 1) % 4]) for i in range(4)]
            s = out
        s = [b ^ k for b, k in zip(s, round_keys[r])]
    return bytes(s)

def _ghash_mult(x, y):
    z, v = 0, y
    for i in range(127, -1, -1):
        if (x >> i) & 1: z ^= v
        v = (v >> 1) ^ (0xe1 << 120) if v & 1 else v >> 1
    return z

def _ghash(h, aad, ct):
    def blocks(data):
        for i in range(0, len(data), 16):
            yield int.from_bytes(data[i:i + 16].ljust(16, b"\0"), "big")
    y = 0
    for b in list(blocks(aad)) + list(blocks(ct)):
        y = _ghash_mult(y ^ b, h)
    y = _ghash_mult(y ^ ((len(aad) * 8) << 64 | len(ct) * 8), h)
    return y

def _gcm_ctr(rk, j0, data):
    out = bytearray()
    counter = int.from_bytes(j0[12:], "big")
    for i in range(0, len(data), 16):
        counter = (counter + 1) & 0xffffffff
        ks = aes_encrypt_block(rk, j0[:12] + counter.to_bytes(4, "big"))
        out += bytes(a ^ b for a, b in zip(data[i:i + 16], ks))
    return bytes(out)

def aes_gcm_encrypt(key, nonce, plaintext, aad=b""):
    """(ciphertext, 16-byte tag) - 12-byte nonces only"""
    rk = aes_expand_key(key)
    h = int.from_bytes(aes_encrypt_block(rk, bytes(16)), "big")
    j0 = nonce + b"\0\0\0\1"
    ct = _gcm_ctr(rk, j0, plaintext)
    s = _ghash(h, aad, ct)
    tag = (int.from_bytes(aes_encrypt_block(rk, j0), "big") ^ s).to_bytes(16, "big")
    return ct, tag

def aes_gcm_decrypt(key, nonce, ciphertext, tag, aad=b""):
    """the plaintext, or None when the tag doesn't match (wrong key, or not this format)"""
    rk = aes_expand_key(key)
    h = int.from_bytes(aes_encrypt_block(rk, bytes(16)), "big")
    j0 = nonce + b"\0\0\0\1"
    s = _ghash(h, aad, ciphertext)
    if (int.from_bytes(aes_encrypt_block(rk, j0), "big") ^ s).to_bytes(16, "big")[:len(tag)] != tag:
        return None
    return _gcm_ctr(rk, j0, ciphertext)


# ------------------------------------------------------------------------------------------
# The relay: what 343's relay servers did. Every game in a squad (or match) talks only to the
# relay, over UDP, and the relay passes their traffic on.
#
# Each packet is AES-128-GCM with the squad's match key - nonce(12) tag(16) ciphertext - around
# the game's reliable-delivery layer (BXConnection): a 2-byte length, then fields, each a tag
# byte: 2 = a message (u16 length, u16 sequence number, data), 3/4 = the pieces of a long one (4:
# the last), 10 = a ping (id, u16), 11 = the answer to one (id, u16 delay in ms), 6 = the newest
# sequence number sent, 7 = the next one expected (acknowledging everything before it), 8 = the
# last 7 heard, 1 = disconnect, 5 = resend requests (a count, then the sequence numbers missing), 9 = fragments.
#
# The messages are the relay's own: a type byte, the body, and a machine ID at the end (to whom,
# from the game: 0xff = everyone; from whom, from the relay). 8 = join (the session's ID, the
# game's address, checksum, version, player's Xbox ID and name), 9 = its answer (the same, with
# the machine and client ID given, and the arbiter - the session's first player - named),
# 10 = a player who is in the session, 16 = one who left, 29 = a new arbiter. Anything else is
# the games' own traffic, passed on.
# ------------------------------------------------------------------------------------------
RELAY_FROM_RELAY = 0xfe          # (the machine ID the relay's own messages come from)
RELAY_EVERYONE = 0xff
RELAY_TIMEOUT = 20.0             # seconds without a packet: that game is gone
RELAY_PIECE = 1000               # (longer messages go as pieces)
RELAY_FIELDS_MAX = 0x4c4         # the most a game puts in one packet (1220 bytes of fields): the relay keeps to it too
RELAY_RESEND = 0.3               # seconds: the oldest message a game hasn't acknowledged goes again after this
RELAY_RESEND_ALL = 1.0           # (and any other it hasn't, after this - the game asks for what it's missing sooner)
RELAY_BURST = 16                 # packets at most at a time to one game


def _u16(b, i):
    return b[i] | b[i + 1] << 8


def _p16(v):
    return struct.pack("<H", v & 0xffff)


def _seq_before(a, b):
    """sequence number A comes before B (16 bits, wrapping)"""
    d = (b - a) & 0xffff
    return d != 0 and d < 0x8000


def _relay_str(data, i):
    n, shift = 0, 0
    while True:
        c = data[i]; i += 1
        n |= (c & 0x7f) << shift; shift += 7
        if not c & 0x80:
            break
    return data[i:i + n], i + n


def _relay_put_str(s):
    n, out = len(s), bytearray()
    while n >= 0x80:
        out.append(n & 0x7f | 0x80); n >>= 7
    out.append(n)
    return bytes(out) + s


class RelayConn:
    """one game's connection to the relay: the game's reliable-delivery layer, from the other end"""

    def __init__(self, addr, key, match, port=RELAY_PORT):
        self.addr, self.key, self.match = addr, key, match
        self.port = port             # (the relay's port it came to: answered from the same)
        self.where = (port, addr)
        self.reset()

    def reset(self):
        self.send_next = 0
        self.unacked = {}            # sequence number -> [tag, data, when last sent]
        self.recv_next = 0
        self.early = {}              # sequence number -> (tag, data), arrived before their turn
        self.requested = set()       # sequence numbers the game asked for again (resend requests)
        self.sent_upto = 0xffff      # the newest sequence number sent so far (what field 6 tells the game)
        self.pieces = b""
        self.remote_ack = 0
        self.pongs = []              # pings to answer: (id, when)
        self.ping_id = 0
        self.last_heard = self.last_sent = 0.0
        self.session = None
        self.machine = None
        self.info = None
        self.shown = 0               # (how many of its settings messages the log has shown)
        self.chatty = 0              # (and of its voice and status messages)
        self.channel = 0             # (and of its channel data: settings, and in a match its orders)

    def name(self):
        return self.info["name"] if self.info else "%s:%d" % self.addr

    def receive(self, plain, now):
        """the messages in PLAIN (decrypted), in order, and whether the game said goodbye"""
        out, bye = [], False
        n = _u16(plain, 0)
        f = plain[2:2 + n]
        i = 0
        while i < len(f):
            t = f[i]
            if t == 1:
                bye = True; i += 2
            elif t in (2, 3, 4):
                ln, seq = _u16(f, i + 1), _u16(f, i + 3)
                data = f[i + 5:i + 5 + ln]; i += 5 + ln
                if t == 2 and data[:1] == b"\x08" and seq == 0 and self.recv_next != 0:
                    out.append(("restart", None))           # (the game started over: a new join)
                    self.recv_next = 0
                    self.early.clear()
                if seq == self.recv_next:
                    out += self._take(t, data)
                    self.recv_next = (self.recv_next + 1) & 0xffff
                    while self.recv_next in self.early:
                        out += self._take(*self.early.pop(self.recv_next))
                        self.recv_next = (self.recv_next + 1) & 0xffff
                elif _seq_before(self.recv_next, seq) and len(self.early) < 512:
                    self.early[seq] = (t, data)
            elif t == 5:
                for k in range(f[i + 1]):
                    s = _u16(f, i + 2 + 2 * k)
                    if s in self.unacked:
                        self.requested.add(s)
                i += 2 + 2 * f[i + 1]
            elif t == 7:
                v = _u16(f, i + 1); i += 3
                self.remote_ack = v
                for s in [s for s in self.unacked if _seq_before(s, v)]:
                    del self.unacked[s]
                    self.requested.discard(s)
            elif t in (6, 8):
                i += 3
            elif t == 9:
                i += 11 + _u16(f, i + 1)
            elif t == 10:
                self.pongs.append((f[i + 1], now)); i += 4
            elif t == 11:
                i += 4
            else:
                break
        return out, bye

    @staticmethod
    def peek(plain):
        """PLAIN's (a join at sequence 0 - a connection starting -, the game's 06 and 07), taking nothing"""
        n = _u16(plain, 0)
        f = plain[2:2 + n]
        i, join, newest, expects = 0, False, None, None
        while i < len(f):
            t = f[i]
            if t == 1:
                i += 2
            elif t in (2, 3, 4):
                ln, seq = _u16(f, i + 1), _u16(f, i + 3)
                join = join or (t == 2 and seq == 0 and f[i + 5:i + 6] == b"\x08")
                i += 5 + ln
            elif t == 5:
                i += 2 + 2 * f[i + 1]
            elif t in (6, 7, 8):
                v = _u16(f, i + 1); i += 3
                if t == 6:
                    newest = v
                elif t == 7:
                    expects = v
            elif t == 9:
                i += 11 + _u16(f, i + 1)
            elif t in (10, 11):
                i += 4
            else:
                break
        return join, newest, expects

    def _take(self, tag, data):
        if tag == 2:
            return [("message", data)]
        self.pieces += data
        if tag == 4:
            whole, self.pieces = self.pieces, b""
            return [("message", whole)]
        return []

    def queue(self, payload):
        chunks = [payload[i:i + RELAY_PIECE] for i in range(0, len(payload), RELAY_PIECE)] or [b""]
        for k, c in enumerate(chunks):
            tag = 2 if len(chunks) == 1 else (4 if k == len(chunks) - 1 else 3)
            self.unacked[self.send_next] = [tag, c, 0.0]
            self.send_next = (self.send_next + 1) & 0xffff

    def packets(self, now, force=False):
        """the packets for this game now (encrypted) - none when there's nothing to say yet.

        As the game's own: messages in order, the first the game is missing first; one that doesn't
        fit waits for the next packet (nothing after it goes ahead of it - the game would only hold
        it back and ask for the one missing); what the game asks for again (5) goes at once; the
        oldest it hasn't acknowledged goes again after RELAY_RESEND, the rest after RELAY_RESEND_ALL;
        at most RELAY_FIELDS_MAX bytes of fields a packet, as the game sends; several packets when
        there's more."""
        out = []
        first_unacked = next(iter(self.unacked), None)
        while len(out) < RELAY_BURST:
            fields = bytearray()
            room = RELAY_FIELDS_MAX - 4 - 9              # (the ping, and the 06 07 08 at the end)
            if not out:
                for pid, when in self.pongs[-16:]:
                    fields += b"\x0b" + bytes([pid]) + _p16(min(0xffff, int((now - when) * 1000)))
                self.pongs = []
            took = False
            for seq in sorted(self.requested, key=lambda s: (s - (first_unacked or 0)) & 0xffff):
                entry = self.unacked.get(seq)
                if entry is None or entry[2] == 0.0:      # (gone, or not sent yet: it goes in its turn)
                    self.requested.discard(seq)
                    continue
                if len(fields) + 5 + len(entry[1]) > room:
                    break
                fields += bytes([entry[0]]) + _p16(len(entry[1])) + _p16(seq) + entry[1]
                entry[2] = now
                self.requested.discard(seq)
                took = True
            for seq, entry in self.unacked.items():
                tag, data, last = entry
                due = last == 0.0 or now - last >= (RELAY_RESEND if seq == first_unacked else RELAY_RESEND_ALL)
                if not due:
                    continue
                if len(fields) + 5 + len(data) > room:
                    break                                 # (it goes first in the next packet)
                fields += bytes([tag]) + _p16(len(data)) + _p16(seq) + data
                if last == 0.0:
                    self.sent_upto = seq
                entry[2] = now
                took = True
            if out and not took:
                break
            if not out and not took and not fields and not force and now - self.last_sent < 0.25:
                break
            if not out and not took and not fields and not force and now - self.last_heard > 2.0:
                break                    # (a game gone quiet isn't kept awake - only what it's owed is resent)
            fields += b"\x0a" + bytes([self.ping_id]) + b"\0\0"
            self.ping_id = (self.ping_id + 1) & 0xff
            fields += b"\x06" + _p16(self.sent_upto) + b"\x07" + _p16(self.recv_next) + b"\x08" + _p16(self.remote_ack)
            plain = _p16(len(fields)) + bytes(fields)
            nonce = os.urandom(12)
            ct, tag = aes_gcm_encrypt(self.key, nonce, plain)
            self.last_sent = now
            out.append(nonce + tag + ct)
        return out


class RelaySession:
    def __init__(self, sid):
        self.sid = sid
        self.members = {}            # machine ID -> RelayConn
        self.arbiter = 0             # (Xbox ID)
        self.next_machine = 1
        self.match = None            # the match being started or played here (RelayMatch)
        self.settings = {}           # the leader's latest match settings (channel 5), by kind
        self.settings_by = {}        # (and whose they are: Xbox ID, by kind)


# ------------------------------------------------------------------------------------------
# The match server. 343's relay wasn't only a relay: it ran each match. A game sends it what's
# "for the server" (destination 0xfe), and the games' own code (in "serverless" mode, with no relay,
# those come straight back to the sender) shows what the server did with them:
#   - the squad's commands (join the match, joined it, ...) and the channel data (the match settings,
#     the players' orders) go to everyone, the sender too, from the sender's machine;
#   - the match's start-up is the server's to run. The leader sends the start-up config (30: who
#     plays - three lists of Xbox IDs, the first the humans); every game that gets it answers with
#     its state (32) = 1 "here"; the server answers that with start-up info (33: state, stage, the
#     players - Xbox ID and player slot each -, a time and a byte): stage 1 state 1 "you arrived",
#     and the leader's first settings (each game, the leader too, puts itself in its player slot
#     from them - its team, leader... - and tells everyone, then answers state 2). Once every game
#     has: stage 1 state 3 "everyone's here", on which the leader sends the final settings, built
#     from what everyone told it (sooner, and the players not yet in them are left with no team:
#     everyone a spectator, "0 v 0"). With the final settings: stage 2 state 3, final 3 - choosing
#     leaders, for the time given (a game gives up 8 seconds after it); when it's up, stage 3: off
#     they go, launching - and the server counts them in: channel 3 packets [1, 0x0c, 3, seconds,
#     -1] - and at [.., 0, 0] they start loading (without it a game gives up after 30 seconds,
#     asking to abort: 31). Each game answers loading done with state 3; then stage 4
#     state 3: playing, and from then on a game step (34: step number - from 1 -, 1, length 100 ms,
#     1 frame) every 100 ms - the games' orders in between apply at the next step, the same for
#     everyone since everyone gets them in the same order. (The 1 after the step number is what
#     makes a game take the step: with 0 it drops it, and waits for steps forever - "underflow".)
#   - the server's own packets come "from" 0xff (a game drops anything else "from" 0xfe that isn't
#     the relay's own join answers and the like).
# A game not yet in the match (still joining it) drops what's for the match, so the config and the
# settings are kept and sent to each game that hasn't answered yet: when it says it joined, and
# every 2 seconds until it answers. The first settings go to every game again after it arrived,
# the leader too: before that it has no player slot to put itself in.
# ------------------------------------------------------------------------------------------
RELAY_FROM_SERVER = 0xff
MATCH_STEP = 0.1                     # (seconds: the step length the game's own packets default to)
MATCH_LEADERS = 30                   # (seconds for choosing leaders)
MATCH_FINAL_WAIT = 10                # (seconds to wait for the leader's final settings before choosing leaders anyway)
MATCH_COUNTDOWN = 3                  # (seconds counted down after the launch)


class RelayMatch:
    def __init__(self, config):
        self.config = config         # the leader's start-up config (the message, without its machine)
        self.humans = []             # Xbox IDs, in the config's order (player slots 1, 2, ...)
        self.states = {}             # Xbox ID -> the last state its game reported (32)
        self.settings_sent = set()   # Xbox IDs given the first settings after they arrived
        self.set_up = set()          # (and that answered state 2 after that: in their slots, everyone told)
        self.connected_at = 0.0      # when "everyone's here" went out
        self.config_sent = {}        # Xbox ID -> when the config was last sent to its game
        self.stage = "arriving"      # arriving -> setup -> leaders -> loading -> playing
        self.step = 0
        self.next_step = 0.0
        self.leaders_until = 0.0
        self.countdown = []          # (when, seconds) still to send after the launch
        try:
            n = struct.unpack_from("<I", config, 1)[0]
            self.humans = [struct.unpack_from("<Q", config, 5 + 8 * k)[0] for k in range(min(n, 16))]
        except struct.error:
            pass

    def slot(self, xuid):
        return self.humans.index(xuid) + 1 if xuid in self.humans else 0

    def entries(self, xuids):
        return b"".join(struct.pack("<QII", x, self.slot(x), 0) for x in xuids)

    def info(self, state, stage, xuids, time_ms=0, last=0):
        """start-up info (33)"""
        e = self.entries(xuids)
        return (bytes([33, state, stage]) + struct.pack("<I", len(e) // 16) + e + struct.pack("<I", time_ms)
                + bytes([last]))

    def all_at(self, state):
        return self.humans and all(self.states.get(x, 0) >= state for x in self.humans)


class Relay:
    """the relay itself: UDP, every game's connection, the sessions they joined"""

    def __init__(self, bind):
        self.socks = {}              # the relay's port -> its socket
        failed = []
        for port in range(RELAY_PORT, RELAY_PORT + RELAY_PORT_COUNT):
            s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
            s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
            try:
                s.bind((bind, port))
            except OSError as e:
                s.close()
                failed.append("%d (%s)" % (port, e.strerror))
                continue
            self.socks[port] = s
        if not self.socks:
            raise OSError(0, "none of UDP %d-%d" % (RELAY_PORT, RELAY_PORT + RELAY_PORT_COUNT - 1))
        RELAY_PORTS.usable(sorted(self.socks))
        self.conns = {}              # (the relay's port, (ip, port)) -> RelayConn
        self.sessions = {}           # session ID -> RelaySession
        self.lock = threading.Lock()
        threading.Thread(target=self.run, daemon=True).start()
        threading.Thread(target=self.tick, daemon=True).start()
        log("relay: listening on %s at %s (a port per party)" % (port_list([("UDP", p) for p in sorted(self.socks)]), bind))
        if failed:
            log("relay: can't use UDP port %s - the others will do" % ", ".join(failed))

    # --- the network ---
    def run(self):
        sel = selectors.DefaultSelector()
        for port, s in self.socks.items():
            sel.register(s, selectors.EVENT_READ, port)
        while True:
            for key, _ in sel.select():
                try:
                    data, addr = key.fileobj.recvfrom(65536)
                except OSError:
                    continue
                try:
                    self.handle(data, addr, key.data)
                except Exception as e:           # (one bad packet must not stop the relay)
                    log("relay: ERROR with a packet from %s:%d: %r" % (addr[0], addr[1], e))

    def tick(self):
        while True:
            with self.lock:
                due = [s.match.next_step for s in self.sessions.values() if s.match and s.match.stage == "playing"]
            now = time.time()
            time.sleep(max(0.0, min(due + [now + 0.1]) - now))
            now = time.time()
            with self.lock:
                self.match_tick(now)
                RELAY_PORTS.in_use({conn.port for conn in self.conns.values()}, now)
                for conn in list(self.conns.values()):
                    if now - conn.last_heard > RELAY_TIMEOUT:
                        log("relay: %s went quiet - gone" % conn.name())
                        self.leave(conn)
                        del self.conns[conn.where]
                        continue
                    self.flush(conn, now)

    def flush(self, conn, now, force=False):
        for pkt in conn.packets(now, force):
            try:
                self.socks[conn.port].sendto(pkt, conn.addr)
            except OSError as e:
                log("relay: can't send to %s (%s)" % (conn.name(), e))
                break

    def handle(self, data, addr, port=RELAY_PORT):
        now = time.time()
        where = (port, addr)
        with self.lock:
            conn = self.conns.get(where)
            pt = None
            if conn:
                nonce, tag, ct = data[:12], data[12:28], data[28:]
                pt = aes_gcm_decrypt(conn.key, nonce, ct, tag) if len(data) >= 28 else None
            if pt is None:
                found = decrypt_game_packet(data)
                if not found:
                    log("relay: a packet from %s:%d it can't read (no match key fits) - dropped" % addr)
                    return
                match, off, pt = found
                if conn is None:
                    conn = self.moved(match, pt, addr, port, now)
                if conn is None or conn.match != match:
                    if conn:
                        self.leave(conn)
                    conn = self.conns[where] = RelayConn(addr, MATCH_KEYS[match], match, port)
                    log("relay: %s:%d is connecting to port %d (match %s)" % (addr[0], addr[1], port, match))
            conn.last_heard = now
            events, bye = conn.receive(pt, now)
            for kind, payload in events:
                if kind == "restart":
                    log("relay: %s started its connection over" % conn.name())
                    self.leave(conn)
                    conn.reset(); conn.last_heard = now
                elif kind == "message":
                    self.message(conn, payload, now)
            if bye:
                log("relay: %s said goodbye" % conn.name())
                self.leave(conn)
                del self.conns[where]
                return
            self.flush(conn, now, force=bool(events))

    def moved(self, match, pt, addr, port, now):
        """A game already connected, now at another address - its socket made again after an error
        (from another port), or a router giving it a new port - carrying on the same connection, not
        starting one: found by its match and by where its sequence numbers are, and moved there."""
        try:
            join, newest, expects = RelayConn.peek(pt)
        except (IndexError, struct.error):
            return None
        if join or expects is None:
            return None
        fits = []
        for c in self.conns.values():
            if c.match != match or c.session is None or now - c.last_heard < 0.5:
                continue                              # (another game, or one still talking from where it is)
            behind = (c.send_next - expects) & 0xffff     # what it's still to get from the relay
            if behind > len(c.unacked) + 1:
                continue
            gap = ((newest + 1 - c.recv_next) & 0xffff) if newest is not None else 0
            if gap > 512:
                continue
            fits.append((behind + gap, c))
        fits.sort(key=lambda f: f[0])
        best = fits[0][1] if fits else None
        if len(fits) > 1 and fits[1][0] == fits[0][0]:
            log("relay: a packet from %s:%d could be any of %d quiet connections - not guessed"
                % (addr[0], addr[1], sum(1 for f in fits if f[0] == fits[0][0])))
            best = None
        if best:
            del self.conns[best.where]
            log("relay: %s's game is now at %s:%d (port %d) - the same connection, carried on"
                % (best.name(), addr[0], addr[1], port))
            best.addr, best.port, best.where = addr, port, (port, addr)
            self.conns[best.where] = best
        return best

    # --- the relay's messages ---
    # (the game's names for them, for the log: its packet type table, without the leading "c")
    TYPES = dict(enumerate((
        "TypedPacket ChannelPacket TypedMessageDataPacket KickPacket PingPacket PongPacket WrapperPacket "
        "TypedTextPacket JoinRequestPacket JoinResponsePacket InitPeerPacket VoiceDataPacket VoiceStatePacket "
        "VoiceMutePacket TextchatDataPacket TextchatMutePacket DisconnectSync LanInfoPacket DesyncNotifyPacket "
        "VoteStartPacket VoteResultPacket VotePacket GameResultReportPacket ArbitratedStats MetagameEventPacket "
        "GotoNextMissionPacket PlayersLoadedReadyPacket SynchronizedReadyPacket PlayerInLiveSessionPacket "
        "RelayArbiterChanged RelayGameStartupConfig RelayGameStartupAbortRequest RelayGameStartupPlayerState "
        "RelayGameStartupInfo RelayGameStep FrameChecksum RelayGameEvent RelayGameEnd RelaySpawnServerPacket "
        "RelaySpawnServerResponsePacket RelayRequestServerStatsPacket RelayServerStatsPacket "
        "RelayRequestServerLogPacket RelayLogPacket RelayConfigPacket RelayHttpRequestPacket RelayLockLeaderPacket "
        "FileTransferInfo FileTransferData SpectatorSettingsPacket FileHashesPacket ResignTeamPacket "
        "ResignTeamVotePacket RosterModeValidateDeckPacket RosterModeSendDeckForValidationPacket "
        "RosterModeSendDeckPacket RosterModeSendObfuscatedDeckPacket GameFinalizePacket GameLoadedPacketForUI "
        "PartyHostSettingsPacket PartyMemberSettingsPacket PartyMemberSettingsEchoPacket "
        "PartyMatchMakingJoinCommand PartyMatchMakingSessionJoinCommand GameCommandForPartySession PartyKickRequest "
        "PartyJoinTarget PartyJoinResults PartyMatchMakingStatusInfo PartyAddAICommand PartyVerifyBanState "
        "MigrateRelayPacket PartySpectateGamePacket PartyUINotificationPacket PartyRefreshHoppers "
        "GameNextMissionRequest GameNextMissionCounter PartyRequestStartCoOp PartyResponseStartCoOp "
        "PartyJoinNewParty").split()))

    def message(self, conn, p, now):
        if not p:
            return
        t = p[0]
        chatty, repeated = t in (11, 12, 13, 28, 34, 35), t in (59, 60, 61)
        if (conn.chatty < 4) if chatty else (conn.shown < 12) if repeated else (conn.channel < 40) if t == 1 else True:
            if chatty:
                conn.chatty += 1
            elif repeated:
                conn.shown += 1
            elif t == 1:
                conn.channel += 1
            log("relay:   from %s: type %d (%s), %d bytes%s" % (conn.name(), t, self.TYPES.get(t, "?"), len(p),
                ("" if t == 8 else ", to %s" % self.who(conn, p))))
        if t == 8:
            return self.join(conn, p)
        if not conn.session or len(p) < 5:
            return
        dest = struct.unpack_from("<I", p, len(p) - 4)[0]
        out = p[:-4] + struct.pack("<I", conn.machine)
        if dest == RELAY_EVERYONE:
            for m in conn.session.members.values():
                if m is not conn:
                    m.queue(out); self.flush(m, now, True)
        elif dest == RELAY_FROM_RELAY:
            self.for_server(conn, p, now)
        else:
            m = conn.session.members.get(dest)
            if m:
                m.queue(out); self.flush(m, now, True)

    # --- what's for the server ---
    def send_server(self, m, payload, now):
        m.queue(payload + struct.pack("<I", RELAY_FROM_SERVER)); self.flush(m, now, True)

    def to_everyone(self, conn, p, now):
        """P (from CONN) to everyone in its session, CONN too, from CONN's machine"""
        out = p[:-4] + struct.pack("<I", conn.machine)
        for m in conn.session.members.values():
            m.queue(out); self.flush(m, now, True)

    def member_by_xuid(self, session, xuid):
        for m in session.members.values():
            if m.info and m.info["xuid"] == xuid:
                return m
        return None

    def for_server(self, conn, p, now):
        t, body = p[0], p[:-4]
        session = conn.session
        if not session:
            return
        xuid = conn.info["xuid"] if conn.info else 0
        match = session.match
        if t in (12, 13, 28, 35):
            return                                    # (voice, "in the live session", checksums: kept)
        # (the squad's settings - the leader's (59), a member's (60), the leader's echo of a member's
        #  (61), with the team it was given - go to everyone, like the commands: a game that never gets
        #  the echo of its own keeps asking for "any team", and lands on whichever team the leader's
        #  final settings have room on - both players red, "2 v 0", an instant victory)
        if t == 30:
            match = session.match = RelayMatch(body)
            log("relay: match started up by %s - players %s" % (conn.name(), ", ".join(
                (self.member_by_xuid(session, x).name() if self.member_by_xuid(session, x) else str(x)) for x in match.humans)))
            log("relay:   its start-up config: %s" % body.hex())
            for m in session.members.values():
                self.send_server(m, body, now)
                if m.info:
                    match.config_sent[m.info["xuid"]] = now
            return
        if t == 31:
            log("relay: %s asked to abort the match's start: %s" % (conn.name(), body.hex()))
            session.match = None
            return
        if t == 32:
            state = struct.unpack_from("<I", p, 1)[0] if len(p) >= 9 else 0
            log("relay:   %s's game: state %d" % (conn.name(), state))
            if not match:
                return
            before = match.states.get(xuid, 0)
            match.states[xuid] = max(before, state)
            if state == 1 and xuid in match.humans:
                here = [x for x in match.humans if match.states.get(x, 0) >= 1]
                self.send_server(conn, match.info(1, 1, here), now)          # you arrived
                if 0x10 in session.settings and xuid not in match.settings_sent:
                    match.settings_sent.add(xuid)                          # (and the leader's first settings)
                    conn.queue(session.settings[0x10]); self.flush(conn, now, True)
            if state == 2 and xuid in match.humans and (xuid in match.settings_sent or 0x10 not in session.settings):
                match.set_up.add(xuid)
            if match.stage == "arriving" and all(x in match.set_up for x in match.humans):
                match.stage = "setup"
                match.connected_at = now
                log("relay: everyone's in the match, in their slots - waiting for the leader's final settings")
                for x in match.humans:
                    m = self.member_by_xuid(session, x)
                    if m:
                        self.send_server(m, match.info(3, 1, match.humans), now)
            if match.stage == "loading" and match.all_at(3):
                match.stage = "playing"
                match.step, match.next_step = 1, now
                log("relay: everyone has loaded - the match is on")
                for x in match.humans:
                    m = self.member_by_xuid(session, x)
                    if m:
                        self.send_server(m, match.info(3, 4, match.humans), now)
            return
        if t == 37:
            log("relay: %s says the match is over: %s" % (conn.name(), body[:64].hex()))
            if match:
                match.stage = "over"
            return
        if t == 1 and len(p) >= 3:
            kind, channel = p[1], p[2]
            if channel == 5:
                session.settings[kind] = p[:-4] + struct.pack("<I", conn.machine)
                session.settings_by[kind] = xuid
                log("relay:   %s's match settings (kind %#x): %d bytes" % (conn.name(), kind, len(p)))
            self.to_everyone(conn, p, now)
            if channel == 5 and kind == 0x13 and match and match.stage == "setup":
                self.choose_leaders(session, match, now)
            return
        if t == 64 and match and xuid not in [x for x in match.humans if match.states.get(x, 0) >= 1]:
            self.to_everyone(conn, p, now)
            if xuid in match.humans:
                self.send_server(conn, match.config, now)        # (it's in the match now: its config)
                match.config_sent[xuid] = now
            return
        self.to_everyone(conn, p, now)

    def choose_leaders(self, session, match, now):
        match.stage = "leaders"
        match.leaders_until = now + MATCH_LEADERS
        log("relay: the final settings are out - choosing leaders (%d seconds)" % MATCH_LEADERS)
        for x in match.humans:
            m = self.member_by_xuid(session, x)
            if m:
                self.send_server(m, match.info(3, 2, match.humans, MATCH_LEADERS * 1000, 3), now)

    def match_tick(self, now):
        for session in self.sessions.values():
            match = session.match
            if not match:
                continue
            if match.stage == "arriving":
                for x in match.humans:
                    if match.states.get(x, 0) < 1 and now - match.config_sent.get(x, 0) >= 2.0:
                        m = self.member_by_xuid(session, x)
                        if m:
                            self.send_server(m, match.config, now)
                            match.config_sent[x] = now
            if match.stage == "setup" and now - match.connected_at >= MATCH_FINAL_WAIT:
                log("relay: no final settings from the leader after %d seconds - choosing leaders anyway" % MATCH_FINAL_WAIT)
                self.choose_leaders(session, match, now)
            if match.stage == "leaders" and now >= match.leaders_until:
                match.stage = "loading"
                log("relay: leaders chosen - launching the match, counting down")
                for x in match.humans:
                    m = self.member_by_xuid(session, x)
                    if m:
                        self.send_server(m, match.info(3, 3, match.humans), now)
                match.countdown = [(now + 0.5 + k, n) for k, n in enumerate(range(MATCH_COUNTDOWN, -1, -1))]
            while match.countdown and now >= match.countdown[0][0]:
                n = match.countdown.pop(0)[1]
                tick = bytes([1, 0x0c, 3]) + struct.pack("<II", n, 0 if n == 0 else 0xffffffff)
                for x in match.humans:
                    m = self.member_by_xuid(session, x)
                    if m:
                        self.send_server(m, tick, now)
                if n == 0:
                    log("relay:   ...go: loading")
            if match.stage == "playing":
                while now >= match.next_step:
                    step = bytes([34]) + struct.pack("<I", match.step) + bytes([1, 100, 1])
                    for m in session.members.values():
                        m.queue(step + struct.pack("<I", RELAY_FROM_SERVER))
                    match.step += 1
                    match.next_step += MATCH_STEP
                    if match.step % 600 == 0:
                        log("relay: match step %d" % match.step)

    def who(self, conn, p):
        dest = struct.unpack_from("<I", p, len(p) - 4)[0] if len(p) >= 5 else -1
        if dest == RELAY_EVERYONE:
            return "everyone"
        if dest == RELAY_FROM_RELAY:
            return "the relay"
        m = conn.session.members.get(dest) if conn.session else None
        return m.name() if m else "machine %d" % dest

    def join(self, conn, p):
        try:
            sid = p[1:65].split(b"\0")[0].decode("ascii", "replace")
            info = {"sockaddr": p[65:193], "crc": p[197:201], "version": p[201:205]}
            i = 218
            strs = []
            for _ in range(3):
                s, i = _relay_str(p, i); strs.append(s)
            info["strs"] = strs
            info["xuid"] = struct.unpack_from("<Q", p, i)[0]; i += 8
            name, i = _relay_str(p, i)
            info["name"] = name.decode("utf-8", "replace")
        except (IndexError, struct.error):
            log("relay: a join from %s it can't read" % conn.name())
            return
        if conn.session:
            self.leave(conn)
        # the same player again, on a new connection, while the old one hasn't timed out: the old one is gone
        old_session = self.sessions.get(sid)
        for old in [m for m in (old_session.members.values() if old_session else ()) if m.info["xuid"] == info["xuid"]]:
            log("relay:   %s is back on a new connection: the old one is dropped" % old.name())
            self.leave(old)
        session = self.sessions.get(sid)
        if session is None:
            session = self.sessions[sid] = RelaySession(sid)
        if not session.members:
            session.arbiter = info["xuid"]
        conn.info, conn.session = info, session
        conn.machine = session.next_machine
        session.next_machine = session.next_machine % 200 + 1
        log("relay: %s joined session %s as machine %d%s" % (info["name"], sid, conn.machine,
            " (the arbiter: first in)" if session.arbiter == info["xuid"] else ""))
        # In the order the game needs: everyone in the session introduced (10), itself last - that's
        # how its game learns its own client ID and puts itself in its party - and then the answer (9),
        # which it takes as "connected" and at once looks for itself among the party's members
        # (without itself there: "no party member my clientID", "Unable to join the squad")
        for other in [session.members[k] for k in sorted(session.members)]:
            conn.queue(self.peer_packet(10, session, other))
            other.queue(self.peer_packet(10, session, conn))
            log("relay:   %s and %s are told about each other" % (info["name"], other.name()))
        conn.queue(self.peer_packet(10, session, conn))
        conn.queue(self.peer_packet(9, session, conn))
        session.members[conn.machine] = conn

    def peer_packet(self, kind, session, m):
        """a join answer (9) or a player-in-the-session (10) about M"""
        i = m.info
        return (bytes([kind]) + session.sid.encode()[:64].ljust(64, b"\0") + i["sockaddr"]
                + struct.pack("<I", 0) + i["crc"] + i["version"] + struct.pack("<I", m.machine)
                + struct.pack("<Q", session.arbiter) + b"\0"
                + b"".join(_relay_put_str(s) for s in i["strs"])
                + struct.pack("<Q", i["xuid"]) + _relay_put_str(i["name"].encode())
                + bytes([m.machine & 0xff]) + struct.pack("<I", RELAY_FROM_RELAY))

    def leave(self, conn):
        session = conn.session
        if not session or session.members.get(conn.machine) is not conn:
            conn.session = None
            return
        del session.members[conn.machine]
        conn.session = None
        log("relay: %s left session %s" % (conn.name(), session.sid))
        for m in session.members.values():
            m.queue(b"\x10" + struct.pack("<I", conn.machine) + b"\x01" + struct.pack("<I", RELAY_FROM_RELAY))
        if not session.members:
            del self.sessions[session.sid]
        elif conn.info and session.arbiter == conn.info["xuid"]:
            heir = session.members[min(session.members)]
            session.arbiter = heir.info["xuid"]
            log("relay:   %s is the arbiter now" % heir.name())
            for m in session.members.values():
                m.queue(b"\x1d" + struct.pack("<Q", session.arbiter) + struct.pack("<I", RELAY_FROM_RELAY))


def start_relay(bind):
    try:
        return Relay(bind)
    except OSError as e:
        log("relay: can't use its UDP ports (%s)" % e.strerror)
        return None


# ------------------------------------------------------------------------------------------
# UPnP: asking the router to open the server's ports while it runs (and close them after)
# ------------------------------------------------------------------------------------------
class Upnp:
    SERVICES = ("urn:schemas-upnp-org:service:WANIPConnection:2", "urn:schemas-upnp-org:service:WANIPConnection:1",
                "urn:schemas-upnp-org:service:WANPPPConnection:1")

    def __init__(self):
        self.control = self.service = self.local_ip = None
        self.mapped = []

    def discover(self, timeout=3.0):
        msg = ("M-SEARCH * HTTP/1.1\r\nHOST: 239.255.255.250:1900\r\nMAN: \"ssdp:discover\"\r\nMX: 2\r\n"
               "ST: urn:schemas-upnp-org:device:InternetGatewayDevice:1\r\n\r\n").encode()
        sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        sock.settimeout(timeout)
        locations = []
        try:
            sock.sendto(msg, ("239.255.255.250", 1900))
            while True:
                data, _ = sock.recvfrom(4096)
                mloc = re.search(rb"(?im)^location:\s*(\S+)", data)
                if mloc and mloc.group(1).decode() not in locations:
                    locations.append(mloc.group(1).decode())
        except OSError:
            pass
        finally:
            sock.close()
        for loc in locations:
            if self.use(loc):
                return True
        return False

    def use(self, location):
        """the router's description at location: its port mapping service"""
        try:
            xml = urlopen(location, timeout=5).read()
            root = ElementTree.fromstring(xml)
        except (OSError, ValueError, ElementTree.ParseError):
            return False
        ns = lambda tag: [e for e in root.iter() if e.tag.split("}")[-1] == tag]
        base = next((e.text for e in ns("URLBase") if e.text), location)
        for svc in ns("service"):
            kind = next((c.text for c in svc if c.tag.split("}")[-1] == "serviceType"), "")
            ctrl = next((c.text for c in svc if c.tag.split("}")[-1] == "controlURL"), "")
            if kind in self.SERVICES and ctrl:
                self.service, self.control = kind, urljoin(base, ctrl)
                host = urlsplit(self.control)
                probe = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
                try:
                    probe.connect((host.hostname, host.port or 80))
                    self.local_ip = probe.getsockname()[0]
                finally:
                    probe.close()
                return True
        return False

    def call(self, action, args):
        body = ('<?xml version="1.0"?><s:Envelope xmlns:s="http://schemas.xmlsoap.org/soap/envelope/" '
                's:encodingStyle="http://schemas.xmlsoap.org/soap/encoding/"><s:Body><u:%s xmlns:u="%s">%s'
                '</u:%s></s:Body></s:Envelope>' % (action, self.service,
                "".join("<%s>%s</%s>" % (k, v, k) for k, v in args), action)).encode()
        req = Request(self.control, data=body, method="POST", headers={
            "Content-Type": 'text/xml; charset="utf-8"', "SOAPAction": '"%s#%s"' % (self.service, action)})
        try:
            return 200, urlopen(req, timeout=5).read()
        except OSError as e:
            return getattr(e, "code", 0) or 0, (e.read() if hasattr(e, "read") else b"")

    def external_ip(self):
        status, xml = self.call("GetExternalIPAddress", [])
        mip = re.search(rb"<NewExternalIPAddress>([^<]*)<", xml or b"")
        return mip.group(1).decode() if status == 200 and mip else None

    def add(self, proto, port, lease=3600):
        args = [("NewRemoteHost", ""), ("NewExternalPort", port), ("NewProtocol", proto), ("NewInternalPort", port),
                ("NewInternalClient", self.local_ip), ("NewEnabled", 1),
                ("NewPortMappingDescription", "hw2server %s %d" % (proto, port)), ("NewLeaseDuration", lease)]
        status, xml = self.call("AddPortMapping", args)
        if status != 200 and lease and b"725" in (xml or b""):     # OnlyPermanentLeasesSupported
            args[-1] = ("NewLeaseDuration", 0)
            status, xml = self.call("AddPortMapping", args)
        if status == 200 and (proto, port) not in self.mapped:
            self.mapped.append((proto, port))
        return status == 200

    def remove_all(self):
        for proto, port in self.mapped:
            self.call("DeletePortMapping", [("NewRemoteHost", ""), ("NewExternalPort", port), ("NewProtocol", proto)])
        if self.mapped:
            log("upnp: closed %s on the router" % ", ".join("%s %d" % m for m in self.mapped))
        self.mapped = []


def local_ip_guess():
    """this computer's address on its own network (no packet is sent)"""
    try:
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as probe:
            probe.connect(("192.0.2.1", 9))
            return probe.getsockname()[0]
    except OSError:
        return "this computer"


ADDRESS_FILE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "Address for friends.txt")
JOIN_CODE_FILE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "Join code.txt")


def write_join_code(code):
    """Join code.txt beside this file: the code friends type (None: the file goes, as it'd be old)"""
    try:
        if code is None:
            if os.path.exists(JOIN_CODE_FILE):
                os.remove(JOIN_CODE_FILE)
            return
        with open(JOIN_CODE_FILE, "w", encoding="utf-8", newline="\r\n") as f:
            f.write("Your join code:  %s\n\n"
                    "Friends type it in their setup (choice 3). It changes when your internet address does:\n"
                    "this file always has the one from the last time the server ran.\n" % code)
    except OSError as e:
        log("upnp: couldn't write %s: %s" % (JOIN_CODE_FILE, e))


def tell_friends_address(text):
    """the address friends type in their setup - or why there isn't one - in a file anyone can open"""
    try:
        with open(ADDRESS_FILE, "w", encoding="utf-8", newline="\r\n") as f:
            f.write(text.rstrip("\n") + "\n")
    except OSError as e:
        log("upnp: couldn't write %s: %s" % (ADDRESS_FILE, e))


def start_upnp(ports):
    def run():
        upnp = Upnp()
        if not upnp.discover():
            log("upnp: no router answered (UPnP off, or not on this network) - for friends to reach this "
                "server, forward %s to this PC by hand" % port_list(ports))
            write_join_code(None)
            tell_friends_address(
                "Friends can't reach your server yet: your router didn't answer when the server asked it to\n"
                "open its ports (its UPnP setting is off).\n\n"
                "Either switch UPnP on in your router's settings, or set it to send these to this computer\n"
                "(%s): %s.\n" % (local_ip_guess(), port_list(ports)))
            return
        done = [p for p in ports if upnp.add(*p)]
        missing = [p for p in ports if p not in done]
        ip = upnp.external_ip()
        if done:
            log("upnp: the router opened %s to this PC (%s)" % (port_list(done), upnp.local_ip))
        if missing:
            log("upnp: the router refused %s - forward those by hand" % port_list(missing))
        if ip:
            log("upnp: friends put \"server\": \"%s:%d\" in their xbox_live.json" % (ip, ports[0][1]))
        friend_address = ip if ports[0][1] == 13600 else "%s:%d" % (ip, ports[0][1])
        shared = False      # (a home network's own address, or one the provider shares between customers)
        try:
            shared = any(ipaddress.ip_address(ip or "0.0.0.0") in ipaddress.ip_network(n)
                         for n in ("10.0.0.0/8", "172.16.0.0/12", "192.168.0.0/16", "100.64.0.0/10"))
        except ValueError:
            pass
        if not ip or missing or shared:
            write_join_code(None)
        if not ip or missing:
            tell_friends_address(
                "Friends can't reach your server yet: your router %s.\n\n"
                "Set your router to send these to this computer (%s): %s.\n"
                % ("didn't say what your internet address is" if not ip else
                   "wouldn't open " + port_list(missing), upnp.local_ip, port_list(ports)))
        elif shared:
            tell_friends_address(
                "Friends can't reach your server from the internet: the address your router has (%s) isn't\n"
                "one the internet can reach - your internet provider shares one address between customers,\n"
                "or there's a second router in front of this one.\n\n"
                "Friends in your own home can type this computer's address in their setup instead: %s\n"
                % (ip, upnp.local_ip))
        else:
            code = join_code(ip, ports[0][1])
            write_join_code(code)
            log("upnp: friends' join code: %s" % code)
            tell_friends_address(
                "Tell your friends to type this join code when their setup asks for it (choice 3):\n\n"
                "    %s\n\n"
                "or your address instead:  %s\n\n"
                "(Both come from your internet address, which can change from time to time: this file always\n"
                "has the one from the last time the server ran.)\n" % (code, friend_address))
        atexit.register(upnp.remove_all)
        while True:                           # (leases last an hour: renewed every half hour)
            time.sleep(1800)
            for p in done:
                upnp.add(*p)
    threading.Thread(target=run, daemon=True).start()


# reputation: everyone in good standing
@route("GET", r"userstats/users/xuid\((\d+)\)/scids/([0-9a-f-]+)/stats/(.+)")
def userstats(req, m):
    xuid, scid, names = m.group(1), m.group(2), m.group(3)
    stats = []
    for name in names.split(","):
        name = name.strip()
        if not name:
            continue
        value = "0" if name.lower().endswith("isbad") else "75"
        stats.append({"statname": name, "type": "Integer", "value": value})
    return Reply(200, {"user": {"xuid": xuid, "gamertag": PLAYERS.gamertag(xuid), "stats": stats}})


# ------------------------------------------------------------------------------------------
# live notifications (Xbox Live "real-time activity"): one WebSocket per game, JSON arrays:
#   [1, seq, uri]          subscribe       -> [1, seq, 0, subscriptionId, data]
#   [2, seq, subId]        unsubscribe     -> [2, seq, 0]
#                          an event        <- [3, subscriptionId, data]
# The one that matters is the multiplayer sessions' (".../connections/"): its data is the
# connection id the game puts in its session member, and its events are "shoulder taps" - this
# session changed, fetch it.
# ------------------------------------------------------------------------------------------
WS_GUID = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11"


def compact(obj):
    return json.dumps(obj, separators=(",", ":"))


class WebSocket:
    """the server end of an RFC 6455 connection (frames from the client are masked)"""
    def __init__(self, sock, rfile):
        self.sock, self.rfile = sock, rfile
        self.lock = threading.Lock()
        self.closed = False

    def _read(self, n):
        data = self.rfile.read(n)
        if data is None or len(data) < n:
            raise EOFError
        return data

    def send(self, payload, opcode=1):
        if isinstance(payload, str):
            payload = payload.encode()
        n = len(payload)
        if n < 126:
            head = struct.pack(">BB", 0x80 | opcode, n)
        elif n < 65536:
            head = struct.pack(">BBH", 0x80 | opcode, 126, n)
        else:
            head = struct.pack(">BBQ", 0x80 | opcode, 127, n)
        with self.lock:
            if self.closed and opcode != 8:
                return False
            try:
                self.sock.sendall(head + payload)
                return True
            except OSError:
                self.closed = True
                return False

    def receive(self):
        """the next whole message (opcode, bytes); (8, b"") when it's over"""
        message, kind = b"", None
        while True:
            try:
                b0, b1 = self._read(2)
                n = b1 & 0x7f
                if n == 126:
                    n = struct.unpack(">H", self._read(2))[0]
                elif n == 127:
                    n = struct.unpack(">Q", self._read(8))[0]
                mask = self._read(4) if b1 & 0x80 else b"\0\0\0\0"
                data = bytearray(self._read(n))
            except (EOFError, OSError, ValueError):
                return 8, b""
            for i in range(n):
                data[i] ^= mask[i & 3]
            opcode = b0 & 0x0f
            if opcode == 8:
                self.send(bytes(data[:2]) or struct.pack(">H", 1000), 8)
                self.closed = True
                return 8, bytes(data)
            if opcode == 9:
                self.send(bytes(data), 10)
                continue
            if opcode == 10:
                continue
            if opcode in (1, 2):
                kind, message = opcode, b""
            message += bytes(data)
            if b0 & 0x80:
                return kind or 1, message


class RtaConnection:
    def __init__(self, ws, xuid):
        self.ws, self.xuid = ws, xuid
        self.subs = {}              # subscription id -> uri
        self.session_subs = {}      # subscription id -> its multiplayer sessions connection id


class Rta:
    def __init__(self):
        self.lock = threading.Lock()
        self.session_conns = {}     # sessions connection id -> (RtaConnection, subscription id)
        self.conns = set()
        self.next_sub = 1

    def _drop(self, conn, sub):
        cid = conn.session_subs.pop(sub, None)
        if cid:
            self.session_conns.pop(cid, None)
        return cid

    def run(self, conn):
        name = PLAYERS.gamertag(conn.xuid) if conn.xuid else "someone"
        PLAYERS.rta(conn.xuid, +1)
        with self.lock:
            self.conns.add(conn)
        log("rta: %s connected (live notifications)" % name)
        try:
            while True:
                opcode, payload = conn.ws.receive()
                if opcode == 8:
                    break
                try:
                    msg = json.loads(payload)
                except ValueError:
                    log("rta: %s sent something that isn't JSON: %s" % (name, short(payload, 200)))
                    continue
                self.handle(conn, name, msg)
        finally:
            with self.lock:
                self.conns.discard(conn)
                gone = [self._drop(conn, sub) for sub in list(conn.session_subs)]
            for cid in gone:
                SESSIONS.drop_connection(cid)
            PLAYERS.rta(conn.xuid, -1)
            log("rta: %s disconnected" % name)

    def handle(self, conn, name, msg):
        if not isinstance(msg, list) or not msg:
            return
        if msg[0] == 1 and len(msg) >= 3:                   # subscribe
            seq, uri = msg[1], str(msg[2])
            with self.lock:
                sub = self.next_sub
                self.next_sub += 1
                conn.subs[sub] = uri
            data = None
            who = re.search(r"userpresence\.xboxlive\.com/users/xuid\((\d+)\)/(devices|titles/\d+)", uri, re.I)
            if who:                                         # (their presence now; the SDK wants it)
                data = presence_record(who.group(1))
            if "/connections" in uri.lower() and "sessiondirectory" in uri.lower():
                cid = str(uuid.uuid4())
                with self.lock:
                    conn.session_subs[sub] = cid
                    self.session_conns[cid] = (conn, sub)
                data = {"ConnectionId": cid}
            conn.ws.send(compact([1, seq, 0, sub, data]))
            log("rta: %s subscribed to %s (#%d)" % (name, uri, sub))
        elif msg[0] == 2 and len(msg) >= 3:                 # unsubscribe
            seq, sub = msg[1], msg[2]
            with self.lock:
                conn.subs.pop(sub, None)
                cid = self._drop(conn, sub)
            conn.ws.send(compact([2, seq, 0]))
            if cid:
                SESSIONS.drop_connection(cid)
        else:
            log("rta: %s sent %s" % (name, short(json.dumps(msg), 200)))

    def notify(self, pattern, event):
        """send event on every subscription whose address matches pattern"""
        with self.lock:
            targets = [(c, sub) for c in self.conns for sub, uri in list(c.subs.items()) if re.search(pattern, uri, re.I)]
        for conn, sub in targets:
            conn.ws.send(compact([3, sub, event]))
        return len(targets)

    def tap(self, connection_ids, resource, change, branch):
        """tell these connections that a session changed"""
        with self.lock:
            targets = [self.session_conns[c] for c in connection_ids if c in self.session_conns]
        event = {"shoulderTaps": [{"resource": resource, "changeNumber": change, "branch": branch}]}
        for conn, sub in targets:
            conn.ws.send(compact([3, sub, event]))
        if targets:
            log("rta: told %s that session %s changed (%d)" % (
                ", ".join(PLAYERS.gamertag(c.xuid) for c, _ in targets), resource.split("~")[-1], change))


RTA = Rta()


def presence_changed(xuid, online):
    """a player came online or went offline: everyone's friends list and status follow"""
    friends = {"NotificationType": "Added" if online else "Removed", "Xuids": [str(xuid)]}
    others = r"social\.xboxlive\.com/users/xuid\((?!%s\))\d+\)/friends" % re.escape(str(xuid))
    n = RTA.notify(others, friends)
    RTA.notify(r"userpresence\.xboxlive\.com/users/xuid\(%s\)/devices" % re.escape(str(xuid)),
               "WindowsOneCore:%s" % ("true" if online else "false"))
    RTA.notify(r"userpresence\.xboxlive\.com/users/xuid\(%s\)/titles/" % re.escape(str(xuid)),
               "started" if online else "ended")
    if n:
        log("rta: told %d friends list%s that %s %s" % (n, "" if n == 1 else "s", PLAYERS.gamertag(xuid),
                                                    "came online" if online else "went offline"))


def start_sweeper():
    def run():
        while True:
            time.sleep(15)
            PLAYERS.sweep()
    threading.Thread(target=run, daemon=True).start()


# ------------------------------------------------------------------------------------------
# HTTP
# ------------------------------------------------------------------------------------------
class Handler(BaseHTTPRequestHandler):
    server_version = "hw2server/" + VERSION
    protocol_version = "HTTP/1.1"

    def log_message(self, fmt, *args):   # (our own logging instead)
        pass

    def handle_websocket(self, xuid):
        key = self.headers.get("Sec-WebSocket-Key", "")
        accept = base64.b64encode(hashlib.sha1((key + WS_GUID).encode()).digest()).decode()
        offered = [p.strip() for p in (self.headers.get("Sec-WebSocket-Protocol") or "").split(",") if p.strip()]
        log("-> WebSocket %s  [%s]%s" % (self.path, PLAYERS.gamertag(xuid) if xuid else "no user",
                                          ("  protocol " + offered[0]) if offered else ""))
        if not self.path.startswith("/xbl/rta"):
            log("   <- 404 (no such WebSocket here)")
            self.send_response(404)
            self.send_header("Content-Length", "0")
            self.end_headers()
            return
        self.send_response(101, "Switching Protocols")
        self.send_header("Upgrade", "websocket")
        self.send_header("Connection", "Upgrade")
        self.send_header("Sec-WebSocket-Accept", accept)
        if offered:
            self.send_header("Sec-WebSocket-Protocol", offered[0])
        self.end_headers()
        self.wfile.flush()
        self.close_connection = True
        RTA.run(RtaConnection(WebSocket(self.connection, self.rfile), xuid))

    def identify(self):
        """the player's ID, and whether the key that came with it is theirs"""
        mx = re.search(r"x=(\d+);?([^\s;,]*)", self.headers.get("Authorization", "")
                       or self.headers.get("X-343-Authorization-XBL3", ""))
        if not mx and self.path.startswith("/hw/"):
            # 343's services: the Spartan token this server gave ("v3=<ID>.<...>"), else the name
            ms = re.search(r"(\d{8,20})\.", self.headers.get("X-343-Authorization-Spartan", ""))
            return (ms.group(1) if ms else PLAYERS.xuid_of(self.headers.get("X-Uwpshim-Gamertag"))), True
        xuid = mx.group(1) if mx else None
        ok = PLAYERS.check(xuid, mx.group(2) if mx else None, self.headers.get("X-Uwpshim-Gamertag"))
        if not ok:
            log("?? REFUSED %s %s - player ID %s came with the wrong key (someone else's ID?)"
                % (self.command, self.path, xuid))
        return xuid, ok

    def refuse(self):
        body = b'{"error":"that player ID belongs to someone else on this server"}'
        self.send_response(403)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        if self.command != "HEAD":
            self.wfile.write(body)

    def handle_any(self):
        if self.headers.get("Upgrade", "").lower() == "websocket":
            xuid, ok = self.identify()
            if not ok:
                return self.refuse()
            return self.handle_websocket(xuid)
        length = int(self.headers.get("Content-Length") or 0)
        self.body = self.rfile.read(length) if length > 0 else b""
        parts = urlsplit(self.path)
        self.query = parse_qs(parts.query)
        xuid, ok = self.identify()
        self.xuid = xuid
        if not ok:
            return self.refuse()

        reply = None
        path = parts.path
        if path.startswith("/uwpshim/"):
            reply = uwpshim_request(self, path)
        elif path.startswith("/xbl/") or path.startswith("/hw/"):
            sub = path[len("/xbl/"):] if path.startswith("/xbl/") else "@hw/" + path[len("/hw/"):]
            for method, pattern, fn in ROUTES:
                if method == self.command:
                    m = pattern.match(sub)
                    if m:
                        try:
                            reply = fn(self, m)
                        except Exception as e:   # a bug here must not kill the server
                            log("ERROR in %s: %r" % (fn.__name__, e))
                            reply = Reply(500, {"error": str(e)})
                        break
        known = reply is not None
        if reply is None:
            reply = Reply(404, {"error": "hw2server %s doesn't answer this yet" % VERSION})

        quiet = path == "/uwpshim/invites" and not reply.body      # (every few seconds: only when there's one)
        if not quiet:
            log("%s %s %s  [%s, contract %s]%s" % (
                "->" if known else "?? UNANSWERED", self.command, self.path,
                PLAYERS.gamertag(xuid) if xuid else "no user", self.headers.get("x-xbl-contract-version", "-"),
                ("  body: " + short(self.body)) if self.body else ""))
            if reply.body and reply.headers.get("Content-Type", "").startswith("image/"):
                log("   <- %d (%s, %d bytes)" % (reply.status, reply.headers["Content-Type"], len(reply.body)))
            elif reply.body:
                log("   <- %d %s" % (reply.status, short(reply.body, 300)))
            else:
                log("   <- %d" % reply.status)

        self.send_response(reply.status)
        for k, v in reply.headers.items():
            self.send_header(k, v)
        self.send_header("Content-Length", str(len(reply.body)))
        self.end_headers()
        if self.command != "HEAD":
            self.wfile.write(reply.body)

    do_GET = do_POST = do_PUT = do_DELETE = do_PATCH = do_HEAD = handle_any


def serve(bind, port):
    httpd = ThreadingHTTPServer((bind, port), Handler)
    httpd.daemon_threads = True
    log("hw2server %s listening on %s:%d - set \"server\": \"<this machine>:%d\" in xbox_live.json"
        % (VERSION, bind, port, port))
    return httpd


def main():
    global LOG_FILE
    ap = argparse.ArgumentParser(description="your own server for Halo Wars 2's online services")
    ap.add_argument("--bind", default="0.0.0.0", help="address to listen on (default all)")
    ap.add_argument("--port", type=int, default=13600)
    ap.add_argument("--log", help="also write the log to this file")
    ap.add_argument("--data", help="where players.json is kept (default: next to this file)")
    ap.add_argument("--no-upnp", action="store_true", help="don't ask the router to open the ports")
    ap.add_argument("--join-code", metavar="IP", help="print the join code for this internet address, and stop")
    ap.add_argument("--run", action="store_true",
                    help="start the server, run the command after -- (the game), stop with it")
    ap.add_argument("command", nargs=argparse.REMAINDER)
    a = ap.parse_args()
    if a.join_code:
        try:
            print(join_code(a.join_code, a.port))
        except ValueError as e:
            ap.error(str(e))
        return
    global SERVER_PORT
    SERVER_PORT = a.port
    if a.log:
        LOG_FILE = open(a.log, "a", encoding="utf-8")
    PLAYERS.load(os.path.join(a.data or os.path.dirname(os.path.abspath(__file__)), "players.json"))
    signal.signal(signal.SIGTERM, lambda *_: sys.exit(0))   # (so the router's ports are closed)

    def start_all(bind):
        start_sweeper()
        start_qos(bind)
        start_relay(bind)
        if bind not in ("127.0.0.1", "localhost") and not a.no_upnp:
            start_upnp([("TCP", a.port)] + [("UDP", p) for p in range(RELAY_PORT, RELAY_PORT + RELAY_PORT_COUNT)]
                       + [("UDP", QOS_PORT)])

    if a.run:
        cmd = a.command[1:] if a.command[:1] == ["--"] else a.command
        if not cmd:
            ap.error("--run needs the game's command after --")
        bind = a.bind      # (all addresses, as when it runs on its own: friends can reach it)
        try:
            httpd = serve(bind, a.port)
            start_all(bind)
        except OSError as e:
            # (another hw2server already has the port - a second wrapper line, say: the game
            # still starts, and that one answers it)
            log("port %d is taken (%s): starting the game with the server that has it" % (a.port, e.strerror))
            sys.exit(subprocess.call(cmd))
        threading.Thread(target=httpd.serve_forever, daemon=True).start()
        code = subprocess.call(cmd)
        log("the game ended (%d); server stopping" % code)
        httpd.shutdown()
        sys.exit(code)
    httpd = serve(a.bind, a.port)
    start_all(a.bind)
    try:
        httpd.serve_forever()
    except KeyboardInterrupt:
        log("stopped")


if __name__ == "__main__":
    main()
