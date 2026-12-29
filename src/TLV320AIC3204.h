// SPDX-FileCopyrightText: Copyright (c) 2026 Cooper Dalrymple
//
// SPDX-License-Identifier: GPLv3

#ifndef _TLV320AIC3204_H
#define _TLV320AIC3204_H

#include <Arduino.h>
#include <Wire.h>

// Default I2C address (7-bit format for Wire library)
#define TLV320AIC3204_DEFAULT_ADDR 0x18

// Default frequency of the main clock when it is routed through the PLL
#define TLV320AIC3204_DEFAULT_MCLK 12000000UL

// Value returned by the passthrough volume getters when the control is muted. Passing this value
// (or anything below the minimum volume) to the matching setter mutes the control.
#define TLV320AIC3204_VOLUME_MUTED (-99.9f)

// Audio interface formats. Use with `setAudioInterface`.
enum tlv320aic3204_audio_interface_t : uint8_t {
    TLV320AIC3204_AUDIO_INTERFACE_I2S = 0b00,  // I2S format
    TLV320AIC3204_AUDIO_INTERFACE_DSP = 0b01,  // DSP format
    TLV320AIC3204_AUDIO_INTERFACE_RJF = 0b10,  // Right justified format
    TLV320AIC3204_AUDIO_INTERFACE_LJF = 0b11   // Left justified format
};

// DAC data paths. Use with `setDACPath`, `setLeftDACPath` and `setRightDACPath`.
enum tlv320aic3204_dac_path_t : uint8_t {
    TLV320AIC3204_DAC_PATH_DISABLED = 0b00,  // DAC data path off
    TLV320AIC3204_DAC_PATH_NORMAL = 0b01,    // Normal DAC data path (L->L or R->R)
    TLV320AIC3204_DAC_PATH_SWAPPED = 0b10,   // Swapped DAC data path (R->L or L->R)
    TLV320AIC3204_DAC_PATH_MIXED = 0b11      // Mixed DAC data path ((L+R)/2)
};

// MICBIAS output voltages (when common mode is 0.9V). Use with `setMicBiasMode`.
enum tlv320aic3204_micbias_mode_t : uint8_t {
    TLV320AIC3204_MICBIAS_MODE_1V25 = 0b00,   // 1.25V
    TLV320AIC3204_MICBIAS_MODE_1V7 = 0b01,    // 1.7V
    TLV320AIC3204_MICBIAS_MODE_2V5 = 0b10,    // 2.5V
    TLV320AIC3204_MICBIAS_MODE_SOURCE = 0b11  // Connected to the supply chosen with `setMicBiasSource`
};

// Power supplies. Use with `setMicBiasSource`.
enum tlv320aic3204_source_t : uint8_t {
    TLV320AIC3204_SOURCE_AVDD = 0,
    TLV320AIC3204_SOURCE_LDOIN = 1
};

// Analog input pairs. Use with `connectInput`, `connectLeftInput` and `connectRightInput`.
enum tlv320aic3204_input_t : uint8_t {
    TLV320AIC3204_INPUT_1 = 0,  // IN1L / IN1R
    TLV320AIC3204_INPUT_2 = 1,  // IN2L / IN2R
    TLV320AIC3204_INPUT_3 = 2   // IN3L / IN3R
};

// Input resistances. Use with `connectInput`, `connectLeftInput` and `connectRightInput`.
enum tlv320aic3204_impedance_t : uint8_t {
    TLV320AIC3204_IMPEDANCE_10K = 0b01,
    TLV320AIC3204_IMPEDANCE_20K = 0b10,
    TLV320AIC3204_IMPEDANCE_40K = 0b11
};

// Clock sources of the codec. See `setClockBCLK`, `setClockMCLK` and `setClockMCLKDirect`.
enum tlv320aic3204_clock_source_t : uint8_t {
    TLV320AIC3204_CLOCK_BCLK = 0,        // I2S bit clock multiplied by the PLL (no main clock needed)
    TLV320AIC3204_CLOCK_MCLK = 1,        // Main clock multiplied by the PLL
    TLV320AIC3204_CLOCK_MCLK_DIRECT = 2  // Main clock used directly without the PLL
};

