#!/usr/bin/env bash
# Halo Wars 2 CE - setup for Linux: your name and the server, written into
# "Game files/xbox_live.json", and whether you own the DLC, written into
# "Game files/store_products.txt". Run it again any time to change them.
export LC_ALL=C
cd "$(dirname "$0")" || exit 1
files="Game files"
if [ ! -f "$files/uwpshim.dll" ]; then
    echo 'The "Game files" folder isn'"'"'t next to this script.'
    echo 'Keep everything from the zip together, and run this from that folder.'
    exit 1
fi
echo
echo '  Halo Wars 2 CE - setup'
echo '  ======================'
echo

# Join codes: an internet address written as HW2-XXXX-XXXX - the address made one number,
# written with 32 symbols that can't be mistaken for each other, and a check symbol at the end
# (hw2server.py makes them the same way). A code with 3 more symbols has a port in it too.
SYMBOLS=23456789ABCDEFGHJKLMNPQRSTUVWXYZ

join_code() {                  # an address with four numbers -> its join code (port 13600)
    local IFS=. a b c d n i v check=0 text=
    local -a vals=()
    read -r a b c d <<< "$1"
    n=$(( (10#$a << 24) | (10#$b << 16) | (10#$c << 8) | 10#$d ))
    for ((i = 0; i < 7; i++)); do vals=( $((n % 32)) "${vals[@]}" ); n=$((n / 32)); done
    for ((i = 0; i < 7; i++)); do check=$(( (check + vals[i] * (2 * i + 1)) % 32 )); done
    vals+=( "$check" )
    for v in "${vals[@]}"; do text+=${SYMBOLS:v:1}; done
    echo "HW2-${text:0:4}-${text:4:4}"
}

read_join_code() {             # a join code -> "address:port" (fails if it isn't one, or is mistyped)
    local t=${1^^} c i rest n=0 check=0 port=13600 last
    local -a vals=()
    t=${t//[[:space:]-]/}
    if [[ $t == HW2* ]] && (( ${#t} - 3 == 8 || ${#t} - 3 == 11 )); then t=${t:3}; fi
    (( ${#t} == 8 || ${#t} == 11 )) || return 1
    for ((i = 0; i < ${#t}; i++)); do
        c=${t:i:1}
        rest=${SYMBOLS%%"$c"*}
        [[ $rest == "$SYMBOLS" ]] && return 1
        vals+=( "${#rest}" )
    done
    last=$(( ${#vals[@]} - 1 ))
    for ((i = 0; i < last; i++)); do
        check=$(( (check + vals[i] * (2 * i + 1)) % 32 ))
        n=$(( n * 32 + vals[i] ))
    done
    (( check == vals[last] )) || return 1
    if (( ${#t} == 11 )); then
        (( n < (1 << 48) )) || return 1
        port=$(( n % 65536 )); n=$(( n / 65536 ))
        (( port > 0 )) || return 1
    fi
    (( n < (1 << 32) )) || return 1
    echo "$(( n >> 24 & 255 )).$(( n >> 16 & 255 )).$(( n >> 8 & 255 )).$(( n & 255 )):$port"
}

four_numbers() {               # "81.2.3.4": four numbers from 0 to 255, with dots
    [[ $1 =~ ^(0|[1-9][0-9]{0,2})\.(0|[1-9][0-9]{0,2})\.(0|[1-9][0-9]{0,2})\.(0|[1-9][0-9]{0,2})$ ]] || return 1
    local i
    for i in 1 2 3 4; do (( BASH_REMATCH[i] <= 255 )) || return 1; done
}

find_servers() {               # the servers on this home network: "address port name" lines
    python3 - <<'PY'
import socket, time
s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
s.setsockopt(socket.SOL_SOCKET, socket.SO_BROADCAST, 1)
s.settimeout(0.2)
targets = ["255.255.255.255"]
try:                                   # (and each address on this network in turn: a firewall lets
    p = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)    # those answers in, as replies)
    p.connect(("192.0.2.1", 9))
    base = p.getsockname()[0].rsplit(".", 1)[0]
    p.close()
    targets += ["%s.%d" % (base, i) for i in range(1, 255)]
except OSError:
    pass
for t in targets:
    try:
        s.sendto(b"HW2FIND1", (t, 3075))
    except OSError:
        pass
found = {}
end = time.time() + 2
while time.time() < end:
    try:
        data, addr = s.recvfrom(2048)
    except socket.timeout:
        continue
    except OSError:
        break
    if data.startswith(b"HW2HERE1 ") and addr[0] not in found:
        parts = data[9:].decode("utf-8", "replace").split(" ", 1)
        if parts[0].isdigit():
            found[addr[0]] = (parts[0], parts[1] if len(parts) > 1 else "a server")
for ip, (port, name) in found.items():
    print(ip, port, name)
PY
}

while :; do
    read -r -p 'Your name in the game - letters, numbers and spaces, up to 15: ' name || exit 1
    name="${name#"${name%%[! ]*}"}"; name="${name%"${name##*[! ]}"}"
    [ -n "$name" ] || continue
    if ! [[ $name =~ ^[A-Za-z0-9\ ]+$ ]]; then echo 'Only letters, numbers and spaces, please.'; continue; fi
    if [ ${#name} -gt 15 ]; then echo "That's longer than 15 characters."; continue; fi
    break
done

code=
hosting=
while :; do
    echo
    echo 'Where is the game server?'
    echo '  1 = on this computer - I'"'"'m hosting'
    echo '  2 = find one on my home network'
    echo '  3 = I have a join code or an address'
    read -r -p 'Type 1, 2 or 3: ' pick || exit 1

    if [ "$pick" = 1 ]; then
        server=127.0.0.1:13600
        hosting=1
        echo
        echo 'For friends over the internet: type your public IP to make your join code'
        echo '(search "what is my IP" - use the one with dots), or just press Enter to skip.'
        while :; do
            read -r -p 'Your public IP: ' ip || exit 1
            ip="${ip// /}"
            [ -n "$ip" ] || break
            if ! four_numbers "$ip"; then echo "That isn't an IP with four numbers, like 81.2.3.4."; continue; fi
            case "$ip" in
                10.*|127.*|0.*|192.168.*|169.254.*|172.1[6-9].*|172.2[0-9].*|172.3[01].*)
                    echo 'That'"'"'s an address inside your home network, not your public IP.'
                    echo 'Search "what is my IP" to see your public one.'
                    continue ;;
                100.6[4-9].*|100.[7-9][0-9].*|100.1[01][0-9].*|100.12[0-7].*)
                    echo 'That address is one your internet provider shares between customers, so friends over'
                    echo 'the internet can'"'"'t reach a server here. "README for hosts.txt" says more.'
                    break ;;
            esac
            code=$(join_code "$ip")
            printf 'Your join code:  %s\r\n\r\nFriends type it in their setup (choice 3). It changes when your public IP does:\r\nrun this setup again then, and choose 1, for the new one.\r\n' "$code" > 'Join code.txt'
            break
        done
        break
    fi

    if [ "$pick" = 2 ]; then
        if ! command -v python3 >/dev/null 2>&1; then
            echo
            echo 'Searching needs Python 3, which isn'"'"'t on this computer.'
            echo 'Choose 3 instead, and type the host'"'"'s address or join code.'
            continue
        fi
        echo
        echo 'Looking for servers on your home network...'
        mapfile -t found < <(find_servers)
        if [ ${#found[@]} -eq 0 ]; then
            echo 'No server answered. Has the host started their server (hw2server.py)?'
            echo 'You can also choose 3, and type their address or join code.'
            continue
        fi
        for i in "${!found[@]}"; do
            read -r fip fport fname <<< "${found[i]}"
            echo "  $((i + 1)) = $fname ($fip)"
        done
        while :; do
            if [ ${#found[@]} -eq 1 ]; then prompt='Type 1 (or Enter to look again): '; else prompt="Type 1 to ${#found[@]} (or Enter to look again): "; fi
            read -r -p "$prompt" which || exit 1
            [ -n "$which" ] || continue 2
            if [[ $which =~ ^[0-9]+$ ]] && (( which >= 1 && which <= ${#found[@]} )); then
                read -r fip fport fname <<< "${found[which - 1]}"
                server="$fip:$fport"
                break 2
            fi
        done
    fi

    if [ "$pick" = 3 ]; then
        while :; do
            read -r -p 'The join code (like HW2-3AJ6-2S63) or the address: ' answer || exit 1
            answer="${answer// /}"
            [ -n "$answer" ] || continue
            plain="${answer^^}"; plain="${plain//-/}"
            if [[ ${answer^^} == HW2* ]] || { [[ $answer != *[.:]* ]] && (( ${#plain} == 8 || ${#plain} == 11 )); }; then
                if server=$(read_join_code "$answer"); then break; fi
                echo "That code isn't right - check it, and type it again."
                continue
            fi
            if ! [[ $answer =~ ^[A-Za-z0-9.:-]+$ ]]; then
                echo "That doesn't look like an address - only letters, numbers, dots, a dash or a colon."; continue
            fi
            server="$answer"
            [[ $server == *:* ]] || server="$server:13600"
            break
        done
        break
    fi
done

echo
echo 'Do you own the Halo Wars 2 DLC? That'"'"'s the Season Pass and Awakening the Nightmare,'
echo 'or the Complete or Ultimate Edition, which have them.'
echo '  y = yes, unlock it all'
echo '  n = no'
while :; do
    read -r -p 'Type y or n: ' answer || exit 1
    answer="${answer// /}"
    case "${answer,,}" in
        y|yes) dlc=1; break ;;
        n|no) dlc=0; break ;;
    esac
done

if ! printf '{\n    "gamertag": "%s",\n    "server": "%s"\n}\n' "$name" "$server" > "$files/xbox_live.json"; then
    echo "Couldn't write $files/xbox_live.json."; exit 1
fi
# The DLC: Owned on the Complete Edition lines of store_products.txt (the "# --- Complete
# Edition" part, up to the next "# ---"), 1 or 0 - each line as it was apart from that
store="$files/store_products.txt"
if [ ! -f "$store" ]; then
    echo "$store isn't there, so the DLC can't be set. Keep everything from the zip together."; exit 1
fi
if ! awk -v own="$dlc" '
        /^# ---/ { part = ($0 ~ /^# --- Complete Edition/) }
        part && !/^[ \t]*#/ { sub(/\| *[01] *\|/, "| " own " |") }
        { print }' "$store" > "$store.new" || ! mv -f "$store.new" "$store"; then
    rm -f "$store.new"
    echo "Couldn't change $store."; exit 1
fi
echo
echo "Done: you're \"$name\", playing on $server."
if [ "$dlc" = 1 ]; then echo 'The DLC is unlocked.'; else echo 'The DLC stays locked.'; fi
if [ -n "$code" ]; then
    echo
    echo "Your join code for friends over the internet:  $code"
    echo '(It'"'"'s in "Join code.txt" in this folder too.)'
fi
echo
echo 'Now copy everything in the "Game files" folder into your Halo Wars 2 folder - the one'
echo 'with HaloWars2_WinAppDX12Final.exe in it - and let it replace the files there.'
if [ -n "$hosting" ]; then
    echo
    echo 'You'"'"'re the host, so start the server every time, before the game. Open a terminal in'
    echo 'your Halo Wars 2 folder and type:  python3 hw2server.py'
    echo 'Leave it open while you play. For friends over the internet, forward TCP 13600,'
    echo 'UDP 13600-13615 and UDP 3075 on your router to this computer ("README for hosts.txt").'
    echo
fi
echo 'Then start the game with Proton (GE-Proton).'
if [ ! -f "$files/msvcp140_app.dll" ] || [ ! -f "$files/vcruntime140_app_orig.dll" ]; then
    echo
    echo 'The game also needs Microsoft'"'"'s runtime files beside it (msvcp140_app.dll and the rest).'
    echo 'They'"'"'re Microsoft'"'"'s, so they aren'"'"'t part of this kit. If your Halo Wars 2 folder doesn'"'"'t have'
    echo 'them already: run setup-windows.bat once on a Windows PC, then copy the files ending in'
    echo '_app.dll, and vcruntime140_app_orig.dll, from its "Game files" folder into your Halo Wars 2 folder.'
fi
if command -v xdg-open >/dev/null 2>&1; then
    echo 'The "Game files" folder opens now.'
    xdg-open "$files" >/dev/null 2>&1 &
fi
