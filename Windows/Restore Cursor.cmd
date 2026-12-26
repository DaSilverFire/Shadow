@echo off
rem Puts back the pointers that are chosen in Windows' settings.
"%~dp0Shadow.exe" --quit
"%~dp0Shadow.exe" --restore
