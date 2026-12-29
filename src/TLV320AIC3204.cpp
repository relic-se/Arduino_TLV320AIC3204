// SPDX-FileCopyrightText: Copyright (c) 2026 Cooper Dalrymple
//
// SPDX-License-Identifier: GPLv3

#include "TLV320AIC3204.h"

#define REG_PAGE 0x00

// Page 0 Registers
#define REG_SOFTWARE_RESET 0x01
#define REG_CLOCK_1 0x04
#define REG_CLOCK_2 0x05
#define REG_CLOCK_3 0x06
#define REG_CLOCK_4 0x07
#define REG_CLOCK_5 0x08
#define REG_NDAC 0x0B
#define REG_MDAC 0x0C
#define REG_DAC_OSR_MSB 0x0D
#define REG_DAC_OSR_LSB 0x0E
#define REG_NADC 0x12
#define REG_MADC 0x13
#define REG_ADC_OSR 0x14
#define REG_AUDIO_INTERFACE_1 0x1B
#define REG_AUDIO_INTERFACE_3 0x1D
#define REG_BCLK_DIVIDER      0x1E
#define REG_DAC_PROCESSING_BLOCK 0x3C
#define REG_ADC_PROCESSING_BLOCK 0x3D
#define REG_DAC_CHANNEL_1 0x3F
#define REG_DAC_CHANNEL_2 0x40
#define REG_LEFT_DAC_VOLUME 0x41
#define REG_RIGHT_DAC_VOLUME 0x42
#define REG_ADC_CHANNEL_1 0x51
#define REG_ADC_CHANNEL_2 0x52
#define REG_LEFT_ADC_VOLUME 0x53
#define REG_RIGHT_ADC_VOLUME 0x54

// Page 1 Registers
#define REG_POWER_CONFIG 0x01
#define REG_LDO_CONTROL 0x02
#define REG_OUTPUT_DRIVER_POWER 0x09
#define REG_COMMON_MODE 0x0A
#define REG_HPL_ROUTING 0x0C
#define REG_HPR_ROUTING 0x0D
#define REG_LOL_ROUTING 0x0E
#define REG_LOR_ROUTING 0x0F
#define REG_HPL_GAIN 0x10
#define REG_HPR_GAIN 0x11
#define REG_LOL_GAIN 0x12
#define REG_LOR_GAIN 0x13
#define REG_IN1L_TO_HPL_VOLUME 0x16
#define REG_IN1R_TO_HPR_VOLUME 0x17
#define REG_MIXER_LEFT_VOLUME 0x18
#define REG_MIXER_RIGHT_VOLUME 0x19
#define REG_MICBIAS 0x33
#define REG_LEFT_MICPGA_POS 0x34
#define REG_LEFT_MICPGA_NEG 0x36
#define REG_RIGHT_MICPGA_POS 0x37
#define REG_RIGHT_MICPGA_NEG 0x39
#define REG_FLOATING_INPUT 0x3A
#define REG_LEFT_MICPGA_GAIN 0x3B
#define REG_RIGHT_MICPGA_GAIN 0x3C
#define REG_INPUT_POWERUP 0x47
#define REG_REF_POWERUP 0x7B

#define PAGE_UNKNOWN 0xFF

#define PLL_CLKIN_MCLK 0b00
#define PLL_CLKIN_BCLK 0b01

#define CODEC_CLKIN_MCLK 0b00
#define CODEC_CLKIN_PLL 0b11

#define BDIV_CLKIN_DAC_CLK     0b00
#define BDIV_CLKIN_DAC_MOD_CLK 0b01

#define REF_POWERUP_40MS 0b001
#define INPUT_POWERUP_6_4MS 0b110010

// Clock limits (see section 2.7 of the application guide). The PLL output range is the one
// guaranteed at every supply voltage.
#define PLL_CLKIN_MIN 512000UL
#define PLL_CLKIN_MIN_FRACTIONAL 10000000UL
#define PLL_CLKIN_MAX 20000000UL
#define PLL_CLK_MIN 80000000UL
#define PLL_CLK_MAX 103000000UL
#define MCLK_MAX 50000000UL
#define DIVIDED_CLK_MAX 55296000UL  // DAC_CLK and ADC_CLK
#define DAC_MOD_CLK_MIN 2800000UL
#define DAC_MOD_CLK_MAX 6200000UL

// Decimation filter A (used by the default processing block PRB_R1)
#define ADC_OSR 128

// Resource classes of the default processing blocks (PRB_P1 and PRB_R1) multiplied by 32
#define DAC_RESOURCES 256  // MDAC * DOSR must be at least this
#define ADC_RESOURCES 192  // MADC * AOSR must be at least this

#define SAMPLE_RATE_MIN 8000UL
#define SAMPLE_RATE_MAX 48000UL

// Volume in tenths of a decibel of each setting of the IN1 to headphone output volume controls.
// The setting following the last entry is mute.
static const int16_t VOLUME_TABLE_IN1_TO_HP[] PROGMEM = {
    0, -5, -10, -15, -20, -25, -30, -35, -40, -45,                      //   0
    -50, -55, -60, -65, -70, -75, -80, -85, -90, -95,                   //  10
    -100, -105, -110, -115, -120, -125, -130, -135, -140, -145,         //  20
    -150, -155, -160, -165, -170, -175, -181, -186, -191, -196,         //  30
    -201, -206, -211, -216, -221, -226, -231, -236, -241, -246,         //  40
    -251, -256, -261, -266, -271, -276, -281, -286, -291, -296,         //  50
    -301, -306, -311, -316, -321, -326, -331, -336, -341, -346,         //  60
    -352, -357, -362, -367, -372, -377, -382, -387, -392, -397,         //  70
    -402, -407, -412, -417, -421, -427, -432, -438, -443, -448,         //  80
    -452, -458, -462, -467, -474, -479, -482, -487, -493, -500,         //  90
    -503, -510, -514, -518, -522, -527, -537, -542, -553, -567,         // 100
    -583, -602, -627, -643, -662, -687, -723                            // 110
};

// Volume in tenths of a decibel of each setting of the mixer amplifier (input passthrough) volume
// controls. The setting following the last entry is mute.
static const int16_t VOLUME_TABLE_MIXER[] PROGMEM = {
    0, -4, -9, -13, -18, -23, -29, -33, -39, -43,                       //  0
    -48, -52, -58, -63, -66, -72, -78, -82, -85, -93,                   // 10
    -97, -101, -106, -110, -115, -120, -126, -132, -138, -145,          // 20
    -153, -161, -170, -181, -192, -206, -221, -241, -266, -301          // 30
};

#define TABLE_SIZE(table) ((uint8_t)(sizeof(table) / sizeof(table[0])))

// Known good clock configurations. AOSR is always 128.
struct ClockTableRow {
    uint32_t sampleRate;
    uint8_t p;
    uint8_t r;
    uint8_t j;
    uint16_t d;
    uint8_t ndac;
    uint8_t mdac;
    uint16_t dosr;
    uint8_t nadc;
    uint8_t madc;
};

// PLL configurations when BCLK at 32 times the sample rate (16-bit stereo) is the PLL input. The
// rates of 8000 and 11025 are not possible because BCLK would be below the minimum PLL input
// frequency of 512 kHz.
static const ClockTableRow CLOCK_TABLE_BCLK_32[] PROGMEM = {
    // Rate, PLLP, PLLR, PLLJ, PLLD, NDAC, MDAC, DOSR, NADC, MADC
    { 16000, 1, 4, 48, 0, 6, 4, 256, 8, 6 },
    { 32000, 1, 2, 48, 0, 6, 4, 128, 6, 4 },
    { 48000, 1, 1, 56, 0, 7, 2, 128, 7, 2 },
    { 22050, 1, 2, 60, 0, 5, 3, 256, 5, 6 },
    { 44100, 1, 1, 60, 0, 5, 3, 128, 5, 3 }
};

// PLL configurations when a main clock of 12 MHz is the PLL input
static const ClockTableRow CLOCK_TABLE_MCLK_12MHZ[] PROGMEM = {
    // Rate, PLLP, PLLR, PLLJ, PLLD, NDAC, MDAC, DOSR, NADC, MADC
    { 8000, 1, 1, 8, 1920, 8, 2, 768, 8, 12 },
    { 16000, 1, 1, 8, 1920, 6, 4, 256, 8, 6 },
    { 32000, 1, 1, 8, 1920, 6, 4, 128, 6, 4 },
    { 48000, 1, 1, 7, 1680, 7, 2, 128, 7, 2 },
    { 11025, 1, 1, 7, 560, 5, 6, 256, 5, 12 },
    { 22050, 1, 1, 7, 560, 5, 3, 256, 5, 6 },
    { 44100, 1, 1, 7, 560, 5, 3, 128, 5, 3 }
};

