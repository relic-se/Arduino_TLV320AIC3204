// SPDX-FileCopyrightText: Copyright (c) 2026 Cooper Dalrymple
//
// SPDX-License-Identifier: GPLv3

#ifndef _TLV320AIC3204_H
#define _TLV320AIC3204_H

#if (ARDUINO >= 100)
#include "Arduino.h"
#else
#include "WProgram.h"
#endif

#include <Wire.h>

// I2C address (7-bit format for Wire library)
#define TLV320AIC3204_ADDR 0x18

#define TLV320AIC3204_REG_PAGE 0x00

// Page 0 Registers
#define TLV320AIC3204_REG_SOFTWARE_RESET 0x01
#define TLV320AIC3204_REG_CLOCK_1 0x04
#define TLV320AIC3204_REG_CLOCK_2 0x05
#define TLV320AIC3204_REG_CLOCK_3 0x06
#define TLV320AIC3204_REG_CLOCK_4 0x07
#define TLV320AIC3204_REG_CLOCK_5 0x08
#define TLV320AIC3204_REG_NDAC 0x0B
#define TLV320AIC3204_REG_MDAC 0x0C
#define TLV320AIC3204_REG_DAC_OSR_MSB 0x0D
#define TLV320AIC3204_REG_DAC_OSR_LSB 0x0E
#define TLV320AIC3204_REG_NADC 0x12
#define TLV320AIC3204_REG_MADC 0x13
#define TLV320AIC3204_REG_ADC_OSR 0x14
#define TLV320AIC3204_REG_AUDIO_INTERFACE_1 0x1B
#define TLV320AIC3204_REG_AUDIO_INTERFACE_3 0x1D
#define TLV320AIC3204_REG_DAC_PROCESSING_BLOCK 0x3C
#define TLV320AIC3204_REG_ADC_PROCESSING_BLOCK 0x3D
#define TLV320AIC3204_REG_DAC_CHANNEL_1 0x3F
#define TLV320AIC3204_REG_DAC_CHANNEL_2 0x40
#define TLV320AIC3204_REG_LEFT_DAC_VOLUME 0x41
#define TLV320AIC3204_REG_RIGHT_DAC_VOLUME 0x42
#define TLV320AIC3204_REG_ADC_CHANNEL_1 0x51
#define TLV320AIC3204_REG_ADC_CHANNEL_2 0x52
#define TLV320AIC3204_REG_LEFT_ADC_VOLUME 0x53
#define TLV320AIC3204_REG_RIGHT_ADC_VOLUME 0x54

// Page 1 Registers
#define TLV320AIC3204_REG_POWER_CONFIG 0x01
#define TLV320AIC3204_REG_LDO_CONTROL 0x02
#define TLV320AIC3204_REG_OUTPUT_DRIVER_POWER 0x09
#define TLV320AIC3204_REG_COMMON_MODE 0x0A
#define TLV320AIC3204_REG_HPL_ROUTING 0x0C
#define TLV320AIC3204_REG_HPR_ROUTING 0x0D
#define TLV320AIC3204_REG_LOL_ROUTING 0x0E
#define TLV320AIC3204_REG_LOR_ROUTING 0x0F
#define TLV320AIC3204_REG_HPL_GAIN 0x10
#define TLV320AIC3204_REG_HPR_GAIN 0x11
#define TLV320AIC3204_REG_LOL_GAIN 0x12
#define TLV320AIC3204_REG_LOR_GAIN 0x13
#define TLV320AIC3204_REG_IN1L_TO_HPL_VOLUME 0x16
#define TLV320AIC3204_REG_IN1R_TO_HPR_VOLUME 0x17
#define TLV320AIC3204_REG_MIXER_LEFT_VOLUME 0x18
#define TLV320AIC3204_REG_MIXER_RIGHT_VOLUME 0x19
#define TLV320AIC3204_REG_MICBIAS 0x33
#define TLV320AIC3204_REG_LEFT_MICPGA_POS 0x34
#define TLV320AIC3204_REG_LEFT_MICPGA_NEG 0x36
#define TLV320AIC3204_REG_RIGHT_MICPGA_POS 0x37
#define TLV320AIC3204_REG_RIGHT_MICPGA_NEG 0x39
#define TLV320AIC3204_REG_FLOATING_INPUT 0x3A
#define TLV320AIC3204_REG_LEFT_MICPGA_GAIN 0x3B
#define TLV320AIC3204_REG_RIGHT_MICPGA_GAIN 0x3C
#define TLV320AIC3204_REG_INPUT_POWERUP 0x47
#define TLV320AIC3204_REG_REF_POWERUP 0x7B

