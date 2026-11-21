@echo off
rem Board of example1 on the Nucleo-H533RE: generates board\Board.h and board\Board.cpp (one function per
rem peripheral, e.g. board::gpioa(), with its address). Here are the device and the instances that the PSAL uses.
rem Arguments are passed on, e.g. --check.
python "%~dp0..\..\..\..\extern\minerva-h533\extern\ral-stm32h5\extern\ralgen\gen_board.py" ^
	--device "%~dp0..\..\..\..\extern\minerva-h533\extern\ral-stm32h5\devices\stm32h533.json" ^
	--output "%~dp0board" ^
	%* ^
	EXTI FLASH GPIOA GPIOC ICACHE PWR RCC TIM2 USART2
