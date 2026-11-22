# Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
# SPDX-License-Identifier: BSL-1.0

"""msgflow: lists who sends which message to whom, from the compile commands of a firmware build.

Usage: python msgflow.py <project folder>

Analyzes the firmware <project folder>/<name>_h533 (<name>: name of the project folder) and writes
<project folder>/msgflow.txt. First CMake configures the firmware with its preset Release (cmake and ninja in the
PATH): this writes compile_commands.json to <name>_h533/build/Release, nothing is built. Each C++ file is parsed with libclang as the cross compiler (arm-none-eabi-g++) sees it: the compiler is
asked for its target, system include folders and predefined macros.

Output, one line per send, sorted, without duplicates:

    <sender class> <message> <receiver>

    sender class    full name of the class that contains the call; for class templates without template
                    arguments, e.g. minerva::drv::UartFor; outside of classes the function, e.g. main()
    message         full name of the message type, e.g. messages::ButtonClicked
    receiver        literal of config::ModuleId, e.g. LedModule

Rules:
- Counted are calls of minerva::Dispatcher::sendMsg<kReceiver>(msg).
- If kReceiver is a template parameter (a sendMsg inside a template), the receivers are taken from the places where
  the template is used with a concrete config::ModuleId, also across several template levels. A template that is
  never used sends nothing.
- Files in the system include folders of the compiler are not analyzed.
- A parse error stops the tool: the result would be incomplete. Sends that cannot be resolved are reported as
  warnings and left out.
"""

import os
import re
import subprocess
import sys
import time
from pathlib import Path

import clang.cindex as ci

SEND_CLASS = "minerva::Dispatcher"
SEND_FUNCTION = "sendMsg"
RECEIVER_ENUM = "config::ModuleId"

K = ci.CursorKind
CPP_SUFFIXES = {".cpp", ".cc", ".cxx"}
FUNCTION_KINDS = {K.FUNCTION_DECL, K.CXX_METHOD, K.CONSTRUCTOR, K.DESTRUCTOR, K.CONVERSION_FUNCTION,
                  K.FUNCTION_TEMPLATE}
CLASS_KINDS = {K.CLASS_DECL, K.STRUCT_DECL, K.UNION_DECL, K.CLASS_TEMPLATE,
               K.CLASS_TEMPLATE_PARTIAL_SPECIALIZATION}
SCOPE_KINDS = CLASS_KINDS | {K.NAMESPACE, K.ENUM_DECL}
TEMPLATE_KINDS = {K.CLASS_TEMPLATE, K.CLASS_TEMPLATE_PARTIAL_SPECIALIZATION, K.FUNCTION_TEMPLATE}

# Options of the compile command that the compiler needs to report its predefined macros.
MACRO_OPTION_PREFIXES = ("-m", "-f", "-O", "-std=")
# Options of the compile command that are not passed to libclang (with value: the next argument is dropped too).
DROPPED_OPTIONS = {"-c", "-MD", "-MMD", "-MP"}
DROPPED_OPTIONS_WITH_VALUE = {"-o", "-MF", "-MT", "-MQ"}
# Predefined macros of GCC that are not passed to libclang: they describe the types _Float32, _Float64, _Float128,
# _Float32x and _Float64x, which clang does not know in C++. libstdc++ (from GCC 14 on, e.g. <limits>) uses these
# types whenever the macros are defined.
DROPPED_MACROS = re.compile(r"^#define __FLT(32|64|128)X?_\w*.*\n?", re.MULTILINE)


class Error(Exception):
    pass


def warn(text):
    print(f"msgflow: warning: {text}", file=sys.stderr)


# ---------------------------------------------------------------------------------------------------------------
# Cross compiler

