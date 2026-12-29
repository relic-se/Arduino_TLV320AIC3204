// SPDX-FileCopyrightText: Copyright (c) 2026 Cooper Dalrymple
//
// SPDX-License-Identifier: GPLv3

// Tests of the driver against a simulated register map. Runs on a computer, no hardware needed:
//
//   g++ -std=c++11 -Wall -Wextra -Imock -I../../src test.cpp ../../src/TLV320AIC3204.cpp -o test
//   ./test

#include <stdio.h>

#include <TLV320AIC3204.h>

TwoWire Wire;

void pinMode(int, int) {}
void delay(unsigned long) {}

void digitalWrite(int pin, int value)
{
    if (pin == MOCK_RESET_PIN && value == LOW) Wire.resetDevice();
}

static int failures = 0;
static int checks = 0;

#define CHECK(condition) \
    do { \
        checks++; \
        if (!(condition)) { \
            failures++; \
            printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, #condition); \
        } \
    } while (0)

#define CHECK_REG(page, address, expected) \
    do { \
        checks++; \
        if (Wire.registers[page][address] != (expected)) { \
            failures++; \
            printf("FAILED %s:%d: page %d register 0x%02X is 0x%02X, expected 0x%02X\n", __FILE__, __LINE__, page, address, Wire.registers[page][address], (unsigned int)(expected)); \
        } \
    } while (0)

static bool near(float a, float b) { return a - b < 0.01f && b - a < 0.01f; }

// Exposes the clock calculations of the driver
class TestCodec : public TLV320AIC3204
{

public:
    using TLV320AIC3204::TLV320AIC3204;
    using TLV320AIC3204::ClockConfig;

    static bool compute(tlv320aic3204_clock_source_t source, uint32_t param, uint32_t sampleRate, uint8_t bitDepth, ClockConfig &config)
    {
        return _computeClockConfig(source, param, sampleRate, bitDepth, config);
    }

};

// Checks a clock configuration against the limits of the datasheet, independently of the driver
static bool validClockConfig(tlv320aic3204_clock_source_t source, uint32_t param, uint32_t sampleRate, uint8_t bitDepth, const TestCodec::ClockConfig &c)
{
    uint64_t clkin;
    switch (source) {
        case TLV320AIC3204_CLOCK_BCLK: clkin = (uint64_t)sampleRate * (param ? param : bitDepth * 2); break;
        case TLV320AIC3204_CLOCK_MCLK: clkin = param; break;
        default: clkin = (uint64_t)param * sampleRate; break;
    }

    uint64_t codecClkin = clkin;
    if (source != TLV320AIC3204_CLOCK_MCLK_DIRECT) {
        if (!c.pll) return false;
        if (c.p < 1 || c.p > 8 || c.r < 1 || c.r > 4 || c.j < 1 || c.j > 63 || c.d > 9999) return false;
        if (clkin < 512000ULL * c.p || clkin > 20000000ULL * c.p) return false;
        if (c.d != 0 && clkin < 10000000ULL * c.p) return false;
        uint64_t numerator = clkin * c.r * (c.j * 10000ULL + c.d);
        uint64_t denominator = c.p * 10000ULL;
        if (numerator % denominator) return false;
        codecClkin = numerator / denominator;
        if (codecClkin < 80000000ULL || codecClkin > 103000000ULL) return false;
    } else {
        if (c.pll || clkin > 50000000ULL) return false;
    }

    if (c.ndac < 1 || c.ndac > 128 || c.mdac < 1 || c.mdac > 128 || c.nadc < 1 || c.nadc > 128 || c.madc < 1 || c.madc > 128) return false;
    if (c.dosr < 1 || c.dosr > 1024 || c.dosr % 8 || c.aosr != 128) return false;

    // The sample rate must be exact
    if (codecClkin != (uint64_t)sampleRate * c.ndac * c.mdac * c.dosr) return false;
    if (codecClkin != (uint64_t)sampleRate * c.nadc * c.madc * c.aosr) return false;

    uint64_t dacModClk = (uint64_t)sampleRate * c.dosr;
    if (dacModClk <= 2800000 || dacModClk >= 6200000) return false;
    if (codecClkin / c.ndac > 55296000 || codecClkin / c.nadc > 55296000) return false;

    // Resource classes of PRB_P1 (8) and PRB_R1 (6)
    if (c.mdac * c.dosr < 8 * 32 || c.madc * c.aosr < 6 * 32) return false;

    return true;
}

