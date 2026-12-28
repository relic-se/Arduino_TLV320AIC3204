// SPDX-FileCopyrightText: Copyright (c) 2026 Cooper Dalrymple
//
// SPDX-License-Identifier: GPLv3

// Prints the level of the signal on input 1.

// Hardware configuration intended for use with μChameleon (https://github.com/relic-se/uChameleon_Hardware)

// I2C Configuration:
// RST <- GPIO4
// SDA0 <-> GPIO20
// SCL0 <- GPIO21

// I2S Configuration:
// BCLK <- GPIO6
// LRCLK <- GPIO7  # LRCLK = BCLK + 1
// DOUT -> GPIO9

// True Bypass Relay <- GPIO10

#include <I2S.h>
#include <Wire.h>

#include <TLV320AIC3204.h>

#define BUFFER_SIZE 512

#define RESET_PIN   4
#define I2C_SDA_PIN 20
#define I2C_SCL_PIN 21

#define I2S_BCLK_PIN 6
#define I2S_DOUT_PIN 9

#define BYPASS_PIN 10

TLV320AIC3204 codec; // defaults to 16 bit, 44.1 kHz

I2S i2s(INPUT);
int16_t buffer[BUFFER_SIZE];

void setup()
{
    Serial.begin(115200);
    while (!Serial);

    Serial.println("Example 2 - ADC Input");

    Wire.setSDA(I2C_SDA_PIN);
    Wire.setSCL(I2C_SCL_PIN);
    Wire.begin();

    // Initialize Codec

    if (!codec.begin(RESET_PIN)) // Begin communication over I2C
    {
        Serial.println("The device did not respond. Please check wiring.");
        while (1); // Freeze
    }
    Serial.println("Device is connected properly.");

    // Connect IN1L to Left MICPGA and IN1R to Right MICPGA

    codec.connectInput(TLV320AIC3204_INPUT_1, TLV320AIC3204_IMPEDANCE_20K);
    codec.setInputGain(6.0); // dB

    // Setup ADC Input

    // NOTE: DAC must be enabled for ADC functionality
    codec.enableDAC();

    codec.setADCVolume(0.0); // dB
    codec.enableADC();
    codec.disableADCMute();

    // Setup I2S Bus

    i2s.setBCLK(I2S_BCLK_PIN); // NOTE: LRCLK = BCLK + 1
    i2s.setDATA(I2S_DOUT_PIN);
    i2s.setBitsPerSample(codec.getBitDepth());
    i2s.setFrequency(codec.getSampleRate());
    i2s.begin();

    // Disable True Bypass Relay

    pinMode(BYPASS_PIN, OUTPUT);
    digitalWrite(BYPASS_PIN, HIGH);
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

    // Average level of each channel
    int32_t left = 0, right = 0;
    for (i = 0; i < BUFFER_SIZE; i += 2) {
        left += abs(buffer[i]);
        right += abs(buffer[i + 1]);
    }
    Serial.printf("%d %d\r\n", (int)(left / (BUFFER_SIZE / 2)), (int)(right / (BUFFER_SIZE / 2)));
}