class Compiler:
    """What libclang needs to know about the cross compiler for one set of options."""

    def __init__(self, executable, options):
        self.target = self._run(executable, ["-dumpmachine"]).stdout.strip()
        query = [*options, "-x", "c++", "-E", "-"]
        self.macros = DROPPED_MACROS.sub("", self._run(executable, ["-dM", *query]).stdout)
        self.include_folders = self._include_folders(self._run(executable, ["-v", *query]).stderr)

    @staticmethod
    def _run(executable, arguments):
        result = subprocess.run([executable, *arguments], input="", capture_output=True, text=True)
        if result.returncode != 0:
            raise Error(f"{executable} {' '.join(arguments)} failed:\n{result.stderr}")
        return result

    @staticmethod
    def _include_folders(verbose_output):
        folders = []
        inside = False
        for line in verbose_output.splitlines():
            if line.startswith("#include <...>"):
                inside = True
            elif line.startswith("End of search list"):
                break
            elif inside:
                folder = os.path.normcase(os.path.normpath(line.strip()))
                if folder not in folders:
                    folders.append(folder)
        if not folders:
            raise Error("the compiler reports no system include folders")
        return folders


def split_command(command):
    """Returns (compiler, options for libclang, options for the macro query) of a compile command."""
    compiler, *arguments = command.arguments
    source = os.path.normcase(os.path.normpath(os.path.join(command.directory, command.filename)))
    options = []
    skip_next = False
    for argument in arguments:
        if skip_next:
            skip_next = False
        elif argument in DROPPED_OPTIONS_WITH_VALUE:
            skip_next = True
        elif argument in DROPPED_OPTIONS or argument.startswith(("-W", "--driver-mode=")):
            pass  # warnings (with -Werror) are the business of the compiler, not of this analysis
        elif os.path.normcase(os.path.normpath(os.path.join(command.directory, argument))) == source:
            pass
        else:
            options.append(argument)
    macro_options = [option for option in options if option.startswith(MACRO_OPTION_PREFIXES)]
    return compiler, options, macro_options


# ---------------------------------------------------------------------------------------------------------------
# AST helpers

def full_name(cursor):
    """Full name with namespaces and classes, without template arguments."""
    parts = []
    while cursor is not None and cursor.kind != K.TRANSLATION_UNIT:
        if cursor.kind in SCOPE_KINDS or cursor.kind in FUNCTION_KINDS:
            parts.append(cursor.spelling or "(anonymous)")
        cursor = cursor.semantic_parent
    return "::".join(reversed(parts))


def template_key(template):
    """Same key for a template and for its specializations: scope and name."""
    parent = template.semantic_parent
    return (parent.get_usr() if parent is not None else "", template.spelling)


def is_receiver_type(type_):
    declaration = type_.get_canonical().get_declaration()
    return declaration.kind == K.ENUM_DECL and full_name(declaration) == RECEIVER_ENUM


def receiver_parameter_index(parameter):
    """(template key, index among the config::ModuleId parameters) of a template parameter."""
    template = parameter.semantic_parent
    if template is None or template.kind not in TEMPLATE_KINDS:
        return None
    receiver_parameters = [child.get_usr() for child in template.get_children()
                           if child.kind == K.TEMPLATE_NON_TYPE_PARAMETER and is_receiver_type(child.type)]
    return template_key(template), receiver_parameters.index(parameter.get_usr())


def receiver_argument(expression):
    """A config::ModuleId template argument: ("literal", name) or ("parameter", template key, index)."""
    target = expression.referenced
    if target is not None and target.kind == K.ENUM_CONSTANT_DECL:
        return ("literal", target.spelling)
    if target is not None and target.kind == K.TEMPLATE_NON_TYPE_PARAMETER:
        position = receiver_parameter_index(target)
        if position is not None:
            return ("parameter", *position)
    return None


def receiver_arguments(children):
    return [receiver_argument(child) for child in children
            if child.kind == K.DECL_REF_EXPR and is_receiver_type(child.type)]


def sender_name(function):
    if function is None:
        return None
    parent = function.semantic_parent
    if parent is not None and parent.kind in CLASS_KINDS:
        return full_name(parent)
    return full_name(function) + "()"


