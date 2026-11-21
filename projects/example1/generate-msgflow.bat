@echo off
rem Writes msgflow.txt (sender, message, receiver) from the Release firmware build in h533/ with tools/msgflow.
call "%~dp0..\..\tools\msgflow\msgflow.bat" "%~dp0."