class TLV320AIC3204
{

public:
    // sampleRate: 8000 to 48000 Hz. bitDepth: 16, 20, 24 or 32.
    TLV320AIC3204(uint32_t sampleRate = 44100, uint8_t bitDepth = 16, uint8_t addr = TLV320AIC3204_DEFAULT_ADDR);

    // Resets and configures the device. Power is configured according to Figure 21 of the
    // datasheet with 3.3V power to LDOIN. Returns false if the device does not respond or the
    // sample rate is not possible with the selected clock source.
    // resetPin: If provided, a hardware reset is used instead of a software reset.
    bool begin(int16_t resetPin = -1, TwoWire &wirePort = Wire);
    bool begin(TwoWire &wirePort);
    bool isConnected();

    // Resets all device registers to their defaults. `begin` must be called again afterwards.
    bool reset();

    // Clocking
    // These may be called before `begin` to select how the codec is clocked, or afterwards to
    // change it. Each returns false and changes nothing if the request is not possible.

    // Generate the internal clocks from the I2S bit clock using the PLL (default).
    // bclkRatio: The number of bit clocks per frame (LRCLK period). Use 0 for 2 x bit depth.
    bool setClockBCLK(uint16_t bclkRatio = 0);

    // Generate the internal clocks from the MCLK pin using the PLL. The main clock must be
    // generated from the same source as the I2S bus or samples will be dropped or repeated.
    bool setClockMCLK(uint32_t frequency = TLV320AIC3204_DEFAULT_MCLK);

    // Use the MCLK pin directly without the PLL for the lowest jitter. The main clock must be
    // exactly `multiplier` times the sample rate. Must be a multiple of 128 (typically 256).
    bool setClockMCLKDirect(uint16_t multiplier = 256);

    tlv320aic3204_clock_source_t getClockSource();

    // Master mode: the codec generates the bit clock (BCLK) and word clock (WCLK) of the I2S bus
    // from its main clock rather than receiving them. The I2S bus of the microcontroller must be
    // a slave (both clocks as inputs) before this is enabled. Requires `setClockMCLK` or
    // `setClockMCLKDirect`.
    // bclkRatio: Number of bit clocks per frame, 0 for 2 x bit depth. Not every number can be
    // divided down from the clocks of the codec, 64 is always possible (for example 24-bit
    // samples in 32-bit slots).
    bool enableMasterMode(uint16_t bclkRatio = 0);
    bool disableMasterMode();
    bool isMasterModeEnabled();

    bool setSampleRate(uint32_t value);
    uint32_t getSampleRate();

    bool setBitDepth(uint8_t value);
    uint8_t getBitDepth();

    bool setAudioInterface(tlv320aic3204_audio_interface_t value);
    tlv320aic3204_audio_interface_t getAudioInterface();

    // DAC

    bool enableDACLoopback();  // I2S DAC input is routed to ADC output
    bool disableDACLoopback();
    bool isDACLoopbackEnabled();

    bool setDACProcessingBlock(uint8_t value);  // 1 to 25, see Table 3 of the datasheet
    uint8_t getDACProcessingBlock();

    bool enableDAC();
    bool disableDAC();
    bool enableLeftDAC();
    bool disableLeftDAC();
    bool enableRightDAC();
    bool disableRightDAC();
    bool isDACEnabled();
    bool isLeftDACEnabled();
    bool isRightDACEnabled();

    bool setDACPath(tlv320aic3204_dac_path_t value);
    bool setLeftDACPath(tlv320aic3204_dac_path_t value);
    bool setRightDACPath(tlv320aic3204_dac_path_t value);
    tlv320aic3204_dac_path_t getLeftDACPath();
    tlv320aic3204_dac_path_t getRightDACPath();

    bool enableDACMute();
    bool disableDACMute();
    bool enableLeftDACMute();
    bool disableLeftDACMute();
    bool enableRightDACMute();
    bool disableRightDACMute();
    bool isDACMuted();
    bool isLeftDACMuted();
    bool isRightDACMuted();

    // Digital volume from -63.5 dB to 24 dB in 0.5 dB steps
    bool setDACVolume(float value);
    bool setLeftDACVolume(float value);
    bool setRightDACVolume(float value);
    float getDACVolume();
    float getLeftDACVolume();
    float getRightDACVolume();

    // ADC

    bool enableADCLoopback();  // I2S ADC output is routed to DAC input
    bool disableADCLoopback();
    bool isADCLoopbackEnabled();

