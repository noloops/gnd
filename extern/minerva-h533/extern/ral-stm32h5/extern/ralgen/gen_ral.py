# Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
# SPDX-License-Identifier: BSL-1.0

"""Generator 1: the register access layer of a family, from a corrected SVD file.

Usage (Python 3.11 or newer, no packages):
    gen_ral.py [--check] <ral.toml>

    --check    only compares; exit code 1 if a file is not up to date

Input: ral.toml (which peripherals and instances, see the comments there) and the SVD file it names.
Output, relative to the folder of ral.toml:

    src/periph/<periph>/<Type>Fields.h   one enum class per register, ral::bit<>() / ral::bits<>()     (layer c)
    src/periph/<periph>/<Type>.h         struct of ral::Reg<E>, gaps as reserved words, sizeof check  (layer e1)
    tests/LayoutTest.cpp                 offsetof checks of all registers (not in the headers: MISRA C++:2023
                                         Rule 21.2.4 does not allow offsetof)
    devices/<device>.json                the instances: peripheral, type, header, address (input of gen_board.py)

Rules of the generation:
    - Names of a peripheral: <periph> in ral.toml, e.g. usart; namespace <namespace>::usart, struct Usart. The
      name must be the start of the name of its base peripheral (USART1 -> usart, GPIOA -> gpio); an index only
      where a family has several layouts (tim1, tim2).
    - Register names without the peripheral name (USART_CR1 -> CR1); enum names in CamelCase (CR1 -> Cr1).
    - A register and its alternates (e.g. CR1 and CR1_ALTERNATE1, the FIFO variant) give one enum: the union of
      their fields. A field name in both must have the same bits; different names for the same bits are both kept
      (RXNEIE and RXFNEIE = bit 5). The comment of a field that only an alternate has names that alternate.
    - Literals from the highest bit to the lowest, as in the reference manual; gaps as "// Bits x:y Reserved".
    - Field arrays, found automatically: fields that differ only in one number, strictly from 0 to N, of the same
      width and without gaps, become one literal, e.g. MODE0 to MODE15 -> MODE_0_15 = ral::bits_array<31U, 0U, 2U>()
      and BS0 to BS15 -> BS_0_15 = ral::bit_array<15U, 0U>(). A driver chooses a field with at<T>(index).
    - The comment of a literal is the description of the SVD file. No access types (rw, rc_w1, ...): the SVD files
      of ST do not have them correctly (no modifiedWriteValues), the reference manual has them.
    - No values of fields (enumeratedValues): the developers read them in the reference manual.
    - Every instance must have the registers of the base peripheral: derived from it, or the same layout.
    - A register narrower than 32 bits (e.g. the 16-bit CR1 of TIM) is an error, unless the peripheral has
      word_access in ral.toml: the reference manual allows 32-bit access (e.g. RM0481 44.5, "can be accessed by
      half-words (16-bit) or words (32-bit)"). Then it is a ral::Reg<E> of 32 bits like the others, the upper bits
      reserved, and its comment names the width and the reference.
    - Arrays: the SVD files of ST have no dim and no clusters, repeated registers are written out (ICACHE CRR0 to
      CRR3, GPDMA C0LBAR ... C7LLR). arrays in ral.toml names only the first and the last element; the generator
      finds the elements by their number and checks that they really are an array: the same registers, fields,
      widths and reset values at a constant distance, nothing else in between. Otherwise it is an error.
        { first = "CRR0", last = "CRR3" }   registers:  ral::Reg<Crrx> CRR_0_3[4U]
        { first = "C0", last = "C5" },      groups:     struct Cx_0_5 {LBAR, ..., LLR}, Cx_0_5 C_0_5[6U];
        { first = "C6", last = "C7" }                   struct Cx_6_7 {LBAR, ..., TR3, BR2, LLR}, Cx_6_7 C_6_7[2U]
      The members end with the lowest and the highest number (CRR_0_3, C_0_5): unique and the range visible where
      the array is used. Enums and structs too, unless they are the same in all arrays of that name (same fields,
      width, reset value): GPDMA Cxcr for all channels, but Cxbr1_0_5 and Cxbr1_6_7 (2D fields), Cxtr3_6_7 (only in
      C_6_7), Cx_0_5 and Cx_6_7; an array alone: Crrx. The names otherwise as in the reference manual (ICACHE_CRRx, GPDMA_CxCR). The index of an array
      starts with 0; if the first number is not 0 (C_6_7: index 0 is C6), the member says so in its comment.
      The comments name the first and the last register and the description with the number as x.
    - Register arrays (dim) and clusters in the SVD file are an error: the SVD files of ST have none.
"""

