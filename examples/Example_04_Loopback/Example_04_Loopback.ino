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
// DOUT -> GPIO9

// True Bypass Relay <- GPIO10

#include <I2S.h>
#include <Wire.h>

#include <TLV320AIC3204.h>

#define RESET_PIN   4
#define I2C_SDA_PIN 20
#define I2C_SCL_PIN 21

#define I2S_BCLK_PIN 6
#define I2S_DIN_PIN  8
#define I2S_DOUT_PIN 9

#define BYPASS_PIN 10

TLV320AIC3204 codec; // defaults to 16 bit, 44.1 kHz

I2S i2s(INPUT_PULLUP); // INPUT_PULLUP = Bidirectional

void setup()
{
    Serial.begin(115200);
    while (!Serial);
    
    Serial.println("Example 4 - Loopback");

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

    // Connect IN1 to MICPGA

    codec.connectLeftInput(INPUT_1, IMPEDANCE_20K);
    codec.setLeftInputGain(6.0); // dB

    codec.connectRightInput(INPUT_1, IMPEDANCE_20K);
    codec.setRightInputGain(6.0); // dB

    // Setup ADC Input

    codec.setLeftADCVolume(0.0); // dB
    codec.setRightADCVolume(0.0); // dB

    codec.enableLeftADC();
    codec.enableRightADC();

    codec.disableLeftADCMute();
    codec.disableRightADCMute();

    // Setup I2S Bus

    i2s.setBCLK(I2S_BCLK_PIN); // NOTE: LRCLK = BCLK + 1
    i2s.setDIN(I2S_DIN_PIN);
    i2s.setDOUT(I2S_DOUT_PIN);
    i2s.setBitsPerSample(16);
    i2s.setFrequency(44100);
    i2s.begin();

    // Disable True Bypass Relay
    
    pinMode(BYPASS_PIN, OUTPUT);
    digitalWrite(BYPASS_PIN, HIGH);
}

void loop()
{
    int16_t l, r;
    i2s.read16(&l, &r);
    i2s.write16(l, r);
}