static void testBegin()
{
    printf("begin\n");

    // Software reset
    Wire = TwoWire();
    Wire.registers[1][0x09] = 0x3C;  // Left over state
    unsigned int resets = Wire.resets;
    TLV320AIC3204 codec;
    CHECK(!codec.isConnected());  // Not begun
    CHECK(codec.begin());
    CHECK(Wire.resets == resets + 1);
    CHECK_REG(1, 0x09, 0x00);

    // Power configuration
    CHECK_REG(1, 0x01, 0x08);
    CHECK_REG(1, 0x02, 0x01);
    CHECK_REG(1, 0x7B, 0x01);
    CHECK_REG(1, 0x47, 0x32);
    CHECK_REG(1, 0x0A, 0x0B);

    // Starts quiet
    CHECK_REG(0, 0x41, 0x81);
    CHECK_REG(0, 0x42, 0x81);
    CHECK_REG(0, 0x53, 0x68);
    CHECK_REG(0, 0x54, 0x68);
    CHECK(near(codec.getDACVolume(), -63.5f));
    CHECK(near(codec.getADCVolume(), -12.0f));

    // I2S, 16-bit, 44.1 kHz from BCLK
    CHECK_REG(0, 0x1B, 0x00);
    CHECK_REG(0, 0x04, 0x07);  // PLL_CLKIN = BCLK, CODEC_CLKIN = PLL
    CHECK_REG(0, 0x05, 0x91);  // PLL on, P = 1, R = 1
    CHECK_REG(0, 0x06, 60);
    CHECK_REG(0, 0x07, 0);
    CHECK_REG(0, 0x08, 0);
    CHECK_REG(0, 0x0B, 0x85);
    CHECK_REG(0, 0x0C, 0x83);
    CHECK_REG(0, 0x0D, 0x00);
    CHECK_REG(0, 0x0E, 0x80);
    CHECK_REG(0, 0x12, 0x85);
    CHECK_REG(0, 0x13, 0x83);
    CHECK_REG(0, 0x14, 0x80);
    CHECK(codec.getSampleRate() == 44100);
    CHECK(codec.getBitDepth() == 16);
    CHECK(codec.getAudioInterface() == TLV320AIC3204_AUDIO_INTERFACE_I2S);

    // Hardware reset is performed before probing the bus
    Wire = TwoWire();
    Wire.needsReset = true;
    TLV320AIC3204 hardware;
    CHECK(!hardware.begin());
    CHECK(hardware.begin(MOCK_RESET_PIN));

    // The page is selected again after a hardware reset
    CHECK(hardware.enableLineOutput());
    CHECK(Wire.page == 1);
    CHECK(hardware.reset());
    CHECK(Wire.page == 0);
    CHECK(hardware.enableLineOutput());
    CHECK_REG(1, 0x09, 0x0C);
    CHECK_REG(0, 0x09, 0x00);

    // Missing device
    Wire = TwoWire();
    Wire.connected = false;
    TLV320AIC3204 missing;
    CHECK(!missing.begin());
    CHECK(!missing.begin(MOCK_RESET_PIN));
    CHECK(!missing.enableDAC());
    CHECK(Wire.writes == 0);

    // Impossible sample rate for the clock source
    Wire = TwoWire();
    TLV320AIC3204 slow(8000);
    CHECK(!slow.begin());
    TLV320AIC3204 slowMain(8000);
    CHECK(slowMain.setClockMCLK());
    CHECK(slowMain.begin());
}