import argparse
import hashlib
import json
import pathlib
import re
import sys
import tomllib
import xml.etree.ElementTree as ET

GENERATOR = "extern/ralgen/gen_ral.py"


class GenError(Exception):
    pass


def number(text):
    text = text.strip().lower()
    return int(text, 16) if text.startswith("0x") else int(text)


def camel(name):
    """CR1 -> Cr1, CCMR1_Input -> Ccmr1Input."""
    return "".join(part[:1].upper() + part[1:].lower() for part in name.split("_") if part)


def describe(text, limit=72):
    text = " ".join((text or "").split()).rstrip(".")
    text = re.sub(r"less than/?(?:sub|sup)>", "", text)  # broken <sub> of ST: tless thansub>LOWless than/sub>
    text = text.replace("*/", "* /")
    return text if len(text) <= limit else text[:limit - 3].rstrip() + "..."


def strip_prefix(register_name, peripheral):
    """Register name without the peripheral name, e.g. USART_CR1 -> CR1, GPIOA_MODER -> MODER."""
    name = peripheral.findtext("name")
    prefixes = {name, re.sub(r"\d+$", "", name), (peripheral.findtext("groupName") or "").strip()}
    for prefix in sorted((p for p in prefixes if p), key=len, reverse=True):
        if register_name.startswith(prefix + "_"):
            return register_name[len(prefix) + 1:]
    return register_name


# --- Model ---

class Field:
    def __init__(self, name, offset, width, description, only_in, count=1):
        """only_in: the name of the alternate register if only that one has the field, else None.
        count: 1 for a field, the number of fields for a field array (offset and width of field 0)."""
        self.name, self.offset, self.width = name, offset, width
        self.description, self.only_in, self.count = description, only_in, count

    @property
    def high(self):
        return self.offset + self.width * self.count - 1


def merge_field_arrays(fields, place):
    """Replaces fields that differ only in one number by a field array: the numbers strictly from 0 to N (each once,
    no leading zeros), at least two, of the same width, without gaps (field n + 1 right above field n), all in the
    same register or the same alternate. MODE0 to MODE15 -> MODE_0_15. OC1M and OC2M (from 1), EXTI12 to EXTI15
    (from 12) or M0 and M1 (with a gap) stay single fields."""
    groups = {}
    for field in fields:
        parts = re.split(r"(\d+)", field.name)
        for i in range(1, len(parts), 2):
            if parts[i] == str(int(parts[i])):  # a leading zero is no index
                key = ("".join(parts[:i]), "".join(parts[i + 1:]))
                groups.setdefault(key, {}).setdefault(int(parts[i]), []).append(field)
    arrays, used = [], set()
    for (prefix, suffix), by_index in sorted(groups.items()):
        count = len(by_index)
        if count < 2 or sorted(by_index) != list(range(count)) or any(len(f) != 1 for f in by_index.values()):
            continue
        members = [by_index[i][0] for i in range(count)]
        if any(id(f) in used for f in members):
            continue
        width = members[0].width
        if any(f.width != width or f.offset != members[0].offset + i * width for i, f in enumerate(members)):
            continue
        if len({f.only_in for f in members}) != 1:
            continue
        name = f"{f'{prefix}{suffix}'.strip('_')}_0_{count - 1}"
        arrays.append(Field(name, members[0].offset, width, members[0].description, members[0].only_in, count))
        used.update(id(f) for f in members)
    result = [f for f in fields if id(f) not in used] + arrays
    names = [f.name for f in result]
    duplicates = sorted({n for n in names if names.count(n) > 1})
    if duplicates:
        raise GenError(f"{place}: field array with the name of another field: {', '.join(duplicates)}")
    return sorted(result, key=lambda f: (-f.offset, f.name))


class Register:
    def __init__(self, name, svd_names, offset, size, reset, description, fields, enum=None, title=None, where=None):
        """enum, title (the SVD names in the comment) and where (the offset in the comment): for the registers of an
        array, else derived."""
        self.name, self.svd_names, self.offset, self.size = name, svd_names, offset, size
        self.reset, self.description, self.fields = reset, description, fields
        self.enum = enum or camel(name)
        alternates = f", alternates {', '.join(svd_names[1:])}" if len(svd_names) > 1 else ""
        self.title = title or f"{svd_names[0]}{alternates}"
        self.where = where or f"offset 0x{offset:02X}"

    @property
    def end(self):
        return self.offset + 4

    @property
    def enum_registers(self):
        return [self]


