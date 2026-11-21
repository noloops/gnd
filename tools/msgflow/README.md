# msgflow

msgflow analyzes the source code of a firmware project for call sites of the static method template `minerva::Dispatcher::sendMsg`, including the message-type and the receiver enum (which are known at compile time). Run `projects/<project>/generate-msgflow.bat` to analyze a project, the result is written to `projects/<project>/msgflow.txt`. You can visualize the analysis using `msgflow-viewer.bat` by dragging the project folder into its window.

## Technologies and how they work together

The analysis needs to understand C++ the way a compiler does: it has to know types, templates and macros, not just text. msgflow therefore lets a real compiler front end read the code, the same way it is read for the firmware build, and then evaluates what that front end found. Several tools take part in this.

### CMake: the compile commands

[CMake](https://cmake.org) generates the firmware build. With the option [`CMAKE_EXPORT_COMPILE_COMMANDS`](https://cmake.org/cmake/help/latest/variable/CMAKE_EXPORT_COMPILE_COMMANDS.html), it also writes the file `compile_commands.json`: for every source file, the exact command line used to compile it (include folders, defines, CPU options, C++ standard). This is a standard format, read by many tools.

msgflow runs only the configure step of CMake (no build) to get this file. So the analysis sees every file with exactly the settings of the real firmware build, without having to know anything about the project structure.

### arm-none-eabi-gcc: asked, not used for compiling

The firmware is built with the cross compiler [arm-none-eabi-gcc](https://developer.arm.com/downloads/-/arm-gnu-toolchain-downloads), part of the [STM32CubeCLT](https://www.st.com/en/development-tools/stm32cubeclt.html). msgflow does **not** compile anything with it. It only asks the compiler three questions, because only the compiler itself knows the answers:

- **Target:** which processor family the code is built for (`arm-none-eabi`). This decides, for example, that pointers and `long` are 32 bits.
- **System headers:** where the headers of the C and C++ standard libraries for the embedded target are located (newlib, libstdc++).
- **Predefined macros:** the symbols the compiler defines by itself, without any `#define` in the code, e.g. the compiler version (`__GNUC__`), the architecture (`__ARM_ARCH`) or whether a floating point unit is used (`__ARM_FP`). Code and vendor headers (CMSIS, ST) use them in `#if` to choose what is compiled.

These answers depend only on the compiler and its options, not on the source code, so they can be asked before the analysis starts.

### Clang and libclang: reading the code

[Clang](https://clang.llvm.org) is the C/C++ compiler of the LLVM project. Its front end reads source code, runs the preprocessor and turns the code into an [abstract syntax tree (AST)](https://en.wikipedia.org/wiki/Abstract_syntax_tree): a tree of declarations, calls and expressions with their resolved types. [libclang](https://clang.llvm.org/docs/LibClang.html) makes this front end available as a library to other programs. msgflow uses it only to read the code; it does not generate any machine code.

Clang would normally read the code as Clang code for the PC. To make it read the code exactly as arm-none-eabi-gcc does, msgflow passes the answers of the cross compiler to it:

- the **target**, so that types have the sizes of the embedded processor;
- the **system headers** of the cross compiler instead of Clang's own;
- the **predefined macros** of the cross compiler instead of Clang's own. Clang's macros are switched off, and those of arm-none-eabi-gcc are loaded in front of every file. So every `#if` in the code and in the vendor headers takes the same branch as in the firmware build.

Together with the command lines from `compile_commands.json`, libclang thus parses every C++ file of the firmware as arm-none-eabi-gcc sees it.

### Python: putting it together

The script `msgflow.py`:
1. reads `compile_commands.json`,
2. asks arm-none-eabi-gcc for target, system headers and predefined macros,
3. has libclang parse every C++ file with these settings,
4. walks through the AST of each file, collects the message sends and combines the results of all files (including sends inside templates, whose receiver is only known where the template is used),
5. writes `msgflow.txt`.

A **Python library** (also called a package) is code that others have written for Python and that a script can use, here the Python interface to libclang. Libraries are published on [PyPI](https://pypi.org), the Python package index, and installed with [pip](https://pip.pypa.io), the package installer that comes with Python. The library [`libclang`](https://pypi.org/project/libclang/) on PyPI contains both the Python interface and libclang itself, so no separate LLVM installation is needed.

## What has to be installed

- **Python 3** from [python.org](https://www.python.org/downloads/), with `python` in the PATH.
- **STM32CubeCLT**, which contains arm-none-eabi-gcc, CMake and [Ninja](https://ninja-build.org) (the build tool used by CMake), with these in the PATH. It is needed for the firmware build anyway.

Everything else is installed automatically. On its first run, `msgflow.bat` creates a [virtual Python environment](https://docs.python.org/3/library/venv.html) in `tools/msgflow/.venv/`: a private folder with its own copy of the Python libraries, separate from the rest of the computer. pip then installs the libraries listed in `requirements.txt` into it, with fixed versions, so everybody uses the same ones. This needs access to PyPI once. The folder is not checked in.
