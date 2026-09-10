// SPDX-FileCopyrightText: Copyright (c) 2026 Cooper Dalrymple
//
// SPDX-License-Identifier: GPLv3

#include "TLV320AIC3204.h"

TLV320AIC3204::TLV320AIC3204(uint16_t sample_rate, uint8_t bit_depth, uint8_t addr)
    : _sample_rate(sample_rate), _bit_depth(bit_depth), _addr(addr)
{

};

bool TLV320AIC3204::begin(pin_size_t resetPin, TwoWire &wirePort)
{
    _resetPin = resetPin;
    _i2cPort = &wirePort;

    if (_resetPin >= 0) {
        pinMode(_resetPin, OUTPUT);
        digitalWrite(_resetPin, HIGH);
        delay(2);
    }

    if (!isConnected()) return false;
    if (!reset()) return false;

    // Power Configuration
    if (!enablePowerIsolation()) return false;
    if (!enableAvddLdo()) return false;
    if (!setReferencePowerup(REF_POWERUP_40MS)) return false;
    if (!setInputPowerup(INPUT_POWERUP_6_4MS)) return false;
    if (!enableAnalogBlockPower()) return false;
    if (!enableLdoin3v3()) return false;
    if (!setLineOutputPowerSource(SOURCE_LDOIN)) return false;
    if (!setHeadphoneOutputPowerSource(SOURCE_LDOIN)) return false;

    // I2S Configuration
    if (!setAudioInterface(AUDIO_INTERFACE_I2S)) return false;
    if (!setBitDepth(_bit_depth)) return false;
    if (!setSampleRate(_sample_rate)) return false;

    return true;
};

bool TLV320AIC3204::isConnected()
{
    _i2cPort->beginTransmission(_addr);
    return _i2cPort->endTransmission() == 0;
};

bool TLV320AIC3204::_writeData(uint8_t address, uint8_t value)
{
    _i2cPort->beginTransmission(_addr);
    _i2cPort->write((address << 1) | 0x01);
    _i2cPort->write(value);
    return _i2cPort->endTransmission() == 0;
};

bool TLV320AIC3204::_setPage(uint8_t value)
{
    if (value == _page) return true;
    _page = value;
    return _writeData(TLV320AIC3204_REG_PAGE, value);
};

uint8_t TLV320AIC3204::_readRegister(uint8_t page, uint8_t address)
{
    _setPage(page);
    
    _i2cPort->beginTransmission(_addr);
    _i2cPort->write(address << 1);
    _i2cPort->endTransmission(false);

    _i2cPort->requestFrom(_addr, 1);
    return _i2cPort->available() ? _i2cPort->read() : 0x00;
};

bool TLV320AIC3204::_readRegisterBit(uint8_t page, uint8_t address, uint8_t bit)
{
    return (_readRegister(page, address) & 1 << (bit & 0x07)) > 0;
};

uint8_t TLV320AIC3204::_readRegisterBits(uint8_t page, uint8_t address, uint8_t msb, uint8_t lsb)
{
    return (_readRegister(page, address) >> lsb) & ((1 << (msb - lsb + 1)) - 1);
};

bool TLV320AIC3204::_writeRegister(uint8_t page, uint8_t address, uint8_t value)
{
    if (!_setPage(page)) return false;
    return _writeData(address, value);
};

bool TLV320AIC3204::_writeRegisterBit(uint8_t page, uint8_t address, uint8_t bit, bool value)
{
    uint8_t data = _readRegister(page, address);
    if (value) {
        data |= 1 << (bit & 0x07);
    } else {
        data &= ~(1 << (bit & 0x07));
    }
    return _writeRegister(page, address, data);
};

bool TLV320AIC3204::_writeRegisterBits(uint8_t page, uint8_t address, uint8_t msb, uint8_t lsb, uint8_t value)
{
    uint8_t bits = (msb - lsb) + 1;
    uint8_t mask = ((1 << bits) - 1) << lsb;
    uint8_t data = _readRegister(page, address);
    data &= ~mask; // clear bits
    data |= (value << lsb) & mask; // set bits
    return _writeRegister(page, address, data);
};