static void testClocking()
{
    printf("clocking\n");

    Wire = TwoWire();
    TLV320AIC3204 codec(48000, 16);
    CHECK(codec.setClockMCLK());
    CHECK(codec.getClockSource() == TLV320AIC3204_CLOCK_MCLK);
    CHECK(Wire.writes == 0);  // Nothing is written before begin
    CHECK(codec.begin());

    // 12 MHz * 7.1680 = 86.016 MHz
    CHECK_REG(0, 0x04, 0x03);  // PLL_CLKIN = MCLK, CODEC_CLKIN = PLL
    CHECK_REG(0, 0x05, 0x91);
    CHECK_REG(0, 0x06, 7);
    CHECK_REG(0, 0x07, 1680 >> 8);
    CHECK_REG(0, 0x08, 1680 & 0xFF);
    CHECK_REG(0, 0x0B, 0x87);
    CHECK_REG(0, 0x0C, 0x82);

    // Changing the sample rate keeps the DAC and ADC powered
    CHECK(codec.enableDAC());
    CHECK(codec.enableLeftADC());
    CHECK(codec.setSampleRate(8000));
    CHECK(codec.isLeftDACEnabled() && codec.isRightDACEnabled());
    CHECK(codec.isLeftADCEnabled() && !codec.isRightADCEnabled());
    CHECK_REG(0, 0x06, 8);
    CHECK_REG(0, 0x07, 1920 >> 8);
    CHECK_REG(0, 0x08, 1920 & 0xFF);
    CHECK_REG(0, 0x0D, 768 >> 8);
    CHECK_REG(0, 0x0E, 768 & 0xFF);
    CHECK_REG(0, 0x13, 0x8C);

    // Rejected requests change nothing
    unsigned int writes = Wire.writes;
    CHECK(!codec.setSampleRate(96000));
    CHECK(!codec.setSampleRate(4000));
    CHECK(!codec.setBitDepth(18));
    CHECK(!codec.setClockBCLK());  // 8000 * 32 is too slow for the PLL
    CHECK(!codec.setClockMCLKDirect(200));
    CHECK(codec.getSampleRate() == 8000);
    CHECK(codec.getClockSource() == TLV320AIC3204_CLOCK_MCLK);
    CHECK(Wire.writes == writes);

    // Unchanged clocks are not written again
    CHECK(codec.setSampleRate(8000));
    CHECK(Wire.writes == writes);

    // Bit depth
    CHECK(codec.setBitDepth(24));
    CHECK_REG(0, 0x1B, 0x20);
    CHECK(codec.setBitDepth(32));
    CHECK_REG(0, 0x1B, 0x30);
    CHECK(codec.getBitDepth() == 32);

    // BCLK at 64 times the sample rate is fast enough for 8000
    CHECK(codec.setClockBCLK());
    CHECK((Wire.registers[0][0x04] & 0x0F) == 0x07);
    CHECK(!codec.setBitDepth(16));
    CHECK(codec.getBitDepth() == 32);

    // Direct main clock leaves the PLL off
    CHECK(codec.setSampleRate(44100));
    CHECK(codec.setClockMCLKDirect(256));
    CHECK((Wire.registers[0][0x04] & 0x03) == 0x00);
    CHECK((Wire.registers[0][0x05] & 0x80) == 0x00);
    CHECK_REG(0, 0x0B, 0x81);
    CHECK_REG(0, 0x0C, 0x82);
    CHECK_REG(0, 0x0E, 0x80);
    CHECK_REG(0, 0x12, 0x81);
    CHECK_REG(0, 0x13, 0x82);

    // Every configuration the driver produces must be within the limits of the device
    static const uint32_t rates[] = { 8000, 11025, 12000, 16000, 22050, 24000, 32000, 44100, 48000 };
    struct Source {
        const char *name;
        tlv320aic3204_clock_source_t source;
        uint32_t param;
        uint8_t bitDepth;
    };
    static const Source sources[] = {
        { "BCLK x32", TLV320AIC3204_CLOCK_BCLK, 0, 16 },
        { "BCLK x40", TLV320AIC3204_CLOCK_BCLK, 0, 20 },
        { "BCLK x48", TLV320AIC3204_CLOCK_BCLK, 0, 24 },
        { "BCLK x64", TLV320AIC3204_CLOCK_BCLK, 0, 32 },
        { "BCLK x64 (16-bit)", TLV320AIC3204_CLOCK_BCLK, 64, 16 },
        { "MCLK 12 MHz", TLV320AIC3204_CLOCK_MCLK, 12000000, 16 },
        { "MCLK 12.288 MHz", TLV320AIC3204_CLOCK_MCLK, 12288000, 16 },
        { "MCLK 11.2896 MHz", TLV320AIC3204_CLOCK_MCLK, 11289600, 16 },
        { "MCLK 16 MHz", TLV320AIC3204_CLOCK_MCLK, 16000000, 16 },
        { "MCLK 24 MHz", TLV320AIC3204_CLOCK_MCLK, 24000000, 16 },
        { "MCLK direct x256", TLV320AIC3204_CLOCK_MCLK_DIRECT, 256, 16 },
        { "MCLK direct x384", TLV320AIC3204_CLOCK_MCLK_DIRECT, 384, 16 },
        { "MCLK direct x512", TLV320AIC3204_CLOCK_MCLK_DIRECT, 512, 16 },
        { "MCLK direct x768", TLV320AIC3204_CLOCK_MCLK_DIRECT, 768, 16 },
        { "MCLK direct x1024", TLV320AIC3204_CLOCK_MCLK_DIRECT, 1024, 16 }
    };

    for (const Source &s : sources) {
        printf("  %s\n", s.name);
        for (uint32_t rate : rates) {
            TestCodec::ClockConfig c;
            if (!TestCodec::compute(s.source, s.param, rate, s.bitDepth, c)) {
                printf("    %5u: not possible\n", (unsigned int)rate);
                continue;
            }
            printf("    %5u: P=%u R=%u J=%u D=%u NDAC=%u MDAC=%u DOSR=%u NADC=%u MADC=%u AOSR=%u%s\n",
                (unsigned int)rate, c.p, c.r, c.j, c.d, c.ndac, c.mdac, c.dosr, c.nadc, c.madc, c.aosr, c.pll ? "" : " (PLL off)");
            CHECK(validClockConfig(s.source, s.param, rate, s.bitDepth, c));
        }
    }

    // Rates which must and must not be possible
    TestCodec::ClockConfig c;
    static const uint32_t standard[] = { 8000, 11025, 16000, 22050, 32000, 44100, 48000 };
    for (uint32_t rate : standard) {
        CHECK(TestCodec::compute(TLV320AIC3204_CLOCK_BCLK, 0, rate, 16, c) == (rate >= 16000));
        CHECK(TestCodec::compute(TLV320AIC3204_CLOCK_BCLK, 0, rate, 24, c) == (rate >= 11025));
        CHECK(TestCodec::compute(TLV320AIC3204_CLOCK_BCLK, 0, rate, 32, c));
        CHECK(TestCodec::compute(TLV320AIC3204_CLOCK_MCLK, 12000000, rate, 16, c));
        CHECK(TestCodec::compute(TLV320AIC3204_CLOCK_MCLK_DIRECT, 256, rate, 16, c) == (rate >= 11025));
    }
    CHECK(TestCodec::compute(TLV320AIC3204_CLOCK_MCLK, 12288000, 48000, 16, c));
    CHECK(TestCodec::compute(TLV320AIC3204_CLOCK_MCLK, 11289600, 44100, 16, c));
    CHECK(!TestCodec::compute(TLV320AIC3204_CLOCK_MCLK, 100000, 44100, 16, c));
    CHECK(!TestCodec::compute(TLV320AIC3204_CLOCK_MCLK_DIRECT, 0, 44100, 16, c));
}

