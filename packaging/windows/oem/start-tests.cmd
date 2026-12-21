@echo off
rem Runs the tests of packaging/test-windows.sh from the shared folder and switches Windows off, also when there are none:
rem the script on the host waits for that and reads the results.
set "TESTS=\\host.lan\Data\windows-tests\run-tests.ps1"

rem the network may come up after the logon, ping waits two seconds
for /l %%i in (1,1,60) do (
    if exist "%TESTS%" goto run
    ping.exe -n 3 127.0.0.1 >nul
)
goto off

:run
powershell.exe -NoLogo -NoProfile -ExecutionPolicy Bypass -File "%TESTS%"

:off
shutdown.exe /s /f /t 0
