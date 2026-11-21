# Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
# SPDX-License-Identifier: BSL-1.0

"""kojin: generates ModuleId.h, TypeIds.h, MsgDispatch.h/.cpp and one module struct with dispatch class per
group from a definition file (e.g. kojin.def.txt) and the module definitions (<Module>.def.txt).

Usage: python kojin.py <definition file>

Definition file:

    # comment
    $Config config/                   folder of TypeIds.h (generated) and Messages.h (written by hand)
    $Kojin src/app/kojin/             folder of all other generated files
    $IncludePath src/                 folders for the include paths in generated files, in this order
    $IncludePath ./

    $Group HighPrioModules            the following modules form a group, until the next $Group
    $Include src/app/modules/ButtonModule.def.txt
                                      module definition, relative to the definition file

    $PlainTypes                       types without receiver: registered in TypeIds.h only
        messages::SomeMsg

<Module>.def.txt, next to the header <Module>.h of the module:

    $Module app::ButtonModule         module class (full namespace, leading :: optional)
        $Start                        optional: the module has start()
        $Timeouts                     optional: the module has handleTimeout()
        $Signals                      optional: the module has handleSignal()
        minerva::InputChanged    message structs received by the module, one per line

Rules:
- Keywords start with $. Indented lines name C++ types. Blank lines and lines starting with # are ignored.
- $Config, $Kojin and at least one $IncludePath come before all other keywords. Folders are relative to
  the definition file and end with '/'.
- $Include inserts the module of a .def.txt where the line stands; each file only once. Modules before the
  first $Group belong to no group. $PlainTypes belongs to no group.
- A .def.txt contains exactly one $Module, and its class name without namespace equals the file name without
  .def.txt. $Start, $Timeouts and $Signals come before the messages. A module without $Timeouts and $Signals
  needs at least one message.
- The generator knows no inheritance: a module lists every message the concrete class receives, including the
  handlers it inherits.

Generated files (everything in <Kojin>/ is in namespace kojin):
- <Config>/ModuleId.h: enum class config::ModuleId with None = 0 and one literal per module (class name without
  namespace), numbered from 1 in the order of the definition file. The modules of a group are consecutive.
- <Config>/TypeIds.h: TypeIds and the trait config::Accepts<ModuleId, TMsg> (checked by
  gnd::makeRawMsg<kReceiver>()).
- MsgDispatch.h/.cpp: kojin::handleRawMsg() per module with messages, switching on the TypeId.
- <Group>.h: struct kojin::<Group> with one member per module (class name with lower-case first letter), in
  the order of the definition file. An aggregate without constructor: the application creates it by aggregate
  initialization and passes the services the modules need.
- <Group>Dispatch.h/.cpp: class kojin::<Group>Dispatch with kModuleIdFirst/kModuleIdLast (the ModuleIds of
  the group) and static functions: start() (modules with $Start, in the order of the definition file) and route()
  for messages, signals and timeouts by receiver. start() and the route() for signals or timeouts only exist if a
  module of the group needs them.

Copied unchanged from templates/ next to this script into <Kojin>/:
- KojinAsserts.h: kojin_assert() and KojinAssertId (scope KojinScope) for the default cases.
- GndVersion.cpp: static_assert on gnd::kVersion, the gnd version the generated code is written for.

Conventions:
- <Config>/Messages.h includes all message headers (written by hand).
- config::ScopeId has KojinScope (the scope of KojinAsserts.h).
- The project builds the generated .cpp files, including GndVersion.cpp.

Include paths in generated files: for each file the shortest path (fewest parts) relative to an $IncludePath
folder that contains it; with equal length the folder listed first. A file under no $IncludePath is an error,
so no path with ../ is generated. Exception: a file in the same folder as the generated file (the own header,
other generated files) is included by its name only, e.g. #include "MsgDispatch.h"; the compilers look for it
next to the including file first. So the generated folders do not depend on where they are in the project.
The includes form blocks: the own header, the files of the same folder, the fixed framework includes
(gnd/...), then one block per $IncludePath in the order of the list, each sorted (as clang-format with
IncludeBlocks: Preserve and SortIncludes: CaseSensitive, so formatting changes nothing).

TypeIds are numbered from 1 in order of first appearance. ModuleIds and TypeIds change when the order in
the definition file changes; they are not stored or transmitted. Messages are forward declared as struct, modules as
class. All files are generated completely and only written if their content changes.
"""