template <typename Config>
static bool findClockTableRow(const ClockTableRow *table, uint8_t size, uint32_t sampleRate, Config &config)
{
    for (uint8_t i = 0; i < size; i++) {
        ClockTableRow row;
        memcpy_P(&row, &table[i], sizeof(row));
        if (row.sampleRate != sampleRate) continue;
        config.pll = true;
        config.p = row.p;
        config.r = row.r;
        config.j = row.j;
        config.d = row.d;
        config.ndac = row.ndac;
        config.mdac = row.mdac;
        config.dosr = row.dosr;
        config.nadc = row.nadc;
        config.madc = row.madc;
        config.aosr = ADC_OSR;
        return true;
    }
    return false;
}

static int32_t roundToInt(float value)
{
    return (int32_t)(value >= 0 ? value + 0.5f : value - 0.5f);
}

static int32_t clampInt(int32_t value, int32_t low, int32_t high)
{
    return value < low ? low : (value > high ? high : value);
}

static bool isValidBitDepth(uint8_t value)
{
    return value == 16 || value == 20 || value == 24 || value == 32;
}

TLV320AIC3204::TLV320AIC3204(uint32_t sampleRate, uint8_t bitDepth, uint8_t addr)
    : _addr(addr), _sampleRate(sampleRate), _bitDepth(bitDepth)
{
    _clockConfig = ClockConfig();
}

bool TLV320AIC3204::begin(int16_t resetPin, TwoWire &wirePort)
{
    _resetPin = resetPin;
    _i2cPort = &wirePort;
    _page = PAGE_UNKNOWN;
    _begun = false;
    _clockConfigApplied = false;

    // Perform the hardware reset before looking for the device on the I2C bus. The codec may not
    // respond until it has been reset after power-up.
    if (_resetPin >= 0) {
        pinMode(_resetPin, OUTPUT);
        digitalWrite(_resetPin, HIGH);
        delay(2);
        reset();
    }

    if (!isConnected()) return false;
    if (_resetPin < 0 && !reset()) return false;

    bool result = true;

    // Power Configuration (See Figure 21 of the datasheet)
    result &= _writeRegisterBit(1, REG_POWER_CONFIG, 3, true);  // Disconnect AVDD from DVDD
    result &= _writeRegisterBit(1, REG_LDO_CONTROL, 0, true);  // Power up AVDD LDO
    result &= _writeRegisterBits(1, REG_REF_POWERUP, 2, 0, REF_POWERUP_40MS);
    result &= _writeRegisterBits(1, REG_INPUT_POWERUP, 5, 0, INPUT_POWERUP_6_4MS);
    result &= _writeRegisterBit(1, REG_LDO_CONTROL, 3, false);  // Power up analog blocks
    result &= _writeRegisterBit(1, REG_COMMON_MODE, 0, true);  // LDOIN is 1.8V to 3.6V
    result &= _writeRegisterBit(1, REG_COMMON_MODE, 3, true);  // Line output powered by LDOIN
    result &= _writeRegisterBit(1, REG_COMMON_MODE, 1, true);  // Headphone output powered by LDOIN

    // Start quiet until the sketch sets the volumes
    result &= setDACVolume(-63.5f);
    result &= setADCVolume(-12.0f);

    // I2S Configuration
    result &= setAudioInterface(TLV320AIC3204_AUDIO_INTERFACE_I2S);
    _begun = true;
    result &= _configure(_clockSource, _clockParam, _sampleRate, _bitDepth, _master);

    return result;
}

bool TLV320AIC3204::begin(TwoWire &wirePort)
{
    return begin(-1, wirePort);
}

bool TLV320AIC3204::isConnected()
{
    if (_i2cPort == nullptr) return false;

    // Select page 0 rather than sending an empty transmission. Some cores bit-bang an empty
    // transmission, which can disturb the transmission that follows it.
    _page = PAGE_UNKNOWN;
    return _setPage(0);
}

bool TLV320AIC3204::reset()
{
    bool result = true;
    if (_resetPin >= 0) {
        digitalWrite(_resetPin, LOW);
        delay(2);
        digitalWrite(_resetPin, HIGH);
        delay(2);
    } else {
        result = _writeRegister(0, REG_SOFTWARE_RESET, 0x01);
    }
    delay(10);

    // The device returns to page 0 after a reset, force the next access to select its page
    _page = PAGE_UNKNOWN;
    _begun = false;
    _clockConfigApplied = false;
    return result;
}

// Register access

bool TLV320AIC3204::_setPage(uint8_t value)
{
    if (_i2cPort == nullptr) return false;
    if (value == _page) return true;

    _i2cPort->beginTransmission(_addr);
    _i2cPort->write((uint8_t)REG_PAGE);
    _i2cPort->write(value);
    if (_i2cPort->endTransmission() != 0) {
        _page = PAGE_UNKNOWN;
        return false;
    }

    _page = value;
    return true;
}

bool TLV320AIC3204::_readRegister(uint8_t page, uint8_t address, uint8_t &value)
{
    if (!_setPage(page)) return false;

    _i2cPort->beginTransmission(_addr);
    _i2cPort->write(address);
    if (_i2cPort->endTransmission(false) != 0) return false;

    if (_i2cPort->requestFrom(_addr, (uint8_t)1) != 1) return false;
    value = (uint8_t)_i2cPort->read();
    return true;
}

bool TLV320AIC3204::_readRegisterBit(uint8_t page, uint8_t address, uint8_t bit)
{
    uint8_t data;
    if (!_readRegister(page, address, data)) return false;
    return (data >> (bit & 0x07)) & 1;
}

uint8_t TLV320AIC3204::_readRegisterBits(uint8_t page, uint8_t address, uint8_t msb, uint8_t lsb)
{
    uint8_t data;
    if (!_readRegister(page, address, data)) return 0;
    return (data >> lsb) & ((1 << (msb - lsb + 1)) - 1);
}

int8_t TLV320AIC3204::_readSignedRegisterBits(uint8_t page, uint8_t address, uint8_t msb, uint8_t lsb)
{
    // Sign extend the two's complement value
    uint8_t bits = (msb - lsb) + 1;
    int16_t data = _readRegisterBits(page, address, msb, lsb);
    if (data & (1 << (bits - 1))) data -= 1 << bits;
    return (int8_t)data;
}

float TLV320AIC3204::_readVolumeRegister(uint8_t page, uint8_t address, const int16_t *table, uint8_t tableSize)
{
    uint8_t index = _readRegisterBits(page, address, 6, 0);
    if (index >= tableSize) return TLV320AIC3204_VOLUME_MUTED;
    return (int16_t)pgm_read_word(&table[index]) / 10.0f;
}

bool TLV320AIC3204::_writeRegister(uint8_t page, uint8_t address, uint8_t value)
{
    if (!_setPage(page)) return false;

    _i2cPort->beginTransmission(_addr);
    _i2cPort->write(address);
    _i2cPort->write(value);
    return _i2cPort->endTransmission() == 0;
}

bool TLV320AIC3204::_writeRegisterBit(uint8_t page, uint8_t address, uint8_t bit, bool value)
{
    return _writeRegisterBits(page, address, bit, bit, value ? 1 : 0);
}

bool TLV320AIC3204::_writeRegisterBits(uint8_t page, uint8_t address, uint8_t msb, uint8_t lsb, uint8_t value)
{
    uint8_t bits = (msb - lsb) + 1;
    uint8_t mask = (uint8_t)(((1 << bits) - 1) << lsb);
    uint8_t data;
    if (!_readRegister(page, address, data)) return false;
    data &= ~mask;  // clear bits
    data |= (uint8_t)(value << lsb) & mask;  // set bits
    return _writeRegister(page, address, data);
}

bool TLV320AIC3204::_writeSignedRegisterBits(uint8_t page, uint8_t address, uint8_t msb, uint8_t lsb, int8_t value)
{
    // Signed settings are stored as two's complement, the upper bits are removed by the mask
    return _writeRegisterBits(page, address, msb, lsb, (uint8_t)value);
}

bool TLV320AIC3204::_writeVolumeRegister(uint8_t page, uint8_t address, float value, const int16_t *table, uint8_t tableSize)
{
    int16_t tenths = (int16_t)roundToInt((value < -100.0f ? -100.0f : (value > 0.0f ? 0.0f : value)) * 10.0f);

    // The mute setting directly follows the last entry of the table
    uint8_t index = tableSize;
    for (uint8_t i = 0; i < tableSize; i++) {
        if (tenths >= (int16_t)pgm_read_word(&table[i])) {
            index = i;
            break;
        }
    }

    return _writeRegisterBits(page, address, 6, 0, index);
}

// Clocking

uint16_t TLV320AIC3204::_bclkRatio(uint16_t ratio, uint8_t bitDepth)
{
    return ratio ? ratio : (uint16_t)bitDepth * 2;
}