bool TLV320AIC3204::_writeSignedRegisterBits(uint8_t page, uint8_t address, uint8_t msb, uint8_t lsb, int8_t value)
{
    if (!_writeRegisterBits(page, address, msb - 1, lsb, (uint8_t) abs(value))) return false;
    return _writeRegisterBit(page, address, msb, value < 0);
};

bool TLV320AIC3204::_writeVolumeRegisterBits(uint8_t page, uint8_t address, int8_t value, bool mute, const float * table, uint8_t table_size)
{
    // value = constrain(value, table[table_size - 1], table[0])

    uint8_t index = 0;
    do {
        if (value >= table[index]) break;
    } while (++index < table_size);

    if (index == table_size && !mute) index--;
    
    return _writeRegisterBits(page, address, 6, 0, index);
};

bool TLV320AIC3204::reset()
{
    if (_resetPin >= 0) {
        digitalWrite(_resetPin, LOW);
        delay(2);
        digitalWrite(_resetPin, HIGH);
        delay(2);
        return true;
    } else {
        bool result = _writeRegisterBit(0, TLV320AIC3204_REG_SOFTWARE_RESET, 0, true);
        if (result) delay(10);
        return result;
    }
};

bool TLV320AIC3204::enablePowerIsolation()
{
    return _writeRegisterBit(1, TLV320AIC3204_REG_POWER_CONFIG, 3, true);
};

bool TLV320AIC3204::enableAvddLdo()
{
    return _writeRegisterBit(1, TLV320AIC3204_REG_LDO_CONTROL, 0, true);
};

bool TLV320AIC3204::setReferencePowerup(uint8_t value)
{
    return _writeRegisterBits(1, TLV320AIC3204_REG_REF_POWERUP, 2, 0, value);
};

bool TLV320AIC3204::setInputPowerup(uint8_t value)
{
    return _writeRegisterBits(1, TLV320AIC3204_REG_INPUT_POWERUP, 5, 0, value);
};

bool TLV320AIC3204::enableAnalogBlockPower()
{
    return _writeRegisterBit(1, TLV320AIC3204_REG_LDO_CONTROL, 3, false);
};

bool TLV320AIC3204::enableLdoin3v3()
{
    return _writeRegisterBit(1, TLV320AIC3204_REG_COMMON_MODE, 0, true);
};

bool TLV320AIC3204::setLineOutputPowerSource(uint8_t value)
{
    return _writeRegisterBit(1, TLV320AIC3204_REG_COMMON_MODE, 3, (bool)value);
};

bool TLV320AIC3204::setHeadphoneOutputPowerSource(uint8_t value)
{
    return _writeRegisterBit(1, TLV320AIC3204_REG_COMMON_MODE, 1, true);
};

bool TLV320AIC3204::setAudioInterface(uint8_t value)
{
    return _writeRegisterBits(0, TLV320AIC3204_REG_AUDIO_INTERFACE_1, 7, 6, value);
};

bool TLV320AIC3204::setBitDepth(uint8_t value)
{
    if (value != 16 && value != 20 && value != 24 && value != 32) return false;
    return _writeRegisterBits(0, TLV320AIC3204_REG_AUDIO_INTERFACE_1, 5, 4, min((value - 16) / 4, 0b11));
};

bool TLV320AIC3204::setSampleRate(uint16_t value)
{
    size_t count = sizeof(SAMPLE_RATES) / sizeof(SAMPLE_RATES[0]);
    size_t i;
    for (i = 0; i < count; i++)
    {
        if (SAMPLE_RATES[i] == value) break;
    }
    if (i >= count) return false;
    _sample_rate = value;

    const pll_config config = PLL_CONFIG_BCLK[i];

    bool result = true;

    // Ensure DAC, ADC and PLL are powered down
    result &= disableLeftDAC();
    result &= disableRightDAC();
    result &= disableLeftADC();
    result &= disableRightADC();
    result &= disablePLL();
    delay(1);

    // Set PLL clock scaling registers
    result &= setPLLP(config.p);
    result &= setPLLR(config.r);
    result &= setPLLJ(config.j);
    result &= setPLLD(config.d);

    // Set mux for PLL input clock source (PLL_CLKIN)
    result &= setPLLCLKIN(PLL_CLKIN_BCLK);

    // Power up  PLL and wait briefly for PLL lock
    result &= enablePLL();
    delay(10);

    // Set mux to route PLL output (PLL_CLK) to CODEC_CLKIN
    result &= setCodecCLKIN(CODEC_CLKIN_PLL);

    // Configure codec clock dividers for oversampling and DSP
    result &= setNDAC(config.ndac);
    result &= enableNDAC();
    result &= setMDAC(config.mdac);
    result &= enableMDAC();
    result &= setDOSR(config.dosr);

    result &= setNADC(config.nadc);
    result &= enableNADC();
    result &= setMADC(config.madc);
    result &= enableMADC();
    result &= setAOSR(config.aosr);

    return result;
};