    bool setADCProcessingBlock(uint8_t value);  // 1 to 18, see Table 2 of the datasheet
    uint8_t getADCProcessingBlock();

    bool enableADC();
    bool disableADC();
    bool enableLeftADC();
    bool disableLeftADC();
    bool enableRightADC();
    bool disableRightADC();
    bool isADCEnabled();
    bool isLeftADCEnabled();
    bool isRightADCEnabled();

    bool enableADCMute();
    bool disableADCMute();
    bool enableLeftADCMute();
    bool disableLeftADCMute();
    bool enableRightADCMute();
    bool disableRightADCMute();
    bool isADCMuted();
    bool isLeftADCMuted();
    bool isRightADCMuted();

    // Digital volume from -12 dB to 20 dB in 0.5 dB steps
    bool setADCVolume(float value);
    bool setLeftADCVolume(float value);
    bool setRightADCVolume(float value);
    float getADCVolume();
    float getLeftADCVolume();
    float getRightADCVolume();

    // Headphone Output

    bool enableHeadphoneOutput();
    bool disableHeadphoneOutput();
    bool enableLeftHeadphoneOutput();
    bool disableLeftHeadphoneOutput();
    bool enableRightHeadphoneOutput();
    bool disableRightHeadphoneOutput();
    bool isHeadphoneOutputEnabled();
    bool isLeftHeadphoneOutputEnabled();
    bool isRightHeadphoneOutputEnabled();

    bool enableHeadphoneOutputMute();
    bool disableHeadphoneOutputMute();
    bool enableLeftHeadphoneOutputMute();
    bool disableLeftHeadphoneOutputMute();
    bool enableRightHeadphoneOutputMute();
    bool disableRightHeadphoneOutputMute();
    bool isHeadphoneOutputMuted();
    bool isLeftHeadphoneOutputMuted();
    bool isRightHeadphoneOutputMuted();

    // Amplifier gain from -6 dB to 29 dB in 1 dB steps
    bool setHeadphoneOutputGain(int8_t value);
    bool setLeftHeadphoneOutputGain(int8_t value);
    bool setRightHeadphoneOutputGain(int8_t value);
    float getHeadphoneOutputGain();
    int8_t getLeftHeadphoneOutputGain();
    int8_t getRightHeadphoneOutputGain();

    // Headphone Output Routing

    bool enableDACtoHeadphoneOutput();
    bool disableDACtoHeadphoneOutput();
    bool enableLeftDACtoLeftHeadphoneOutput();
    bool disableLeftDACtoLeftHeadphoneOutput();
    bool enableRightDACtoRightHeadphoneOutput();
    bool disableRightDACtoRightHeadphoneOutput();
    bool isDACtoHeadphoneOutputEnabled();
    bool isLeftDACtoLeftHeadphoneOutputEnabled();
    bool isRightDACtoRightHeadphoneOutputEnabled();

    // Routes the input passthrough mixer (see "Input Passthrough") to the headphone output
    bool enableInputtoHeadphoneOutput();
    bool disableInputtoHeadphoneOutput();
    bool enableLeftInputtoLeftHeadphoneOutput();
    bool disableLeftInputtoLeftHeadphoneOutput();
    bool enableRightInputtoRightHeadphoneOutput();
    bool disableRightInputtoRightHeadphoneOutput();
    bool isInputtoHeadphoneOutputEnabled();
    bool isLeftInputtoLeftHeadphoneOutputEnabled();
    bool isRightInputtoRightHeadphoneOutputEnabled();

    // Routes IN1L / IN1R directly to the headphone output
    bool enableInput1toHeadphoneOutput();
    bool disableInput1toHeadphoneOutput();
    bool enableLeftInput1toLeftHeadphoneOutput();
    bool disableLeftInput1toLeftHeadphoneOutput();
    bool enableRightInput1toRightHeadphoneOutput();
    bool disableRightInput1toRightHeadphoneOutput();
    bool isInput1toHeadphoneOutputEnabled();
    bool isLeftInput1toLeftHeadphoneOutputEnabled();
    bool isRightInput1toRightHeadphoneOutputEnabled();

