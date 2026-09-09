// SPDX-FileCopyrightText: Copyright (c) 2026 Cooper Dalrymple
//
// SPDX-License-Identifier: GPLv3

// I2S Bus Configuration:
// BCLK <- GPIO6
// LRCLK <- GPIO7  # LRCLK = BCLK + 1
// DOUT -> GPIO9

#include <I2S.h>
#include <Wire.h>

#include <TLV320AIC3204.h>

#define BUFFER_SIZE 512

TLV320AIC3204 codec; // defaults to 16 bit, 44.1 kHz

I2S i2s(INPUT);
int16_t buffer[BLOCKS_SIZE];

void setup()
{
    Serial.begin(115200);
    while (!Serial);
    
    Serial.println("Example 2 - ADC Input");

    Wire.setSDA(20);
    Wire.setSCL(21);
    Wire.begin();

    // Initialize Codec

    if (!codec.begin()) // Begin communication over I2C
    {
        Serial.println("The device did not respond. Please check wiring.");
        while (1); // Freeze
    }
    Serial.println("Device is connected properly.");

    // Connect IN1L to Left MICPGA and IN1R to Right MICPGA

    codec.connectLeftInput(INPUT_1, IMPEDANCE_20K);
    codec.setLeftInputGain(6.0); // dB

    codec.connectRightInput(INPUT_1, IMPEDANCE_20K);
    codec.setRightInputGain(6.0); // dB

    // Setup ADC Input

    // BUG: DAC must be enabled for ADC functionality
    codec.enableLeftDAC();
    codec.enableRightDAC();

    codec.setLeftADCVolume(0.0); // dB
    codec.setRightADCVolume(0.0); // dB

    codec.enableLeftADC();
    codec.enableRightADC();

    codec.disableLeftADCMute();
    codec.disableRightADCMute();

    // Setup I2S Bus

    i2s.setBCLK(6); // NOTE: LRCLK = BCLK + 1
    i2s.setDATA(9);
    i2s.setBitsPerSample(16);
    i2s.setFrequency(44100);
    i2s.begin();
}

void loop()
{
    int16_t l, r;
    size_t i = 0;
    do {
        i2s.read16(&l, &r);
        buffer[i++] = l;
        buffer[i++] = r;
    } while (i < BUFFER_SIZE);

    l = r = 0;
    for (i = 0; i < BUFFER_SIZE; i += 2) {
        l += abs(buffer[i]) / BUFFER_SIZE;
        r += abs(buffer[i + 1]) / BUFFER_SIZE;
    }
    Serial.printf("%d %d\r\n", l, r);
}