class RegisterArray:
    """Registers with the same fields one after the other: CRR0 to CRR3 -> ral::Reg<Crrx> CRR[4U]."""

    def __init__(self, name, element, count):
        self.name, self.element, self.count = name, element, count
        self.offset = element.offset

    @property
    def end(self):
        return self.offset + 4 * self.count

    @property
    def enum_registers(self):
        return [self.element]


class Cluster:
    """Groups of registers with the same layout at a constant distance: C0LBAR ... C0LLR to C5LBAR ... C5LLR ->
    struct Cx with LBAR ... LLR, member Cx C[6U]."""

    def __init__(self, name, type_name, registers, offset, stride, count, elements):
        self.name, self.type, self.registers = name, type_name, registers
        self.offset, self.stride, self.count, self.elements = offset, stride, count, elements

    @property
    def end(self):
        return self.offset + self.stride * self.count

    @property
    def enum_registers(self):
        return self.registers


def registers_of(peripheral, device, what, word_access=None):
    """The registers of a peripheral, each with the fields of its alternates, sorted by offset.

    word_access: the reference that allows 32-bit access to narrower registers, or None.
    """
    registers = peripheral.find("registers")
    if registers is None:
        raise GenError(f"{what}: no registers")
    if registers.find("cluster") is not None:
        raise GenError(f"{what}: clusters are not supported")
    elements = registers.findall("register")
    result = []
    for element in elements:
        if element.findtext("alternateRegister"):
            continue
        svd_name = element.findtext("name")
        place = f"{what}.{svd_name}"
        if element.find("dim") is not None:
            raise GenError(f"{place}: register arrays (dim) are not supported")
        size = number(element.findtext("size") or peripheral.findtext("size") or device.findtext("size") or "32")
        if size not in (8, 16, 32):
            raise GenError(f"{place}: {size}-bit registers are not supported")
        if size != 32 and word_access is None:
            raise GenError(f"{place}: {size}-bit register; add word_access to ral.toml if the reference manual "
                           f"allows 32-bit access")
        alternates = [r for r in elements if r.findtext("alternateRegister") == svd_name]
        fields = {}
        for source in [element, *alternates]:
            for f in source.findall("fields/field"):
                name = f.findtext("name")
                offset, width = number(f.findtext("bitOffset")), number(f.findtext("bitWidth"))
                if offset + width > size:
                    raise GenError(f"{place}: field {name} outside of the {size}-bit register")
                if name in fields:
                    if (fields[name].offset, fields[name].width) != (offset, width):
                        raise GenError(f"{place}: field {name} has other bits in {source.findtext('name')}")
                    continue
                fields[name] = Field(name, offset, width, describe(f.findtext("description")),
                                     None if source is element else source.findtext("name"))
        for alternate in alternates:
            if number(alternate.findtext("addressOffset")) != number(element.findtext("addressOffset")):
                raise GenError(f"{place}: alternate {alternate.findtext('name')} has another offset")
        result.append(Register(strip_prefix(svd_name, peripheral), [svd_name] + [a.findtext("name") for a in alternates],
                               number(element.findtext("addressOffset")), size,
                               number(element.findtext("resetValue") or "0"), describe(element.findtext("description")),
                               merge_field_arrays(list(fields.values()), place)))
    result.sort(key=lambda r: r.offset)
    for register in result:
        if register.offset % 4 != 0:
            raise GenError(f"{what}.{register.name}: offset 0x{register.offset:02X} is not a multiple of 4")
    for previous, current in zip(result, result[1:]):
        if previous.offset == current.offset:
            raise GenError(f"{what}: {previous.name} and {current.name} at the same offset, not alternates")
    names = [r.name for r in result]
    if len(set(names)) != len(names):
        raise GenError(f"{what}: register names are not unique without the peripheral name")
    return result


def layout(registers):
    return [(r.name, r.offset, r.size, [(f.name, f.offset, f.width, f.count) for f in r.fields]) for r in registers]


# --- Arrays ---

def split_index(first, last, place):
    """("C0", "C5") -> ("C", 0, 5, ""): the names must differ in exactly one number."""
    a, b = re.split(r"(\d+)", first), re.split(r"(\d+)", last)
    differ = [i for i in range(1, len(a), 2) if len(a) == len(b) and a[i] != b[i]]
    if len(a) != len(b) or len(differ) != 1 or any(a[i] != b[i] for i in range(0, len(a), 2)):
        raise GenError(f"{place}: first and last must differ in exactly one number")
    i = differ[0]
    low, high = int(a[i]), int(b[i])
    if low >= high:
        raise GenError(f"{place}: the number of first must be lower than the number of last")
    return "".join(a[:i]), low, high, "".join(a[i + 1:])


