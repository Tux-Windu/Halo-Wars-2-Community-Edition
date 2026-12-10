@echo off
rem Halo Wars 2 CE - setup for Windows: your name and the server, written into
rem "Game files\xbox_live.json", and whether you own the DLC, written into
rem "Game files\store_products.txt". Run it again any time to change them.
setlocal EnableExtensions EnableDelayedExpansion
title Halo Wars 2 CE - setup
set "FILES=%~dp0Game files"
if not exist "%FILES%\uwpshim.dll" (
    echo The "Game files" folder isn't next to this file.
    echo Keep everything from the zip together, and run this from that folder.
    echo.
    pause
    exit /b 1
)
rem Join codes: an internet address written as HW2-XXXX-XXXX - the address made one number,
rem written with 32 symbols that can't be mistaken for each other, and a check symbol at the end
rem (hw2server.py makes them the same way). A code with 3 more symbols has a port in it too.
set "SYMBOLS=23456789ABCDEFGHJKLMNPQRSTUVWXYZ"
set "CODE="
set "HOSTING="
echo.
echo   Halo Wars 2 CE - setup
echo   ======================
echo.
call :runtime
set /a EMPTY=0

:name
set "NAME="
set /p "NAME=Your name in the game - letters, numbers and spaces, up to 15: "
if not defined NAME call :empty && goto name
if not defined NAME exit /b 1
set /a EMPTY=0
rem (only spaces: asked again - the trimming below then always has something else to stop at)
set "LEFT=!NAME: =!"
if not defined LEFT goto name
:trim_front
if "!NAME:~0,1!"==" " set "NAME=!NAME:~1!" & goto trim_front
:trim_back
if "!NAME:~-1!"==" " set "NAME=!NAME:~0,-1!" & goto trim_back
if not defined NAME goto name
rem (what's left once every letter, number and space is taken out must be nothing)
set "LEFT=!NAME!"
for %%c in (a b c d e f g h i j k l m n o p q r s t u v w x y z 0 1 2 3 4 5 6 7 8 9) do call :strip %%c
if defined LEFT set "LEFT=!LEFT: =!"
if defined LEFT (
    echo Only letters, numbers and spaces, please.
    goto name
)
if not "!NAME:~0,15!"=="!NAME!" (
    echo That's longer than 15 characters.
    goto name
)

:host
echo.
echo Where is the game server?
echo   1 = on this computer - I'm hosting
echo   2 = find one on my home network
echo   3 = I have a join code or an address
set "PICK="
set /p "PICK=Type 1, 2 or 3: "
if not defined PICK call :empty && goto host
if not defined PICK exit /b 1
set /a EMPTY=0
if "!PICK!"=="1" goto hosting
if "!PICK!"=="2" goto search
if "!PICK!"=="3" goto address
goto host

:hosting
set "SERVER=127.0.0.1:13600"
set "HOSTING=1"
echo.
echo For friends over the internet: type your public IP to make your join code
echo (search "what is my IP" - use the one with dots), or just press Enter to skip.
:public
set "IP="
set /p "IP=Your public IP: "
if not defined IP goto write
set "IP=!IP: =!"
if not defined IP goto write
call :fournumbers "!IP!"
if errorlevel 1 (
    echo That isn't an IP with four numbers, like 81.2.3.4.
    goto public
)
call :homeaddress
if errorlevel 2 (
    echo That address is one your internet provider shares between customers, so friends over
    echo the internet can't reach a server here. "README for hosts.txt" says more.
    goto write
)
if errorlevel 1 (
    echo That's an address inside your home network, not your public IP.
    echo Search "what is my IP" to see your public one.
    goto public
)
call :joincode
> "%~dp0Join code.txt" (
    echo Your join code:  !CODE!
    echo.
    echo Friends type it in their setup ^(choice 3^). It changes when your public IP does:
    echo run this setup again then, and choose 1, for the new one.
)
goto write

:search
echo.
echo Looking for servers on your home network...
set /a FOUND=0
for /f "usebackq tokens=1,2*" %%a in (`powershell -NoProfile -Command "$u=New-Object Net.Sockets.UdpClient; $u.EnableBroadcast=$true; $u.Client.ReceiveTimeout=300; $m=[Text.Encoding]::ASCII.GetBytes('HW2FIND1'); [void]$u.Send($m,$m.Length,(New-Object Net.IPEndPoint([Net.IPAddress]::Broadcast,3075))); $end=[DateTime]::Now.AddSeconds(2); $seen=@{}; while([DateTime]::Now -lt $end){ $ep=New-Object Net.IPEndPoint([Net.IPAddress]::Any,0); try{ $d=$u.Receive([ref]$ep) }catch{ continue }; $t=[Text.Encoding]::UTF8.GetString($d); $k=$ep.Address.ToString(); if($t.StartsWith('HW2HERE1 ') -and -not $seen.ContainsKey($k)){ $seen[$k]=1; $p=$t.Substring(9).Split(' ',2); Write-Output ($k+' '+$p[0]+' '+$p[1]) } }" 2^>nul`) do (
    set /a FOUND+=1
    set "FIP!FOUND!=%%a"
    set "FPORT!FOUND!=%%b"
    set "FNAME!FOUND!=%%c"
)
if !FOUND!==0 (
    echo No server answered. Has the host started their server ^(hw2server.py^)?
    echo You can also choose 3, and type their address or join code.
    goto host
)
for /l %%i in (1,1,!FOUND!) do call :showfound %%i
set "ASK=Type 1 to !FOUND!, or press Enter to look again: "
if !FOUND!==1 set "ASK=Type 1, or press Enter to look again: "
:which
set "WHICH="
set /p "WHICH=!ASK!"
if not defined WHICH call :empty && goto search
if not defined WHICH exit /b 1
set /a EMPTY=0
set "LEFT=!WHICH!"
for %%c in (0 1 2 3 4 5 6 7 8 9) do call :strip %%c
if defined LEFT goto which
if !WHICH! lss 1 goto which
if !WHICH! gtr !FOUND! goto which
call set "SERVER=%%FIP!WHICH!%%:%%FPORT!WHICH!%%"
goto write

:address
set "SERVER="
set /p "SERVER=The join code (like HW2-3AJ6-2S63) or the address: "
if not defined SERVER call :empty && goto address
if not defined SERVER exit /b 1
set /a EMPTY=0
set "SERVER=!SERVER: =!"
if not defined SERVER goto address
rem (a join code: it starts with HW2, or it's 8 or 11 letters and numbers with no dot or colon)
set "ISCODE="
if /i "!SERVER:~0,3!"=="HW2" set "ISCODE=1"
set "T=!SERVER:-=!"
set "LEFT=!T!"
for %%c in (. :) do call :strip %%c
if "!LEFT!"=="!T!" (
    call :length "!T!"
    if !LEN!==8 set "ISCODE=1"
    if !LEN!==11 set "ISCODE=1"
)
if defined ISCODE (
    call :readcode "!SERVER!"
    if errorlevel 1 (
        echo That code isn't right - check it, and type it again.
        goto address
    )
    goto write
)
set "LEFT=!SERVER!"
for %%c in (a b c d e f g h i j k l m n o p q r s t u v w x y z 0 1 2 3 4 5 6 7 8 9 . -) do call :strip %%c
if defined LEFT set "LEFT=!LEFT::=!"
if defined LEFT (
    echo That doesn't look like an address - only letters, numbers, dots, a dash or a colon.
    goto address
)
if "!SERVER::=!"=="!SERVER!" set "SERVER=!SERVER!:13600"

:write
call :askdlc
if errorlevel 1 exit /b 1
rem (errorlevel back to 0 first: an empty answer, or a check above, leaves it set - then only
rem the file not being written sets it below)
ver > nul
> "%FILES%\xbox_live.json" (
    echo {
    echo     "gamertag": "!NAME!",
    echo     "server": "!SERVER!"
    echo }
)
if errorlevel 1 (
    echo Couldn't write "%FILES%\xbox_live.json".
    pause
    exit /b 1
)
call :dlcfile
if errorlevel 1 (
    echo Couldn't change "%FILES%\store_products.txt". Keep everything from the zip together.
    pause
    exit /b 1
)
echo.
echo Done: you're "!NAME!", playing on !SERVER!.
if "!DLC!"=="1" (echo The DLC is unlocked.) else echo The DLC stays locked.
if defined CODE (
    echo.
    echo Your join code for friends over the internet:  !CODE!
    echo ^(It's in "Join code.txt" in this folder too.^)
)
echo.
echo Now copy everything in the "Game files" folder into your Halo Wars 2 folder - the one
echo with HaloWars2_WinAppDX12Final.exe in it - and let it replace the files there.
if defined HOSTING (
    echo.
    echo You're the host, so start the server every time, before the game. Open a terminal in your
    echo Halo Wars 2 folder ^(right click in it, Open in Terminal^) and type:  py hw2server.py
    echo Leave it open while you play. For friends over the internet, forward TCP 13600,
    echo UDP 13600-13615 and UDP 3075 on your router to this computer ^("README for hosts.txt"^).
    echo.
)
echo The "Game files" folder opens now.
echo.
start "" explorer "%FILES%"
pause
exit /b 0

rem Microsoft's VC++ runtime, which the game needs beside it (msvcp140_app.dll and the rest):
rem copied into "Game files" from the Microsoft.VCLibs.140.00 package Windows already has. It's
rem Microsoft's, so it isn't part of this kit. Nothing to do when it's there already.
:runtime
if exist "%FILES%\msvcp140_app.dll" if exist "%FILES%\vcruntime140_app_orig.dll" exit /b 0
set "VCLIBS="
for /f "usebackq delims=" %%p in (`powershell -NoProfile -Command "$p=@(Get-AppxPackage -Name Microsoft.VCLibs.140.00); $b=$null; for($i=0; $i -lt $p.Count; $i++){ $x=$p[$i]; if($x.Architecture -eq 'X64' -and ($b -eq $null -or [version]$x.Version -gt [version]$b.Version)){ $b=$x } }; if($b){ Write-Output $b.InstallLocation }" 2^>nul`) do set "VCLIBS=%%p"
if not defined VCLIBS goto runtime_missing
if not exist "!VCLIBS!\msvcp140_app.dll" goto runtime_missing
copy /y "!VCLIBS!\vcruntime140_app.dll" "%FILES%\vcruntime140_app_orig.dll" >nul || goto runtime_missing
for %%d in (msvcp140_app.dll vccorlib140_app.dll concrt140_app.dll vcruntime140_1_app.dll) do (
    copy /y "!VCLIBS!\%%d" "%FILES%\%%d" >nul || goto runtime_missing
)
for %%d in (msvcp140_1_app.dll msvcp140_2_app.dll msvcp140_atomic_wait_app.dll msvcp140_codecvt_ids_app.dll vcamp140_app.dll vcomp140_app.dll) do (
    if exist "!VCLIBS!\%%d" copy /y "!VCLIBS!\%%d" "%FILES%\%%d" >nul
)
echo Microsoft's runtime files, which the game needs, are now in "Game files" too - copied from
echo this PC's Windows.
echo.
exit /b 0
:runtime_missing
echo Couldn't find Microsoft's runtime files on this PC (the Microsoft.VCLibs.140.00 package),
echo which the game needs beside it. Installing an app from the Microsoft Store adds them; then
echo run this setup again. If your Halo Wars 2 folder already has msvcp140_app.dll and
echo vcruntime140_app_orig.dll, you can carry on without them.
echo.
exit /b 0

rem whether they own the DLC, in DLC: 1 (yes) or 0 (no)
:askdlc
echo.
echo Do you own the Halo Wars 2 DLC? That's the Season Pass and Awakening the Nightmare,
echo or the Complete or Ultimate Edition, which have them.
echo   y = yes, unlock it all
echo   n = no
:askdlc_again
set "ANSWER="
set /p "ANSWER=Type y or n: "
if not defined ANSWER call :empty && goto askdlc_again
if not defined ANSWER exit /b 1
set /a EMPTY=0
set "ANSWER=!ANSWER: =!"
if /i "!ANSWER!"=="y" set "DLC=1" & exit /b 0
if /i "!ANSWER!"=="yes" set "DLC=1" & exit /b 0
if /i "!ANSWER!"=="n" set "DLC=0" & exit /b 0
if /i "!ANSWER!"=="no" set "DLC=0" & exit /b 0
goto askdlc_again

rem the DLC: Owned on the Complete Edition lines of "Game files\store_products.txt" (its
rem "# --- Complete Edition" part, up to the next "# ---") set to DLC, each line as it was apart
rem from that. The new copy replaces the file only with every line in it. (The file has no empty
rem lines: for /f would leave them out, and echo would print "ECHO is off." for one.)
:dlcfile
set "STORE=%FILES%\store_products.txt"
if not exist "%STORE%" exit /b 1
if exist "%STORE%.new" del "%STORE%.new"
set "PART="
set /a LINES=0, COPIED=0
for /f "usebackq delims=" %%l in ("%STORE%") do (
    set "L=%%l"
    if "!L:~0,5!"=="# ---" set "PART="
    if "!L:~0,22!"=="# --- Complete Edition" set "PART=1"
    if defined PART if not "!L:~0,1!"=="#" (
        if "!DLC!"=="1" set "L=!L:| 0 |=| 1 |!"
        if "!DLC!"=="0" set "L=!L:| 1 |=| 0 |!"
    )
    >>"%STORE%.new" echo !L!
    set /a LINES+=1
)
if !LINES!==0 exit /b 1
if exist "%STORE%.new" for /f "usebackq delims=" %%l in ("%STORE%.new") do set /a COPIED+=1
if not !COPIED!==!LINES! (
    if exist "%STORE%.new" del "%STORE%.new"
    exit /b 1
)
move /y "%STORE%.new" "%STORE%" > nul
exit /b

rem server number %1 of those found: its line in the list
:showfound
call set "SN=%%FNAME%~1%%"
call set "SI=%%FIP%~1%%"
echo   %~1 = !SN! (!SI!)
exit /b 0

rem an empty answer: asked again (success), unless 20 came in a row - the input has ended
:empty
set /a EMPTY+=1
if !EMPTY! geq 20 (
    echo No answer - stopping.
    exit /b 1
)
exit /b 0

rem every copy of the character %1 taken out of LEFT (any case). Only while something is left:
rem cmd gives an empty (undefined) variable's substitution back as text ("v=")
:strip
if defined LEFT set "LEFT=!LEFT:%~1=!"
exit /b 0

rem the length of %1 (up to 64), in LEN - by comparing it with its own beginning, never reading
rem past its end (some cmd versions give text back for that)
:length
set "LS=%~1"
set /a LEN=0
if not defined LS exit /b 0
for /l %%n in (1,1,64) do (
    call set "LP=%%LS:~0,%%n%%"
    if "!LP!"=="!LS!" (
        set /a LEN=%%n
        exit /b 0
    )
)
set /a LEN=65
exit /b 0

rem %1 is four numbers from 0 to 255 with dots, with no leading zeros (errorlevel 0); O1-O4 are them
:fournumbers
set "O1=" & set "O2=" & set "O3=" & set "O4=" & set "O5="
for /f "tokens=1-5 delims=." %%a in ("%~1") do (
    set "O1=%%a" & set "O2=%%b" & set "O3=%%c" & set "O4=%%d" & set "O5=%%e"
)
if defined O5 exit /b 1
if not defined O4 exit /b 1
set "LEFT=%~1"
for %%c in (0 1 2 3 4 5 6 7 8 9 .) do call :strip %%c
if defined LEFT exit /b 1
set "LS=%~1"
if not "!LS:..=!"=="!LS!" exit /b 1
if "!LS:~0,1!"=="." exit /b 1
if "!LS:~-1!"=="." exit /b 1
for %%o in (!O1! !O2! !O3! !O4!) do (
    set "P=%%o"
    if not "!P:~0,3!"=="!P!" exit /b 1
    if "!P:~0,1!"=="0" if not "!P!"=="0" exit /b 1
    if %%o gtr 255 exit /b 1
)
exit /b 0

rem O1-O4: 1 for an address inside a home network, 2 for one a provider shares, 0 otherwise
:homeaddress
if !O1!==10 exit /b 1
if !O1!==127 exit /b 1
if !O1!==0 exit /b 1
if !O1!==192 if !O2!==168 exit /b 1
if !O1!==169 if !O2!==254 exit /b 1
if !O1!==172 if !O2! geq 16 if !O2! leq 31 exit /b 1
if !O1!==100 if !O2! geq 64 if !O2! leq 127 exit /b 2
exit /b 0

rem the join code for O1-O4 (port 13600), in CODE
:joincode
set "BITS=000"
for %%o in (!O1! !O2! !O3! !O4!) do call :tobits %%o 8
set "TEXT="
set /a CHECK=0
for /l %%i in (0,1,6) do (
    set /a "S=%%i*5, W=%%i*2+1"
    call set "CH=%%BITS:~!S!,5%%"
    call :frombits "!CH!" 5
    call set "TEXT=!TEXT!%%SYMBOLS:~!VAL!,1%%"
    set /a "CHECK=(CHECK+VAL*W) %% 32"
)
call set "TEXT=!TEXT!%%SYMBOLS:~!CHECK!,1%%"
set "CODE=HW2-!TEXT:~0,4!-!TEXT:~4,4!"
exit /b 0

rem the address and port a join code (%1) stands for, in SERVER - errorlevel 1 if it isn't one
:readcode
set "T=%~1"
set "T=!T: =!"
set "T=!T:-=!"
if not defined T exit /b 1
set "LEFT=!T!"
for %%c in (a b c d e f g h i j k l m n o p q r s t u v w x y z 0 1 2 3 4 5 6 7 8 9) do call :strip %%c
if defined LEFT exit /b 1
call :length "!T!"
set /a LEN3=LEN-3
if /i "!T:~0,3!"=="HW2" (
    if !LEN3!==8 set "T=!T:~3!" & set /a LEN=8
    if !LEN3!==11 set "T=!T:~3!" & set /a LEN=11
)
if not !LEN!==8 if not !LEN!==11 exit /b 1
set /a LAST=LEN-1
set "BITS="
set /a CHECK=0
for /l %%i in (0,1,%LAST%) do (
    call set "C=%%T:~%%i,1%%"
    call :symbol
    if errorlevel 1 exit /b 1
    if %%i lss !LAST! (
        set /a "CHECK=(CHECK+VAL*(%%i*2+1)) %% 32"
        call :tobits !VAL! 5
    ) else (
        if not !VAL!==!CHECK! exit /b 1
    )
)
set "PORT=13600"
if !LEN!==8 (
    if not "!BITS:~0,3!"=="000" exit /b 1
    set "BITS=!BITS:~3!"
) else (
    if not "!BITS:~0,2!"=="00" exit /b 1
    call :frombits "!BITS:~34,16!" 16
    set "PORT=!VAL!"
    set "BITS=!BITS:~2,32!"
    if !PORT!==0 exit /b 1
)
call :frombits "!BITS:~0,8!" 8
set "A1=!VAL!"
call :frombits "!BITS:~8,8!" 8
set "A2=!VAL!"
call :frombits "!BITS:~16,8!" 8
set "A3=!VAL!"
call :frombits "!BITS:~24,8!" 8
set "SERVER=!A1!.!A2!.!A3!.!VAL!:!PORT!"
exit /b 0

rem the value (0-31) of the symbol in C, in VAL - errorlevel 1 if it isn't one
:symbol
for /l %%j in (0,1,31) do (
    call set "SC=%%SYMBOLS:~%%j,1%%"
    if /i "!SC!"=="!C!" (
        set /a VAL=%%j
        exit /b 0
    )
)
exit /b 1

rem %1 (a number) written as %2 binary digits, added to the end of BITS
:tobits
set /a "V=%~1"
set "B="
for /l %%k in (1,1,%~2) do (
    set /a "R=V %% 2, V=V / 2"
    set "B=!R!!B!"
)
set "BITS=!BITS!!B!"
exit /b 0

rem the number the %2 binary digits %1 stand for, in VAL
:frombits
set "B=%~1"
set /a VAL=0, BL=%~2-1
for /l %%k in (0,1,%BL%) do (
    call set "D=%%B:~%%k,1%%"
    set /a "VAL=VAL*2+D"
)
exit /b 0
