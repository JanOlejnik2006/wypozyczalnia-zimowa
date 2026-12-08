@echo off
rem Buduje i uruchamia aplikacje (Windows) - wystarczy dwuklik.
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0odpal.ps1" %*
if errorlevel 1 pause
