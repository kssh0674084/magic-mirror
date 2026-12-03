@echo off
rem Launch JoyMirror in desktop preview mode (no HMD, mouse operable).
setlocal
set UE_ROOT=D:\Program Files\Epic Games\UE_5.7
"%UE_ROOT%\Engine\Binaries\Win64\UnrealEditor.exe" "%~dp0JoyMirror.uproject" -game -windowed -resx=1280 -resy=800 -nohmd -log
endlocal