def general_description(elements, low):
    """The description of the first element with its number as x, if that fits all elements ("region 0" -> "region
    x"); else the description of the first element."""
    def general(register, index):
        return re.sub(rf"\b{index}\b", "x", register.description, count=1)
    candidate = general(elements[0], low)
    return candidate if all(general(e, low + i) == candidate for i, e in enumerate(elements)) else elements[0].description


def make_array(items, first, last, what):
    """Replaces the registers of the array from first to last by a RegisterArray or a Cluster. Checks that all
    elements have the same registers and fields at the same distance, and that nothing else lies in between."""
    place = f"{what}: array {first} to {last}"
    prefix, low, high, suffix = split_index(first, last, place)
    registers = [r for r in items if isinstance(r, Register)]
    single = any(r.name == first for r in registers)

    def members(index):
        key = f"{prefix}{index}{suffix}"
        if single:
            return [r for r in registers if r.name == key]
        return [r for r in registers if r.name.startswith(key) and len(r.name) > len(key) and not r.name[len(key)].isdigit()]

    elements = []
    for index in range(low, high + 1):
        element = members(index)
        if not element:
            raise GenError(f"{place}: no register {prefix}{index}{suffix}{'' if single else '...'}")
        elements.append(element)
    key_length = [len(f"{prefix}{index}{suffix}") for index in range(low, high + 1)]

    def signature(element, length):
        base = min(r.offset for r in element)
        return {r.name[length:].lstrip("_"): (r.offset - base, r.size, r.reset, layout([r])[0][3]) for r in element}

    reference = signature(elements[0], key_length[0])
    for index, element, length in zip(range(low, high + 1), elements, key_length):
        current = signature(element, length)
        if set(current) != set(reference):
            only = sorted(set(current) ^ set(reference))
            raise GenError(f"{place}: {prefix}{index}{suffix} has other registers than {first} ({', '.join(only)})")
        for name in reference:
            if current[name] != reference[name]:
                raise GenError(f"{place}: {prefix}{index}{suffix}{name} differs from {first}{name} (offset, width, "
                               f"reset value or fields)")
    bases = [min(r.offset for r in element) for element in elements]
    strides = {b - a for a, b in zip(bases, bases[1:])}
    if len(strides) != 1:
        raise GenError(f"{place}: the elements are not at a constant distance")
    stride = strides.pop()
    span = max(offset for offset, _, _, _ in reference.values()) + 4
    if single and stride != 4:
        raise GenError(f"{place}: registers 0x{stride:X} apart; a register array must be contiguous")
    if stride % 4 != 0 or span > stride:
        raise GenError(f"{place}: the elements overlap or are not word aligned")
    in_array = {id(r) for element in elements for r in element}
    end = bases[0] + stride * len(elements)
    for r in registers:
        if id(r) not in in_array and bases[0] <= r.offset < end:
            raise GenError(f"{place}: {r.name} lies between the elements")

    # The range in all names: unique (GPDMA C_0_5 and C_6_7) and visible where the array is used.
    span_name = f"_{low}_{high}"
    name = prefix + suffix + span_name
    general = f"{prefix}x{suffix}"
    type_name = camel(general) + span_name
    index = "x" if low == 0 else f"(x - {low})"
    count = len(elements)
    if single:
        first_register, last_register = elements[0][0], elements[-1][0]
        element = Register(name, first_register.svd_names, first_register.offset, first_register.size,
                           first_register.reset, general_description([e[0] for e in elements], low),
                           first_register.fields, enum=type_name,
                           title=f"{first_register.svd_names[0]} to {last_register.svd_names[0]}",
                           where=f"offset 0x{first_register.offset:02X} + 4 * {index}")
        element.base_enum = camel(general)
        array = RegisterArray(name, element, count)
    else:
        inner = []
        for register in sorted(elements[0], key=lambda r: r.offset):
            rest = register.name[key_length[0]:].lstrip("_")
            copies = [next(r for r in e if r.name[length:].lstrip("_") == rest) for e, length in zip(elements, key_length)]
            inner.append(Register(rest, register.svd_names, register.offset - bases[0], register.size, register.reset,
                                  general_description(copies, low), register.fields,
                                  enum=camel(general + rest) + span_name,
                                  title=f"{copies[0].svd_names[0]} to {copies[-1].svd_names[0]}",
                                  where=f"offset 0x{register.offset - bases[0]:02X} in {type_name}"))
            inner[-1].base_enum = camel(general + rest)
        array = Cluster(name, type_name, inner, bases[0], stride, count, elements)
    array.low, array.first, array.last, array.general = low, first, last, camel(general)
    return [r for r in items if id(r) not in in_array] + [array]


