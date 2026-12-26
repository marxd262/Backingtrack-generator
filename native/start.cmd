@echo off
rem Double-click: starts the app. It builds first only when something that goes into the app changed since the last finished build
rem (build.ps1 -IfChanged); to build in any case: build.ps1 -Run -NoTests. It runs no tests: run_tests.cmd does that.
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0build.ps1" -Run -NoTests -IfChanged || pause