// PLL

bool TLV320AIC3204::enablePLL()
{
    return _writeRegisterBit(0, TLV320AIC3204_REG_CLOCK_2, 7, true);
};

bool TLV320AIC3204::disablePLL()
{
    return _writeRegisterBit(0, TLV320AIC3204_REG_CLOCK_2, 7, false);
};

bool TLV320AIC3204::setPLLP(uint8_t value)
{
    return _writeRegisterBits(0, TLV320AIC3204_REG_CLOCK_2, 6, 4, value);
};

bool TLV320AIC3204::setPLLR(uint8_t value)
{
    return _writeRegisterBits(0, TLV320AIC3204_REG_CLOCK_2, 2, 0, value);
};

bool TLV320AIC3204::setPLLJ(uint8_t value)
{
    return _writeRegisterBits(0, TLV320AIC3204_REG_CLOCK_3, 5, 0, value);
};

bool TLV320AIC3204::setPLLD(uint16_t value)
{
    if (!_writeRegisterBits(0, TLV320AIC3204_REG_CLOCK_4, 5, 0, (value >> 8) & 0x3F)) return false;
    return _writeRegister(0, TLV320AIC3204_REG_CLOCK_5, value & 0xFF);
};

bool TLV320AIC3204::setPLLCLKIN(uint8_t value)
{
    return _writeRegisterBits(0, TLV320AIC3204_REG_CLOCK_1, 3, 2, value);
};

bool TLV320AIC3204::setCodecCLKIN(uint8_t value)
{
    return _writeRegisterBits(0, TLV320AIC3204_REG_CLOCK_1, 1, 0, value);
};

bool TLV320AIC3204::enableNDAC()
{
    return _writeRegisterBit(0, TLV320AIC3204_REG_NDAC, 7, true);
};

bool TLV320AIC3204::setNDAC(uint8_t value)
{
    return _writeRegisterBits(0, TLV320AIC3204_REG_NDAC, 6, 0, value);
};

bool TLV320AIC3204::enableMDAC()
{
    return _writeRegisterBit(0, TLV320AIC3204_REG_MDAC, 7, true);
};

bool TLV320AIC3204::setMDAC(uint8_t value)
{
    return _writeRegisterBits(0, TLV320AIC3204_REG_MDAC, 6, 0, value);
};

bool TLV320AIC3204::setDOSR(uint16_t value)
{
    if (!_writeRegisterBits(0, TLV320AIC3204_REG_DAC_OSR_MSB, 1, 0, (value >> 8) & 0x03)) return false;
    return _writeRegister(0, TLV320AIC3204_REG_DAC_OSR_LSB, value & 0xFF);
};

bool TLV320AIC3204::enableNADC()
{
    return _writeRegisterBit(0, TLV320AIC3204_REG_NADC, 7, true);
};

bool TLV320AIC3204::setNADC(uint8_t value)
{
    return _writeRegisterBits(0, TLV320AIC3204_REG_NADC, 6, 0, value);
};

bool TLV320AIC3204::enableMADC()
{
    return _writeRegisterBit(0, TLV320AIC3204_REG_MADC, 7, true);
};

bool TLV320AIC3204::setMADC(uint8_t value)
{
    return _writeRegisterBits(0, TLV320AIC3204_REG_MADC, 6, 0, value);
};

bool TLV320AIC3204::setAOSR(uint8_t value)
{
    return _writeRegister(0, TLV320AIC3204_REG_ADC_OSR, value);
};

// DAC

bool TLV320AIC3204::enableDACLoopback()
{
    return _writeRegisterBit(0, TLV320AIC3204_REG_AUDIO_INTERFACE_3, 5, true);
};

