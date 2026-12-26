@echo off
setlocal EnableExtensions
cd /d "%~dp0.." || exit /b 1
set "pe=%CD%\build\WinPE_arm64"
set "iso=%CD%\build\WinNeo-arm64.iso"
set "boot=%pe%\media\EFI\Microsoft\Boot"
if exist "%pe%" exit /b 2
if exist "%iso%" exit /b 2
if not exist "build\WinNeoArrival.exe" exit /b 16
if not exist "build\WinNeo.efi" exit /b 3
where copype.cmd || exit /b 4
where MakeWinPEMedia.cmd || exit /b 4
call copype arm64 "%pe%" || exit /b 5
set "wim=%pe%\media\sources\boot.wim"
dism /English /Get-ImageInfo /ImageFile:"%wim%" /Index:1 | findstr /i "Architecture.*arm64" || exit /b 6
dism /Mount-Image /ImageFile:"%wim%" /Index:1 /MountDir:"%pe%\mount" || exit /b 7
copy /y "%~dp0..\build\WinNeoArrival.exe" "%pe%\mount\Windows\System32\WinNeoArrival.exe" || goto discard
copy /y "%~dp0startnet.cmd" "%pe%\mount\Windows\System32\startnet.cmd" || goto discard
dism /Unmount-Image /MountDir:"%pe%\mount" /Commit || exit /b 8
if not exist "%boot%\bootmgfw.efi" (
  copy /b "%pe%\media\EFI\Boot\bootaa64.efi" "%boot%\bootmgfw.efi" || exit /b 9
)
copy /b "%~dp0..\build\WinNeo.efi" "%pe%\media\WinNeo.efi" || exit /b 10
bcdedit /store "%boot%\BCD" /enum all >"%pe%\BCD.txt" || exit /b 11
findstr /i /l "boot.wim" "%pe%\BCD.txt" || exit /b 12
findstr /i /l "boot.sdi" "%pe%\BCD.txt" || exit /b 12
if not exist "%pe%\media\boot\boot.sdi" exit /b 13
call MakeWinPEMedia /ISO "%pe%" "%iso%" || exit /b 14
certutil -hashfile "%iso%" SHA256
exit /b %errorlevel%
:discard
dism /Unmount-Image /MountDir:"%pe%\mount" /Discard
exit /b 15
