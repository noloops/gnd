@echo off
rem Register access layer of the library: generates src\periph\, devices\ and tests\LayoutTest.cpp from ral.toml
rem and svd\STM32H533.svd. Arguments are passed on, e.g. --check.
python "%~dp0extern\ralgen\gen_ral.py" %* "%~dp0ral.toml"
