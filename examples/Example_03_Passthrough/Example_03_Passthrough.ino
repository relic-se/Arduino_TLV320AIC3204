// SPDX-FileCopyrightText: Copyright (c) 2026 Cooper Dalrymple
//
// SPDX-License-Identifier: GPLv3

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

    // codec.enableLeftInput1toLeftHeadphoneOutput();
    // codec.setLeftInput1toLeftHeadphoneOutputVolume(0.0); // dB

    // codec.enableRightInput1toRightHeadphoneOutput();
    // codec.setRightInput1toRightHeadphoneOutputVolume(0.0); // dB

    // Enable mic input and connect to desired source

    codec.connectLeftInput(INPUT_1);
    codec.setLeftInputGain(0.0); // dB

    codec.connectRightInput(INPUT_1);
    codec.setRightInputGain(0.0); // dB

    // Setup Passsthrough Input Mixer

    codec.enableLeftInputtoLeftLineOutput();
    codec.enableRightInputtoRightLineOutput();

    // Line Output

    codec.enableLeftLineOutput();
    codec.enableRightLineOutput();

    codec.disableLeftLineOutputMute();
    codec.disableRightLineOutputMute();

    // Headphone Output

    // codec.enableLeftInputtoLeftHeadphoneOutput();
    // codec.enableRightInputtoRightHeadphoneOutput();

    // codec.enableLeftHeadphoneOutput();
    // codec.enableRightHeadphoneOutput();

    // codec.disableLeftHeadphoneOutputMute();
    // codec.disableRightHeadphoneOutputMute();

    // Disable True Bypass Relay
    
    pinMode(BYPASS_PIN, OUTPUT);
    digitalWrite(BYPASS_PIN, HIGH);
}

void loop()
{
    // Nothing to see here...
}
