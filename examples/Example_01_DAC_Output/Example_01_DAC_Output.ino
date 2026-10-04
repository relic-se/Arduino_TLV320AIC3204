// SPDX-FileCopyrightText: Copyright (c) 2026 Cooper Dalrymple
//
// SPDX-License-Identifier: GPLv3

// Hardware configuration intended for use with μChameleon (https://github.com/relic-se/uChameleon_Hardware)

// I2C Configuration:
// RST <- GPIO4
// SDA0 <-> GPIO20
// SCL0 <- GPIO21

// I2S Configuration:
// BCLK <- GPIO6
// LRCLK <- GPIO7  # LRCLK = BCLK + 1
// DIN <- GPIO8

// True Bypass Relay <- GPIO10

#include <I2S.h>
#include <Wire.h>

#include <TLV320AIC3204.h>

#define RESET_PIN   4
#define I2C_SDA_PIN 20
#define I2C_SCL_PIN 21

#define I2S_BCLK_PIN 6
#define I2S_DIN_PIN  8

#define BYPASS_PIN 10

const int frequency = 440; // Hz
const int amplitude = (int)(((2 << (16 - 1)) - 1) * 0.75);
const int sampleRate = 44100; // Hz

const int halfPeriod = sampleRate / frequency; // half wavelength of square wave

TLV320AIC3204 codec(sampleRate); // defaults to 16 bit, 44.1 kHz

I2S i2s(OUTPUT);

int16_t sample = amplitude; // current sample value
size_t count = 0;

void setup()
{
    Serial.begin(115200);
    while (!Serial);

    Serial.println("Example 1 - DAC Output");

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

    // Setup DAC Output

    codec.setLeftDACVolume(0.0); // dB
    codec.setRightDACVolume(0.0); // dB

    codec.enableLeftDAC();
    codec.enableRightDAC();

    codec.disableLeftDACMute();
    codec.disableRightDACMute();

    // Line Output
    
    codec.enableLeftDACtoLeftLineOutput();
    codec.enableRightDACtoRightLineOutput();

    codec.enableLeftLineOutput();
    codec.enableRightLineOutput();

    codec.disableLeftLineOutputMute();
    codec.disableRightLineOutputMute();

    // Headphone Output

    // codec.enableLeftDACtoLeftHeadphoneOutput();
    // codec.enableRightDACtoRightHeadphoneOutput();

    // codec.enableLeftHeadphoneOutput();
    // codec.enableRightHeadphoneOutput();

    // codec.disableLeftHeadphoneOutputMute();
    // codec.disableRightHeadphoneOutputMute();

    // Setup I2S Bus

    i2s.setBCLK(I2S_BCLK_PIN); // NOTE: LRCLK = BCLK + 1
    i2s.setDATA(I2S_DIN_PIN);
    i2s.setBitsPerSample(16);
    i2s.setFrequency(44100);
    i2s.begin();

    // Disable True Bypass Relay
    
    pinMode(BYPASS_PIN, OUTPUT);
    digitalWrite(BYPASS_PIN, HIGH);
}

void loop()
{
    if (count % halfPeriod == 0) {
        // Invert the sample every half wavelength count multiple to generate square wave
        sample *= -1;
    }

    // Write the same sample twice, once for left and once for the right channel
    i2s.write(sample);
    i2s.write(sample);

    count++;
}
