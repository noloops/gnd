# msgflow viewer

Shows who sends which message to whom: the result of [msgflow](../msgflow/README.md) (`projects/<project>/msgflow.txt`) together with the modules of kojin (`kojin.def.txt`). Operation: see the docstring of [viewer.py](viewer.py).

The viewer is a window (Tk) and runs on **Windows**, not in the devcontainer: the container has no display. It only reads the project folder, which lies in the WSL instance; Windows reaches it as a network path.

## Install (once)

1. **Python 3** for Windows from [python.org](https://www.python.org/downloads/windows/), with the option *Add python.exe to PATH*. Tk is part of it.
2. **The Python library** [tkinterdnd2](https://pypi.org/project/tkinterdnd2/) (drag and drop) in the version of `requirements.txt`, in PowerShell:

   ```
   python -m pip install --user -r \\wsl.localhost\<distribution>\home\<user>\<clone>\tools\msgflow_viewer\requirements.txt
   ```

   `<distribution>`, `<user>` and `<clone>` are those of the working copy in WSL, e.g. `\\wsl.localhost\Devcontainers\home\me\git\gnd`. In the Windows Explorer the WSL instances are listed under *Linux*.

## Use

1. Write `msgflow.txt` in the devcontainer: task `msgflow: <project>` (Terminal > Run Task).
2. Start the viewer on Windows (PowerShell):

   ```
   python \\wsl.localhost\<distribution>\home\<user>\<clone>\tools\msgflow_viewer\viewer.py
   ```

3. Drag the project folder (e.g. `...\<clone>\projects\example1`) from the Windows Explorer into the window. The folder can also be given on the command line after `viewer.py`. After a new analysis, F5 reloads the files.
