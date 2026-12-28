// SPDX-FileCopyrightText: Copyright (c) 2026 Cooper Dalrymple
//
// SPDX-License-Identifier: GPLv3

// Routes input 1 to the line output in the analog domain, without using the ADC, DAC or I2S bus.

// Hardware configuration intended for use with μChameleon (https://github.com/relic-se/uChameleon_Hardware)

// I2C Configuration:
// RST <- GPIO4
// SDA0 <-> GPIO20
// SCL0 <- GPIO21

// True Bypass Relay <- GPIO10

#include <Wire.h>

#include <TLV320AIC3204.h>

#define RESET_PIN   4
#define I2C_SDA_PIN 20
#define I2C_SCL_PIN 21

#define BYPASS_PIN 10

TLV320AIC3204 codec; // defaults to 16 bit, 44.1 kHz

void setup()
{
    Serial.begin(115200);
    while (!Serial);

    Serial.println("Example 3 - Passthrough");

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

    // Direct Passthrough of Input 1 to Headphones

    // codec.enableInput1toHeadphoneOutput();
    // codec.setInput1toHeadphoneOutputVolume(0.0); // dB

    // Enable mic input and connect to desired source

    codec.connectInput(TLV320AIC3204_INPUT_1);
    codec.setInputGain(0.0); // dB

    // Setup Passthrough Input Mixer

    codec.setInputPassthroughVolume(0.0); // dB
    codec.enableInputPassthrough();
    codec.enableInputtoLineOutput();

    // Line Output

    codec.enableLineOutput();
    codec.disableLineOutputMute();

    // Headphone Output

    // codec.enableInputtoHeadphoneOutput();
    // codec.enableHeadphoneOutput();
    // codec.disableHeadphoneOutputMute();

    // Disable True Bypass Relay

    pinMode(BYPASS_PIN, OUTPUT);
    digitalWrite(BYPASS_PIN, HIGH);
}

void loop()
{
    // Nothing to see here...
}
