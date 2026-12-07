@echo off
REM x64 Native Tools Command Prompt icinde calistir.
cl /nologo /std:c++17 /EHsc /O2 /W3 /DUNICODE /D_UNICODE ^
   main.cpp core.cpp config.cpp widgets.cpp screens.cpp preview.cpp cat.cpp ^
   fivem\process.cpp fivem\game.cpp fivem\esp.cpp fivem\radar.cpp fivem\player.cpp ^
   fivem\aim.cpp fivem\silent.cpp ^
   /link d3d11.lib dxgi.lib d2d1.lib dwrite.lib dcomp.lib pdh.lib user32.lib ole32.lib shell32.lib comdlg32.lib winmm.lib windowscodecs.lib shlwapi.lib psapi.lib ^
   /SUBSYSTEM:WINDOWS /OUT:vortex.exe
if %ERRORLEVEL%==0 echo. && echo Derlendi: vortex.exe