// Finds clock dividers that produce the sample rate from a CODEC_CLKIN of `ratio` times the sample
// rate within the limits of the default processing blocks.
bool TLV320AIC3204::_solveDividers(uint32_t sampleRate, uint32_t ratio, ClockConfig &config)
{
    // ADC: CODEC_CLKIN = NADC * MADC * AOSR * ADC_FS
    if (ratio == 0 || ratio % ADC_OSR) return false;
    uint32_t adcDivider = ratio / ADC_OSR;
    uint8_t madc = 0;
    for (uint32_t m = 1; m <= 128; m++) {
        if (m * ADC_OSR < ADC_RESOURCES) continue;
        if (m * ADC_OSR * sampleRate > DIVIDED_CLK_MAX) break;
        if (adcDivider % m || adcDivider / m > 128) continue;
        madc = m;
        break;
    }
    if (!madc) return false;

    // DAC: CODEC_CLKIN = NDAC * MDAC * DOSR * DAC_FS
    // Interpolation filter A requires DOSR to be a multiple of 8. Multiples of 128 are preferred.
    for (int16_t step = 128; step >= 8; step -= 120) {
        for (uint32_t dosr = step; dosr <= 1024; dosr += step) {
            uint32_t dacModClk = dosr * sampleRate;
            if (dacModClk <= DAC_MOD_CLK_MIN || dacModClk >= DAC_MOD_CLK_MAX) continue;
            if (ratio % dosr) continue;
            uint32_t dacDivider = ratio / dosr;
            for (uint32_t m = 1; m <= 128; m++) {
                if (m * dosr < DAC_RESOURCES) continue;
                if (m * dacModClk > DIVIDED_CLK_MAX) break;
                if (dacDivider % m || dacDivider / m > 128) continue;

                config.ndac = dacDivider / m;
                config.mdac = m;
                config.dosr = dosr;
                config.nadc = adcDivider / madc;
                config.madc = madc;
                config.aosr = ADC_OSR;
                return true;
            }
        }
    }

    return false;
}

// Finds a PLL configuration and clock dividers that produce the sample rate from the frequency of
// the PLL input: PLL_CLK = PLL_CLKIN * R * J.D / P
bool TLV320AIC3204::_solvePLL(uint32_t clkin, uint32_t sampleRate, ClockConfig &config)
{
    uint32_t ratioMin = (PLL_CLK_MIN + sampleRate - 1) / sampleRate;
    ratioMin = ((ratioMin + ADC_OSR - 1) / ADC_OSR) * ADC_OSR;

    for (uint8_t p = 1; p <= 8; p++) {
        if (clkin < PLL_CLKIN_MIN * p) break;
        if (clkin > PLL_CLKIN_MAX * p) continue;
        for (uint8_t r = 1; r <= 4; r++) {
            for (uint32_t ratio = ratioMin; (uint64_t)ratio * sampleRate <= PLL_CLK_MAX; ratio += ADC_OSR) {
                // J.D multiplied by 10000 must be an integer for the sample rate to be exact
                uint64_t numerator = (uint64_t)ratio * sampleRate * p * 10000;
                uint64_t denominator = (uint64_t)clkin * r;
                if (numerator % denominator) continue;
                uint64_t jd = numerator / denominator;
                uint32_t j = (uint32_t)(jd / 10000);
                uint16_t d = (uint16_t)(jd % 10000);
                if (j < 4 || j > 63) continue;

                // The fractional divider requires a fast PLL input
                if (d != 0 && (r != 1 || clkin < PLL_CLKIN_MIN_FRACTIONAL * p)) continue;

                if (!_solveDividers(sampleRate, ratio, config)) continue;
                config.pll = true;
                config.p = p;
                config.r = r;
                config.j = (uint8_t)j;
                config.d = d;
                return true;
            }
        }
    }

    return false;
}

bool TLV320AIC3204::_computeClockConfig(tlv320aic3204_clock_source_t source, uint32_t param, uint32_t sampleRate, uint8_t bitDepth, ClockConfig &config)
{
    if (sampleRate < SAMPLE_RATE_MIN || sampleRate > SAMPLE_RATE_MAX) return false;
    if (!isValidBitDepth(bitDepth)) return false;

    config = ClockConfig();

    switch (source) {
        case TLV320AIC3204_CLOCK_BCLK: {
            if (param > 0xFFFF) return false;
            uint32_t ratio = _bclkRatio((uint16_t)param, bitDepth);
            if (ratio == 32 && findClockTableRow(CLOCK_TABLE_BCLK_32, TABLE_SIZE(CLOCK_TABLE_BCLK_32), sampleRate, config)) return true;
            return _solvePLL(sampleRate * ratio, sampleRate, config);
        }

        case TLV320AIC3204_CLOCK_MCLK:
            if (param == TLV320AIC3204_DEFAULT_MCLK && findClockTableRow(CLOCK_TABLE_MCLK_12MHZ, TABLE_SIZE(CLOCK_TABLE_MCLK_12MHZ), sampleRate, config)) return true;
            return _solvePLL(param, sampleRate, config);

        case TLV320AIC3204_CLOCK_MCLK_DIRECT:
            if ((uint64_t)param * sampleRate > MCLK_MAX) return false;
            config.pll = false;
            return _solveDividers(sampleRate, param, config);
    }

    return false;
}

// Finds the divider which generates a bit clock of `ratio` times the sample rate in master mode:
// BCLK = BDIV_CLKIN / N, with BDIV_CLKIN either DAC_MOD_CLK (DOSR * DAC_FS) or DAC_CLK
// (MDAC * DOSR * DAC_FS)
bool TLV320AIC3204::_solveBitClock(uint32_t ratio, ClockConfig &config)
{
    if (!ratio) return false;
    uint32_t modClk = config.dosr;
    uint32_t dacClk = (uint32_t)config.mdac * config.dosr;

    if (modClk % ratio == 0 && modClk / ratio <= 128) {
        config.bdivMod = true;
        config.bdiv = modClk / ratio;
    } else if (dacClk % ratio == 0 && dacClk / ratio <= 128) {
        config.bdivMod = false;
        config.bdiv = dacClk / ratio;
    } else {
        return false;
    }

    config.master = true;
    return true;
}

bool TLV320AIC3204::_configure(tlv320aic3204_clock_source_t source, uint32_t param, uint32_t sampleRate, uint8_t bitDepth, bool master)
{
    ClockConfig config;
    if (!_computeClockConfig(source, param, sampleRate, bitDepth, config)) return false;

    if (master) {
        // The codec can not generate the clock it is clocked from
        if (source == TLV320AIC3204_CLOCK_BCLK) return false;

        // A frame holds a sample for each channel
        uint32_t ratio = _bclkRatio(_masterRatio, bitDepth);
        if (ratio < (uint32_t)bitDepth * 2 || !_solveBitClock(ratio, config)) return false;
    }

    bool clockChanged = !_clockConfigApplied
        || source != _clockSource
        || config.pll != _clockConfig.pll
        || config.p != _clockConfig.p
        || config.r != _clockConfig.r
        || config.j != _clockConfig.j
        || config.d != _clockConfig.d
        || config.ndac != _clockConfig.ndac
        || config.mdac != _clockConfig.mdac
        || config.dosr != _clockConfig.dosr
        || config.nadc != _clockConfig.nadc
        || config.madc != _clockConfig.madc
        || config.aosr != _clockConfig.aosr
        || config.master != _clockConfig.master
        || config.bdivMod != _clockConfig.bdivMod
        || config.bdiv != _clockConfig.bdiv;
    bool bitDepthChanged = !_clockConfigApplied || bitDepth != _bitDepth;

    _clockSource = source;
    _clockParam = param;
    _master = master;
    _sampleRate = sampleRate;
    _bitDepth = bitDepth;

    // The configuration is written to the device by `begin`
    if (!_begun) return true;

    bool result = true;
    if (bitDepthChanged) result &= _writeRegisterBits(0, REG_AUDIO_INTERFACE_1, 5, 4, (bitDepth - 16) / 4 > 0b11 ? 0b11 : (bitDepth - 16) / 4);
    if (clockChanged) result &= _applyClockConfig(config);
    return result;
}