def merge(items):
    """Enums and structs that are the same in all arrays of a name lose the range: Cxlbar_0_5 and Cxlbar_6_7 ->
    Cxlbar. The same means: in every array with this name (C_0_5 and C_6_7), with the same fields, width and reset
    value. Cxtr3_6_7 (only in C_6_7) and Cxbr1_0_5 / Cxbr1_6_7 (other fields) keep the range. An array alone keeps
    no range in its types (ICACHE: Crrx), its member keeps it (CRR_0_3)."""
    arrays = [item for item in items if not isinstance(item, Register)]
    families = {}
    for array in arrays:
        families.setdefault(array.general, []).append(array)
    for family in families.values():
        bases = {r.base_enum for array in family for r in array.enum_registers}
        for base in sorted(bases):
            copies = [next((r for r in array.enum_registers if r.base_enum == base), None) for array in family]
            if None in copies or len({(r.size, r.reset, tuple(map(tuple, layout([r])[0][3]))) for r in copies}) != 1:
                continue
            for r in copies:
                r.enum = base
                r.emit = r is copies[0]
            copies[0].title = f"{copies[0].title.split(' to ')[0]} to {copies[-1].title.split(' to ')[-1]}"
        clusters = [array for array in family if isinstance(array, Cluster)]
        shapes = {(c.stride, tuple((r.name, r.offset, r.enum) for r in c.registers)) for c in clusters}
        if clusters and len(shapes) == 1:
            for cluster in clusters:
                cluster.type = cluster.general
        for cluster in clusters:
            for r in cluster.registers:
                if getattr(r, "emit", True):
                    places = sorted({c.type for c in clusters if any(x.enum == r.enum for x in c.registers)})
                    r.where = f"offset 0x{r.offset:02X} in {' and '.join(places)}"
        wheres = {}
        for array in family:
            if isinstance(array, RegisterArray):
                wheres.setdefault(array.element.enum, []).append(array.element.where)
        for array in family:
            if isinstance(array, RegisterArray) and getattr(array.element, "emit", True):
                array.element.where = " and ".join(wheres[array.element.enum])


def emitted_enums(items):
    """The registers that give an enum: each merged enum once."""
    return [r for item in items for r in item.enum_registers if getattr(r, "emit", True)]


def distinct_clusters(items):
    """The clusters with their own struct: each merged struct once."""
    result = {}
    for item in items:
        if isinstance(item, Cluster):
            result.setdefault(item.type, item)
    return list(result.values())


def arrange(registers, arrays, what):
    """The registers with the arrays of ral.toml, sorted by offset; the names must stay unique."""
    items = list(registers)
    for first, last in arrays:
        items = make_array(items, first, last, what)
    items.sort(key=lambda item: item.offset)
    merge(items)
    enums = [r.enum for r in emitted_enums(items)] + sorted({i.type for i in items if isinstance(i, Cluster)})
    names = [item.name for item in items]
    duplicates = sorted({e for e in enums if enums.count(e) > 1} | {n for n in names if names.count(n) > 1})
    if duplicates:
        raise GenError(f"{what}: names not unique with the arrays: {', '.join(duplicates)}")
    return items


# --- Output ---

HEADER_NOTE = "// Generated by {generator} from {svd} (SHA-256 {sha}) and {config}. Do not edit."
LICENSE_NOTE = "// Contains register data and descriptions from {svd}{copyright}."
SPDX_NOTE = "// SPDX-License-Identifier: {spdx}"


def svd_license(svd_bytes):
    """Copyright and SPDX license identifier from the comments before the root element of the SVD file, e.g.
    ("Copyright (c) 2025 STMicroelectronics", "Apache-2.0"); None for what is not there. The generated files contain
    data and descriptions of the SVD file and therefore name its copyright and license."""
    text = svd_bytes.decode("utf-8", errors="replace")
    start = text.find("<device")
    comments = " ".join(re.findall(r"<!--(.*?)-->", text[:start] if start >= 0 else "", re.S))
    copyright_match = re.search(r"Copyright[^\n]*", comments)
    spdx_match = re.search(r"SPDX-License-Identifier:\s*(\S+)", comments)
    return (copyright_match.group(0).strip().rstrip(".") if copyright_match else None,
            spdx_match.group(1) if spdx_match else None)