    // Volume from -72.3 dB to 0 dB. Values below -72.3 dB mute the path.
    bool setInput1toHeadphoneOutputVolume(float value);
    bool setLeftInput1toLeftHeadphoneOutputVolume(float value);
    bool setRightInput1toRightHeadphoneOutputVolume(float value);
    float getInput1toHeadphoneOutputVolume();
    float getLeftInput1toLeftHeadphoneOutputVolume();
    float getRightInput1toRightHeadphoneOutputVolume();

    // Line Output

    bool enableLineOutput();
    bool disableLineOutput();
    bool enableLeftLineOutput();
    bool disableLeftLineOutput();
    bool enableRightLineOutput();
    bool disableRightLineOutput();
    bool isLineOutputEnabled();
    bool isLeftLineOutputEnabled();
    bool isRightLineOutputEnabled();

    bool enableLineOutputMute();
    bool disableLineOutputMute();
    bool enableLeftLineOutputMute();
    bool disableLeftLineOutputMute();
    bool enableRightLineOutputMute();
    bool disableRightLineOutputMute();
    bool isLineOutputMuted();
    bool isLeftLineOutputMuted();
    bool isRightLineOutputMuted();

    // Driver gain from -6 dB to 29 dB in 1 dB steps
    bool setLineOutputGain(int8_t value);
    bool setLeftLineOutputGain(int8_t value);
    bool setRightLineOutputGain(int8_t value);
    float getLineOutputGain();
    int8_t getLeftLineOutputGain();
    int8_t getRightLineOutputGain();

    // Line Output Routing

    bool enableDACtoLineOutput();
    bool disableDACtoLineOutput();
    bool enableLeftDACtoLeftLineOutput();
    bool disableLeftDACtoLeftLineOutput();
    bool enableRightDACtoRightLineOutput();
    bool disableRightDACtoRightLineOutput();
    bool isDACtoLineOutputEnabled();
    bool isLeftDACtoLeftLineOutputEnabled();
    bool isRightDACtoRightLineOutputEnabled();

    // Routes the input passthrough mixer (see "Input Passthrough") to the line output
    bool enableInputtoLineOutput();
    bool disableInputtoLineOutput();
    bool enableLeftInputtoLeftLineOutput();
    bool disableLeftInputtoLeftLineOutput();
    bool enableRightInputtoRightLineOutput();
    bool disableRightInputtoRightLineOutput();
    bool isInputtoLineOutputEnabled();
    bool isLeftInputtoLeftLineOutputEnabled();
    bool isRightInputtoRightLineOutputEnabled();

    // MICBIAS

    bool enableMicBias();
    bool disableMicBias();
    bool isMicBiasEnabled();

    bool setMicBiasMode(tlv320aic3204_micbias_mode_t value);
    tlv320aic3204_micbias_mode_t getMicBiasMode();

    bool setMicBiasSource(tlv320aic3204_source_t value);
    bool setMicBiasSourceAVDD();
    bool setMicBiasSourceLDOIN();
    tlv320aic3204_source_t getMicBiasSource();

    // Input
    // Connects an input pair to the input amplifier (MICPGA), replacing any previous connection.
    // Balanced operation uses both pins of the pair to drive a single channel and is only
    // supported with inputs 2 and 3 on the left channel and inputs 1 and 3 on the right channel.

    bool connectInput(tlv320aic3204_input_t input, tlv320aic3204_impedance_t impedance = TLV320AIC3204_IMPEDANCE_10K);
    bool connectLeftInput(tlv320aic3204_input_t input, tlv320aic3204_impedance_t impedance = TLV320AIC3204_IMPEDANCE_10K, bool balanced = false);
    bool connectRightInput(tlv320aic3204_input_t input, tlv320aic3204_impedance_t impedance = TLV320AIC3204_IMPEDANCE_10K, bool balanced = false);

    bool disconnectInput();
    bool disconnectLeftInput();
    bool disconnectRightInput();

    // Amplifier gain from 0 dB to 47.5 dB in 0.5 dB steps
    bool setInputGain(float value);
    bool setLeftInputGain(float value);
    bool setRightInputGain(float value);
    float getInputGain();
    float getLeftInputGain();
    float getRightInputGain();

    // Input Passthrough
    // The passthrough mixer carries the output of the input amplifier to the analog outputs
    // without going through the ADC and DAC.