import re
import sys
import textwrap
from pathlib import Path

NAME_PATTERN = re.compile(r"^(::)?[A-Za-z_]\w*(::[A-Za-z_]\w*)*$")
IDENTIFIER_PATTERN = re.compile(r"^[A-Za-z_]\w*$")
HEADER_KEYWORDS = ("$Config", "$Kojin", "$IncludePath")
INPUT_KEYWORDS = HEADER_KEYWORDS + ("$Group", "$Include", "$PlainTypes")
DEFINITION_SUFFIX = ".def.txt"
TEMPLATES = Path(__file__).resolve().parent / "templates"  # <name>.txt is copied unchanged to <Kojin>/<name>
COPIED = ("KojinAsserts.h", "GndVersion.cpp")
NAMESPACE = "kojin"  # of all files in <Kojin>/
UNEXPECTED_MESSAGE = "kojin_assert(false, KojinAssertId::UnexpectedMessage);"
UNKNOWN_RECEIVER = "kojin_assert(false, KojinAssertId::UnknownReceiver);"


class InputError(Exception):
    pass


class Module:
    def __init__(self, name, path, line):
        self.name = name  # full name without leading ::, None for $PlainTypes
        self.path = path  # file with the definition (a .def.txt, or the definition file for $PlainTypes)
        self.line = line
        self.messages = []
        self.start = False
        self.timeouts = False
        self.signals = False
        self.group = None  # name of the $Group, None if the module belongs to no group

    def location(self):
        return f"{self.path}:{self.line}"

    def short_name(self):
        return split_name(self.name)[1]

    def member_name(self):
        """Member in the group struct: the class name with lower-case first letter."""
        short = self.short_name()
        return short[0].lower() + short[1:]

    def header(self):
        return self.path.parent / f"{self.short_name()}.h"


class Input:
    def __init__(self, path):
        self.path = path
        self.folders = {}  # $Config and $Kojin -> Path
        self.include_paths = []  # Paths in the order of the $IncludePath lines
        self.modules = []  # modules and $PlainTypes blocks in the order of the input
        self.groups = []  # (name, [modules]) in the order of the $Group lines


# --- Parsing ---------------------------------------------------------------------------------------------------


def content_lines(path):
    """(number, line) of all lines that are neither blank nor comments; trailing whitespace removed."""
    for number, raw in enumerate(path.read_text(encoding="utf-8").splitlines(), start=1):
        line = raw.rstrip()
        if line and not line.lstrip().startswith("#"):
            yield number, line


def split_keyword(text, location):
    if not text.startswith("$"):
        raise InputError(f"{location}: keyword expected (starting with $), got '{text}'")
    parts = text.split(None, 1)
    return parts[0], (parts[1].strip() if len(parts) > 1 else "")


def parse_name(text, location):
    if not NAME_PATTERN.match(text):
        raise InputError(f"{location}: invalid name '{text}'")
    return text[2:] if text.startswith("::") else text


def add_message(module, text, location):
    name = parse_name(text, location)
    if name in module.messages:
        raise InputError(f"{location}: '{name}' listed twice")
    module.messages.append(name)


def parse_folder(path, value, location):
    if not value.endswith("/"):
        raise InputError(f"{location}: folder must end with '/': '{value}'")
    folder = (path.parent / value).resolve()
    if not folder.is_dir():
        raise InputError(f"{location}: folder not found: {folder}")
    return folder


