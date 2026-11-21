# Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
# SPDX-License-Identifier: BSL-1.0

"""Tests of gen_ral.py: python -m unittest discover -s tests -t . (in ralgen)"""

import contextlib
import io
import json
import pathlib
import tempfile
import textwrap
import unittest

import gen_ral
from gen_ral import GenError


def field(name, offset, width, description="d"):
    return (f"<field><name>{name}</name><description>{description}</description><bitOffset>{offset}</bitOffset>"
            f"<bitWidth>{width}</bitWidth></field>")


def register(name, offset, *fields, extra="", size=32, description=None):
    return (f"<register><name>{name}</name><description>{description or name + ' register'}</description>{extra}"
            f"<addressOffset>0x{offset:X}</addressOffset><size>{size}</size>"
            f"<resetValue>0x0</resetValue><fields>{''.join(fields)}</fields></register>")


def peripheral(name, *registers, derived_from=None, base=0x40000000, group=None):
    attribute = f' derivedFrom="{derived_from}"' if derived_from else ""
    group_element = f"<groupName>{group}</groupName>" if group else ""
    body = f"<registers>{''.join(registers)}</registers>" if registers else ""
    return (f"<peripheral{attribute}><name>{name}</name>{group_element}<baseAddress>0x{base:08X}</baseAddress>"
            f"{body}</peripheral>")


UART_REGISTERS = (
    register("UART_CR1", 0, field("UE", 0, 1), field("RXFNEIE", 5, 1), field("DEAT", 21, 5)),
    register("UART_CR1_ALTERNATE1", 0, field("UE", 0, 1), field("RXNEIE", 5, 1),
             extra="<alternateRegister>UART_CR1</alternateRegister>"),
    register("UART_ISR", 0xC, field("TXE", 7, 1)),
)

GOOD = (peripheral("UART1", *UART_REGISTERS, base=0x40013800, group="UART"),
        peripheral("UART1_S", derived_from="UART1", base=0x50013800),
        peripheral("UART2", derived_from="UART1", base=0x40004400))

CONFIG = """
svd = "dev.svd"
device = "dev"

[periph.uart]
base = "UART1"
instances = ["UART1", "UART2"]
"""