bool TLV320AIC3204::disableDACLoopback()
{
    return _writeRegisterBit(0, TLV320AIC3204_REG_AUDIO_INTERFACE_3, 5, false);
};

bool TLV320AIC3204::setDACProcessingBlock(uint8_t value)
{
    return _writeRegisterBits(0, TLV320AIC3204_REG_DAC_PROCESSING_BLOCK, 4, 0, value);
};

bool TLV320AIC3204::enableLeftDAC()
{
    return _writeRegisterBit(0, TLV320AIC3204_REG_DAC_CHANNEL_1, 7, true);
};

bool TLV320AIC3204::disableLeftDAC()
{
    return _writeRegisterBit(0, TLV320AIC3204_REG_DAC_CHANNEL_1, 7, false);
};

bool TLV320AIC3204::enableRightDAC()
{
    return _writeRegisterBit(0, TLV320AIC3204_REG_DAC_CHANNEL_1, 6, true);
};

bool TLV320AIC3204::disableRightDAC()
{
    return _writeRegisterBit(0, TLV320AIC3204_REG_DAC_CHANNEL_1, 6, false);
};

bool TLV320AIC3204::setLeftDACPath(uint8_t value)
{
    return _writeRegisterBits(0, TLV320AIC3204_REG_DAC_CHANNEL_1, 5, 4, value);
};

bool TLV320AIC3204::setRightDACPath(uint8_t value)
{
    return _writeRegisterBits(0, TLV320AIC3204_REG_DAC_CHANNEL_1, 3, 2, value);
};

bool TLV320AIC3204::enableLeftDACMute()
{
    return _writeRegisterBit(0, TLV320AIC3204_REG_DAC_CHANNEL_2, 3, true);
};

bool TLV320AIC3204::disableLeftDACMute()
{
    return _writeRegisterBit(0, TLV320AIC3204_REG_DAC_CHANNEL_2, 3, false);
};

bool TLV320AIC3204::enableRightDACMute()
{
    return _writeRegisterBit(0, TLV320AIC3204_REG_DAC_CHANNEL_2, 2, true);
};

bool TLV320AIC3204::disableRightDACMute()
{
    return _writeRegisterBit(0, TLV320AIC3204_REG_DAC_CHANNEL_2, 2, false);
};

bool TLV320AIC3204::setLeftDACVolume(float value)
{
    return _writeSignedRegisterBits(0, TLV320AIC3204_REG_LEFT_DAC_VOLUME, 7, 0, constrain(round(value * 2), -127, 48));
};

bool TLV320AIC3204::setRightDACVolume(float value)
{
    return _writeSignedRegisterBits(0, TLV320AIC3204_REG_RIGHT_DAC_VOLUME, 7, 0, constrain(round(value * 2), -127, 48));
};

// ADC

bool TLV320AIC3204::enableADCLoopback()
{
    return _writeRegisterBit(0, TLV320AIC3204_REG_AUDIO_INTERFACE_3, 4, true);
};

bool TLV320AIC3204::disableADCLoopback()
{
    return _writeRegisterBit(0, TLV320AIC3204_REG_AUDIO_INTERFACE_3, 4, false);
};

bool TLV320AIC3204::setADCProcessingBlock(uint8_t value)
{
    return _writeRegisterBits(0, TLV320AIC3204_REG_ADC_PROCESSING_BLOCK, 4, 0, value);
};

bool TLV320AIC3204::enableLeftADC()
{
    return _writeRegisterBit(0, TLV320AIC3204_REG_ADC_CHANNEL_1, 7, true);
};

bool TLV320AIC3204::disableLeftADC()
{
    return _writeRegisterBit(0, TLV320AIC3204_REG_ADC_CHANNEL_1, 7, false);
};

bool TLV320AIC3204::enableRightADC()
{
    return _writeRegisterBit(0, TLV320AIC3204_REG_ADC_CHANNEL_1, 6, true);
};

bool TLV320AIC3204::disableRightADC()
{
    return _writeRegisterBit(0, TLV320AIC3204_REG_ADC_CHANNEL_1, 6, false);
};

bool TLV320AIC3204::enableLeftADCMute()
{
    return _writeRegisterBit(0, TLV320AIC3204_REG_ADC_CHANNEL_2, 7, true);
};

