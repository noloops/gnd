# Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
# SPDX-License-Identifier: BSL-1.0

"""Tests of gen_board.py: python -m unittest discover -s tests -t . (in ralgen)"""

import contextlib
import io
import json
import pathlib
import tempfile
import unittest

import gen_board
from gen_board import GenError

DEVICE = {"device": "dev", "instances": {
    "UART1": {"periph": "uart", "type": "stm32::uart::Uart", "header": "periph/uart/Uart.h", "address": "0x40013800"},
    "GPIOA": {"periph": "gpio", "type": "stm32::gpio::Gpio", "header": "periph/gpio/Gpio.h", "address": "0x42020000"}}}


class Generation(unittest.TestCase):
    def folder(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        root = pathlib.Path(directory.name)
        (root / "dev.json").write_text(json.dumps(DEVICE), encoding="utf-8")
        return root

    def generate(self, instances):
        root = self.folder()
        outputs = gen_board.generate(root / "dev.json", root / "board", instances)
        return {p.name: c for p, c in outputs.items()}

    def test_header_has_no_addresses(self):
        header = self.generate(["UART1", "GPIOA"])["Board.h"]
        self.assertIn('#include "periph/gpio/Gpio.h"\n#include "periph/uart/Uart.h"', header)
        self.assertIn("\tvolatile stm32::gpio::Gpio& gpioa() noexcept;\n"
                      "\tvolatile stm32::uart::Uart& uart1() noexcept;", header)
        self.assertNotIn("0x", header)

    def test_source_has_the_addresses(self):
        source = self.generate(["UART1"])["Board.cpp"]
        self.assertIn("\t\tconstexpr std::uintptr_t address = 0x40013800U;\n"
                      "\t\treturn *reinterpret_cast<volatile stm32::uart::Uart*>(address);", source)

    def test_not_offered(self):
        with self.assertRaisesRegex(GenError, "not offered by the library .*: SPI1"):
            self.generate(["UART1", "SPI1"])

    def test_selected_twice(self):
        with self.assertRaisesRegex(GenError, "selected twice"):
            self.generate(["UART1", "UART1"])

    def test_command_line(self):
        root = self.folder()
        arguments = ["--device", str(root / "dev.json"), "--output", str(root / "board"), "UART1", "GPIOA"]
        with contextlib.redirect_stdout(io.StringIO()), contextlib.redirect_stderr(io.StringIO()):
            self.assertEqual(gen_board.main(["--check", *arguments]), 1)
            self.assertEqual(gen_board.main(arguments), 0)
            self.assertEqual(gen_board.main([*arguments, "--check"]), 0)
        self.assertIn("uart1()", (root / "board" / "Board.h").read_text(encoding="utf-8"))


if __name__ == "__main__":
    unittest.main()
