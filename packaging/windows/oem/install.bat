@echo off
rem dockur copies this folder to C:\OEM and runs this file once, at the first logon after Windows is installed.

rem Programs from the shared folder start without a security question, it counts as the local intranet.
reg.exe add "HKCU\Software\Microsoft\Windows\CurrentVersion\Internet Settings\ZoneMap\Domains\host.lan" /v file /t REG_DWORD /d 1 /f

rem The tests run at every logon, and Windows logs on by itself as it starts.
reg.exe add "HKCU\Software\Microsoft\Windows\CurrentVersion\Run" /v SetsmithTests /t REG_SZ /d "cmd.exe /d /c C:\OEM\start-tests.cmd" /f

rem Whether this first logon still sees the new entry is a matter of time, so the tests wait for the next one.
shutdown.exe /r /f /t 0
