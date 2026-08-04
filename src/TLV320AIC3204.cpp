// SPDX-FileCopyrightText: Copyright (c) 2026 Cooper Dalrymple
//
// SPDX-License-Identifier: GPLv3

#include "TLV320AIC3204.h"

TLV320AIC3204::TLV320AIC3204(uint16_t sample_rate, uint8_t bit_depth, uint8_t addr)
    : _sample_rate(sample_rate), _bit_depth(bit_depth), _addr(addr) {

};

bool TLV320AIC3204::begin(TwoWire &wirePort)
{
    _i2cPort = &wirePort;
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
    _i2cPort->write((reg << 1) | 0x01);
    _i2cPort->write(value);
    return _i2cPort->endTransmission() == 0;
};

bool TLV320AIC3204::_setPage(uint8_t value)
{
    if (value == _page) return;
    _page = value;
    _writeData(TLV320AIC3204_REG_PAGE, value);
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
    setPage(page);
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
    return _writeRegister(page, address, (_readRegister(page, address) & ~(((1 << (msb - lsb + 1)) - 1) << lsb)) | (value << lsb));
};

bool TLV320AIC3204::reset()
{
    bool result = _writeRegisterBit(0, TLV320AIC3204_REG_SOFTWARE_RESET, 0, true);
    if (result) delay(10);
    return result;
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
    // TODO!
};