bool TLV320AIC3204::disableLeftADCMute()
{
    return _writeRegisterBit(0, TLV320AIC3204_REG_ADC_CHANNEL_2, 7, false);
};

bool TLV320AIC3204::enableRightADCMute()
{
    return _writeRegisterBit(0, TLV320AIC3204_REG_ADC_CHANNEL_2, 3, true);
};

bool TLV320AIC3204::disableRightADCMute()
{
    return _writeRegisterBit(0, TLV320AIC3204_REG_ADC_CHANNEL_2, 3, false);
};

bool TLV320AIC3204::setLeftADCVolume(float value)
{
    return _writeSignedRegisterBits(0, TLV320AIC3204_REG_LEFT_ADC_VOLUME, 6, 0, constrain(round(value * 2), -24, 40));
};

bool TLV320AIC3204::setRightADCVolume(float value)
{
    return _writeSignedRegisterBits(0, TLV320AIC3204_REG_RIGHT_ADC_VOLUME, 6, 0, constrain(round(value * 2), -24, 40));
};

// Headphone Output

bool TLV320AIC3204::enableLeftHeadphoneOutput()
{
    return _writeRegisterBit(1, TLV320AIC3204_REG_OUTPUT_DRIVER_POWER, 5, true);
};

bool TLV320AIC3204::disableLeftHeadphoneOutput()
{
    return _writeRegisterBit(1, TLV320AIC3204_REG_OUTPUT_DRIVER_POWER, 5, false);
};

bool TLV320AIC3204::enableRightHeadphoneOutput()
{
    return _writeRegisterBit(1, TLV320AIC3204_REG_OUTPUT_DRIVER_POWER, 4, true);
};

bool TLV320AIC3204::disableRightHeadphoneOutput()
{
    return _writeRegisterBit(1, TLV320AIC3204_REG_OUTPUT_DRIVER_POWER, 4, false);
};

bool TLV320AIC3204::enableLeftHeadphoneOutputMute()
{
    return _writeRegisterBit(1, TLV320AIC3204_REG_HPL_GAIN, 6, true);
};

bool TLV320AIC3204::disableLeftHeadphoneOutputMute()
{
    return _writeRegisterBit(1, TLV320AIC3204_REG_HPL_GAIN, 6, false);
};

bool TLV320AIC3204::enableRightHeadphoneOutputMute()
{
    return _writeRegisterBit(1, TLV320AIC3204_REG_HPR_GAIN, 6, true);
};

bool TLV320AIC3204::disableRightHeadphoneOutputMute()
{
    return _writeRegisterBit(1, TLV320AIC3204_REG_HPR_GAIN, 6, false);
};

bool TLV320AIC3204::setLeftHeadphoneOutputGain(int8_t value)
{
    return _writeSignedRegisterBits(1, TLV320AIC3204_REG_HPL_GAIN, 5, 0, constrain(value, -6, 29));
};

bool TLV320AIC3204::setRightHeadphoneOutputGain(int8_t value)
{
    return _writeSignedRegisterBits(1, TLV320AIC3204_REG_HPR_GAIN, 5, 0, constrain(value, -6, 29));
};

// Headphone Output Routing

bool TLV320AIC3204::enableLeftDACtoLeftHeadphoneOutput()
{
    return _writeRegisterBit(1, TLV320AIC3204_REG_HPL_ROUTING, 3, true);
};

bool TLV320AIC3204::disableLeftDACtoLeftHeadphoneOutput()
{
    return _writeRegisterBit(1, TLV320AIC3204_REG_HPL_ROUTING, 3, false);
};

bool TLV320AIC3204::enableRightDACtoRightHeadphoneOutput()
{
    return _writeRegisterBit(1, TLV320AIC3204_REG_HPR_ROUTING, 3, true);
};

bool TLV320AIC3204::disableRightDACtoRightHeadphoneOutput()
{
    return _writeRegisterBit(1, TLV320AIC3204_REG_HPR_ROUTING, 3, false);
};

bool TLV320AIC3204::enableLeftInputtoLeftHeadphoneOutput()
{
    return _writeRegisterBit(1, TLV320AIC3204_REG_HPL_ROUTING, 1, true);
};

bool TLV320AIC3204::disableLeftInputtoLeftHeadphoneOutput()
{
    return _writeRegisterBit(1, TLV320AIC3204_REG_HPL_ROUTING, 1, false);
};

