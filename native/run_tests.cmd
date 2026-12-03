@echo off
rem Double-click: builds what changed, runs the build's tests (ctest; several minutes), then the sound check against the frozen figures. The page tests (npm run test:app) and the unit tests (npm test) are separate. It does not start the app: start.cmd does that.
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0build.ps1"
if errorlevel 1 goto done
node "%~dp0tools\sound-compare.mjs"
if errorlevel 1 echo. & echo *** SOUND CHECK FAILED: see the cases marked FAIL above ***
:done
pause