#define PLL_CLKIN_MCLK 0b00
#define PLL_CLKIN_BCLK 0b01
#define PLL_CLKIN_GPIO 0b10
#define PLL_CLKIN_DIN 0b11

#define CODEC_CLKIN_MCLK 0b00
#define CODEC_CLKIN_BCLK 0b01
#define CODEC_CLKIN_GPIO 0b10
#define CODEC_CLKIN_PLL 0b11

#define ADC_OSR_256 0b00000000
#define ADC_OSR_32 0b00100000
#define ADC_OSR_64 0b01000000
#define ADC_OSR_128 0b10000000

#define REF_POWERUP_SLOW 0b000
#define REF_POWERUP_40MS 0b001
#define REF_POWERUP_80MS 0b010
#define REF_POWERUP_120MS 0b011
#define REF_FORCE_POWERUP_SLOW 0b100
#define REF_FORCE_POWERUP_40MS 0b101
#define REF_FORCE_POWERUP_80MS 0b110
#define REF_FORCE_POWERUP_120MS 0b111

#define INPUT_POWERUP_3_1MS 0b110001
#define INPUT_POWERUP_6_4MS 0b110010
#define INPUT_POWERUP_1_6MS 0b110011

const float UINT7_VOLUME_TABLE[] = {
    0,  //       0  Begin linear segment: round((-1.99 * dB) - 0.2
    -0.5,  //    1
    -1,  //      2
    -1.5,  //    3
    -2,  //      4
    -2.5,  //    5
    -3,  //      6
    -3.5,  //    7
    -4,  //      8
    -4.5,  //    9
    -5,  //     10
    -5.5,  //   11
    -6,  //     12
    -6.5,  //   13
    -7,  //     14
    -7.5,  //   15
    -8,  //     16
    -8.5,  //   17
    -9,  //     18
    -9.5,  //   19
    -10,  //    20
    -10.5,  //  21
    -11,  //    22
    -11.5,  //  23
    -12,  //    24
    -12.5,  //  25
    -13,  //    26
    -13.5,  //  27
    -14,  //    28
    -14.5,  //  29
    -15,  //    30
    -15.5,  //  31
    -16,  //    32
    -16.5,  //  33
    -17,  //    34
    -17.5,  //  35
    -18.1,  //  36
    -18.6,  //  37
    -19.1,  //  38
    -19.6,  //  39
    -20.1,  //  40
    -20.6,  //  41
    -21.1,  //  42
    -21.6,  //  43
    -22.1,  //  44
    -22.6,  //  45
    -23.1,  //  46
    -23.6,  //  47
    -24.1,  //  48
    -24.6,  //  49
    -25.1,  //  50
    -25.6,  //  51
    -26.1,  //  52
    -26.6,  //  53
    -27.1,  //  54
    -27.6,  //  55
    -28.1,  //  56
    -28.6,  //  57
    -29.1,  //  58
    -29.6,  //  59
    -30.1,  //  60
    -30.6,  //  61
    -31.1,  //  62
    -31.6,  //  63
    -32.1,  //  64
    -32.6,  //  65
    -33.1,  //  66
    -33.6,  //  67
    -34.1,  //  68
    -34.6,  //  69
    -35.2,  //  70
    -35.7,  //  71
    -36.2,  //  72
    -36.7,  //  73
    -37.2,  //  74
    -37.7,  //  75
    -38.2,  //  76
    -38.7,  //  77
    -39.2,  //  78
    -39.7,  //  79
    -40.2,  //  80
    -40.7,  //  81
    -41.2,  //  82
    -41.7,  //  83
    -42.1,  //  84
    -42.7,  //  85
    -43.2,  //  86
    -43.8,  //  87
    -44.3,  //  88
    -44.8,  //  89
    -45.2,  //  90
    -45.8,  //  91
    -46.2,  //  92
    -46.7,  //  93
    -47.4,  //  94
    -47.9,  //  95
    -48.2,  //  96
    -48.7,  //  97
    -49.3,  //  98
    -50,  //    99
    -50.3,  // 100
    -51,  //   101
    -51.4,  // 102
    -51.8,  // 103
    -52.2,  // 104
    -52.7,  // 105  End linear segment: round((-1.99 * dB) - 0.2
    -53.7,  // 106  Begin curved segment
    -54.2,  // 107
    -55.3,  // 108
    -56.7,  // 109
    -58.3,  // 110
    -60.2,  // 111
    -62.7,  // 112
    -64.3,  // 113
    -66.2,  // 114
    -68.7,  // 115
    -72.2,  // 116  End curved segment
    -78.3  // 117  Begin constant segment -78.3 dB
};