class Generation(unittest.TestCase):
    def generate(self, peripherals=GOOD, config=CONFIG):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        root = pathlib.Path(directory.name)
        (root / "dev.svd").write_text(f"<device><name>DEV</name><peripherals>{''.join(peripherals)}"
                                      f"</peripherals></device>", encoding="utf-8")
        (root / "ral.toml").write_text(textwrap.dedent(config), encoding="utf-8")
        outputs = gen_ral.generate(root / "ral.toml")
        return {path.relative_to(root.resolve()).as_posix(): content for path, content in outputs.items()}

    def test_files(self):
        self.assertEqual(sorted(self.generate()), ["devices/dev.json", "src/periph/uart/Uart.h",
                                                   "src/periph/uart/UartFields.h", "tests/LayoutTest.cpp"])

    def test_enum_with_alternate_and_reserved_bits(self):
        fields = self.generate()["src/periph/uart/UartFields.h"]
        expected = "\n".join([
            "\tenum class Cr1 : std::uint32_t {",
            "\t\t// Bits 31:26 Reserved",
            "\t\tDEAT = ral::bits<25U, 21U>(), // d",
            "\t\t// Bits 20:6 Reserved",
            "\t\tRXFNEIE = ral::bit<5U>(),     // d",
            "\t\tRXNEIE = ral::bit<5U>(),      // d (only UART_CR1_ALTERNATE1)",
            "\t\t// Bits 4:1 Reserved",
            "\t\tUE = ral::bit<0U>(),          // d",
            "\t};"])
        self.assertIn(expected, fields)
        self.assertIn("TXE = ral::bit<7U>(), // d", fields)
        self.assertIn("/// UART_CR1, alternates UART_CR1_ALTERNATE1: UART_CR1 register (offset 0x00", fields)

    def test_struct_with_gap(self):
        struct = self.generate()["src/periph/uart/Uart.h"]
        self.assertIn("\t\tral::Reg<Cr1> CR1;\n\t\tstd::uint32_t RESERVED_0x04[2U];\n\t\tral::Reg<Isr> ISR;", struct)
        self.assertIn("static_assert(sizeof(Uart) == 0x10U", struct)
        self.assertNotIn("offsetof", struct)

    def test_layout_test(self):
        layout_test = self.generate()["tests/LayoutTest.cpp"]
        self.assertIn("static_assert(offsetof(stm32::uart::Uart, ISR) == 0x0CU);", layout_test)
        self.assertIn("// MISRA C++:2023 Rule 21.2.4 does not allow the macro offsetof.", layout_test)

    def test_device_description(self):
        description = json.loads(self.generate()["devices/dev.json"])
        self.assertEqual(description["instances"]["UART1"], {
            "periph": "uart", "type": "stm32::uart::Uart", "header": "periph/uart/Uart.h", "address": "0x40013800"})

    def test_command_line(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        root = pathlib.Path(directory.name)
        (root / "dev.svd").write_text(f"<device><peripherals>{''.join(GOOD)}</peripherals></device>", encoding="utf-8")
        (root / "ral.toml").write_text(CONFIG, encoding="utf-8")
        with contextlib.redirect_stdout(io.StringIO()), contextlib.redirect_stderr(io.StringIO()):
            self.assertEqual(gen_ral.main(["--check", str(root / "ral.toml")]), 1)
            self.assertEqual(gen_ral.main([str(root / "ral.toml")]), 0)
            self.assertEqual(gen_ral.main(["--check", str(root / "ral.toml")]), 0)
        self.assertTrue((root / "src" / "periph" / "uart" / "Uart.h").exists())

    def test_instance_with_the_same_layout_but_not_derived(self):
        uart3 = peripheral("UART3", *(r.replace("UART_", "UART3_") for r in UART_REGISTERS), base=0x40004800)
        config = CONFIG.replace('["UART1", "UART2"]', '["UART1", "UART2", "UART3"]')
        self.assertIn("UART3", json.loads(self.generate((*GOOD, uart3), config)["devices/dev.json"])["instances"])

    def test_instance_with_other_registers(self):
        uart3 = peripheral("UART3", register("UART3_CR1", 0, field("UE", 0, 1)), base=0x40004800)
        config = CONFIG.replace('["UART1", "UART2"]', '["UART1", "UART3"]')
        with self.assertRaisesRegex(GenError, "UART3 has not the registers of UART1"):
            self.generate((*GOOD, uart3), config)

    def test_field_with_other_bits_in_the_alternate(self):
        registers = (register("UART_CR1", 0, field("UE", 0, 1)),
                     register("UART_CR1_ALTERNATE1", 0, field("UE", 1, 1),
                              extra="<alternateRegister>UART_CR1</alternateRegister>"))
        with self.assertRaisesRegex(GenError, "field UE has other bits"):
            self.generate((peripheral("UART1", *registers, group="UART"),
                           peripheral("UART2", derived_from="UART1")))

    def test_unknown_instance(self):
        with self.assertRaisesRegex(GenError, "instance UART9 not in the SVD file"):
            self.generate(config=CONFIG.replace('"UART2"]', '"UART9"]'))

    def test_unknown_key(self):
        with self.assertRaisesRegex(GenError, "unknown key size"):
            self.generate(config=CONFIG + "size = 32\n")

    def test_name_in_lower_case(self):
        with self.assertRaisesRegex(GenError, "must be lower case"):
            self.generate(config=CONFIG.replace("[periph.uart]", "[periph.Uart]"))

    def test_name_is_the_start_of_the_base(self):
        with self.assertRaisesRegex(GenError, "must be the start of the name of base UART1"):
            self.generate(config=CONFIG.replace("[periph.uart]", "[periph.usart]"))

    def test_name_with_index(self):
        config = CONFIG.replace("[periph.uart]", "[periph.uart1]")
        self.assertIn("struct Uart1 final", self.generate(config=config)["src/periph/uart1/Uart1.h"])


class NarrowRegisters(unittest.TestCase):
    """16-bit registers (as CR1 of TIM in the SVD file of ST): only with word_access."""

    CR1_16 = register("UART_CR1", 0, field("UE", 0, 1), size=16)
    ONE_INSTANCE = CONFIG.replace('"UART2"]', "]")
    WORD_ACCESS = ONE_INSTANCE + 'word_access = "RM 1.2"\n'

    def generate(self, config, *registers):
        registers = registers or (self.CR1_16, register("UART_ISR", 4, field("TXE", 7, 1)))
        return Generation.generate(self, (peripheral("UART1", *registers),), config)

    def test_error_without_word_access(self):
        with self.assertRaisesRegex(GenError, "UART_CR1: 16-bit register; add word_access"):
            self.generate(self.ONE_INSTANCE)

    def test_32_bit_register_with_word_access(self):
        outputs = self.generate(self.WORD_ACCESS)
        self.assertIn("\t/// 16-bit register, accessed with 32 bits (RM 1.2)\n\tenum class Cr1 : std::uint32_t {\n"
                      "\t\t// Bits 31:1 Reserved", outputs["src/periph/uart/UartFields.h"])
        self.assertIn("\t\tral::Reg<Cr1> CR1;\n\t\tral::Reg<Isr> ISR;", outputs["src/periph/uart/Uart.h"])

    def test_word_access_names_the_reference(self):
        with self.assertRaisesRegex(GenError, "word_access must name the reference"):
            self.generate(self.ONE_INSTANCE + "word_access = true\n")

    def test_field_outside_of_the_register(self):
        with self.assertRaisesRegex(GenError, "field M1 outside of the 16-bit register"):
            self.generate(self.WORD_ACCESS, register("UART_CR1", 0, field("M1", 28, 1), size=16))

    def test_offset_not_a_multiple_of_4(self):
        with self.assertRaisesRegex(GenError, "CR2: offset 0x02 is not a multiple of 4"):
            self.generate(self.WORD_ACCESS, self.CR1_16, register("UART_CR2", 2, field("UE", 0, 1), size=16))


class Arrays(unittest.TestCase):
    """arrays in ral.toml: only first and last element; the generator checks that it really is an array."""

    @staticmethod
    def channel(index, base=0x10, stride=0x10, extra=(), reset_cr=0):
        offset = base + index * stride
        return (register(f"DMA_C{index}CR", offset, field("EN", 0, 1), field("PRIO", 22, 2),
                         description=f"DMA channel {index} control register"),
                register(f"DMA_C{index}SR", offset + 8, field("TCF", 1, 1)), *extra)

    def generate(self, registers, arrays):
        config = f'svd = "dev.svd"\ndevice = "dev"\n[periph.dma]\nbase = "DMA1"\ninstances = ["DMA1"]\narrays = [{arrays}]\n'
        return Generation.generate(self, (peripheral("DMA1", *registers),), config)

    def test_register_array(self):
        registers = (register("DMA_ISR", 0, field("TCIF", 0, 1)),
                     *(register(f"DMA_CRR{i}", 4 + 4 * i, field("REN", 0, 1), description=f"region {i} register")
                       for i in range(4)))
        outputs = self.generate(registers, '{ first = "CRR0", last = "CRR3" }')
        self.assertIn("\t\tral::Reg<Isr> ISR;\n\t\tral::Reg<Crrx> CRR_0_3[4U];\n\t};", outputs["src/periph/dma/Dma.h"])
        self.assertIn("\t/// DMA_CRR0 to DMA_CRR3: region x register (offset 0x04 + 4 * x, reset value 0x00000000)\n"
                      "\tenum class Crrx : std::uint32_t {", outputs["src/periph/dma/DmaFields.h"])
        self.assertIn("static_assert(offsetof(stm32::dma::Dma, CRR_0_3) == 0x04U);", outputs["tests/LayoutTest.cpp"])

    def test_cluster(self):
        registers = (register("DMA_ISR", 0, field("TCIF", 0, 1)), *(r for i in range(3) for r in self.channel(i)))
        outputs = self.generate(registers, '{ first = "C0", last = "C2" }')
        struct = outputs["src/periph/dma/Dma.h"]
        self.assertIn("\tstruct Cx final {\n\t\tral::Reg<Cxcr> CR;\n\t\tstd::uint32_t RESERVED_0x04[1U];\n"
                      "\t\tral::Reg<Cxsr> SR;\n\t\tstd::uint32_t RESERVED_0x0C[1U];\n\t};\n\n"
                      "\tstatic_assert(sizeof(Cx) == 0x10U", struct)
        self.assertIn("\t\tral::Reg<Isr> ISR;\n\t\tstd::uint32_t RESERVED_0x04[3U];\n\t\tCx C_0_2[3U];\n\t};", struct)
        self.assertIn("/// DMA_C0CR to DMA_C2CR: DMA channel x control register (offset 0x00 in Cx",
                      outputs["src/periph/dma/DmaFields.h"])
        layout_test = outputs["tests/LayoutTest.cpp"]
        self.assertIn("static_assert(offsetof(stm32::dma::Dma, C_0_2) == 0x10U);", layout_test)
        self.assertIn("static_assert(offsetof(stm32::dma::Cx, SR) == 0x08U);", layout_test)

    def test_element_with_other_registers(self):
        # as GPDMA: only the channels 6 and 7 have TR3 and BR2
        registers = (*self.channel(0), *self.channel(1, extra=(register("DMA_C1TR3", 0x2C, field("X", 0, 1)),)))
        with self.assertRaisesRegex(GenError, "C1 has other registers than C0 \\(TR3\\)"):
            self.generate(registers, '{ first = "C0", last = "C1" }')

    def test_element_with_other_fields(self):
        other = register("DMA_C1CR", 0x20, field("EN", 0, 1))
        registers = (*self.channel(0), other, register("DMA_C1SR", 0x28, field("TCF", 1, 1)))
        with self.assertRaisesRegex(GenError, "C1CR differs from C0CR"):
            self.generate(registers, '{ first = "C0", last = "C1" }')

    def test_not_at_a_constant_distance(self):
        registers = (*self.channel(0), *self.channel(1), *self.channel(2, base=0x18))
        with self.assertRaisesRegex(GenError, "not at a constant distance"):
            self.generate(registers, '{ first = "C0", last = "C2" }')

    def test_register_between_the_elements(self):
        registers = (*self.channel(0), register("DMA_OTHER", 0x1C, field("X", 0, 1)), *self.channel(1))
        with self.assertRaisesRegex(GenError, "OTHER lies between the elements"):
            self.generate(registers, '{ first = "C0", last = "C1" }')

    def test_element_missing(self):
        with self.assertRaisesRegex(GenError, "no register C2..."):
            self.generate((*self.channel(0), *self.channel(1), *self.channel(3)), '{ first = "C0", last = "C3" }')

    def test_register_array_not_contiguous(self):
        registers = (register("DMA_CRR0", 0, field("REN", 0, 1)), register("DMA_CRR1", 8, field("REN", 0, 1)))
        with self.assertRaisesRegex(GenError, "must be contiguous"):
            self.generate(registers, '{ first = "CRR0", last = "CRR1" }')

    def test_first_and_last_differ_in_one_number(self):
        with self.assertRaisesRegex(GenError, "differ in exactly one number"):
            self.generate(self.channel(0), '{ first = "C0", last = "D1" }')

    def test_two_arrays_the_same(self):
        # the same in both arrays: one struct and one enum without the range
        registers = (*self.channel(0), *self.channel(1), *self.channel(2), *self.channel(3))
        outputs = self.generate(registers, '{ first = "C0", last = "C1" }, { first = "C2", last = "C3" }')
        struct = outputs["src/periph/dma/Dma.h"]
        self.assertIn("\t\tCx C_0_1[2U];\n\t\tCx C_2_3[2U]; // index 0 to 1: C2 to C3\n", struct)
        self.assertEqual(struct.count("struct Cx final"), 1)
        fields = outputs["src/periph/dma/DmaFields.h"]
        self.assertIn("/// DMA_C0CR to DMA_C3CR: DMA channel x control register (offset 0x00 in Cx,", fields)
        self.assertEqual(fields.count("enum class Cxcr "), 1)

    def test_two_arrays_partly_the_same(self):
        # as GPDMA C0 to C5 and C6 to C7: CR the same, SR other fields, TR3 only in the second array
        def channel(index):
            cr, sr = self.channel(index)
            if index >= 2:
                sr = register(f"DMA_C{index}SR", 0x18 + index * 0x10, field("TCF", 1, 1), field("TOF", 8, 1))
                return cr, sr, register(f"DMA_C{index}TR3", 0x1C + index * 0x10, field("DAO", 0, 13))
            return cr, sr
        registers = tuple(r for i in range(4) for r in channel(i))
        outputs = self.generate(registers, '{ first = "C0", last = "C1" }, { first = "C2", last = "C3" }')
        struct = outputs["src/periph/dma/Dma.h"]
        self.assertIn("\tstruct Cx_0_1 final {\n\t\tral::Reg<Cxcr> CR;\n\t\tstd::uint32_t RESERVED_0x04[1U];\n"
                      "\t\tral::Reg<Cxsr_0_1> SR;", struct)
        self.assertIn("\tstruct Cx_2_3 final {\n\t\tral::Reg<Cxcr> CR;\n\t\tstd::uint32_t RESERVED_0x04[1U];\n"
                      "\t\tral::Reg<Cxsr_2_3> SR;\n\t\tral::Reg<Cxtr3_2_3> TR3;", struct)
        fields = outputs["src/periph/dma/DmaFields.h"]
        self.assertIn("(offset 0x00 in Cx_0_1 and Cx_2_3,", fields)
        self.assertIn("/// DMA_C2TR3 to DMA_C3TR3:", fields)
        self.assertIn("static_assert(offsetof(stm32::dma::Cx_2_3, TR3) == 0x0CU);", outputs["tests/LayoutTest.cpp"])

    def test_register_array_not_starting_with_0(self):
        registers = tuple(register(f"DMA_CRR{i}", 4 * i, field("REN", 0, 1)) for i in range(4))
        outputs = self.generate(registers, '{ first = "CRR2", last = "CRR3" }')
        self.assertIn("ral::Reg<Crrx> CRR_2_3[2U]; // index 0 to 1: CRR2 to CRR3", outputs["src/periph/dma/Dma.h"])
        self.assertIn("(offset 0x08 + 4 * (x - 2),", outputs["src/periph/dma/DmaFields.h"])

    def test_names_not_unique(self):
        registers = (register("DMA_CRR_0_1", 0x20, field("X", 0, 1)),
                     *(register(f"DMA_CRR{i}", 4 * i, field("REN", 0, 1)) for i in range(2)))
        with self.assertRaisesRegex(GenError, "names not unique with the arrays: CRR_0_1"):
            self.generate(registers, '{ first = "CRR0", last = "CRR1" }')

    def test_form_of_arrays(self):
        with self.assertRaisesRegex(GenError, "arrays must look like"):
            self.generate(self.channel(0), '["C0", "C1"]')


class FieldArrays(unittest.TestCase):
    """Field arrays replace fields that differ only in one number: strictly from 0 to N, same width, no gaps."""

    def generate(self, *fields):
        config = 'svd = "dev.svd"\ndevice = "dev"\n[periph.gpio]\nbase = "GPIOA"\ninstances = ["GPIOA"]\n'
        outputs = Generation.generate(self, (peripheral("GPIOA", register("GPIOA_MODER", 0, *fields)),), config)
        return outputs["src/periph/gpio/GpioFields.h"]

    def test_field_array(self):
        fields = self.generate(*(field(f"MODE{i}", 2 * i, 2) for i in range(4)), field("LOCK", 16, 1))
        self.assertIn("\t\t// Bits 31:17 Reserved\n"
                      "\t\tLOCK = ral::bit<16U>(),                   // d\n"
                      "\t\t// Bits 15:8 Reserved\n"
                      "\t\tMODE_0_3 = ral::bits_array<7U, 0U, 2U>(), // d (4 fields of 2 bits, index = the number)\n"
                      "\t};", fields)
        self.assertNotIn("MODE0", fields)

    def test_two_arrays_of_single_bits(self):
        fields = self.generate(*(field(f"BS{i}", i, 1) for i in range(3)), *(field(f"BR{i}", 16 + i, 1) for i in range(3)))
        self.assertIn("BR_0_2 = ral::bit_array<18U, 16U>(),", fields)
        self.assertIn("BS_0_2 = ral::bit_array<2U, 0U>(),", fields)

    def test_number_inside_the_name(self):
        fields = self.generate(*(field(f"CH{i}EN", i, 1) for i in range(2)))
        self.assertIn("CHEN_0_1 = ral::bit_array<1U, 0U>(),", fields)

    def test_no_array(self):
        cases = {
            "not from 0": [field(f"EXTI{i}", 8 * (i - 12), 8) for i in range(12, 16)],
            "a number missing": [field("F0", 0, 1), field("F1", 1, 1), field("F3", 3, 1)],
            "other widths": [field("F0", 0, 1), field("F1", 1, 2)],
            "a gap (as M0 and M1 of USART CR1)": [field("M0", 12, 1), field("M1", 28, 1)],
            "leading zero": [field("F00", 0, 1), field("F01", 1, 1)],
            "one field": [field("F0", 0, 1)],
        }
        for name, case in cases.items():
            with self.subTest(name):
                self.assertNotIn("_array<", self.generate(*case))


class Helpers(unittest.TestCase):
    def test_camel(self):
        self.assertEqual([gen_ral.camel(n) for n in ("CR1", "CCMR1_Input", "EXTICR4")], ["Cr1", "Ccmr1Input", "Exticr4"])

    def test_describe_cleans_the_html_of_st(self):
        self.assertEqual(gen_ral.describe("Timeout or tless thansub>LOWless than/sub> detection flag.\n"),
                         "Timeout or tLOW detection flag")


if __name__ == "__main__":
    unittest.main()