def message_name(expression):
    type_ = expression.type
    if type_.kind in (ci.TypeKind.LVALUEREFERENCE, ci.TypeKind.RVALUEREFERENCE):
        type_ = type_.get_pointee()
    declaration = type_.get_canonical().get_declaration()
    return full_name(declaration) if declaration.kind in CLASS_KINDS else None


def location(cursor):
    return f"{cursor.location.file.name}:{cursor.location.line}"


# ---------------------------------------------------------------------------------------------------------------
# Analysis

class Facts:
    """Collected over all translation units."""

    def __init__(self):
        self.sends = set()        # (sender, message, receiver)
        self.pending = set()      # (template key, index, sender, message, location): receiver is a parameter
        self.uses = {}            # template key -> set of tuples of receiver arguments
        self.call_sites = set()   # (file, line) of every call of SEND_CLASS::SEND_FUNCTION, resolved or not


def callee(call):
    """The name expression of a call (e.g. Dispatcher::sendMsg<...>), below implicit conversions."""
    children = list(call.get_children())
    expression = children[0] if children else None
    while expression is not None and expression.kind == K.UNEXPOSED_EXPR:
        expression = next(iter(expression.get_children()), None)
    return expression


def is_send_call(call):
    target = call.referenced
    if target is not None and target.kind == K.CXX_METHOD:  # concrete call
        return target.spelling == SEND_FUNCTION and full_name(target.semantic_parent) == SEND_CLASS
    name = callee(call)  # call inside a template: the callee is an unresolved name
    if name is None or name.referenced is None or name.referenced.spelling != SEND_FUNCTION:
        return False
    return any(child.kind == K.TYPE_REF and full_name(child.referenced) == SEND_CLASS
               for child in name.get_children())


def collect_send(call, function, facts):
    facts.call_sites.add((Path(os.path.normpath(call.location.file.name)).as_posix(), call.location.line))
    name = callee(call)
    arguments = list(call.get_arguments()) or list(call.get_children())[1:]
    receivers = receiver_arguments(name.get_children()) if name is not None else []
    sender = sender_name(function)
    message = message_name(arguments[0]) if arguments else None
    if sender is None or message is None or len(receivers) != 1 or receivers[0] is None:
        warn(f"{location(call)}: send not resolved (sender {sender}, message {message})")
    elif receivers[0][0] == "literal":
        facts.sends.add((sender, message, receivers[0][1]))
    else:
        facts.pending.add((*receivers[0][1:], sender, message, location(call)))


def collect_use(cursor, facts):
    """Records where a template is used with config::ModuleId arguments."""
    children = list(cursor.get_children())
    for position, child in enumerate(children):  # class template: Name<...> in a type
        if child.kind == K.TEMPLATE_REF and child.referenced is not None:
            arguments = receiver_arguments(children[position + 1:])
            if arguments:
                facts.uses.setdefault(template_key(child.referenced), set()).add(tuple(arguments))
    target = cursor.referenced  # function template: name<...>() in a call
    if cursor.kind in (K.DECL_REF_EXPR, K.MEMBER_REF_EXPR) and target is not None and target.kind in FUNCTION_KINDS:
        arguments = receiver_arguments(children)
        if arguments:
            facts.uses.setdefault(template_key(target), set()).add(tuple(arguments))


def walk(cursor, function, skipped_folders, facts):
    for child in cursor.get_children():
        file = child.location.file
        if file is not None and os.path.normcase(os.path.normpath(file.name)).startswith(skipped_folders):
            continue
        inner = child if child.kind in FUNCTION_KINDS and child.is_definition() else function
        if child.kind == K.CALL_EXPR and is_send_call(child):
            collect_send(child, inner, facts)
        collect_use(child, facts)
        walk(child, inner, skipped_folders, facts)