def parse(path):
    data = Input(path)
    included = set()
    group = None  # (name, [modules]) of the current $Group
    plain = None  # Module of the current $PlainTypes block
    for number, line in content_lines(path):
        location = f"{path}:{number}"
        if line[0] in " \t":
            if plain is None:
                raise InputError(f"{location}: indented line outside $PlainTypes")
            add_message(plain, line.strip(), location)
            continue
        plain = None

        keyword, value = split_keyword(line, location)
        if keyword in HEADER_KEYWORDS:
            if data.modules or data.groups:
                raise InputError(f"{location}: {keyword} must come before $Group, $Include and $PlainTypes")
            folder = parse_folder(path, value, location)
            if keyword == "$IncludePath":
                if folder in data.include_paths:
                    raise InputError(f"{location}: $IncludePath '{value}' given twice")
                data.include_paths.append(folder)
            else:
                if keyword in data.folders:
                    raise InputError(f"{location}: {keyword} given twice")
                data.folders[keyword] = folder
        elif keyword == "$Group":
            if not IDENTIFIER_PATTERN.match(value):
                raise InputError(f"{location}: invalid group name '{value}'")
            if any(name == value for name, _ in data.groups):
                raise InputError(f"{location}: group '{value}' given twice")
            group = (value, [])
            data.groups.append(group)
        elif keyword == "$Include":
            if not value.endswith(DEFINITION_SUFFIX):
                raise InputError(f"{location}: $Include expects a {DEFINITION_SUFFIX} file, got '{value}'")
            file = (path.parent / value).resolve()
            if not file.is_file():
                raise InputError(f"{location}: file not found: {file}")
            if file in included:
                raise InputError(f"{location}: '{value}' included twice")
            included.add(file)
            module = parse_definition(file)
            check_unique(module, data.modules)
            if group is not None:
                module.group = group[0]
                group[1].append(module)
            data.modules.append(module)
        elif keyword == "$PlainTypes":
            if value:
                raise InputError(f"{location}: $PlainTypes takes no value, the types follow indented")
            plain = Module(None, path, number)
            data.modules.append(plain)
        elif keyword == "$Module":
            raise InputError(f"{location}: $Module belongs in a {DEFINITION_SUFFIX} file, see $Include")
        else:
            raise InputError(f"{location}: unknown keyword '{keyword}' (expected {', '.join(INPUT_KEYWORDS)})")

    for keyword in ("$Config", "$Kojin"):
        if keyword not in data.folders:
            raise InputError(f"{path}: {keyword} missing")
    if not data.include_paths:
        raise InputError(f"{path}: $IncludePath missing")
    for name, modules in data.groups:
        if not modules:
            raise InputError(f"{path}: group '{name}' has no modules")
    for module in data.modules:
        if module.name is None and not module.messages:
            raise InputError(f"{module.location()}: $PlainTypes without types")
    return data


def parse_definition(path):
    """Reads a <Module>.def.txt and returns its Module."""
    module = None
    for number, line in content_lines(path):
        location = f"{path}:{number}"
        if line[0] not in " \t":
            keyword, value = split_keyword(line, location)
            if keyword != "$Module":
                raise InputError(f"{location}: a module definition contains $Module and indented lines only")
            if module is not None:
                raise InputError(f"{location}: only one $Module per file")
            module = Module(parse_name(value, location), path, number)
            expected = path.name[: -len(DEFINITION_SUFFIX)]
            if module.short_name() != expected:
                raise InputError(f"{location}: class name '{module.short_name()}' does not match the file name "
                                 f"'{path.name}'")
            continue

        if module is None:
            raise InputError(f"{location}: indented line before $Module")
        text = line.strip()
        if text.startswith("$"):
            keyword, value = split_keyword(text, location)
            if value:
                raise InputError(f"{location}: {keyword} takes no value")
            if module.messages:
                raise InputError(f"{location}: {keyword} must come before the messages")
            attributes = {"$Start": "start", "$Timeouts": "timeouts", "$Signals": "signals"}
            if keyword not in attributes:
                raise InputError(f"{location}: unknown keyword '{keyword}' (expected {', '.join(attributes)})")
            if getattr(module, attributes[keyword]):
                raise InputError(f"{location}: {keyword} given twice")
            setattr(module, attributes[keyword], True)
        else:
            add_message(module, text, location)

    if module is None:
        raise InputError(f"{path}: $Module missing")
    if not (module.messages or module.timeouts or module.signals):
        raise InputError(f"{module.location()}: module receives nothing (no messages, $Timeouts or $Signals)")
    return module


def check_unique(module, modules):
    for other in modules:
        if other.name is None:
            continue
        if other.name == module.name:
            raise InputError(f"{module.location()}: module '{module.name}' given twice (also at {other.location()})")
        if other.short_name() == module.short_name():
            raise InputError(f"{module.location()}: class name '{module.short_name()}' is also used by "
                             f"{other.location()} (the class name is the literal in config::ModuleId)")


# --- Include paths ---------------------------------------------------------------------------------------------