static void testVolumes()
{
    printf("volumes\n");

    Wire = TwoWire();
    TLV320AIC3204 codec;
    CHECK(codec.begin());

    // Two's complement DAC volume in 0.5 dB steps
    CHECK(codec.setLeftDACVolume(0.0f));
    CHECK_REG(0, 0x41, 0x00);
    CHECK(codec.setLeftDACVolume(-0.5f));
    CHECK_REG(0, 0x41, 0xFF);
    CHECK(near(codec.getLeftDACVolume(), -0.5f));
    CHECK(codec.setRightDACVolume(-63.5f));
    CHECK_REG(0, 0x42, 0x81);
    CHECK(near(codec.getRightDACVolume(), -63.5f));
    CHECK(codec.setDACVolume(24.0f));
    CHECK_REG(0, 0x41, 0x30);
    CHECK_REG(0, 0x42, 0x30);
    CHECK(codec.setDACVolume(100.0f));
    CHECK_REG(0, 0x41, 0x30);
    CHECK(codec.setDACVolume(-100.0f));
    CHECK_REG(0, 0x42, 0x81);
    CHECK(codec.setDACVolume(-6.0f));
    CHECK(near(codec.getDACVolume(), -6.0f));

    // 7-bit ADC volume
    CHECK(codec.setLeftADCVolume(-12.0f));
    CHECK_REG(0, 0x53, 0x68);
    CHECK(codec.setRightADCVolume(20.0f));
    CHECK_REG(0, 0x54, 0x28);
    CHECK(near(codec.getLeftADCVolume(), -12.0f));
    CHECK(near(codec.getRightADCVolume(), 20.0f));
    CHECK(near(codec.getADCVolume(), 4.0f));

    // 6-bit output gains share their register with the mute setting
    CHECK(codec.isHeadphoneOutputMuted());
    CHECK(codec.setLeftHeadphoneOutputGain(-6));
    CHECK_REG(1, 0x10, 0x7A);
    CHECK(codec.getLeftHeadphoneOutputGain() == -6);
    CHECK(codec.disableHeadphoneOutputMute());
    CHECK_REG(1, 0x10, 0x3A);
    CHECK(!codec.isLeftHeadphoneOutputMuted());
    CHECK(codec.setHeadphoneOutputGain(29));
    CHECK_REG(1, 0x10, 0x1D);
    CHECK_REG(1, 0x11, 0x1D);
    CHECK(codec.setHeadphoneOutputGain(50));
    CHECK(codec.getRightHeadphoneOutputGain() == 29);
    CHECK(codec.setLineOutputGain(-1));
    CHECK_REG(1, 0x12, 0x7F);
    CHECK_REG(1, 0x13, 0x7F);
    CHECK(near(codec.getLineOutputGain(), -1.0f));

    // IN1 to headphone output volume
    CHECK(codec.setLeftInput1toLeftHeadphoneOutputVolume(0.0f));
    CHECK_REG(1, 0x16, 0);
    CHECK(codec.setLeftInput1toLeftHeadphoneOutputVolume(-0.5f));
    CHECK_REG(1, 0x16, 1);
    CHECK(near(codec.getLeftInput1toLeftHeadphoneOutputVolume(), -0.5f));
    CHECK(codec.setLeftInput1toLeftHeadphoneOutputVolume(-30.1f));
    CHECK_REG(1, 0x16, 60);
    CHECK(codec.setLeftInput1toLeftHeadphoneOutputVolume(-72.3f));
    CHECK_REG(1, 0x16, 116);
    CHECK(near(codec.getLeftInput1toLeftHeadphoneOutputVolume(), -72.3f));
    CHECK(codec.setInput1toHeadphoneOutputVolume(-80.0f));
    CHECK_REG(1, 0x16, 117);
    CHECK_REG(1, 0x17, 117);
    CHECK(near(codec.getInput1toHeadphoneOutputVolume(), TLV320AIC3204_VOLUME_MUTED));
    CHECK(codec.setInput1toHeadphoneOutputVolume(TLV320AIC3204_VOLUME_MUTED));
    CHECK_REG(1, 0x17, 117);
    CHECK(codec.setInput1toHeadphoneOutputVolume(6.0f));
    CHECK_REG(1, 0x17, 0);

    // Input passthrough volume
    CHECK(codec.setLeftInputPassthroughVolume(-0.4f));
    CHECK_REG(1, 0x18, 1);
    CHECK(codec.setLeftInputPassthroughVolume(-30.1f));
    CHECK_REG(1, 0x18, 39);
    CHECK(near(codec.getLeftInputPassthroughVolume(), -30.1f));
    CHECK(codec.setRightInputPassthroughVolume(-31.0f));
    CHECK_REG(1, 0x19, 40);
    CHECK(near(codec.getRightInputPassthroughVolume(), TLV320AIC3204_VOLUME_MUTED));

    // Input gain
    CHECK(codec.setLeftInputGain(6.0f));
    CHECK_REG(1, 0x3B, 12);
    CHECK(near(codec.getLeftInputGain(), 6.0f));
    CHECK(codec.setRightInputGain(60.0f));
    CHECK_REG(1, 0x3C, 95);
    CHECK(near(codec.getRightInputGain(), 47.5f));
    CHECK(codec.setInputGain(0.0f));
    CHECK_REG(1, 0x3B, 0x80);
    CHECK(near(codec.getInputGain(), 0.0f));
}

