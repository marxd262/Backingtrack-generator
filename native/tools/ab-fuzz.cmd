@echo off
rem A/B set of Task FX: the fuzz behind overdrive or distortion, before (<name>-vorher.wav, the commit before the change) and after
rem (<name>-nachher.wav); LIESMICH.txt and the page say what each pair shows, with the figures. One step: builds the core if btg_session
rem is missing, renders, serves the A/B page. A "vorher" file already there is kept.
cd /d "%~dp0..\.."
if not exist native\build\core\Release\btg_session.exe powershell -NoProfile -ExecutionPolicy Bypass -File native\build.ps1 -NoApp
node native\tools\ab-fuzz.mjs .superpowers\audio-ab\fuzz-fix
if errorlevel 1 pause & exit /b 1
node native\tools\ab-page.mjs --serve .superpowers\audio-ab\fuzz-fix