def resolve(facts):
    """Replaces template parameters by the receivers of the places where the templates are used."""
    todo = list(facts.pending)
    done = set()
    while todo:
        item = todo.pop()
        if item in done:
            continue
        done.add(item)
        key, index, sender, message, where = item
        for arguments in facts.uses.get(key, set()):  # a template that is never used sends nothing
            argument = arguments[index] if index < len(arguments) else None
            if argument is None:
                warn(f"{where}: receiver of a use of template {key[1]} not resolved")
            elif argument[0] == "literal":
                facts.sends.add((sender, message, argument[1]))
            else:
                todo.append((*argument[1:], sender, message, where))


def analyze(build_folder):
    database = ci.CompilationDatabase.fromDirectory(str(build_folder))
    index = ci.Index.create()
    compilers = {}
    facts = Facts()
    commands = [command for command in database.getAllCompileCommands()
                if Path(command.filename).suffix.lower() in CPP_SUFFIXES]
    if not commands:
        raise Error(f"no C++ files in {build_folder / 'compile_commands.json'}")

    print(f"Call sites for {SEND_CLASS}::{SEND_FUNCTION}:", flush=True)
    printed_files = set()
    for command in commands:
        executable, options, macro_options = split_command(command)
        key = (executable, tuple(macro_options))
        if key not in compilers:
            compilers[key] = Compiler(executable, macro_options)
        compiler = compilers[key]

        macro_file = str(build_folder / "msgflow_predefined_macros.h")  # only in memory, not written
        arguments = [f"--target={compiler.target}", "-nostdinc", "-undef", "-include", macro_file,
                     "-Wno-builtin-macro-redefined", "-Wno-unknown-warning-option", *options]
        for folder in compiler.include_folders:
            arguments += ["-isystem", folder]

        os.chdir(command.directory)
        unit = index.parse(command.filename, args=arguments, unsaved_files=[(macro_file, compiler.macros)])
        errors = [diagnostic for diagnostic in unit.diagnostics if diagnostic.severity >= ci.Diagnostic.Error]
        if errors:
            raise Error("\n".join(str(error) for error in errors))
        walk(unit.cursor, None, tuple(compiler.include_folders), facts)
        print_new_call_sites(facts.call_sites, printed_files)

    resolve(facts)
    return facts.sends


def print_new_call_sites(call_sites, printed_files):
    """Number of call sites per file, for the files not printed yet. A file is complete in the first translation
    unit that contains it, so a header included by several files is printed once."""
    counts = {}
    for file, _ in call_sites:
        if file not in printed_files:
            counts[file] = counts.get(file, 0) + 1
    for file in sorted(counts):
        print(f"{counts[file]} in {file}", flush=True)
    printed_files.update(counts)


def configure(firmware_folder):
    """Configure only: writes compile_commands.json, nothing is built. Returns the build folder."""
    if not (firmware_folder / "CMakePresets.json").is_file():
        raise Error(f"no firmware project with CMakePresets.json: {firmware_folder}")
    try:
        result = subprocess.run(["cmake", "--preset", "Release"], cwd=firmware_folder, capture_output=True,
                                text=True)
    except FileNotFoundError:
        raise Error("cmake not found in the PATH") from None
    if result.returncode != 0:
        raise Error(f"cmake --preset Release in {firmware_folder} failed:\n{result.stdout}{result.stderr}")
    return firmware_folder / "build" / "Release"


def main(arguments):
    if len(arguments) != 1:
        print(__doc__.split("\n\n")[1], file=sys.stderr)
        return 2
    start = time.perf_counter()
    project = Path(arguments[0]).resolve()
    output = project / "msgflow.txt"
    try:
        build_folder = configure(project / f"{project.name}_h533")
        sends = analyze(build_folder)
    except Error as error:
        print(f"msgflow: error: {error}", file=sys.stderr)
        return 1
    source = Path(os.path.relpath(build_folder, output.parent)).as_posix()
    lines = [f"# Generated by msgflow from {source} - do not edit manually."]
    lines += [" ".join(send) for send in sorted(sends)]
    output.write_text("\n".join(lines) + "\n", encoding="utf-8", newline="\n")
    print(f"msgflow: {len(sends)} entries written to {output}")
    print(f"msgflow: finished in {time.perf_counter() - start:.1f} s")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
