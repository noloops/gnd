@echo off
rem Opens the msgflow viewer. Drop a project folder (with msgflow.txt and kojin.def.txt) into its window.
rem Usage: msgflow-viewer.bat [project folder]
rem Needs python in the PATH. The first call creates the Python environment .venv next to this file.
setlocal
set "TOOL=%~dp0"
set "PYTHON=%TOOL%.venv\Scripts\python.exe"

if not exist "%PYTHON%" (
	python -m venv "%TOOL%.venv" || exit /b 1
)
"%PYTHON%" -m pip install --disable-pip-version-check -q -r "%TOOL%requirements.txt" || exit /b 1

start "" "%TOOL%.venv\Scripts\pythonw.exe" "%TOOL%viewer.py" %*