const float UINT6_VOLUME_TABLE[] = {
    0.0,
    -0.4,
    -0.9,
    -1.3,
    -1.8,
    -2.3,
    -2.9,
    -3.3,
    -3.9,
    -4.3,
    -4.8,
    -5.2,
    -5.8,
    -6.3,
    -6.6,
    -7.2,
    -7.8,
    -8.2,
    -8.5,
    -9.3,
    -9.7,
    -10.1,
    -10.6,
    -11.0,
    -11.5,
    -12.0,
    -12.6,
    -13.2,
    -13.8,
    -14.5,
    -15.3,
    -16.1,
    -17.0,
    -18.1,
    -19.2,
    -20.6,
    -22.1,
    -24.1,
    -26.6,
    -30.1
};

#define AUDIO_INTERFACE_I2S 0b00
#define AUDIO_INTERFACE_DSP 0b01
#define AUDIO_INTERFACE_RJF 0b10
#define AUDIO_INTERFACE_LJF 0b11

#define DAC_PATH_DISABLED 0b00
#define DAC_PATH_NORMAL 0b01
#define DAC_PATH_SWAPPED 0b10
#define DAC_PATH_MIXED 0b11

#define MICBIAS_MODE_1V25 0b00
#define MICBIAS_MODE_1V7 0b01
#define MICBIAS_MODE_2V5 0b10
#define MICBIAS_MODE_SOURCE 0b11

#define SOURCE_AVDD 0
#define SOURCE_LDOIN 1

#define INPUT_1 2
#define INPUT_2 1
#define INPUT_3 0

#define DISCONNECTED 0b00

#define IMPEDANCE_10K 0b01
#define IMPEDANCE_20K 0b10
#define IMPEDANCE_40K 0b11

const uint SAMPLE_RATES[] = {
    8000,
    16000,
    32000,
    48000,
    11025,
    22050,
    44100
};

typedef struct pll_config_t {
    uint8_t p;
    uint8_t r;
    uint8_t j;
    uint16_t d;
    uint8_t ndac;
    uint8_t mdac;
    uint16_t dosr;
    uint8_t nadc;
    uint8_t madc;
    uint8_t aosr;
} pll_config;

const pll_config PLL_CONFIG_BCLK[] = { // 16 bit
    // PLLP, PLLR, PLLJ, PLLD, NDAC, MDAC, DOSR, NADC, MADC, AOSR
    { 1, 3, 20, 0, 5, 3, 128, 5, 3, ADC_OSR_128 },  // 8000
    { 1, 2, 34, 0, 17, 1, 128, 17, 1, ADC_OSR_128 },  // 16000
    { 1, 2, 34, 0, 17, 1, 128, 17, 1, ADC_OSR_128 },  // 32000
    { 1, 2, 34, 0, 17, 1, 128, 17, 1, ADC_OSR_128 },  // 48000
    { 1, 3, 20, 0, 5, 3, 128, 5, 3, ADC_OSR_128 },  // 11025
    { 1, 4, 38, 0, 19, 1, 256, 19, 1, ADC_OSR_256 },  // 22050
    { 1, 2, 38, 0, 19, 1, 128, 19, 1, ADC_OSR_128 }  // 44100
};

