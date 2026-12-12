@echo off
cl /LD /MT /O2 /EHsc extension.cpp /link /OUT:extension.dll
if errorlevel 1 goto fail
echo IDR_EXTENSION_DLL RCDATA "extension.dll" > extension.rc
rc /fo extension.res extension.rc
if errorlevel 1 goto fail
cl /MT /O2 /EHsc /DUNICODE /D_UNICODE host.cpp extension.res /link /SUBSYSTEM:WINDOWS /OUT:Host.exe
if errorlevel 1 goto fail
echo Done: Host.exe + extension.dll
exit /b 0
:fail
echo BUILD FAILED
exit /b 1