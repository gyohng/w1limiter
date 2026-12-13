@echo off

REM Called by wraptool instead of signtool; the last argument is the file to sign

for %%a in (%*) do set "p=%%~a"
"%~dp0..\tools\busybox64.exe" sh "%~dp0windows-sign_all.sh" "%p%"
