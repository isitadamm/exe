@echo off
cl /MT /O2 /EHsc MyEngineTest.cpp /link /OUT:MyEngineTest.exe
if errorlevel 1 goto fail
echo Done: MyEngineTest.exe
exit /b 0
:fail
echo BUILD FAILED
exit /b 1