def header_note(svd_name, sha, config_name, svd_bytes):
    """First lines of every generated C++ file: generator, source and, if the SVD file names them, its copyright and
    license."""
    lines = [HEADER_NOTE.format(generator=GENERATOR, svd=svd_name, sha=sha[:16], config=config_name)]
    copyright, spdx = svd_license(svd_bytes)
    if copyright or spdx:
        lines.append(LICENSE_NOTE.format(svd=svd_name, copyright=f", {copyright}" if copyright else ""))
    if spdx:
        lines.append(SPDX_NOTE.format(spdx=spdx))
    return "\n".join(lines)


def guard(periph, file_name):
    return f"PERIPH_{periph.upper()}_{re.sub(r'(?<!^)(?=[A-Z])', '', file_name).upper().replace('.', '_')}"


def literal(field):
    if field.count > 1:
        if field.width == 1:
            return f"ral::bit_array<{field.high}U, {field.offset}U>()"
        return f"ral::bits_array<{field.high}U, {field.offset}U, {field.width}U>()"
    if field.width == 1:
        return f"ral::bit<{field.offset}U>()"
    return f"ral::bits<{field.high}U, {field.offset}U>()"


def field_comment(field):
    array = f" ({field.count} fields of {field.width} bit{'s' if field.width > 1 else ''}, index = the number)" \
        if field.count > 1 else ""
    return f"// {field.description}{array}" + (f" (only {field.only_in})" if field.only_in else "")


def fields_header(periph, block, items, note):
    lines = [note, f"#ifndef {guard(periph, block.type + 'Fields.h')}", f"#define {guard(periph, block.type + 'Fields.h')}", "",
             '#include "ral/Field.h"', "", "#include <cstdint>", "",
             f"/// Fields of the {block.type} registers{block.reference}. One enum per register, the literals from",
             "/// the highest bit to the lowest as in the reference manual, the comments from the SVD file. Access types",
             "/// (rw, rc_w1, ...) and the values of the fields: see the reference manual.",
             f"namespace {block.namespace} {{", ""]
    for register in emitted_enums(items):
        lines.append(f"\t/// {register.title}: {register.description} ({register.where}, reset value "
                     f"0x{register.reset:08X})")
        if register.size != 32:
            lines.append(f"\t/// {register.size}-bit register, accessed with 32 bits ({block.word_access})")
        lines.append(f"\tenum class {register.enum} : std::uint32_t {{")
        entries, used, next_high = [], set(), 31
        for field in register.fields:
            if field.high < next_high and not any(b in used for b in range(field.high + 1, next_high + 1)):
                low = field.high + 1
                entries.append((f"// Bit{'s' if next_high > low else ''} {next_high}{':' + str(low) if next_high > low else ''} "
                                f"Reserved", None))
            entries.append((f"{field.name} = {literal(field)},", field_comment(field)))
            used.update(range(field.offset, field.high + 1))
            next_high = min(next_high, field.offset - 1)
        if next_high >= 0:
            entries.append((f"// Bit{'s' if next_high > 0 else ''} {next_high}{':0' if next_high > 0 else ''} Reserved",
                            None))
        width = max((len(text) for text, comment in entries if comment), default=0)
        for text, comment in entries:
            lines.append(f"\t\t{text}" if comment is None else f"\t\t{text:<{width}} {comment}".rstrip())
        lines += ["\t};", ""]
    lines += [f"}} // namespace {block.namespace}", "", f"#endif // {guard(periph, block.type + 'Fields.h')}", ""]
    return "\n".join(lines)


def members(items, size):
    """The members of a struct, gaps as reserved words up to size."""
    lines, offset = [], 0
    for item in items:
        if item.offset > offset:
            lines.append(f"\t\tstd::uint32_t RESERVED_0x{offset:02X}[{(item.offset - offset) // 4}U];")
        # An array that does not start with 0: the index is not the number of the reference manual.
        shifted = f" // index 0 to {item.count - 1}: {item.first} to {item.last}" if getattr(item, "low", 0) else ""
        if isinstance(item, Register):
            lines.append(f"\t\tral::Reg<{item.enum}> {item.name};")
        elif isinstance(item, RegisterArray):
            lines.append(f"\t\tral::Reg<{item.element.enum}> {item.name}[{item.count}U];{shifted}")
        else:
            lines.append(f"\t\t{item.type} {item.name}[{item.count}U];{shifted}")
        offset = item.end
    if size > offset:
        lines.append(f"\t\tstd::uint32_t RESERVED_0x{offset:02X}[{(size - offset) // 4}U];")
    return lines


