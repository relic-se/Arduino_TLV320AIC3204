// SPDX-FileCopyrightText: Copyright (c) 2026 Cooper Dalrymple
//
// SPDX-License-Identifier: GPLv3

// Passes the input through the microcontroller to the line output with the codec as the master of
// the I2S bus. The codec generates the bit clock and word clock from a fixed main clock with its
// PLL, so the sample rate is exact whatever the clock of the microcontroller is.

// Requires a version of the arduino-pico core with bidirectional slave mode in its I2S library
// (https://github.com/earlephilhower/arduino-pico/pull/3721).

// Hardware configuration intended for use with μChameleon (https://github.com/relic-se/uChameleon_Hardware)

// I2C Configuration:
// RST <- GPIO4
// SDA0 <-> GPIO20
// SCL0 <- GPIO21

// I2S Configuration:
// MCLK <- GPIO5
// BCLK -> GPIO6
// LRCLK -> GPIO7  # LRCLK = BCLK + 1
// DIN <- GPIO8
// DOUT -> GPIO9

// True Bypass Relay <- GPIO10

#include <I2S.h>
#include <Wire.h>
#include <hardware/pwm.h>

#include <TLV320AIC3204.h>

#define RESET_PIN   4
#define I2C_SDA_PIN 20
#define I2C_SCL_PIN 21

#define I2S_MCLK_PIN 5
#define I2S_BCLK_PIN 6
#define I2S_DIN_PIN  8 // Data input of the codec (DAC)
#define I2S_DOUT_PIN 9 // Data output of the codec (ADC)

#define BYPASS_PIN 10

#define SYSTEM_CLOCK 150000000 // Hz
#define MAIN_CLOCK   15000000  // Hz, has to divide the system clock

#define BCLK_RATIO 64 // Bit clocks per frame: 24-bit samples in 32-bit slots

TLV320AIC3204 codec(48000, 24);

I2S i2s(INPUT_PULLUP); // INPUT_PULLUP = Bidirectional

void setup()
{
    Serial.begin(115200);
    while (!Serial);

    Serial.println("Example 6 - Master Mode");

    Wire.setSDA(I2C_SDA_PIN);
    Wire.setSCL(I2C_SCL_PIN);
    Wire.begin();

    // Generate Main Clock

    // The main clock does not need to be a multiple of the sample rate, only to be known. It is
    // divided down from the system clock with PWM and needs to be running before the codec is
    // configured.
    set_sys_clock_hz(SYSTEM_CLOCK, false);
    uint32_t period = SYSTEM_CLOCK / MAIN_CLOCK;
    uint slice = pwm_gpio_to_slice_num(I2S_MCLK_PIN);
    pwm_config config = pwm_get_default_config();
    pwm_config_set_wrap(&config, period - 1);
    pwm_init(slice, &config, false);
    pwm_set_gpio_level(I2S_MCLK_PIN, period / 2);
    gpio_set_function(I2S_MCLK_PIN, GPIO_FUNC_PWM);
    pwm_set_enabled(slice, true);

    // Initialize Codec

    // Generate the clocks of the bus from the main clock with the PLL
    if (!codec.setClockMCLK(MAIN_CLOCK) || !codec.enableMasterMode(BCLK_RATIO))
    {
        Serial.println("The sample rate is not possible with this main clock.");
        while (1); // Freeze
    }

    if (!codec.begin(RESET_PIN)) // Begin communication over I2C
    {
        Serial.println("The device did not respond. Please check wiring.");
        while (1); // Freeze
    }
    Serial.println("Device is connected properly.");

    // Connect IN1L to Left MICPGA and IN1R to Right MICPGA

    codec.connectInput(TLV320AIC3204_INPUT_1, TLV320AIC3204_IMPEDANCE_20K);
    codec.setInputGain(0.0); // dB

    // Setup DAC Output

    codec.setDACVolume(0.0); // dB
    codec.enableDAC();
    codec.disableDACMute();

    // Setup ADC Input

    codec.setADCVolume(0.0); // dB
    codec.enableADC();
    codec.disableADCMute();

    // Line Output

    codec.enableDACtoLineOutput();
    codec.enableLineOutput();
    codec.disableLineOutputMute();

    // Setup I2S Bus

    // The bit clock and word clock are inputs. The number of bits per sample of the bus is the
    // size of a slot (half a frame) rather than the bit depth of the codec.
    i2s.setSlave();
    i2s.setBCLK(I2S_BCLK_PIN); // NOTE: LRCLK = BCLK + 1
    i2s.setDOUT(I2S_DIN_PIN);
    i2s.setDIN(I2S_DOUT_PIN);
    i2s.setBitsPerSample(BCLK_RATIO / 2);
    if (!i2s.begin())
    {
        Serial.println("The I2S library of this core does not support bidirectional slave mode.");
        while (1); // Freeze
    }

    // Disable True Bypass Relay

    pinMode(BYPASS_PIN, OUTPUT);
    digitalWrite(BYPASS_PIN, HIGH);
}

void loop()
{
    // Samples are aligned to the start of their slot: the upper 24 bits of each value
    int32_t left, right;
    i2s.read32(&left, &right);
    i2s.write32(left, right);
}