static void testRouting()
{
    printf("routing\n");

    Wire = TwoWire();
    TLV320AIC3204 codec;
    CHECK(codec.begin());

    // DAC
    CHECK(codec.isDACMuted());
    CHECK(codec.enableDAC());
    CHECK_REG(0, 0x3F, 0xD4);
    CHECK(codec.disableLeftDAC());
    CHECK(codec.isDACEnabled() && !codec.isLeftDACEnabled() && codec.isRightDACEnabled());
    CHECK(codec.setDACPath(TLV320AIC3204_DAC_PATH_MIXED));
    CHECK_REG(0, 0x3F, 0x7C);
    CHECK(codec.setLeftDACPath(TLV320AIC3204_DAC_PATH_SWAPPED));
    CHECK(codec.getLeftDACPath() == TLV320AIC3204_DAC_PATH_SWAPPED);
    CHECK(codec.getRightDACPath() == TLV320AIC3204_DAC_PATH_MIXED);
    CHECK(codec.disableDACMute());
    CHECK_REG(0, 0x40, 0x00);
    CHECK(codec.enableRightDACMute());
    CHECK(codec.isDACMuted() && !codec.isLeftDACMuted());
    CHECK(codec.setDACProcessingBlock(25));
    CHECK(!codec.setDACProcessingBlock(26));
    CHECK(codec.getDACProcessingBlock() == 25);
    CHECK(codec.enableDACLoopback() && codec.isDACLoopbackEnabled());
    CHECK_REG(0, 0x1D, 0x20);

    // ADC
    CHECK(codec.isADCMuted());
    CHECK(codec.enableADC());
    CHECK_REG(0, 0x51, 0xC0);
    CHECK(codec.disableADCMute());
    CHECK_REG(0, 0x52, 0x00);
    CHECK(codec.enableLeftADCMute());
    CHECK_REG(0, 0x52, 0x80);
    CHECK(!codec.setADCProcessingBlock(0));
    CHECK(codec.enableADCLoopback() && codec.isADCLoopbackEnabled());
    CHECK_REG(0, 0x1D, 0x30);

    // Outputs
    CHECK(codec.enableDACtoHeadphoneOutput());
    CHECK(codec.enableInput1toHeadphoneOutput());
    CHECK(codec.enableLeftInputtoLeftHeadphoneOutput());
    CHECK_REG(1, 0x0C, 0x0E);
    CHECK_REG(1, 0x0D, 0x0C);
    CHECK(codec.isInputtoHeadphoneOutputEnabled() && !codec.isRightInputtoRightHeadphoneOutputEnabled());
    CHECK(codec.enableDACtoLineOutput());
    CHECK(codec.enableInputtoLineOutput());
    CHECK(codec.disableLeftDACtoLeftLineOutput());
    CHECK_REG(1, 0x0E, 0x02);
    CHECK_REG(1, 0x0F, 0x0A);
    CHECK(codec.isDACtoLineOutputEnabled() && !codec.isLeftDACtoLeftLineOutputEnabled());
    CHECK(codec.enableHeadphoneOutput());
    CHECK(codec.enableLineOutput());
    CHECK(codec.enableInputPassthrough());
    CHECK_REG(1, 0x09, 0x3F);
    CHECK(codec.disableRightLineOutput());
    CHECK(codec.disableLeftInputPassthrough());
    CHECK_REG(1, 0x09, 0x39);
    CHECK(codec.isLineOutputEnabled() && !codec.isRightLineOutputEnabled());
    CHECK(codec.disableLineOutputMute());
    CHECK_REG(1, 0x12, 0x00);
    CHECK(!codec.isLineOutputMuted());

    // MICBIAS
    CHECK(codec.enableMicBias());
    CHECK(codec.setMicBiasMode(TLV320AIC3204_MICBIAS_MODE_2V5));
    CHECK(codec.setMicBiasSource(TLV320AIC3204_SOURCE_LDOIN));
    CHECK_REG(1, 0x33, 0x68);
    CHECK(codec.isMicBiasEnabled());
    CHECK(codec.getMicBiasMode() == TLV320AIC3204_MICBIAS_MODE_2V5);
    CHECK(codec.getMicBiasSource() == TLV320AIC3204_SOURCE_LDOIN);
    CHECK(codec.setMicBiasSourceAVDD());
    CHECK_REG(1, 0x33, 0x60);
}

