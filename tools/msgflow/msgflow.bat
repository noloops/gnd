@echo off
rem Writes <project>\msgflow.txt (sender, message, receiver) from the Release firmware build in <project>\<name>_h533 (<name>: name of the project folder).
rem Usage: msgflow.bat <project folder>
rem Needs python, cmake and ninja in the PATH. The first call creates the Python environment .venv next to this file.
setlocal
set "TOOL=%~dp0"
set "PROJECT=%~f1"
for %%I in ("%PROJECT%") do set "FIRMWARE=%PROJECT%\%%~nxI_h533"
set "PYTHON=%TOOL%.venv\Scripts\python.exe"

if not exist "%PYTHON%" (
	python -m venv "%TOOL%.venv" || exit /b 1
)
"%PYTHON%" -m pip install --disable-pip-version-check -q -r "%TOOL%requirements.txt" || exit /b 1

rem Configure only: creates compile_commands.json, nothing is built.
pushd "%FIRMWARE%" || exit /b 1
cmake --preset Release >nul
set "RESULT=%ERRORLEVEL%"
popd
if not "%RESULT%"=="0" exit /b %RESULT%

"%PYTHON%" "%TOOL%msgflow.py" "%FIRMWARE%\build\Release" "%PROJECT%\msgflow.txt"
