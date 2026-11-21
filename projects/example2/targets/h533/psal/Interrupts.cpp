// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

// Interrupt handlers for the Nucleo-H533RE. The names must match the (weak) entries in startup_stm32h533xx.s.
// PendSV_Handler (high-priority context) is in main.cpp, next to the Application.

#include "psal/Board.h"

#include "stm32h5xx.h"

// Core register SCB->ICSR via CMSIS (memory-mapped I/O, DEV-002).

extern "C" {

/// 1 ms tick: wakes from __WFI() and triggers the high-priority context (check high-priority timeouts).
void TIM2_IRQHandler() {
	psal::h533::Board::tickTimer().onInterrupt();
	SCB->ICSR = SCB_ICSR_PENDSVSET_Msk;
}

void USART2_IRQHandler() {
	psal::h533::Board::serial().onInterrupt();
}

void I2C1_EV_IRQHandler() {
	psal::h533::Board::i2c1().onEventInterrupt();
}

void I2C1_ER_IRQHandler() {
	psal::h533::Board::i2c1().onErrorInterrupt();
}
}