const pll_config PLL_CONFIG_MCLK[] = { // 16 bit
    // PLLP, PLLR, PLLJ, PLLD, NDAC, MDAC, DOSR, NADC, MADC, AOSR
    { 1, 1, 8, 1920, 8, 2, 768, 8, 12, ADC_OSR_128 },  // 8000
    { 1, 1, 8, 1920, 6, 4, 256, 8, 6, ADC_OSR_128 },  // 16000
    { 1, 1, 8, 1920, 6, 4, 128, 6, 4, ADC_OSR_128 },  // 32000
    { 1, 1, 7, 1680, 7, 2, 128, 7, 2, ADC_OSR_128 },  // 48000
    { 1, 1, 7, 560, 5, 6, 256, 5, 12, ADC_OSR_128 },  // 11025
    { 1, 1, 7, 560, 5, 3, 256, 5, 6, ADC_OSR_128 },  // 22050
    { 1, 1, 7, 560, 5, 3, 128, 5, 3, ADC_OSR_128 },  // 44100
};

class TLV320AIC3204
{

public:
    TLV320AIC3204(uint16_t sample_rate = 44100, uint8_t bit_depth = 16, uint8_t addr = TLV320AIC3204_ADDR);
    bool begin(pin_size_t resetPin = -1, TwoWire &wirePort = Wire);
    bool isConnected();

    bool reset();

    // DAC

    bool enableDACLoopback();
    bool disableDACLoopback();

    bool setDACProcessingBlock(uint8_t value);

    bool enableLeftDAC();
    bool disableLeftDAC();
    bool enableRightDAC();
    bool disableRightDAC();

    bool setLeftDACPath(uint8_t value);
    bool setRightDACPath(uint8_t value);

    bool enableLeftDACMute();
    bool disableLeftDACMute();
    bool enableRightDACMute();
    bool disableRightDACMute();

    bool setLeftDACVolume(float value);
    bool setRightDACVolume(float value);

    // ADC

    bool enableADCLoopback();
    bool disableADCLoopback();

    bool setADCProcessingBlock(uint8_t value);

    bool enableLeftADC();
    bool disableLeftADC();
    bool enableRightADC();
    bool disableRightADC();

    bool enableLeftADCMute();
    bool disableLeftADCMute();
    bool enableRightADCMute();
    bool disableRightADCMute();

    bool setLeftADCVolume(float value);
    bool setRightADCVolume(float value);

    // Headphone Output

    bool enableLeftHeadphoneOutput();
    bool disableLeftHeadphoneOutput();
    bool enableRightHeadphoneOutput();
    bool disableRightHeadphoneOutput();

    bool enableLeftHeadphoneOutputMute();
    bool disableLeftHeadphoneOutputMute();
    bool enableRightHeadphoneOutputMute();
    bool disableRightHeadphoneOutputMute();

    bool setLeftHeadphoneOutputGain(int8_t value);
    bool setRightHeadphoneOutputGain(int8_t value);

    // Headphone Output Routing

    bool enableLeftDACtoLeftHeadphoneOutput();
    bool disableLeftDACtoLeftHeadphoneOutput();
    bool enableRightDACtoRightHeadphoneOutput();
    bool disableRightDACtoRightHeadphoneOutput();

    bool enableLeftInputtoLeftHeadphoneOutput();
    bool disableLeftInputtoLeftHeadphoneOutput();
    bool enableRightInputtoRightHeadphoneOutput();
    bool disableRightInputtoRightHeadphoneOutput();

    bool enableLeftInput1toLeftHeadphoneOutput();
    bool disableLeftInput1toLeftHeadphoneOutput();
    bool enableRightInput1toRightHeadphoneOutput();
    bool disableRightInput1toRightHeadphoneOutput();

    bool setLeftInput1toLeftHeadphoneOutputVolume(float value);
    bool setRightInput1toRightHeadphoneOutputVolume(float value);

    // Line Output