bool TLV320AIC3204::_applyClockConfig(const ClockConfig &config)
{
    // Ensure DAC, ADC and PLL are powered down, remembering which channels were in use
    uint8_t dacChannel, adcChannel;
    if (!_readRegister(0, REG_DAC_CHANNEL_1, dacChannel)) return false;
    if (!_readRegister(0, REG_ADC_CHANNEL_1, adcChannel)) return false;

    _clockConfigApplied = false;

    bool result = true;
    result &= _writeRegister(0, REG_DAC_CHANNEL_1, dacChannel & 0x3F);
    result &= _writeRegister(0, REG_ADC_CHANNEL_1, adcChannel & 0x3F);
    result &= _writeRegisterBit(0, REG_CLOCK_2, 7, false);
    delay(1);

    if (config.pll) {
        // Set PLL clock scaling registers (a setting of 0 for P represents 8)
        result &= _writeRegister(0, REG_CLOCK_2, ((config.p & 0x07) << 4) | (config.r & 0x07));
        result &= _writeRegister(0, REG_CLOCK_3, config.j & 0x3F);
        result &= _writeRegister(0, REG_CLOCK_4, (config.d >> 8) & 0x3F);
        result &= _writeRegister(0, REG_CLOCK_5, config.d & 0xFF);

        // Set mux for PLL input clock source (PLL_CLKIN)
        result &= _writeRegisterBits(0, REG_CLOCK_1, 3, 2, _clockSource == TLV320AIC3204_CLOCK_BCLK ? PLL_CLKIN_BCLK : PLL_CLKIN_MCLK);

        // Power up PLL and wait briefly for PLL lock
        result &= _writeRegisterBit(0, REG_CLOCK_2, 7, true);
        delay(10);

        // Set mux to route PLL output (PLL_CLK) to CODEC_CLKIN
        result &= _writeRegisterBits(0, REG_CLOCK_1, 1, 0, CODEC_CLKIN_PLL);
    } else {
        // Set mux to route MCLK to CODEC_CLKIN and leave the PLL powered down
        result &= _writeRegisterBits(0, REG_CLOCK_1, 1, 0, CODEC_CLKIN_MCLK);
    }

    // Configure and power up codec clock dividers for oversampling and DSP (a setting of 0
    // represents 128 for the dividers, 1024 for DOSR and 256 for AOSR)
    result &= _writeRegister(0, REG_NDAC, 0x80 | (config.ndac & 0x7F));
    result &= _writeRegister(0, REG_MDAC, 0x80 | (config.mdac & 0x7F));
    result &= _writeRegister(0, REG_DAC_OSR_MSB, (config.dosr >> 8) & 0x03);
    result &= _writeRegister(0, REG_DAC_OSR_LSB, config.dosr & 0xFF);

    result &= _writeRegister(0, REG_NADC, 0x80 | (config.nadc & 0x7F));
    result &= _writeRegister(0, REG_MADC, 0x80 | (config.madc & 0x7F));
    result &= _writeRegister(0, REG_ADC_OSR, config.aosr & 0xFF);

    if (config.master) {
        // Divide the bit clock down from the DAC clocks before driving BCLK and WCLK
        result &= _writeRegisterBits(0, REG_AUDIO_INTERFACE_3, 1, 0, config.bdivMod ? BDIV_CLKIN_DAC_MOD_CLK : BDIV_CLKIN_DAC_CLK);
        result &= _writeRegister(0, REG_BCLK_DIVIDER, 0x80 | (config.bdiv & 0x7F));
        result &= _writeRegisterBits(0, REG_AUDIO_INTERFACE_1, 3, 2, 0b11);
    } else {
        // Receive BCLK and WCLK and power down the bit clock divider
        result &= _writeRegisterBits(0, REG_AUDIO_INTERFACE_1, 3, 2, 0b00);
        result &= _writeRegister(0, REG_BCLK_DIVIDER, 0x01);
    }

    // Restore the power state of the DAC and ADC
    if (dacChannel & 0xC0) result &= _writeRegister(0, REG_DAC_CHANNEL_1, dacChannel);
    if (adcChannel & 0xC0) result &= _writeRegister(0, REG_ADC_CHANNEL_1, adcChannel);

    if (result) {
        _clockConfig = config;
        _clockConfigApplied = true;
    }
    return result;
}

bool TLV320AIC3204::setClockBCLK(uint16_t bclkRatio)
{
    return _configure(TLV320AIC3204_CLOCK_BCLK, bclkRatio, _sampleRate, _bitDepth, _master);
}

bool TLV320AIC3204::setClockMCLK(uint32_t frequency)
{
    return _configure(TLV320AIC3204_CLOCK_MCLK, frequency, _sampleRate, _bitDepth, _master);
}

bool TLV320AIC3204::setClockMCLKDirect(uint16_t multiplier)
{
    return _configure(TLV320AIC3204_CLOCK_MCLK_DIRECT, multiplier, _sampleRate, _bitDepth, _master);
}

tlv320aic3204_clock_source_t TLV320AIC3204::getClockSource() { return _clockSource; }

bool TLV320AIC3204::enableMasterMode(uint16_t bclkRatio)
{
    uint16_t previous = _masterRatio;
    _masterRatio = bclkRatio;
    if (_configure(_clockSource, _clockParam, _sampleRate, _bitDepth, true)) return true;

    _masterRatio = previous;
    return false;
}

bool TLV320AIC3204::disableMasterMode()
{
    return _configure(_clockSource, _clockParam, _sampleRate, _bitDepth, false);
}

bool TLV320AIC3204::isMasterModeEnabled() { return _master; }

bool TLV320AIC3204::setSampleRate(uint32_t value)
{
    return _configure(_clockSource, _clockParam, value, _bitDepth, _master);
}

uint32_t TLV320AIC3204::getSampleRate() { return _sampleRate; }

bool TLV320AIC3204::setBitDepth(uint8_t value)
{
    return _configure(_clockSource, _clockParam, _sampleRate, value, _master);
}

uint8_t TLV320AIC3204::getBitDepth() { return _bitDepth; }

bool TLV320AIC3204::setAudioInterface(tlv320aic3204_audio_interface_t value)
{
    return _writeRegisterBits(0, REG_AUDIO_INTERFACE_1, 7, 6, value);
}

tlv320aic3204_audio_interface_t TLV320AIC3204::getAudioInterface()
{
    return (tlv320aic3204_audio_interface_t)_readRegisterBits(0, REG_AUDIO_INTERFACE_1, 7, 6);
}

// DAC

bool TLV320AIC3204::enableDACLoopback() { return _writeRegisterBit(0, REG_AUDIO_INTERFACE_3, 5, true); }
bool TLV320AIC3204::disableDACLoopback() { return _writeRegisterBit(0, REG_AUDIO_INTERFACE_3, 5, false); }
bool TLV320AIC3204::isDACLoopbackEnabled() { return _readRegisterBit(0, REG_AUDIO_INTERFACE_3, 5); }

bool TLV320AIC3204::setDACProcessingBlock(uint8_t value)
{
    if (value < 1 || value > 25) return false;
    return _writeRegisterBits(0, REG_DAC_PROCESSING_BLOCK, 4, 0, value);
}

uint8_t TLV320AIC3204::getDACProcessingBlock() { return _readRegisterBits(0, REG_DAC_PROCESSING_BLOCK, 4, 0); }

bool TLV320AIC3204::enableDAC() { return _writeRegisterBits(0, REG_DAC_CHANNEL_1, 7, 6, 0b11); }
bool TLV320AIC3204::disableDAC() { return _writeRegisterBits(0, REG_DAC_CHANNEL_1, 7, 6, 0b00); }
bool TLV320AIC3204::enableLeftDAC() { return _writeRegisterBit(0, REG_DAC_CHANNEL_1, 7, true); }
bool TLV320AIC3204::disableLeftDAC() { return _writeRegisterBit(0, REG_DAC_CHANNEL_1, 7, false); }
bool TLV320AIC3204::enableRightDAC() { return _writeRegisterBit(0, REG_DAC_CHANNEL_1, 6, true); }
bool TLV320AIC3204::disableRightDAC() { return _writeRegisterBit(0, REG_DAC_CHANNEL_1, 6, false); }
bool TLV320AIC3204::isDACEnabled() { return _readRegisterBits(0, REG_DAC_CHANNEL_1, 7, 6) != 0; }
bool TLV320AIC3204::isLeftDACEnabled() { return _readRegisterBit(0, REG_DAC_CHANNEL_1, 7); }
bool TLV320AIC3204::isRightDACEnabled() { return _readRegisterBit(0, REG_DAC_CHANNEL_1, 6); }

bool TLV320AIC3204::setDACPath(tlv320aic3204_dac_path_t value) { return _writeRegisterBits(0, REG_DAC_CHANNEL_1, 5, 2, (value << 2) | value); }
bool TLV320AIC3204::setLeftDACPath(tlv320aic3204_dac_path_t value) { return _writeRegisterBits(0, REG_DAC_CHANNEL_1, 5, 4, value); }
bool TLV320AIC3204::setRightDACPath(tlv320aic3204_dac_path_t value) { return _writeRegisterBits(0, REG_DAC_CHANNEL_1, 3, 2, value); }
tlv320aic3204_dac_path_t TLV320AIC3204::getLeftDACPath() { return (tlv320aic3204_dac_path_t)_readRegisterBits(0, REG_DAC_CHANNEL_1, 5, 4); }
tlv320aic3204_dac_path_t TLV320AIC3204::getRightDACPath() { return (tlv320aic3204_dac_path_t)_readRegisterBits(0, REG_DAC_CHANNEL_1, 3, 2); }

