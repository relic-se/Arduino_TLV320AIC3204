// SPDX-FileCopyrightText: Copyright (c) 2026 Cooper Dalrymple
//
// SPDX-License-Identifier: GPLv3

// Stand-in for the Wire library with a simulated TLV320AIC3204 register map behind it.

#ifndef _MOCK_WIRE_H
#define _MOCK_WIRE_H

#include <Arduino.h>

#define MOCK_RESET_PIN 4

class TwoWire
{

public:
    TwoWire() { resetDevice(); }

    // Simulated device state
    bool connected = true;
    bool needsReset = false;  // Device ignores the bus until it has been reset
    uint8_t page = 0;
    uint8_t registers[2][128];
    unsigned int writes = 0;  // Number of register writes (excluding page selects)
    unsigned int resets = 0;

    void resetDevice()
    {
        memset(registers, 0, sizeof(registers));
        registers[0][0x05] = 0x11;  // PLL P = 1, R = 1
        registers[0][0x06] = 0x04;  // PLL J = 4
        registers[0][0x0B] = 0x01;  // NDAC = 1
        registers[0][0x0C] = 0x01;  // MDAC = 1
        registers[0][0x0E] = 0x80;  // DOSR = 128
        registers[0][0x12] = 0x01;  // NADC = 1
        registers[0][0x13] = 0x01;  // MADC = 1
        registers[0][0x14] = 0x80;  // AOSR = 128
        registers[0][0x3C] = 0x01;  // PRB_P1
        registers[0][0x3D] = 0x01;  // PRB_R1
        registers[0][0x3F] = 0x14;  // DAC paths normal
        registers[0][0x40] = 0x0C;  // DAC muted
        registers[0][0x52] = 0x88;  // ADC muted
        registers[1][0x02] = 0x08;  // Analog blocks powered down
        registers[1][0x10] = 0x40;  // HPL muted
        registers[1][0x11] = 0x40;  // HPR muted
        registers[1][0x12] = 0x40;  // LOL muted
        registers[1][0x13] = 0x40;  // LOR muted
        registers[1][0x3B] = 0x80;  // Left MICPGA gain disabled
        registers[1][0x3C] = 0x80;  // Right MICPGA gain disabled
        page = 0;
        needsReset = false;
        resets++;
    }

    bool responding() { return connected && !needsReset; }

    // Wire API

    void beginTransmission(uint8_t) { _length = 0; }

    size_t write(uint8_t value)
    {
        if (_length < sizeof(_buffer)) _buffer[_length++] = value;
        return 1;
    }

    uint8_t endTransmission(bool = true)
    {
        if (!responding()) return 2;
        if (_length >= 1) _pointer = _buffer[0];
        if (_length >= 2) {
            uint8_t value = _buffer[1];
            if (_pointer == 0x00) {
                page = value;
            } else if (page == 0 && _pointer == 0x01 && (value & 1)) {
                resetDevice();
            } else if (page < 2 && _pointer < 128) {
                registers[page][_pointer] = value;
                writes++;
            }
        }
        return 0;
    }

    uint8_t requestFrom(uint8_t, uint8_t quantity)
    {
        if (!responding() || quantity != 1) return 0;
        _available = true;
        return 1;
    }

    int available() { return _available ? 1 : 0; }

    int read()
    {
        if (!_available) return -1;
        _available = false;
        if (_pointer == 0x00) return page;
        return (page < 2 && _pointer < 128) ? registers[page][_pointer] : 0;
    }

private:
    uint8_t _buffer[4];
    size_t _length = 0;
    uint8_t _pointer = 0;
    bool _available = false;

};

extern TwoWire Wire;

#endif