class Includes:
    def __init__(self, include_paths):
        self.include_paths = include_paths

    def resolve(self, file):
        """(block, path): the shortest path of file relative to an $IncludePath; block is the index of that folder."""
        best = None
        for index, folder in enumerate(self.include_paths):
            try:
                relative = file.resolve().relative_to(folder)
            except ValueError:
                continue
            candidate = (len(relative.parts), index, relative.as_posix())
            if best is None or candidate[:2] < best[:2]:
                best = candidate
        if best is None:
            raise InputError(f"{file} is not under any $IncludePath (include paths with ../ are not generated)")
        return best[1], best[2]

    def path(self, file):
        return self.resolve(file)[1]


def include_lines(includes, folder, own, fixed, files):
    """Include blocks of a file generated into folder: own header (Path or None), the other files of the same
    folder, fixed framework includes, then one block per $IncludePath. Files of the same folder are included by
    their name only (found next to the including file), all others by their path relative to an $IncludePath."""
    blocks = []
    if own is not None:
        blocks.append([own.name])
    local = sorted({file.name for file in files if file.resolve().parent == folder.resolve()})
    if local:
        blocks.append(local)
    if fixed:
        blocks.append(sorted(fixed))
    by_folder = {}
    for file in files:
        if file.resolve().parent == folder.resolve():
            continue
        index, path = includes.resolve(file)
        by_folder.setdefault(index, set()).add(path)
    blocks += [sorted(by_folder[index]) for index in sorted(by_folder)]

    lines = []
    for block in blocks:
        lines += [f'#include "{path}"' for path in block]
        lines.append("")
    return lines


def include_guard(include_path):
    """'app/kojin/MsgDispatch.h' -> 'APP_KOJIN_MSGDISPATCH_h'."""
    return "_".join(part.upper() for part in Path(include_path).with_suffix("").parts) + "_h"


# --- Generation ------------------------------------------------------------------------------------------------


def split_name(name):
    """'a::b::C' -> ('a::b', 'C'); 'C' -> ('', 'C')."""
    namespace, _, short = name.rpartition("::")
    return namespace, short


def group_by_namespace(names):
    """Returns [(namespace, [short names])] in order of first appearance."""
    groups = {}
    for name in names:
        namespace, short = split_name(name)
        groups.setdefault(namespace, []).append(short)
    return list(groups.items())


def forward_declarations(names, keyword):
    lines = []
    for namespace, shorts in group_by_namespace(names):
        if namespace:
            lines.append(f"namespace {namespace} {{")
            lines += [f"\t{keyword} {short};" for short in shorts]
            lines.append(f"}} // namespace {namespace}")
        else:
            lines += [f"{keyword} {short};" for short in shorts]
        lines.append("")
    return lines


def generate_module_ids(includes, file, modules):
    guard = include_guard(includes.path(file))
    lines = file_header(guard)
    lines += ["#include <cstdint>", ""]
    body = wrap_comment(1, "Receivers of messages, signals and timeouts, numbered from 1. The modules of a group are "
                           "consecutive (kModuleIdFirst and kModuleIdLast of its dispatch class).")
    body += ["\tenum class ModuleId : std::uint16_t {", "\t\tNone = 0U,"]
    group = ()  # differs from every group name and from None (no group)
    for value, module in enumerate(modules, start=1):
        if module.group != group:
            group = module.group
            body += ["", f"\t\t// {group if group is not None else 'no group'}"]
        separator = "," if value < len(modules) else ""
        body.append(f"\t\t{module.short_name()} = {value}U{separator}")
    body.append("\t};")
    return lines + ["namespace config {"] + body + ["} // namespace config", "", f"#endif // {guard}"]


def generate_type_ids(includes, file, modules, module_id):
    type_names = []
    for module in modules:
        type_names += [name for name in module.messages if name not in type_names]

    guard = include_guard(includes.path(file))
    lines = file_header(guard) + ["#include <type_traits>", ""]
    lines += include_lines(includes, file.parent, None, ["gnd/TypeId.h"], [module_id])
    lines += forward_declarations(type_names, "struct")
    lines.append("namespace gnd {")
    for type_id, name in enumerate(type_names, start=1):
        lines += [
            "\ttemplate <>",
            f"\tstruct TypeIdOf<{name}> final {{",
            f"\t\tstatic constexpr TypeId kValue {{{type_id}U}};",
            "\t};",
        ]
    lines += ["} // namespace gnd", ""]

    lines += [
        "namespace config {",
        "\t/// True if the module kReceiver handles TMsg; checked by gnd::makeRawMsg<kReceiver>().",
        "\ttemplate <ModuleId kReceiver, typename TMsg>",
        "\tstruct Accepts final : std::false_type {};",
    ]
    for module in modules:
        if module.name is None:
            continue
        literal = module.short_name()  # convention: class name = ModuleId literal
        for message in module.messages:
            lines += [
                "\ttemplate <>",
                f"\tstruct Accepts<ModuleId::{literal}, {message}> final : std::true_type {{}};",
            ]
    lines += ["} // namespace config", "", f"#endif // {guard}"]
    return lines