bool TLV320AIC3204::enableDACMute() { return _writeRegisterBits(0, REG_DAC_CHANNEL_2, 3, 2, 0b11); }
bool TLV320AIC3204::disableDACMute() { return _writeRegisterBits(0, REG_DAC_CHANNEL_2, 3, 2, 0b00); }
bool TLV320AIC3204::enableLeftDACMute() { return _writeRegisterBit(0, REG_DAC_CHANNEL_2, 3, true); }
bool TLV320AIC3204::disableLeftDACMute() { return _writeRegisterBit(0, REG_DAC_CHANNEL_2, 3, false); }
bool TLV320AIC3204::enableRightDACMute() { return _writeRegisterBit(0, REG_DAC_CHANNEL_2, 2, true); }
bool TLV320AIC3204::disableRightDACMute() { return _writeRegisterBit(0, REG_DAC_CHANNEL_2, 2, false); }
bool TLV320AIC3204::isDACMuted() { return _readRegisterBits(0, REG_DAC_CHANNEL_2, 3, 2) != 0; }
bool TLV320AIC3204::isLeftDACMuted() { return _readRegisterBit(0, REG_DAC_CHANNEL_2, 3); }
bool TLV320AIC3204::isRightDACMuted() { return _readRegisterBit(0, REG_DAC_CHANNEL_2, 2); }

bool TLV320AIC3204::setDACVolume(float value)
{
    bool result = setLeftDACVolume(value);
    result &= setRightDACVolume(value);
    return result;
}

bool TLV320AIC3204::setLeftDACVolume(float value)
{
    return _writeSignedRegisterBits(0, REG_LEFT_DAC_VOLUME, 7, 0, clampInt(roundToInt(value * 2), -127, 48));
}

bool TLV320AIC3204::setRightDACVolume(float value)
{
    return _writeSignedRegisterBits(0, REG_RIGHT_DAC_VOLUME, 7, 0, clampInt(roundToInt(value * 2), -127, 48));
}

float TLV320AIC3204::getDACVolume() { return (getLeftDACVolume() + getRightDACVolume()) / 2; }
float TLV320AIC3204::getLeftDACVolume() { return _readSignedRegisterBits(0, REG_LEFT_DAC_VOLUME, 7, 0) / 2.0f; }
float TLV320AIC3204::getRightDACVolume() { return _readSignedRegisterBits(0, REG_RIGHT_DAC_VOLUME, 7, 0) / 2.0f; }

// ADC

bool TLV320AIC3204::enableADCLoopback() { return _writeRegisterBit(0, REG_AUDIO_INTERFACE_3, 4, true); }
bool TLV320AIC3204::disableADCLoopback() { return _writeRegisterBit(0, REG_AUDIO_INTERFACE_3, 4, false); }
bool TLV320AIC3204::isADCLoopbackEnabled() { return _readRegisterBit(0, REG_AUDIO_INTERFACE_3, 4); }

bool TLV320AIC3204::setADCProcessingBlock(uint8_t value)
{
    if (value < 1 || value > 18) return false;
    return _writeRegisterBits(0, REG_ADC_PROCESSING_BLOCK, 4, 0, value);
}

uint8_t TLV320AIC3204::getADCProcessingBlock() { return _readRegisterBits(0, REG_ADC_PROCESSING_BLOCK, 4, 0); }

bool TLV320AIC3204::enableADC() { return _writeRegisterBits(0, REG_ADC_CHANNEL_1, 7, 6, 0b11); }
bool TLV320AIC3204::disableADC() { return _writeRegisterBits(0, REG_ADC_CHANNEL_1, 7, 6, 0b00); }
bool TLV320AIC3204::enableLeftADC() { return _writeRegisterBit(0, REG_ADC_CHANNEL_1, 7, true); }
bool TLV320AIC3204::disableLeftADC() { return _writeRegisterBit(0, REG_ADC_CHANNEL_1, 7, false); }
bool TLV320AIC3204::enableRightADC() { return _writeRegisterBit(0, REG_ADC_CHANNEL_1, 6, true); }
bool TLV320AIC3204::disableRightADC() { return _writeRegisterBit(0, REG_ADC_CHANNEL_1, 6, false); }
bool TLV320AIC3204::isADCEnabled() { return _readRegisterBits(0, REG_ADC_CHANNEL_1, 7, 6) != 0; }
bool TLV320AIC3204::isLeftADCEnabled() { return _readRegisterBit(0, REG_ADC_CHANNEL_1, 7); }
bool TLV320AIC3204::isRightADCEnabled() { return _readRegisterBit(0, REG_ADC_CHANNEL_1, 6); }

bool TLV320AIC3204::enableADCMute()
{
    bool result = enableLeftADCMute();
    result &= enableRightADCMute();
    return result;
}

bool TLV320AIC3204::disableADCMute()
{
    bool result = disableLeftADCMute();
    result &= disableRightADCMute();
    return result;
}

bool TLV320AIC3204::enableLeftADCMute() { return _writeRegisterBit(0, REG_ADC_CHANNEL_2, 7, true); }
bool TLV320AIC3204::disableLeftADCMute() { return _writeRegisterBit(0, REG_ADC_CHANNEL_2, 7, false); }
bool TLV320AIC3204::enableRightADCMute() { return _writeRegisterBit(0, REG_ADC_CHANNEL_2, 3, true); }
bool TLV320AIC3204::disableRightADCMute() { return _writeRegisterBit(0, REG_ADC_CHANNEL_2, 3, false); }
bool TLV320AIC3204::isADCMuted() { return isLeftADCMuted() || isRightADCMuted(); }
bool TLV320AIC3204::isLeftADCMuted() { return _readRegisterBit(0, REG_ADC_CHANNEL_2, 7); }
bool TLV320AIC3204::isRightADCMuted() { return _readRegisterBit(0, REG_ADC_CHANNEL_2, 3); }

bool TLV320AIC3204::setADCVolume(float value)
{
    bool result = setLeftADCVolume(value);
    result &= setRightADCVolume(value);
    return result;
}

bool TLV320AIC3204::setLeftADCVolume(float value)
{
    return _writeSignedRegisterBits(0, REG_LEFT_ADC_VOLUME, 6, 0, clampInt(roundToInt(value * 2), -24, 40));
}

bool TLV320AIC3204::setRightADCVolume(float value)
{
    return _writeSignedRegisterBits(0, REG_RIGHT_ADC_VOLUME, 6, 0, clampInt(roundToInt(value * 2), -24, 40));
}

float TLV320AIC3204::getADCVolume() { return (getLeftADCVolume() + getRightADCVolume()) / 2; }
float TLV320AIC3204::getLeftADCVolume() { return _readSignedRegisterBits(0, REG_LEFT_ADC_VOLUME, 6, 0) / 2.0f; }
float TLV320AIC3204::getRightADCVolume() { return _readSignedRegisterBits(0, REG_RIGHT_ADC_VOLUME, 6, 0) / 2.0f; }

// Headphone Output

bool TLV320AIC3204::enableHeadphoneOutput() { return _writeRegisterBits(1, REG_OUTPUT_DRIVER_POWER, 5, 4, 0b11); }
bool TLV320AIC3204::disableHeadphoneOutput() { return _writeRegisterBits(1, REG_OUTPUT_DRIVER_POWER, 5, 4, 0b00); }
bool TLV320AIC3204::enableLeftHeadphoneOutput() { return _writeRegisterBit(1, REG_OUTPUT_DRIVER_POWER, 5, true); }
bool TLV320AIC3204::disableLeftHeadphoneOutput() { return _writeRegisterBit(1, REG_OUTPUT_DRIVER_POWER, 5, false); }
bool TLV320AIC3204::enableRightHeadphoneOutput() { return _writeRegisterBit(1, REG_OUTPUT_DRIVER_POWER, 4, true); }
bool TLV320AIC3204::disableRightHeadphoneOutput() { return _writeRegisterBit(1, REG_OUTPUT_DRIVER_POWER, 4, false); }
bool TLV320AIC3204::isHeadphoneOutputEnabled() { return _readRegisterBits(1, REG_OUTPUT_DRIVER_POWER, 5, 4) != 0; }
bool TLV320AIC3204::isLeftHeadphoneOutputEnabled() { return _readRegisterBit(1, REG_OUTPUT_DRIVER_POWER, 5); }
bool TLV320AIC3204::isRightHeadphoneOutputEnabled() { return _readRegisterBit(1, REG_OUTPUT_DRIVER_POWER, 4); }

bool TLV320AIC3204::enableHeadphoneOutputMute()
{
    bool result = enableLeftHeadphoneOutputMute();
    result &= enableRightHeadphoneOutputMute();
    return result;
}