bool TLV320AIC3204::enableRightInputtoRightHeadphoneOutput()
{
    return _writeRegisterBit(1, TLV320AIC3204_REG_HPR_ROUTING, 1, true);
};

bool TLV320AIC3204::disableRightInputtoRightHeadphoneOutput()
{
    return _writeRegisterBit(1, TLV320AIC3204_REG_HPR_ROUTING, 1, false);
};

bool TLV320AIC3204::enableLeftInput1toLeftHeadphoneOutput()
{
    return _writeRegisterBit(1, TLV320AIC3204_REG_HPL_ROUTING, 2, true);
};

bool TLV320AIC3204::disableLeftInput1toLeftHeadphoneOutput()
{
    return _writeRegisterBit(1, TLV320AIC3204_REG_HPL_ROUTING, 2, false);
};

bool TLV320AIC3204::enableRightInput1toRightHeadphoneOutput()
{
    return _writeRegisterBit(1, TLV320AIC3204_REG_HPR_ROUTING, 2, true);
};

bool TLV320AIC3204::disableRightInput1toRightHeadphoneOutput()
{
    return _writeRegisterBit(1, TLV320AIC3204_REG_HPR_ROUTING, 2, false);
};

bool TLV320AIC3204::setLeftInput1toLeftHeadphoneOutputVolume(float value)
{
    return _writeVolumeRegisterBits(1, TLV320AIC3204_REG_IN1L_TO_HPL_VOLUME, value, true, UINT7_VOLUME_TABLE, sizeof(UINT7_VOLUME_TABLE) / sizeof(UINT7_VOLUME_TABLE[0]));
};

bool TLV320AIC3204::setRightInput1toRightHeadphoneOutputVolume(float value)
{
    return _writeVolumeRegisterBits(1, TLV320AIC3204_REG_IN1R_TO_HPR_VOLUME, value, true, UINT7_VOLUME_TABLE, sizeof(UINT7_VOLUME_TABLE) / sizeof(UINT7_VOLUME_TABLE[0]));
};

// Line Output

bool TLV320AIC3204::enableLeftLineOutput()
{
    return _writeRegisterBit(1, TLV320AIC3204_REG_OUTPUT_DRIVER_POWER, 3, true);
};

bool TLV320AIC3204::disableLeftLineOutput()
{
    return _writeRegisterBit(1, TLV320AIC3204_REG_OUTPUT_DRIVER_POWER, 3, false);
};

bool TLV320AIC3204::enableRightLineOutput()
{
    return _writeRegisterBit(1, TLV320AIC3204_REG_OUTPUT_DRIVER_POWER, 2, true);
};

bool TLV320AIC3204::disableRightLineOutput()
{
    return _writeRegisterBit(1, TLV320AIC3204_REG_OUTPUT_DRIVER_POWER, 2, false);
};

bool TLV320AIC3204::enableLeftLineOutputMute()
{
    return _writeRegisterBit(1, TLV320AIC3204_REG_LOL_GAIN, 6, true);
};

bool TLV320AIC3204::disableLeftLineOutputMute()
{
    return _writeRegisterBit(1, TLV320AIC3204_REG_LOL_GAIN, 6, false);
};

bool TLV320AIC3204::enableRightLineOutputMute()
{
    return _writeRegisterBit(1, TLV320AIC3204_REG_LOR_GAIN, 6, true);
};

bool TLV320AIC3204::disableRightLineOutputMute()
{
    return _writeRegisterBit(1, TLV320AIC3204_REG_LOR_GAIN, 6, false);
};

bool TLV320AIC3204::setLeftLineOutputGain(int8_t value)
{
    return _writeSignedRegisterBits(1, TLV320AIC3204_REG_LOL_GAIN, 5, 0, constrain(value, -6, 29));
};

bool TLV320AIC3204::setRightLineOutputGain(int8_t value)
{
    return _writeSignedRegisterBits(1, TLV320AIC3204_REG_LOR_GAIN, 5, 0, constrain(value, -6, 29));
};

// Line Output Routing

bool TLV320AIC3204::enableLeftDACtoLeftLineOutput()
{
    return _writeRegisterBit(1, TLV320AIC3204_REG_LOL_ROUTING, 3, true);
};