def namespace_block(body):
    """Wraps lines (already indented by one tab) in namespace kojin, as in the hand-written sources."""
    return [f"namespace {NAMESPACE} {{", ""] + body + [f"}} // namespace {NAMESPACE}"]


def strip_blank_end(lines):
    while lines and lines[-1] == "":
        lines = lines[:-1]
    return lines


COLUMN_LIMIT = 120  # as .clang-format (TabWidth 4, UseTab ForIndentation)


def width(line):
    return len(line.expandtabs(4))


def wrap_signature(indent, text):
    """Lines of a declaration or definition, wrapped like clang-format: parameters packed, continuation lines
    aligned after the opening parenthesis (tabs for the indentation, spaces for the alignment)."""
    tabs = "\t" * indent
    if width(tabs + text) <= COLUMN_LIMIT:
        return [tabs + text]
    open_index = text.index("(")
    close_index = text.rindex(")")
    head, tail = text[: open_index + 1], text[close_index:]
    parameters = text[open_index + 1 : close_index].split(", ")
    continuation = tabs + " " * len(head)
    lines = []
    current = tabs + head + parameters[0]
    for index, parameter in enumerate(parameters[1:], start=2):
        end = tail if index == len(parameters) else ","
        if width(f"{current}, {parameter}{end}") <= COLUMN_LIMIT:
            current = f"{current}, {parameter}"
        else:
            lines.append(current + ",")
            current = continuation + parameter
    lines.append(current + tail)
    return lines


def wrap_comment(indent, text):
    """/// comment lines, wrapped at the column limit."""
    tabs = "\t" * indent
    available = COLUMN_LIMIT - width(tabs + "/// ")
    return [f"{tabs}/// {line}" for line in textwrap.wrap(text, available)]


def file_header(guard):
    lines = [f"#ifndef {guard}", f"#define {guard}", ""] if guard else []
    return lines + ["// Generated by kojin - do not edit manually.", ""]


def handle_raw_msg(module):
    return f"void handleRawMsg({module.name}& module, gnd::RawMsg const& rawMsg) noexcept"


def generate_dispatch_header(includes, file, receivers):
    guard = include_guard(includes.path(file))
    lines = file_header(guard)
    lines += ['#include "gnd/RawMsg.h"', ""]
    lines += forward_declarations([module.name for module in receivers], "class")
    lines += [f"namespace {NAMESPACE} {{"]
    for module in receivers:
        lines += wrap_signature(1, f"{handle_raw_msg(module)};")
    lines += [f"}} // namespace {NAMESPACE}", "", f"#endif // {guard}"]
    return lines


def generate_dispatch_source(includes, header, receivers, files):
    lines = file_header(None)
    lines += include_lines(includes, header.parent, header, ["gnd/Dispatch.h"], files)
    body = []
    for module in receivers:
        body += wrap_signature(1, f"{handle_raw_msg(module)} {{")
        body += ["\t\tswitch (rawMsg.typeId) {"]
        for message in module.messages:
            body += [
                f"\t\t\tcase gnd::TypeIdOf<{message}>::kValue:",
                f"\t\t\t\tgnd::dispatch<{message}>(rawMsg, module);",
                "\t\t\t\tbreak;",
            ]
        body += ["\t\t\tdefault:", f"\t\t\t\t{UNEXPECTED_MESSAGE}", "\t\t\t\tbreak;", "\t\t}", "\t}", ""]
    return lines + namespace_block(strip_blank_end(body))