bool TLV320AIC3204::disableHeadphoneOutputMute()
{
    bool result = disableLeftHeadphoneOutputMute();
    result &= disableRightHeadphoneOutputMute();
    return result;
}

bool TLV320AIC3204::enableLeftHeadphoneOutputMute() { return _writeRegisterBit(1, REG_HPL_GAIN, 6, true); }
bool TLV320AIC3204::disableLeftHeadphoneOutputMute() { return _writeRegisterBit(1, REG_HPL_GAIN, 6, false); }
bool TLV320AIC3204::enableRightHeadphoneOutputMute() { return _writeRegisterBit(1, REG_HPR_GAIN, 6, true); }
bool TLV320AIC3204::disableRightHeadphoneOutputMute() { return _writeRegisterBit(1, REG_HPR_GAIN, 6, false); }
bool TLV320AIC3204::isHeadphoneOutputMuted() { return isLeftHeadphoneOutputMuted() || isRightHeadphoneOutputMuted(); }
bool TLV320AIC3204::isLeftHeadphoneOutputMuted() { return _readRegisterBit(1, REG_HPL_GAIN, 6); }
bool TLV320AIC3204::isRightHeadphoneOutputMuted() { return _readRegisterBit(1, REG_HPR_GAIN, 6); }

bool TLV320AIC3204::setHeadphoneOutputGain(int8_t value)
{
    bool result = setLeftHeadphoneOutputGain(value);
    result &= setRightHeadphoneOutputGain(value);
    return result;
}

bool TLV320AIC3204::setLeftHeadphoneOutputGain(int8_t value)
{
    return _writeSignedRegisterBits(1, REG_HPL_GAIN, 5, 0, clampInt(value, -6, 29));
}

bool TLV320AIC3204::setRightHeadphoneOutputGain(int8_t value)
{
    return _writeSignedRegisterBits(1, REG_HPR_GAIN, 5, 0, clampInt(value, -6, 29));
}

float TLV320AIC3204::getHeadphoneOutputGain() { return (getLeftHeadphoneOutputGain() + getRightHeadphoneOutputGain()) / 2.0f; }
int8_t TLV320AIC3204::getLeftHeadphoneOutputGain() { return _readSignedRegisterBits(1, REG_HPL_GAIN, 5, 0); }
int8_t TLV320AIC3204::getRightHeadphoneOutputGain() { return _readSignedRegisterBits(1, REG_HPR_GAIN, 5, 0); }

// Headphone Output Routing

bool TLV320AIC3204::enableDACtoHeadphoneOutput()
{
    bool result = enableLeftDACtoLeftHeadphoneOutput();
    result &= enableRightDACtoRightHeadphoneOutput();
    return result;
}

bool TLV320AIC3204::disableDACtoHeadphoneOutput()
{
    bool result = disableLeftDACtoLeftHeadphoneOutput();
    result &= disableRightDACtoRightHeadphoneOutput();
    return result;
}

bool TLV320AIC3204::enableLeftDACtoLeftHeadphoneOutput() { return _writeRegisterBit(1, REG_HPL_ROUTING, 3, true); }
bool TLV320AIC3204::disableLeftDACtoLeftHeadphoneOutput() { return _writeRegisterBit(1, REG_HPL_ROUTING, 3, false); }
bool TLV320AIC3204::enableRightDACtoRightHeadphoneOutput() { return _writeRegisterBit(1, REG_HPR_ROUTING, 3, true); }
bool TLV320AIC3204::disableRightDACtoRightHeadphoneOutput() { return _writeRegisterBit(1, REG_HPR_ROUTING, 3, false); }
bool TLV320AIC3204::isDACtoHeadphoneOutputEnabled() { return isLeftDACtoLeftHeadphoneOutputEnabled() || isRightDACtoRightHeadphoneOutputEnabled(); }
bool TLV320AIC3204::isLeftDACtoLeftHeadphoneOutputEnabled() { return _readRegisterBit(1, REG_HPL_ROUTING, 3); }
bool TLV320AIC3204::isRightDACtoRightHeadphoneOutputEnabled() { return _readRegisterBit(1, REG_HPR_ROUTING, 3); }

bool TLV320AIC3204::enableInputtoHeadphoneOutput()
{
    bool result = enableLeftInputtoLeftHeadphoneOutput();
    result &= enableRightInputtoRightHeadphoneOutput();
    return result;
}

bool TLV320AIC3204::disableInputtoHeadphoneOutput()
{
    bool result = disableLeftInputtoLeftHeadphoneOutput();
    result &= disableRightInputtoRightHeadphoneOutput();
    return result;
}

bool TLV320AIC3204::enableLeftInputtoLeftHeadphoneOutput() { return _writeRegisterBit(1, REG_HPL_ROUTING, 1, true); }
bool TLV320AIC3204::disableLeftInputtoLeftHeadphoneOutput() { return _writeRegisterBit(1, REG_HPL_ROUTING, 1, false); }
bool TLV320AIC3204::enableRightInputtoRightHeadphoneOutput() { return _writeRegisterBit(1, REG_HPR_ROUTING, 1, true); }
bool TLV320AIC3204::disableRightInputtoRightHeadphoneOutput() { return _writeRegisterBit(1, REG_HPR_ROUTING, 1, false); }
bool TLV320AIC3204::isInputtoHeadphoneOutputEnabled() { return isLeftInputtoLeftHeadphoneOutputEnabled() || isRightInputtoRightHeadphoneOutputEnabled(); }
bool TLV320AIC3204::isLeftInputtoLeftHeadphoneOutputEnabled() { return _readRegisterBit(1, REG_HPL_ROUTING, 1); }
bool TLV320AIC3204::isRightInputtoRightHeadphoneOutputEnabled() { return _readRegisterBit(1, REG_HPR_ROUTING, 1); }

bool TLV320AIC3204::enableInput1toHeadphoneOutput()
{
    bool result = enableLeftInput1toLeftHeadphoneOutput();
    result &= enableRightInput1toRightHeadphoneOutput();
    return result;
}

bool TLV320AIC3204::disableInput1toHeadphoneOutput()
{
    bool result = disableLeftInput1toLeftHeadphoneOutput();
    result &= disableRightInput1toRightHeadphoneOutput();
    return result;
}

bool TLV320AIC3204::enableLeftInput1toLeftHeadphoneOutput() { return _writeRegisterBit(1, REG_HPL_ROUTING, 2, true); }
bool TLV320AIC3204::disableLeftInput1toLeftHeadphoneOutput() { return _writeRegisterBit(1, REG_HPL_ROUTING, 2, false); }
bool TLV320AIC3204::enableRightInput1toRightHeadphoneOutput() { return _writeRegisterBit(1, REG_HPR_ROUTING, 2, true); }
bool TLV320AIC3204::disableRightInput1toRightHeadphoneOutput() { return _writeRegisterBit(1, REG_HPR_ROUTING, 2, false); }
bool TLV320AIC3204::isInput1toHeadphoneOutputEnabled() { return isLeftInput1toLeftHeadphoneOutputEnabled() || isRightInput1toRightHeadphoneOutputEnabled(); }
bool TLV320AIC3204::isLeftInput1toLeftHeadphoneOutputEnabled() { return _readRegisterBit(1, REG_HPL_ROUTING, 2); }
bool TLV320AIC3204::isRightInput1toRightHeadphoneOutputEnabled() { return _readRegisterBit(1, REG_HPR_ROUTING, 2); }

bool TLV320AIC3204::setInput1toHeadphoneOutputVolume(float value)
{
    bool result = setLeftInput1toLeftHeadphoneOutputVolume(value);
    result &= setRightInput1toRightHeadphoneOutputVolume(value);
    return result;
}

bool TLV320AIC3204::setLeftInput1toLeftHeadphoneOutputVolume(float value)
{
    return _writeVolumeRegister(1, REG_IN1L_TO_HPL_VOLUME, value, VOLUME_TABLE_IN1_TO_HP, TABLE_SIZE(VOLUME_TABLE_IN1_TO_HP));
}

bool TLV320AIC3204::setRightInput1toRightHeadphoneOutputVolume(float value)
{
    return _writeVolumeRegister(1, REG_IN1R_TO_HPR_VOLUME, value, VOLUME_TABLE_IN1_TO_HP, TABLE_SIZE(VOLUME_TABLE_IN1_TO_HP));
}

float TLV320AIC3204::getInput1toHeadphoneOutputVolume()
{
    return (getLeftInput1toLeftHeadphoneOutputVolume() + getRightInput1toRightHeadphoneOutputVolume()) / 2;
}

float TLV320AIC3204::getLeftInput1toLeftHeadphoneOutputVolume()
{
    return _readVolumeRegister(1, REG_IN1L_TO_HPL_VOLUME, VOLUME_TABLE_IN1_TO_HP, TABLE_SIZE(VOLUME_TABLE_IN1_TO_HP));
}