bool TLV320AIC3204::disableLeftDACtoLeftLineOutput()
{
    return _writeRegisterBit(1, TLV320AIC3204_REG_LOL_ROUTING, 3, false);
};

bool TLV320AIC3204::enableRightDACtoRightLineOutput()
{
    return _writeRegisterBit(1, TLV320AIC3204_REG_LOR_ROUTING, 3, true);
};

bool TLV320AIC3204::disableRightDACtoRightLineOutput()
{
    return _writeRegisterBit(1, TLV320AIC3204_REG_LOR_ROUTING, 3, false);
};

bool TLV320AIC3204::enableLeftInputtoLeftLineOutput()
{
    return _writeRegisterBit(1, TLV320AIC3204_REG_LOL_ROUTING, 1, true);
};

bool TLV320AIC3204::disableLeftInputtoLeftLineOutput()
{
    return _writeRegisterBit(1, TLV320AIC3204_REG_LOL_ROUTING, 1, false);
};

bool TLV320AIC3204::enableRightInputtoRightLineOutput()
{
    return _writeRegisterBit(1, TLV320AIC3204_REG_LOR_ROUTING, 1, true);
};

bool TLV320AIC3204::disableRightInputtoRightLineOutput()
{
    return _writeRegisterBit(1, TLV320AIC3204_REG_LOR_ROUTING, 1, false);
};

// MICBIAS

bool TLV320AIC3204::enableMicBias()
{
    return _writeRegisterBit(1, TLV320AIC3204_REG_MICBIAS, 6, true);
};

bool TLV320AIC3204::disableMicBias()
{
    return _writeRegisterBit(1, TLV320AIC3204_REG_MICBIAS, 6, false);
};

bool TLV320AIC3204::setMicBiasMode(uint8_t value)
{
    return _writeRegisterBits(1, TLV320AIC3204_REG_MICBIAS, 5, 4, value);
};

bool TLV320AIC3204::setMicBiasSourceAVDD()
{
    return _writeRegisterBit(1, TLV320AIC3204_REG_MICBIAS, 3, false);
};

bool TLV320AIC3204::setMicBiasSourceLDOIN()
{
    return _writeRegisterBit(1, TLV320AIC3204_REG_MICBIAS, 3, true);
};

// Input

bool TLV320AIC3204::_updateFloating()
{
    uint8_t left_micpga_pos = _readRegister(1, TLV320AIC3204_REG_LEFT_MICPGA_POS);
    uint8_t left_micpga_neg = _readRegister(1, TLV320AIC3204_REG_LEFT_MICPGA_NEG);
    uint8_t right_micpga_pos = _readRegister(1, TLV320AIC3204_REG_RIGHT_MICPGA_POS);
    uint8_t right_micpga_neg = _readRegister(1, TLV320AIC3204_REG_RIGHT_MICPGA_NEG);

    uint8_t in1l_to_left_input_pos = (left_micpga_pos >> 6) & 0b11;
    uint8_t in2l_to_left_input_pos = (left_micpga_pos >> 4) & 0b11;
    uint8_t in3l_to_left_input_pos = (left_micpga_pos >> 2) & 0b11;

    uint8_t in2r_to_left_input_neg = (left_micpga_neg >> 4) & 0b11;
    uint8_t in3r_to_left_input_neg = (left_micpga_neg >> 2) & 0b11;

    uint8_t in1r_to_right_input_pos = (right_micpga_pos >> 6) & 0b11;
    uint8_t in2r_to_right_input_pos = (right_micpga_pos >> 4) & 0b11;
    uint8_t in3r_to_right_input_pos = (right_micpga_pos >> 2) & 0b11;

    uint8_t in1l_to_right_input_neg = (right_micpga_neg >> 4) & 0b11;
    uint8_t in3l_to_right_input_neg = (right_micpga_neg >> 2) & 0b11;

    bool in1l_floating = (
        in1l_to_left_input_pos == DISCONNECTED
        && in1l_to_right_input_neg == DISCONNECTED
    );
    bool in1r_floating = in1r_to_right_input_pos == DISCONNECTED;
    bool in2l_floating = in2l_to_left_input_pos == DISCONNECTED;
    bool in2r_floating = (
        in2r_to_left_input_neg == DISCONNECTED
        && in2r_to_right_input_pos == DISCONNECTED
    );
    bool in3l_floating = (
        in3l_to_left_input_pos == DISCONNECTED
        && in3l_to_right_input_neg == DISCONNECTED
    );
    bool in3r_floating = (
        in3r_to_left_input_neg == DISCONNECTED
        && in3r_to_right_input_pos == DISCONNECTED
    );

    uint8_t value = ((uint8_t) in1l_floating << 7) | ((uint8_t) in1r_floating << 6) | ((uint8_t) in2l_floating << 5) | ((uint8_t) in2r_floating << 4) | ((uint8_t) in3l_floating << 3) | ((uint8_t) in3r_floating << 2);

    return _writeRegister(1, TLV320AIC3204_REG_FLOATING_INPUT, value);
};