def struct_header(periph, block, items, note):
    size = items[-1].end
    lines = [note, f"#ifndef {guard(periph, block.type + '.h')}", f"#define {guard(periph, block.type + '.h')}", "",
             f'#include "periph/{periph}/{block.type}Fields.h"', '#include "ral/Reg.h"', "", "#include <cstdint>", "",
             f"namespace {block.namespace} {{", ""]
    for cluster in distinct_clusters(items):
        same = [c for c in items if isinstance(c, Cluster) and c.type == cluster.type]
        users = " and ".join(f"{block.type}::{c.name}" for c in same)
        count = sum(c.count for c in same)
        first, last = same[0].elements[0][0].svd_names[0], same[-1].elements[-1][0].svd_names[0]
        lines += [f"\t/// One element of {users} ({count} elements, 0x{cluster.stride:02X} bytes each, from {first} "
                  f"to {last}).",
                  f"\tstruct {cluster.type} final {{"]
        lines += members(cluster.registers, cluster.stride)
        lines += ["\t};", "",
                  f"\tstatic_assert(sizeof({cluster.type}) == 0x{cluster.stride:02X}U, \"layout of the registers\");", ""]
    lines += [f"\t/// Registers of one {block.type} (offset 0x00 to 0x{size - 4:02X}). Instances: "
              f"{', '.join(block.instances)}.",
              f"\tstruct {block.type} final {{"]
    lines += members(items, size)
    lines += ["\t};", "", f"\tstatic_assert(sizeof({block.type}) == 0x{size:02X}U, \"layout of the registers\");", "",
              f"}} // namespace {block.namespace}", "", f"#endif // {guard(periph, block.type + '.h')}", ""]
    return "\n".join(lines)


def layout_test(blocks, note):
    lines = [note,
             "//",
             "// Checks the offset of every register in the generated register structs.",
             "//",
             "// MISRA C++:2023 Rule 21.2.4 does not allow the macro offsetof. The generated headers therefore check only",
             "// sizeof; the offsets are checked here. This file is a test, not product code: it is only compiled",
             "// (static_assert, in both presets) and is not part of the MISRA analysis of the product code.",
             ""]
    lines += [f'#include "periph/{periph}/{block.type}.h"' for periph, block, _ in blocks]
    lines += ["", "#include <cstddef>", ""]
    for periph, block, items in blocks:
        qualified = f"{block.namespace}::{block.type}"
        for item in items:
            lines.append(f"static_assert(offsetof({qualified}, {item.name}) == 0x{item.offset:02X}U);")
        for cluster in distinct_clusters(items):
            for register in cluster.registers:
                lines.append(f"static_assert(offsetof({block.namespace}::{cluster.type}, {register.name}) == "
                             f"0x{register.offset:02X}U);")
        lines.append("")
    return "\n".join(lines)


# --- Configuration ---

class Block:
    def __init__(self, periph, config, namespace_root):
        unknown = set(config) - {"base", "instances", "reference", "word_access", "arrays"}
        if unknown:
            raise GenError(f"periph.{periph}: unknown key {sorted(unknown)[0]}")
        for key in ("base", "instances"):
            if key not in config:
                raise GenError(f"periph.{periph}: {key} missing")
        if not re.fullmatch(r"[a-z][a-z0-9]*", periph):
            raise GenError(f"periph.{periph}: the name must be lower case, e.g. usart")
        self.base, self.instances = config["base"], list(config["instances"])
        if not self.base.lower().startswith(periph):
            raise GenError(f"periph.{periph}: the name must be the start of the name of base {self.base}")
        self.type = camel(periph)
        self.reference = f" ({config['reference']})" if "reference" in config else ""
        self.word_access = config.get("word_access")
        if self.word_access is not None and not (isinstance(self.word_access, str) and self.word_access.strip()):
            raise GenError(f"periph.{periph}: word_access must name the reference, e.g. \"RM0481 44.5\"")
        self.namespace = f"{namespace_root}::{periph}"
        self.arrays = []
        for array in config.get("arrays", []):
            if not isinstance(array, dict) or set(array) != {"first", "last"} or not all(
                    isinstance(v, str) for v in array.values()):
                raise GenError(f"periph.{periph}: arrays must look like [{{ first = \"CRR0\", last = \"CRR3\" }}]")
            self.arrays.append((array["first"], array["last"]))