static void testInputs()
{
    printf("inputs\n");

    Wire = TwoWire();
    TLV320AIC3204 codec;
    CHECK(codec.begin());

    // Unbalanced IN1 on both channels
    CHECK(codec.connectInput(TLV320AIC3204_INPUT_1, TLV320AIC3204_IMPEDANCE_20K));
    CHECK_REG(1, 0x34, 0x80);  // IN1L to left positive
    CHECK_REG(1, 0x36, 0x80);  // Common mode to left negative
    CHECK_REG(1, 0x37, 0x80);  // IN1R to right positive
    CHECK_REG(1, 0x39, 0x80);  // Common mode to right negative
    CHECK_REG(1, 0x3A, 0x3C);  // IN2 and IN3 are floating

    // Connecting replaces the previous input
    CHECK(codec.connectLeftInput(TLV320AIC3204_INPUT_3));
    CHECK_REG(1, 0x34, 0x04);
    CHECK_REG(1, 0x36, 0x40);
    CHECK_REG(1, 0x3A, 0xB4);  // IN1L, IN2L, IN2R and IN3R are floating

    // Balanced
    CHECK(codec.connectLeftInput(TLV320AIC3204_INPUT_2, TLV320AIC3204_IMPEDANCE_10K, true));
    CHECK_REG(1, 0x34, 0x10);  // IN2L to left positive
    CHECK_REG(1, 0x36, 0x10);  // IN2R to left negative
    CHECK(codec.connectRightInput(TLV320AIC3204_INPUT_1, TLV320AIC3204_IMPEDANCE_40K, true));
    CHECK_REG(1, 0x37, 0xC0);  // IN1R to right positive
    CHECK_REG(1, 0x39, 0x30);  // IN1L to right negative
    CHECK_REG(1, 0x3A, 0x0C);  // IN3 is floating
    CHECK(codec.connectRightInput(TLV320AIC3204_INPUT_3, TLV320AIC3204_IMPEDANCE_10K, true));
    CHECK_REG(1, 0x37, 0x04);  // IN3R to right positive
    CHECK_REG(1, 0x39, 0x04);  // IN3L to right negative
    CHECK(codec.connectLeftInput(TLV320AIC3204_INPUT_3, TLV320AIC3204_IMPEDANCE_10K, true));
    CHECK_REG(1, 0x34, 0x04);  // IN3L to left positive
    CHECK_REG(1, 0x36, 0x04);  // IN3R to left negative

    // Unsupported
    CHECK(!codec.connectLeftInput(TLV320AIC3204_INPUT_1, TLV320AIC3204_IMPEDANCE_10K, true));
    CHECK(!codec.connectRightInput(TLV320AIC3204_INPUT_2, TLV320AIC3204_IMPEDANCE_10K, true));
    CHECK(!codec.connectLeftInput((tlv320aic3204_input_t)3));
    CHECK(!codec.connectLeftInput(TLV320AIC3204_INPUT_1, (tlv320aic3204_impedance_t)0));
    CHECK_REG(1, 0x34, 0x04);

    CHECK(codec.disconnectLeftInput());
    CHECK_REG(1, 0x34, 0x00);
    CHECK_REG(1, 0x37, 0x04);
    CHECK(codec.disconnectInput());
    CHECK_REG(1, 0x37, 0x00);
    CHECK_REG(1, 0x3A, 0xFC);
}