bool TLV320AIC3204::connectLeftInput(uint8_t input, uint8_t impedance, bool balanced)
{
    if (input == INPUT_1 && balanced) return false;
    if (input > 2) impedance = DISCONNECTED;

    if (!_writeRegister(1, TLV320AIC3204_REG_LEFT_MICPGA_POS, impedance << (2 * (input + 1)))) return false;

    if (!balanced) input = 2; // common mode
    if (!_writeRegister(1, TLV320AIC3204_REG_LEFT_MICPGA_NEG, impedance << (2 * (input + 1)))) return false;

    return _updateFloating();
};

bool TLV320AIC3204::connectRightInput(uint8_t input, uint8_t impedance, bool balanced)
{
    if (input == INPUT_2 && balanced) return false;
    if (input > 2) impedance = DISCONNECTED;

    if (!_writeRegister(1, TLV320AIC3204_REG_RIGHT_MICPGA_POS, impedance << (2 * (input + 1)))) return false;

    if (!balanced) input = 2; // common mode
    else if (input == INPUT_1) input = 1;
    if (!_writeRegister(1, TLV320AIC3204_REG_RIGHT_MICPGA_NEG, impedance << (2 * (input + 1)))) return false;

    return _updateFloating();
};

bool TLV320AIC3204::setLeftInputGain(float value)
{
    uint8_t reg_value = constrain(round(value * 2), 0, 95);
    if (value <= 0) reg_value |= 0x80; // gain disabled
    return _writeRegister(1, TLV320AIC3204_REG_LEFT_MICPGA_GAIN, reg_value);
};

bool TLV320AIC3204::setRightInputGain(float value)
{
    uint8_t reg_value = constrain(round(value * 2), 0, 95);
    if (value <= 0) reg_value |= 0x80; // gain disabled
    return _writeRegister(1, TLV320AIC3204_REG_RIGHT_MICPGA_GAIN, reg_value);
};

// Input Passthrough

bool TLV320AIC3204::enableLeftInputPassthrough()
{
    return _writeRegisterBit(1, TLV320AIC3204_REG_OUTPUT_DRIVER_POWER, 1, true);
};

bool TLV320AIC3204::disableLeftInputPassthrough()
{
    return _writeRegisterBit(1, TLV320AIC3204_REG_OUTPUT_DRIVER_POWER, 1, false);
};

bool TLV320AIC3204::enableRightInputPassthrough()
{
    return _writeRegisterBit(1, TLV320AIC3204_REG_OUTPUT_DRIVER_POWER, 0, true);
};

bool TLV320AIC3204::disableRightInputPassthrough()
{
    return _writeRegisterBit(1, TLV320AIC3204_REG_OUTPUT_DRIVER_POWER, 0, false);
};

bool TLV320AIC3204::setLeftInputPassthroughVolume(float value)
{
    return _writeVolumeRegisterBits(1, TLV320AIC3204_REG_MIXER_LEFT_VOLUME, value, true, UINT6_VOLUME_TABLE, sizeof(UINT6_VOLUME_TABLE) / sizeof(UINT6_VOLUME_TABLE[0]));
};

bool TLV320AIC3204::setRightInputPassthroughVolume(float value)
{
    return _writeVolumeRegisterBits(1, TLV320AIC3204_REG_MIXER_RIGHT_VOLUME, value, true, UINT6_VOLUME_TABLE, sizeof(UINT6_VOLUME_TABLE) / sizeof(UINT6_VOLUME_TABLE[0]));
};
