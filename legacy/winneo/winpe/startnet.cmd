@echo off
set "log=X:\WinNeo.log"
echo WinNeo PE01 %PROCESSOR_ARCHITECTURE% >"%log%"
ver >>"%log%"
type "%log%"
echo WinNeo PE02 wpeinit
wpeinit >>"%log%" 2>&1
echo WinNeo PE03 wpeinit result %errorlevel% >>"%log%"
type "%log%"
X:\Windows\System32\WinNeoArrival.exe
echo WinNeo PE04 reporter result %errorlevel% >>"%log%"
type "%log%"
echo RAM log %log%