float TLV320AIC3204::getRightInput1toRightHeadphoneOutputVolume()
{
    return _readVolumeRegister(1, REG_IN1R_TO_HPR_VOLUME, VOLUME_TABLE_IN1_TO_HP, TABLE_SIZE(VOLUME_TABLE_IN1_TO_HP));
}

// Line Output

bool TLV320AIC3204::enableLineOutput() { return _writeRegisterBits(1, REG_OUTPUT_DRIVER_POWER, 3, 2, 0b11); }
bool TLV320AIC3204::disableLineOutput() { return _writeRegisterBits(1, REG_OUTPUT_DRIVER_POWER, 3, 2, 0b00); }
bool TLV320AIC3204::enableLeftLineOutput() { return _writeRegisterBit(1, REG_OUTPUT_DRIVER_POWER, 3, true); }
bool TLV320AIC3204::disableLeftLineOutput() { return _writeRegisterBit(1, REG_OUTPUT_DRIVER_POWER, 3, false); }
bool TLV320AIC3204::enableRightLineOutput() { return _writeRegisterBit(1, REG_OUTPUT_DRIVER_POWER, 2, true); }
bool TLV320AIC3204::disableRightLineOutput() { return _writeRegisterBit(1, REG_OUTPUT_DRIVER_POWER, 2, false); }
bool TLV320AIC3204::isLineOutputEnabled() { return _readRegisterBits(1, REG_OUTPUT_DRIVER_POWER, 3, 2) != 0; }
bool TLV320AIC3204::isLeftLineOutputEnabled() { return _readRegisterBit(1, REG_OUTPUT_DRIVER_POWER, 3); }
bool TLV320AIC3204::isRightLineOutputEnabled() { return _readRegisterBit(1, REG_OUTPUT_DRIVER_POWER, 2); }

bool TLV320AIC3204::enableLineOutputMute()
{
    bool result = enableLeftLineOutputMute();
    result &= enableRightLineOutputMute();
    return result;
}

bool TLV320AIC3204::disableLineOutputMute()
{
    bool result = disableLeftLineOutputMute();
    result &= disableRightLineOutputMute();
    return result;
}

bool TLV320AIC3204::enableLeftLineOutputMute() { return _writeRegisterBit(1, REG_LOL_GAIN, 6, true); }
bool TLV320AIC3204::disableLeftLineOutputMute() { return _writeRegisterBit(1, REG_LOL_GAIN, 6, false); }
bool TLV320AIC3204::enableRightLineOutputMute() { return _writeRegisterBit(1, REG_LOR_GAIN, 6, true); }
bool TLV320AIC3204::disableRightLineOutputMute() { return _writeRegisterBit(1, REG_LOR_GAIN, 6, false); }
bool TLV320AIC3204::isLineOutputMuted() { return isLeftLineOutputMuted() || isRightLineOutputMuted(); }
bool TLV320AIC3204::isLeftLineOutputMuted() { return _readRegisterBit(1, REG_LOL_GAIN, 6); }
bool TLV320AIC3204::isRightLineOutputMuted() { return _readRegisterBit(1, REG_LOR_GAIN, 6); }

bool TLV320AIC3204::setLineOutputGain(int8_t value)
{
    bool result = setLeftLineOutputGain(value);
    result &= setRightLineOutputGain(value);
    return result;
}

bool TLV320AIC3204::setLeftLineOutputGain(int8_t value)
{
    return _writeSignedRegisterBits(1, REG_LOL_GAIN, 5, 0, clampInt(value, -6, 29));
}

bool TLV320AIC3204::setRightLineOutputGain(int8_t value)
{
    return _writeSignedRegisterBits(1, REG_LOR_GAIN, 5, 0, clampInt(value, -6, 29));
}

float TLV320AIC3204::getLineOutputGain() { return (getLeftLineOutputGain() + getRightLineOutputGain()) / 2.0f; }
int8_t TLV320AIC3204::getLeftLineOutputGain() { return _readSignedRegisterBits(1, REG_LOL_GAIN, 5, 0); }
int8_t TLV320AIC3204::getRightLineOutputGain() { return _readSignedRegisterBits(1, REG_LOR_GAIN, 5, 0); }

// Line Output Routing

bool TLV320AIC3204::enableDACtoLineOutput()
{
    bool result = enableLeftDACtoLeftLineOutput();
    result &= enableRightDACtoRightLineOutput();
    return result;
}

bool TLV320AIC3204::disableDACtoLineOutput()
{
    bool result = disableLeftDACtoLeftLineOutput();
    result &= disableRightDACtoRightLineOutput();
    return result;
}

bool TLV320AIC3204::enableLeftDACtoLeftLineOutput() { return _writeRegisterBit(1, REG_LOL_ROUTING, 3, true); }
bool TLV320AIC3204::disableLeftDACtoLeftLineOutput() { return _writeRegisterBit(1, REG_LOL_ROUTING, 3, false); }
bool TLV320AIC3204::enableRightDACtoRightLineOutput() { return _writeRegisterBit(1, REG_LOR_ROUTING, 3, true); }
bool TLV320AIC3204::disableRightDACtoRightLineOutput() { return _writeRegisterBit(1, REG_LOR_ROUTING, 3, false); }
bool TLV320AIC3204::isDACtoLineOutputEnabled() { return isLeftDACtoLeftLineOutputEnabled() || isRightDACtoRightLineOutputEnabled(); }
bool TLV320AIC3204::isLeftDACtoLeftLineOutputEnabled() { return _readRegisterBit(1, REG_LOL_ROUTING, 3); }
bool TLV320AIC3204::isRightDACtoRightLineOutputEnabled() { return _readRegisterBit(1, REG_LOR_ROUTING, 3); }

bool TLV320AIC3204::enableInputtoLineOutput()
{
    bool result = enableLeftInputtoLeftLineOutput();
    result &= enableRightInputtoRightLineOutput();
    return result;
}

bool TLV320AIC3204::disableInputtoLineOutput()
{
    bool result = disableLeftInputtoLeftLineOutput();
    result &= disableRightInputtoRightLineOutput();
    return result;
}

bool TLV320AIC3204::enableLeftInputtoLeftLineOutput() { return _writeRegisterBit(1, REG_LOL_ROUTING, 1, true); }
bool TLV320AIC3204::disableLeftInputtoLeftLineOutput() { return _writeRegisterBit(1, REG_LOL_ROUTING, 1, false); }
bool TLV320AIC3204::enableRightInputtoRightLineOutput() { return _writeRegisterBit(1, REG_LOR_ROUTING, 1, true); }
bool TLV320AIC3204::disableRightInputtoRightLineOutput() { return _writeRegisterBit(1, REG_LOR_ROUTING, 1, false); }
bool TLV320AIC3204::isInputtoLineOutputEnabled() { return isLeftInputtoLeftLineOutputEnabled() || isRightInputtoRightLineOutputEnabled(); }
bool TLV320AIC3204::isLeftInputtoLeftLineOutputEnabled() { return _readRegisterBit(1, REG_LOL_ROUTING, 1); }
bool TLV320AIC3204::isRightInputtoRightLineOutputEnabled() { return _readRegisterBit(1, REG_LOR_ROUTING, 1); }

// MICBIAS

bool TLV320AIC3204::enableMicBias() { return _writeRegisterBit(1, REG_MICBIAS, 6, true); }
bool TLV320AIC3204::disableMicBias() { return _writeRegisterBit(1, REG_MICBIAS, 6, false); }
bool TLV320AIC3204::isMicBiasEnabled() { return _readRegisterBit(1, REG_MICBIAS, 6); }

bool TLV320AIC3204::setMicBiasMode(tlv320aic3204_micbias_mode_t value) { return _writeRegisterBits(1, REG_MICBIAS, 5, 4, value); }
tlv320aic3204_micbias_mode_t TLV320AIC3204::getMicBiasMode() { return (tlv320aic3204_micbias_mode_t)_readRegisterBits(1, REG_MICBIAS, 5, 4); }

bool TLV320AIC3204::setMicBiasSource(tlv320aic3204_source_t value) { return _writeRegisterBit(1, REG_MICBIAS, 3, value == TLV320AIC3204_SOURCE_LDOIN); }
bool TLV320AIC3204::setMicBiasSourceAVDD() { return setMicBiasSource(TLV320AIC3204_SOURCE_AVDD); }
bool TLV320AIC3204::setMicBiasSourceLDOIN() { return setMicBiasSource(TLV320AIC3204_SOURCE_LDOIN); }
tlv320aic3204_source_t TLV320AIC3204::getMicBiasSource() { return _readRegisterBit(1, REG_MICBIAS, 3) ? TLV320AIC3204_SOURCE_LDOIN : TLV320AIC3204_SOURCE_AVDD; }

// Input

