// SPDX-FileCopyrightText: Copyright (c) 2026 Cooper Dalrymple
//
// SPDX-License-Identifier: GPLv3

// Minimal stand-in for the Arduino core used to run the driver tests on a computer.

#ifndef _MOCK_ARDUINO_H
#define _MOCK_ARDUINO_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define PROGMEM
#define pgm_read_word(address) (*(const uint16_t *)(address))
#define memcpy_P memcpy

#define LOW 0
#define HIGH 1
#define OUTPUT 1

void pinMode(int pin, int mode);
void digitalWrite(int pin, int value);
void delay(unsigned long ms);

#endif