// The number of bit clocks per sample generated in master mode, from the registers
static uint32_t masterBitClockRatio()
{
    uint8_t divider = Wire.registers[0][0x1E];
    if (!(divider & 0x80)) return 0;  // BCLK divider powered down
    uint32_t n = divider & 0x7F ? divider & 0x7F : 128;
    uint32_t mdac = Wire.registers[0][0x0C] & 0x7F ? Wire.registers[0][0x0C] & 0x7F : 128;
    uint32_t dosr = ((Wire.registers[0][0x0D] & 0x03) << 8) | Wire.registers[0][0x0E];
    if (!dosr) dosr = 1024;

    uint32_t clkin;
    switch (Wire.registers[0][0x1D] & 0x03) {
        case 0b00: clkin = mdac * dosr; break;  // DAC_CLK
        case 0b01: clkin = dosr; break;         // DAC_MOD_CLK
        default: return 0;
    }
    return clkin % n ? 0 : clkin / n;
}

static void testMasterMode()
{
    printf("master mode\n");

    Wire = TwoWire();
    TLV320AIC3204 codec(48000, 16);

    // The codec can not generate the bit clock it is clocked from
    CHECK(!codec.enableMasterMode());
    CHECK(!codec.isMasterModeEnabled());

    CHECK(codec.setClockMCLK());
    CHECK(codec.enableMasterMode());
    CHECK(codec.isMasterModeEnabled());
    CHECK(Wire.writes == 0);  // Nothing is written before begin
    CHECK(codec.begin());

    CHECK((Wire.registers[0][0x1B] & 0x0C) == 0x0C);  // BCLK and WCLK are outputs
    CHECK(masterBitClockRatio() == 32);

    // The bit clock follows the bit depth
    CHECK(codec.setBitDepth(32));
    CHECK((Wire.registers[0][0x1B] & 0x3C) == 0x3C);
    CHECK(masterBitClockRatio() == 64);

    // 48 bit clocks per frame can not be divided down from this configuration, 64 always can
    CHECK(!codec.setBitDepth(24));
    CHECK(codec.getBitDepth() == 32);
    CHECK(masterBitClockRatio() == 64);
    CHECK(codec.enableMasterMode(64));
    CHECK(codec.setBitDepth(24));
    CHECK((Wire.registers[0][0x1B] & 0x3C) == 0x2C);
    CHECK(masterBitClockRatio() == 64);
    CHECK(codec.setBitDepth(16));  // 16-bit samples in 32-bit slots
    CHECK(masterBitClockRatio() == 64);

    // A frame has to hold both samples
    CHECK(codec.setBitDepth(24));
    CHECK(!codec.enableMasterMode(32));
    CHECK(masterBitClockRatio() == 64);
    CHECK(codec.setBitDepth(16));
    CHECK(codec.enableMasterMode());
    CHECK(masterBitClockRatio() == 32);
    CHECK(codec.setSampleRate(44100));
    CHECK(masterBitClockRatio() == 32);

    // The clock source can not be changed to the bit clock while it is generated
    CHECK(!codec.setClockBCLK());
    CHECK(codec.getClockSource() == TLV320AIC3204_CLOCK_MCLK);
    CHECK(codec.isMasterModeEnabled());
    CHECK((Wire.registers[0][0x1B] & 0x0C) == 0x0C);

    // The other settings of the registers are kept
    CHECK(codec.enableADCLoopback());
    CHECK(codec.setSampleRate(48000));
    CHECK(codec.isADCLoopbackEnabled());
    CHECK(codec.getAudioInterface() == TLV320AIC3204_AUDIO_INTERFACE_I2S);
    CHECK(masterBitClockRatio() == 32);

    CHECK(codec.disableMasterMode());
    CHECK(!codec.isMasterModeEnabled());
    CHECK((Wire.registers[0][0x1B] & 0x0C) == 0x00);  // BCLK and WCLK are inputs
    CHECK_REG(0, 0x1E, 0x01);                         // BCLK divider powered down
    CHECK(codec.isADCLoopbackEnabled());
    CHECK(codec.setClockBCLK());

    // Without the PLL, and across a reset
    Wire = TwoWire();
    TLV320AIC3204 direct(48000, 16);
    CHECK(direct.setClockMCLKDirect(256));
    CHECK(direct.begin());
    CHECK((Wire.registers[0][0x1B] & 0x0C) == 0x00);
    CHECK(direct.enableMasterMode());
    CHECK((Wire.registers[0][0x1B] & 0x0C) == 0x0C);
    CHECK(masterBitClockRatio() == 32);
    CHECK(direct.reset());
    CHECK((Wire.registers[0][0x1B] & 0x0C) == 0x00);
    CHECK(direct.begin());
    CHECK(direct.isMasterModeEnabled());
    CHECK((Wire.registers[0][0x1B] & 0x0C) == 0x0C);
    CHECK(masterBitClockRatio() == 32);
}

int main()
{
    testBegin();
    testClocking();
    testMasterMode();
    testVolumes();
    testRouting();
    testInputs();

    printf("%d checks, %d failed\n", checks, failures);
    return failures ? 1 : 0;
}
