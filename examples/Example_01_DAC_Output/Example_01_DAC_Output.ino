// SPDX-FileCopyrightText: Copyright (c) 2026 Cooper Dalrymple
//
// SPDX-License-Identifier: GPLv3

#include <Wire.h>
#include <TLV320AIC3204.h>

#define SAMPLE_RATE 8000

TLV320AIC3204 codec(SAMPLE_RATE);

void setup(void)
{
    Serial.begin(9600);
    Serial.println("Example 01 - DAC Output");

    Wire.begin();

    if (!codec.begin())
    {
        Serial.println("Failed to initialize");
        while (1);
    }
    Serial.println("Connected!");

    // TODO: Setup codec
}

void loop(void)
{
    // TODO: Generate waveform
}
