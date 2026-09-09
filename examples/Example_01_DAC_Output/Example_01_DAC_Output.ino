// SPDX-FileCopyrightText: Copyright (c) 2026 Cooper Dalrymple
//
// SPDX-License-Identifier: GPLv3

// I2S Bus Configuration:
// DIN <- GPIO0
// BCLK <- GPIO1
// LRCLK <- GPIO2  # LRCLK = BCLK + 1

#include <I2S.h>
#include <Wire.h>

#include <TLV320AIC3204.h>

const int frequency = 440; // Hz
const int amplitude = 500;
const int sampleRate = 44100; // Hz

const int halfPeriod = sampleRate / frequency; // half wavelength of square wave

TLV320AIC3204 codec(sampleRate); // defaults to 16 bit, 44.1 kHz

I2S i2s(OUTPUT);

int16_t sample = amplitude; // current sample value
size_t count = 0;

void setup()
{
    Serial.begin(115200);
    Serial.println("Example 1 - DAC Output");

    Wire.begin();

    // Initialize Codec

    if (!codec.begin()) // Begin communication over I2C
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

    // Setup I2S Bus

    i2s.setDIN(0);
    i2s.setDOUT(1);
    i2s.setBCLK(2); // NOTE: LRCLK = BCLK + 1
    i2s.setBitsPerSample(16);
    i2s.setFrequency(44100);
    i2s.begin();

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
