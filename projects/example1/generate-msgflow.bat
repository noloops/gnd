@echo off
rem Writes msgflow.txt (sender, message, receiver) from the Release firmware build in example1_h533/ with tools/msgflow.
call "%~dp0..\..\tools\msgflow\msgflow.bat" "%~dp0."