    bool enableLeftLineOutput();
    bool disableLeftLineOutput();
    bool enableRightLineOutput();
    bool disableRightLineOutput();

    bool enableLeftLineOutputMute();
    bool disableLeftLineOutputMute();
    bool enableRightLineOutputMute();
    bool disableRightLineOutputMute();

    bool setLeftLineOutputGain(int8_t value);
    bool setRightLineOutputGain(int8_t value);

    // Line Output Routing

    bool enableLeftDACtoLeftLineOutput();
    bool disableLeftDACtoLeftLineOutput();
    bool enableRightDACtoRightLineOutput();
    bool disableRightDACtoRightLineOutput();

    bool enableLeftInputtoLeftLineOutput();
    bool disableLeftInputtoLeftLineOutput();
    bool enableRightInputtoRightLineOutput();
    bool disableRightInputtoRightLineOutput();

    // MICBIAS

    bool enableMicBias();
    bool disableMicBias();

    bool setMicBiasMode(uint8_t value);

    bool setMicBiasSourceAVDD();
    bool setMicBiasSourceLDOIN();

    // Input

    bool connectLeftInput(uint8_t input, uint8_t impedance = IMPEDANCE_10K, bool balanced = false);
    bool connectRightInput(uint8_t input, uint8_t impedance = IMPEDANCE_10K, bool balanced = false);

    bool setLeftInputGain(float value);
    bool setRightInputGain(float value);

    // Input Passthrough

    bool enableLeftInputPassthrough();
    bool disableLeftInputPassthrough();
    bool enableRightInputPassthrough();
    bool disableRightInputPassthrough();

    bool setLeftInputPassthroughVolume(float value);
    bool setRightInputPassthroughVolume(float value);

protected:
    bool _writeData(uint8_t address, uint8_t value);
    bool _setPage(uint8_t value);

    uint8_t _readRegister(uint8_t page, uint8_t address);
    bool _readRegisterBit(uint8_t page, uint8_t address, uint8_t bit);
    uint8_t _readRegisterBits(uint8_t page, uint8_t address, uint8_t msb, uint8_t lsb);

    bool _writeRegister(uint8_t page, uint8_t address, uint8_t value);
    bool _writeRegisterBit(uint8_t page, uint8_t address, uint8_t bit, bool value);
    bool _writeRegisterBits(uint8_t page, uint8_t address, uint8_t msb, uint8_t lsb, uint8_t value);
    bool _writeSignedRegisterBits(uint8_t page, uint8_t address, uint8_t msb, uint8_t lsb, int8_t value);
    bool _writeVolumeRegisterBits(uint8_t page, uint8_t address, int8_t value, bool mute, const float * table, uint8_t table_size);

    bool enablePowerIsolation();
    bool enableAvddLdo();
    bool setReferencePowerup(uint8_t value);
    bool setInputPowerup(uint8_t value);
    bool enableAnalogBlockPower();
    bool enableLdoin3v3();
    bool setLineOutputPowerSource(uint8_t value);
    bool setHeadphoneOutputPowerSource(uint8_t value);
    
    bool setAudioInterface(uint8_t value);
    bool setBitDepth(uint8_t value);
    bool setSampleRate(uint16_t value);

    // PLL

    bool enablePLL();
    bool disablePLL();
    bool setPLLP(uint8_t value);
    bool setPLLR(uint8_t value);
    bool setPLLJ(uint8_t value);
    bool setPLLD(uint16_t value);

    bool setPLLCLKIN(uint8_t value);
    bool setCodecCLKIN(uint8_t value);

    bool enableNDAC();
    bool setNDAC(uint8_t value);
    bool enableMDAC();
    bool setMDAC(uint8_t value);
    bool setDOSR(uint16_t value);

    bool enableNADC();
    bool setNADC(uint8_t value);
    bool enableMADC();
    bool setMADC(uint8_t value);
    bool setAOSR(uint8_t value);

    // Input

    bool _updateFloating();

private:
    pin_size_t _resetPin;
    TwoWire *_i2cPort;
    uint16_t _sample_rate;
    uint8_t _bit_depth;
    uint8_t _addr;
    uint8_t _page = 0xff;

};

#endif