    bool enableInputPassthrough();
    bool disableInputPassthrough();
    bool enableLeftInputPassthrough();
    bool disableLeftInputPassthrough();
    bool enableRightInputPassthrough();
    bool disableRightInputPassthrough();
    bool isInputPassthroughEnabled();
    bool isLeftInputPassthroughEnabled();
    bool isRightInputPassthroughEnabled();

    // Volume from -30.1 dB to 0 dB. Values below -30.1 dB mute the passthrough.
    bool setInputPassthroughVolume(float value);
    bool setLeftInputPassthroughVolume(float value);
    bool setRightInputPassthroughVolume(float value);
    float getInputPassthroughVolume();
    float getLeftInputPassthroughVolume();
    float getRightInputPassthroughVolume();

protected:
    struct ClockConfig {
        bool pll;       // Whether the PLL is used to generate CODEC_CLKIN
        uint8_t p;      // 1 to 8
        uint8_t r;      // 1 to 4
        uint8_t j;      // 1 to 63
        uint16_t d;     // 0 to 9999
        uint8_t ndac;   // 1 to 128
        uint8_t mdac;   // 1 to 128
        uint16_t dosr;  // 1 to 1024
        uint8_t nadc;   // 1 to 128
        uint8_t madc;   // 1 to 128
        uint16_t aosr;  // 32, 64, 128 or 256
        bool master;    // Whether BCLK and WCLK are generated by the codec
        bool bdivMod;   // Whether the BCLK divider is fed by DAC_MOD_CLK rather than DAC_CLK
        uint8_t bdiv;   // 1 to 128
    };

    // Register access

    bool _setPage(uint8_t value);

    bool _readRegister(uint8_t page, uint8_t address, uint8_t &value);
    bool _readRegisterBit(uint8_t page, uint8_t address, uint8_t bit);
    uint8_t _readRegisterBits(uint8_t page, uint8_t address, uint8_t msb, uint8_t lsb);
    int8_t _readSignedRegisterBits(uint8_t page, uint8_t address, uint8_t msb, uint8_t lsb);
    float _readVolumeRegister(uint8_t page, uint8_t address, const int16_t *table, uint8_t tableSize);

    bool _writeRegister(uint8_t page, uint8_t address, uint8_t value);
    bool _writeRegisterBit(uint8_t page, uint8_t address, uint8_t bit, bool value);
    bool _writeRegisterBits(uint8_t page, uint8_t address, uint8_t msb, uint8_t lsb, uint8_t value);
    bool _writeSignedRegisterBits(uint8_t page, uint8_t address, uint8_t msb, uint8_t lsb, int8_t value);
    bool _writeVolumeRegister(uint8_t page, uint8_t address, float value, const int16_t *table, uint8_t tableSize);

    // Clocking

    static uint16_t _bclkRatio(uint16_t ratio, uint8_t bitDepth);
    static bool _solveDividers(uint32_t sampleRate, uint32_t ratio, ClockConfig &config);
    static bool _solvePLL(uint32_t clkin, uint32_t sampleRate, ClockConfig &config);
    static bool _computeClockConfig(tlv320aic3204_clock_source_t source, uint32_t param, uint32_t sampleRate, uint8_t bitDepth, ClockConfig &config);

    static bool _solveBitClock(uint32_t ratio, ClockConfig &config);
    bool _configure(tlv320aic3204_clock_source_t source, uint32_t param, uint32_t sampleRate, uint8_t bitDepth, bool master);
    bool _applyClockConfig(const ClockConfig &config);

    // Input

    bool _updateFloating();
    bool _setInputGain(uint8_t address, float value);
    float _getInputGain(uint8_t address);

private:
    int16_t _resetPin = -1;
    TwoWire *_i2cPort = nullptr;
    uint8_t _addr;
    uint8_t _page = 0xFF;  // 0xFF = unknown
    bool _begun = false;

    uint32_t _sampleRate;
    uint8_t _bitDepth;
    tlv320aic3204_clock_source_t _clockSource = TLV320AIC3204_CLOCK_BCLK;
    bool _master = false;
    uint16_t _masterRatio = 0;  // BCLK ratio in master mode, 0 for 2 x bit depth
    uint32_t _clockParam = 0;  // BCLK ratio, MCLK frequency or MCLK multiplier
    ClockConfig _clockConfig;
    bool _clockConfigApplied = false;

};

#endif