// Inputs which are not connected to an input amplifier are weakly driven to the common mode
// voltage to keep them from floating.
bool TLV320AIC3204::_updateFloating()
{
    uint8_t leftPos, leftNeg, rightPos, rightNeg;
    if (!_readRegister(1, REG_LEFT_MICPGA_POS, leftPos)) return false;
    if (!_readRegister(1, REG_LEFT_MICPGA_NEG, leftNeg)) return false;
    if (!_readRegister(1, REG_RIGHT_MICPGA_POS, rightPos)) return false;
    if (!_readRegister(1, REG_RIGHT_MICPGA_NEG, rightNeg)) return false;

    bool in1lFloating = !(leftPos & 0xC0) && !(rightNeg & 0x30);
    bool in1rFloating = !(rightPos & 0xC0);
    bool in2lFloating = !(leftPos & 0x30);
    bool in2rFloating = !(leftNeg & 0x30) && !(rightPos & 0x30);
    bool in3lFloating = !(leftPos & 0x0C) && !(rightNeg & 0x0C);
    bool in3rFloating = !(leftNeg & 0x0C) && !(rightPos & 0x0C);

    uint8_t value = (in1lFloating << 7) | (in1rFloating << 6) | (in2lFloating << 5) | (in2rFloating << 4) | (in3lFloating << 3) | (in3rFloating << 2);
    return _writeRegister(1, REG_FLOATING_INPUT, value);
}

bool TLV320AIC3204::connectInput(tlv320aic3204_input_t input, tlv320aic3204_impedance_t impedance)
{
    bool result = connectLeftInput(input, impedance);
    result &= connectRightInput(input, impedance);
    return result;
}

bool TLV320AIC3204::connectLeftInput(tlv320aic3204_input_t input, tlv320aic3204_impedance_t impedance, bool balanced)
{
    if (input > TLV320AIC3204_INPUT_3 || impedance < TLV320AIC3204_IMPEDANCE_10K || impedance > TLV320AIC3204_IMPEDANCE_40K) return false;
    if (input == TLV320AIC3204_INPUT_1 && balanced) return false;  // Balanced IN1 only supported on right channel

    // Positive terminal: IN1L, IN2L or IN3L
    uint8_t shift = 6 - 2 * input;
    if (!_writeRegister(1, REG_LEFT_MICPGA_POS, impedance << shift)) return false;

    // Negative terminal: IN2R or IN3R when balanced, otherwise common mode
    if (!_writeRegister(1, REG_LEFT_MICPGA_NEG, impedance << (balanced ? shift : 6))) return false;

    return _updateFloating();
}

bool TLV320AIC3204::connectRightInput(tlv320aic3204_input_t input, tlv320aic3204_impedance_t impedance, bool balanced)
{
    if (input > TLV320AIC3204_INPUT_3 || impedance < TLV320AIC3204_IMPEDANCE_10K || impedance > TLV320AIC3204_IMPEDANCE_40K) return false;
    if (input == TLV320AIC3204_INPUT_2 && balanced) return false;  // Balanced IN2 only supported on left channel

    // Positive terminal: IN1R, IN2R or IN3R
    if (!_writeRegister(1, REG_RIGHT_MICPGA_POS, impedance << (6 - 2 * input))) return false;

    // Negative terminal: IN1L or IN3L when balanced, otherwise common mode
    uint8_t shift = !balanced ? 6 : (input == TLV320AIC3204_INPUT_1 ? 4 : 2);
    if (!_writeRegister(1, REG_RIGHT_MICPGA_NEG, impedance << shift)) return false;

    return _updateFloating();
}

bool TLV320AIC3204::disconnectInput()
{
    bool result = _writeRegister(1, REG_LEFT_MICPGA_POS, 0x00);
    result &= _writeRegister(1, REG_LEFT_MICPGA_NEG, 0x00);
    result &= _writeRegister(1, REG_RIGHT_MICPGA_POS, 0x00);
    result &= _writeRegister(1, REG_RIGHT_MICPGA_NEG, 0x00);
    result &= _updateFloating();
    return result;
}

bool TLV320AIC3204::disconnectLeftInput()
{
    bool result = _writeRegister(1, REG_LEFT_MICPGA_POS, 0x00);
    result &= _writeRegister(1, REG_LEFT_MICPGA_NEG, 0x00);
    result &= _updateFloating();
    return result;
}

bool TLV320AIC3204::disconnectRightInput()
{
    bool result = _writeRegister(1, REG_RIGHT_MICPGA_POS, 0x00);
    result &= _writeRegister(1, REG_RIGHT_MICPGA_NEG, 0x00);
    result &= _updateFloating();
    return result;
}

bool TLV320AIC3204::_setInputGain(uint8_t address, float value)
{
    uint8_t data = (uint8_t)clampInt(roundToInt(value * 2), 0, 95);
    if (data == 0) data |= 0x80;  // Gain disabled (0 dB)
    return _writeRegister(1, address, data);
}

float TLV320AIC3204::_getInputGain(uint8_t address)
{
    uint8_t data;
    if (!_readRegister(1, address, data) || (data & 0x80)) return 0.0f;
    data &= 0x7F;
    return (data > 95 ? 95 : data) / 2.0f;
}

bool TLV320AIC3204::setInputGain(float value)
{
    bool result = setLeftInputGain(value);
    result &= setRightInputGain(value);
    return result;
}

bool TLV320AIC3204::setLeftInputGain(float value) { return _setInputGain(REG_LEFT_MICPGA_GAIN, value); }
bool TLV320AIC3204::setRightInputGain(float value) { return _setInputGain(REG_RIGHT_MICPGA_GAIN, value); }
float TLV320AIC3204::getInputGain() { return (getLeftInputGain() + getRightInputGain()) / 2; }
float TLV320AIC3204::getLeftInputGain() { return _getInputGain(REG_LEFT_MICPGA_GAIN); }
float TLV320AIC3204::getRightInputGain() { return _getInputGain(REG_RIGHT_MICPGA_GAIN); }

// Input Passthrough

bool TLV320AIC3204::enableInputPassthrough() { return _writeRegisterBits(1, REG_OUTPUT_DRIVER_POWER, 1, 0, 0b11); }
bool TLV320AIC3204::disableInputPassthrough() { return _writeRegisterBits(1, REG_OUTPUT_DRIVER_POWER, 1, 0, 0b00); }
bool TLV320AIC3204::enableLeftInputPassthrough() { return _writeRegisterBit(1, REG_OUTPUT_DRIVER_POWER, 1, true); }
bool TLV320AIC3204::disableLeftInputPassthrough() { return _writeRegisterBit(1, REG_OUTPUT_DRIVER_POWER, 1, false); }
bool TLV320AIC3204::enableRightInputPassthrough() { return _writeRegisterBit(1, REG_OUTPUT_DRIVER_POWER, 0, true); }
bool TLV320AIC3204::disableRightInputPassthrough() { return _writeRegisterBit(1, REG_OUTPUT_DRIVER_POWER, 0, false); }
bool TLV320AIC3204::isInputPassthroughEnabled() { return _readRegisterBits(1, REG_OUTPUT_DRIVER_POWER, 1, 0) != 0; }
bool TLV320AIC3204::isLeftInputPassthroughEnabled() { return _readRegisterBit(1, REG_OUTPUT_DRIVER_POWER, 1); }
bool TLV320AIC3204::isRightInputPassthroughEnabled() { return _readRegisterBit(1, REG_OUTPUT_DRIVER_POWER, 0); }

bool TLV320AIC3204::setInputPassthroughVolume(float value)
{
    bool result = setLeftInputPassthroughVolume(value);
    result &= setRightInputPassthroughVolume(value);
    return result;
}

bool TLV320AIC3204::setLeftInputPassthroughVolume(float value)
{
    return _writeVolumeRegister(1, REG_MIXER_LEFT_VOLUME, value, VOLUME_TABLE_MIXER, TABLE_SIZE(VOLUME_TABLE_MIXER));
}

bool TLV320AIC3204::setRightInputPassthroughVolume(float value)
{
    return _writeVolumeRegister(1, REG_MIXER_RIGHT_VOLUME, value, VOLUME_TABLE_MIXER, TABLE_SIZE(VOLUME_TABLE_MIXER));
}

float TLV320AIC3204::getInputPassthroughVolume()
{
    return (getLeftInputPassthroughVolume() + getRightInputPassthroughVolume()) / 2;
}

float TLV320AIC3204::getLeftInputPassthroughVolume()
{
    return _readVolumeRegister(1, REG_MIXER_LEFT_VOLUME, VOLUME_TABLE_MIXER, TABLE_SIZE(VOLUME_TABLE_MIXER));
}

float TLV320AIC3204::getRightInputPassthroughVolume()
{
    return _readVolumeRegister(1, REG_MIXER_RIGHT_VOLUME, VOLUME_TABLE_MIXER, TABLE_SIZE(VOLUME_TABLE_MIXER));
}