def generate(config_path):
    """Returns {output path: content} for a ral.toml."""
    config_path = pathlib.Path(config_path).resolve()
    with open(config_path, "rb") as f:
        config = tomllib.load(f)
    unknown = set(config) - {"svd", "device", "namespace", "periph"}
    if unknown:
        raise GenError(f"{config_path.name}: unknown key {sorted(unknown)[0]}")
    root = config_path.parent
    svd_path = (root / config["svd"]).resolve()
    if not svd_path.exists():
        raise GenError(f"SVD file not found: {svd_path}")
    svd_bytes = svd_path.read_bytes()
    sha = hashlib.sha256(svd_bytes).hexdigest()
    device = ET.fromstring(svd_bytes)
    peripherals = {p.findtext("name"): p for p in device.find("peripherals").findall("peripheral")}
    note = header_note(svd_path.name, sha, config_path.name, svd_bytes)

    outputs, blocks, instances = {}, [], {}
    for periph, block_config in sorted(config.get("periph", {}).items()):
        block = Block(periph, block_config, config.get("namespace", "stm32"))
        if block.base not in peripherals:
            raise GenError(f"periph.{periph}: base {block.base} not in the SVD file")
        base = peripherals[block.base]
        source = peripherals.get(base.get("derivedFrom"), base)
        registers = registers_of(source, device, block.base, block.word_access)
        for name in block.instances:
            instance = peripherals.get(name)
            if instance is None:
                raise GenError(f"periph.{periph}: instance {name} not in the SVD file")
            if name in instances:
                raise GenError(f"periph.{periph}: instance {name} is also in periph.{instances[name]['periph']}")
            derived_from = instance.get("derivedFrom")
            derived = derived_from is not None and derived_from in (block.base, base.get("derivedFrom"))
            if name != block.base and not derived and layout(registers_of(instance, device, name, block.word_access)) != layout(registers):
                raise GenError(f"periph.{periph}: {name} has not the registers of {block.base}")
            instances[name] = {"periph": periph, "type": f"{block.namespace}::{block.type}",
                               "header": f"periph/{periph}/{block.type}.h",
                               "address": f"0x{number(instance.findtext('baseAddress')):08X}"}
        items = arrange(registers, block.arrays, block.base)
        outputs[root / "src" / "periph" / periph / f"{block.type}Fields.h"] = fields_header(periph, block, items, note)
        outputs[root / "src" / "periph" / periph / f"{block.type}.h"] = struct_header(periph, block, items, note)
        blocks.append((periph, block, items))
    outputs[root / "tests" / "LayoutTest.cpp"] = layout_test(blocks, note)
    description = {"device": config["device"], "generator": GENERATOR,
                   "svd": {"file": svd_path.name, "sha256": sha}, "instances": dict(sorted(instances.items()))}
    outputs[root / "devices" / f"{config['device']}.json"] = json.dumps(description, indent=2) + "\n"
    return outputs


def write_or_check(outputs, check, stale_globs, root):
    stale = [p for p, c in outputs.items() if not p.exists() or p.read_bytes() != c.encode("utf-8")]
    extra = sorted({p for g in stale_globs for p in root.glob(g)} - set(outputs))
    if check:
        for path in stale:
            print(f"not up to date: {path.relative_to(root).as_posix()}", file=sys.stderr)
        for path in extra:
            print(f"not generated: {path.relative_to(root).as_posix()}", file=sys.stderr)
        return 1 if stale or extra else 0
    for path in stale:
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(outputs[path].encode("utf-8"))
        print(f"written: {path.relative_to(root).as_posix()}")
    for path in extra:
        path.unlink()
        print(f"removed: {path.relative_to(root).as_posix()}")
    return 0


def main(arguments=None):
    parser = argparse.ArgumentParser(description="Generates the register access layer of a family.")
    parser.add_argument("--check", action="store_true", help="only compare, do not write")
    parser.add_argument("config", metavar="ral.toml", help="the peripherals and instances of the library")
    args = parser.parse_args(arguments)
    try:
        outputs = generate(args.config)
    except (GenError, OSError, tomllib.TOMLDecodeError) as e:
        print(f"error: {e}", file=sys.stderr)
        return 1
    root = pathlib.Path(args.config).resolve().parent
    return write_or_check(outputs, args.check, ["src/periph/*/*.h", "devices/*.json"], root)


if __name__ == "__main__":
    sys.exit(main())