class Group:
    """A $Group with the names and files of its generated struct and dispatch class."""

    def __init__(self, name, modules, folder):
        self.name = name
        self.modules = modules
        self.dispatch_class = f"{name}Dispatch"
        self.struct_header = folder / f"{name}.h"
        self.dispatch_header = folder / f"{self.dispatch_class}.h"
        self.dispatch_source = folder / f"{self.dispatch_class}.cpp"
        self.started = [module for module in modules if module.start]
        self.receivers = [module for module in modules if module.messages]
        self.signal_receivers = [module for module in modules if module.signals]
        self.timeout_receivers = [module for module in modules if module.timeouts]

    def functions(self):
        """(kind, comment, declaration without 'static' and ';') of the functions this group needs."""
        result = []
        modules = f"{self.name}& modules"
        if self.started:
            result.append(("start", "Starts the modules (once, before enabling interrupts).",
                           f"void start({modules}) noexcept"))
        if self.receivers:
            result.append(("message", "Passes a message to its receiver.",
                           f"void route({modules}, gnd::RawMsg const& rawMsg) noexcept"))
        if self.signal_receivers:
            result.append(("signal", "Passes a signal to its receiver.",
                           f"void route({modules}, gnd::buffer::SignalElement const& signal) noexcept"))
        if self.timeout_receivers:
            result.append(("timeout", "Passes an expired timeout to its receiver.",
                           f"void route({modules}, gnd::timer::TimeoutElement const& timeout) noexcept"))
        return result

    def class_comment(self):
        kinds = [kind for kind, modules in (("messages", self.receivers), ("signals", self.signal_receivers),
                                            ("timeouts", self.timeout_receivers)) if modules]
        routed = kinds[0] if len(kinds) == 1 else ", ".join(kinds[:-1]) + " and " + kinds[-1]
        if self.started:
            text = f"Starts the modules of {self.name} and routes {routed} to them by receiver."
        else:
            text = f"Routes {routed} to the modules of {self.name} by receiver."
        return text + " route() may only be called from the processing loop of the context that owns the modules."


def generate_group_struct(includes, group):
    guard = include_guard(includes.path(group.struct_header))
    lines = file_header(guard)
    lines += include_lines(includes, group.struct_header.parent, None, [],
                           [module.header() for module in group.modules])
    body = wrap_comment(1, f"The modules of the group {group.name}. An aggregate: the application initializes it "
                           "with one element per member, in this order.")
    body += [f"\tstruct {group.name} final {{"]
    body += [f"\t\t{module.name} {module.member_name()};" for module in group.modules]
    body += ["\t};"]
    return lines + namespace_block(body) + ["", f"#endif // {guard}"]


def generate_group_dispatch_header(includes, group, module_id):
    guard = include_guard(includes.path(group.dispatch_header))
    fixed = []
    if group.receivers:
        fixed.append("gnd/RawMsg.h")
    if group.signal_receivers:
        fixed.append("gnd/buffer/SignalBuffer.h")
    if group.timeout_receivers:
        fixed.append("gnd/timer/TimeoutElement.h")
    lines = file_header(guard)
    lines += include_lines(includes, group.dispatch_header.parent, None, fixed, [module_id])
    body = [
        f"\tstruct {group.name};",
        "",
    ]
    body += wrap_comment(1, group.class_comment())
    body += [f"\tclass {group.dispatch_class} final {{", "\tpublic:"]
    body += wrap_comment(2, "The ModuleIds of this group: kModuleIdFirst to kModuleIdLast.")
    body += [
        f"\t\tstatic constexpr config::ModuleId kModuleIdFirst {{config::ModuleId::{group.modules[0].short_name()}}};",
        f"\t\tstatic constexpr config::ModuleId kModuleIdLast {{config::ModuleId::{group.modules[-1].short_name()}}};",
        "",
    ]
    for _, comment, declaration in group.functions():
        body += wrap_comment(2, comment) + wrap_signature(2, f"static {declaration};") + [""]
    body = strip_blank_end(body) + ["\t};"]
    return lines + namespace_block(body) + ["", f"#endif // {guard}"]


def definition(group, declaration):
    """'void start(...) noexcept' -> lines of 'void <Group>Dispatch::start(...) noexcept {'."""
    return wrap_signature(1, declaration.replace("void ", f"void {group.dispatch_class}::", 1) + " {")


