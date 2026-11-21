@echo off
rem Generates config/ModuleId.h, config/TypeIds.h and the files in src/app/kojin/ with kojin.
python "%~dp0..\..\extern\kojin\kojin.py" "%~dp0kojin.def.txt"
