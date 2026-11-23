@echo off
rem Starts the RelWithDebInfo build in a 1280x720 window. Remove the --ui options for fullscreen.
cd /d "%~dp0..\out\build\win-amd64\RelWithDebInfo"
start "" swos.exe --ui.fullscreen=false --ui.window_width=1280 --ui.window_height=720