def route_function(group, declaration, element, modules, call):
    lines = definition(group, declaration) + [f"\t\tswitch ({element}.receiver) {{"]
    for module in modules:
        lines += [
            f"\t\t\tcase config::ModuleId::{module.short_name()}:",
            f"\t\t\t\t{call(module)};",
            "\t\t\t\tbreak;",
        ]
    return lines + ["\t\t\tdefault:", f"\t\t\t\t{UNKNOWN_RECEIVER}", "\t\t\t\tbreak;", "\t\t}", "\t}", ""]


def generate_group_dispatch_source(includes, group, asserts, module_id, msg_dispatch):
    fixed = ["gnd/Dispatch.h"] if (group.signal_receivers or group.timeout_receivers) else []
    files = [asserts, module_id, group.struct_header] + ([msg_dispatch] if group.receivers else [])
    lines = file_header(None)
    lines += include_lines(includes, group.dispatch_header.parent, group.dispatch_header, fixed, files)

    body = []
    for kind, _, declaration in group.functions():
        if kind == "start":
            body += definition(group, declaration)
            body += [f"\t\tmodules.{module.member_name()}.start();" for module in group.started]
            body += ["\t}", ""]
        elif kind == "message":
            body += route_function(group, declaration, "rawMsg", group.receivers,
                                   lambda module: f"handleRawMsg(modules.{module.member_name()}, rawMsg)")
        elif kind == "signal":
            body += route_function(group, declaration, "signal", group.signal_receivers,
                                   lambda module: f"gnd::dispatch(signal, modules.{module.member_name()})")
        else:
            body += route_function(group, declaration, "timeout", group.timeout_receivers,
                                   lambda module: f"gnd::dispatch(timeout, modules.{module.member_name()})")
    return lines + namespace_block(strip_blank_end(body))


def write_if_changed(file, lines):
    content = "\n".join(lines) + "\n"
    if file.exists() and file.read_text(encoding="utf-8") == content:
        print(f"unchanged  {file}")
        return
    with file.open("w", encoding="utf-8") as stream:  # platform line endings
        stream.write(content)
    print(f"written    {file}")


def required_file(file, what):
    if not file.is_file():
        raise InputError(f"{what} not found: {file}")
    return file


def main(argv):
    if len(argv) != 2:
        print(__doc__)
        return 2
    path = Path(argv[1]).resolve()
    try:
        data = parse(path)
        includes = Includes(data.include_paths)
        config = data.folders["$Config"]
        kojin = data.folders["$Kojin"]
        modules = [module for module in data.modules if module.name is not None]
        receivers = [module for module in modules if module.messages]
        groups = [Group(name, group_modules, kojin) for name, group_modules in data.groups]

        if len(modules) > 0xFFFF:
            raise InputError(f"{path}: more modules than config::ModuleId (16 bit) can number")
        module_id = config / "ModuleId.h"
        messages = required_file(config / "Messages.h", "Messages.h (convention, includes all message headers)")
        asserts = kojin / "KojinAsserts.h"
        for module in modules:
            required_file(module.header(), f"{module.location()}: header of the module")

        type_ids = config / "TypeIds.h"
        header = kojin / "MsgDispatch.h"
        source = kojin / "MsgDispatch.cpp"
        source_files = [asserts, messages, type_ids] + [module.header() for module in receivers]
        outputs = [(kojin / name, required_file(TEMPLATES / f"{name}.txt", "template").read_text(encoding="utf-8")
                    .splitlines()) for name in COPIED]
        outputs += [
            (module_id, generate_module_ids(includes, module_id, modules)),
            (type_ids, generate_type_ids(includes, type_ids, data.modules, module_id)),
            (header, generate_dispatch_header(includes, header, receivers)),
            (source, generate_dispatch_source(includes, header, receivers, source_files)),
        ]
        for group in groups:
            outputs += [
                (group.struct_header, generate_group_struct(includes, group)),
                (group.dispatch_header, generate_group_dispatch_header(includes, group, module_id)),
                (group.dispatch_source,
                 generate_group_dispatch_source(includes, group, asserts, module_id, header)),
            ]
        names = [file.name for file, _ in outputs]
        for name in names:
            if names.count(name) > 1:
                raise InputError(f"{path}: generated file '{name}' would be written twice, rename the $Group")
    except (InputError, OSError) as error:
        print(f"error: {error}", file=sys.stderr)
        return 1

    for file, lines in outputs:
        write_if_changed(file, lines)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
