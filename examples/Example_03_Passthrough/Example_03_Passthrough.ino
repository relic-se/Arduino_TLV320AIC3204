// SPDX-FileCopyrightText: Copyright (c) 2026 Cooper Dalrymple
//
// SPDX-License-Identifier: GPLv3

#include <Wire.h>

#include <TLV320AIC3204.h>

TLV320AIC3204 codec; // defaults to 16 bit, 44.1 kHz

void setup()
{
    Serial.begin(115200);
    while (!Serial);
    
    Serial.println("Example 3 - Passthrough");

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
}

void loop()
{
    // Nothing to see here...
}
