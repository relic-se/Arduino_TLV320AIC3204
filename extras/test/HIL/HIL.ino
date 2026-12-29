// SPDX-FileCopyrightText: Copyright (c) 2026 Cooper Dalrymple
//
// SPDX-License-Identifier: GPLv3

// Hardware-in-the-loop test of the library on a μChameleon (https://github.com/relic-se/uChameleon_Hardware)
// with a Raspberry Pi Pico (1 or 2) and the arduino-pico core.
//
// Setup:
// 1. Patch the output jack of the pedal to its input jack with an instrument cable.
// 2. Upload this sketch and open the serial monitor. The test starts once the monitor is open and
//    runs again when anything is sent to the device.
//
// The checks are in four groups:
// - Registers: every setting is written to the codec and read back.
// - Clocking: the codec powers up and passes a clean tone with each clock source and sample rate.
// - Master: the codec generates the clocks of the I2S bus from a 15 MHz main clock, passes a clean
//   tone and runs at the sample rate requested.
// - Levels: a tone is played through the DAC and recorded through the ADC while each volume
//   control in the path is changed, and the change of the recorded level is measured.
//
// Each check prints a line starting with [PASS] or [FAIL] and the run ends with a line starting
// with HIL-END which reports the number of failed checks.

// I2C Configuration:
// RST <- GPIO4
// SDA0 <-> GPIO20
// SCL0 <- GPIO21

// I2S Configuration:
// MCLK <- GPIO5
// BCLK <- GPIO6
// LRCLK <- GPIO7  # LRCLK = BCLK + 1
// DIN <- GPIO8
// DOUT -> GPIO9

// True Bypass Relay <- GPIO10

#include <I2S.h>
#include <Wire.h>
#include <hardware/pio.h>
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

#define MCLK_MULTIPLIER 256

#define MASTER_MCLK         15000000UL  // Hz, main clock given to the codec in master mode
#define MASTER_SYSTEM_CLOCK 150000000UL // Hz, a multiple of the main clock
#define RATE_TOLERANCE      0.002       // of the sample rate

// Signal
#define TONE_FREQUENCY 1000 // Hz, rounded to a whole number of cycles in the table
#define TONE_AMPLITUDE 0.25 // of full scale
#define TABLE_SIZE     400  // samples
#define DAC_VOLUME     -6.0 // dB

// Limits
#define LEVEL_MIN       -50.0 // dBFS, the recorded tone must be at least this loud
#define THD_N_MAX       -40.0 // dB, everything in the recording that is not the tone
#define STEP_TOLERANCE  1.0   // dB, error allowed in the change of level of a volume control
#define MUTE_MIN        40.0  // dB, a muted control must lower the tone by at least this much

// Status flags
#define REG_ADC_FLAGS 36 // Page 0, bit 6: left ADC powered
#define REG_DAC_FLAGS 37 // Page 0, bit 7: left DAC powered

// Gives access to the registers of the device
class TestCodec : public TLV320AIC3204
{

public:
    using TLV320AIC3204::TLV320AIC3204;

    int readRegister(uint8_t page, uint8_t address)
    {
        uint8_t value;
        return _readRegister(page, address, value) ? value : -1;
    }

};

struct ClockTest {
    const char *name;
    tlv320aic3204_clock_source_t source;
    uint32_t sampleRate;
    uint8_t bitDepth;
    bool master; // Whether the codec generates the bit clock and word clock
};

const ClockTest clockTests[] = {
    { "BCLK 16-bit 48000", TLV320AIC3204_CLOCK_BCLK, 48000, 16 },
    { "BCLK 16-bit 44100", TLV320AIC3204_CLOCK_BCLK, 44100, 16 },
    { "BCLK 16-bit 16000", TLV320AIC3204_CLOCK_BCLK, 16000, 16 },
    { "BCLK 32-bit 48000", TLV320AIC3204_CLOCK_BCLK, 48000, 32 },
    { "BCLK 32-bit 8000", TLV320AIC3204_CLOCK_BCLK, 8000, 32 },
    { "MCLK direct 48000", TLV320AIC3204_CLOCK_MCLK_DIRECT, 48000, 16 },
    { "MCLK direct 44100", TLV320AIC3204_CLOCK_MCLK_DIRECT, 44100, 16 },
    { "MCLK direct 16000", TLV320AIC3204_CLOCK_MCLK_DIRECT, 16000, 16 },
    { "MCLK PLL 48000", TLV320AIC3204_CLOCK_MCLK, 48000, 16 },
    { "MCLK PLL 44100", TLV320AIC3204_CLOCK_MCLK, 44100, 16 },
    { "MCLK PLL 8000", TLV320AIC3204_CLOCK_MCLK, 8000, 16 }
};

// Configurations in which the codec generates the clocks of the bus from a fixed main clock.
// Samples of more than 16 bits are sent in 32-bit slots.
const ClockTest masterTests[] = {
    { "master 16-bit 48000", TLV320AIC3204_CLOCK_MCLK, 48000, 16, true },
    { "master 16-bit 44100", TLV320AIC3204_CLOCK_MCLK, 44100, 16, true },
    { "master 24-bit 48000", TLV320AIC3204_CLOCK_MCLK, 48000, 24, true },
    { "master 24-bit 44100", TLV320AIC3204_CLOCK_MCLK, 44100, 24, true }
};

// The configuration used to test the volume controls
const ClockTest levelTest = { "BCLK 16-bit 48000", TLV320AIC3204_CLOCK_BCLK, 48000, 16 };

struct Measurement {
    float level; // dBFS, level of the recorded tone
    float thdN;  // dB, everything else in the recording relative to the tone
};

I2S i2s(INPUT_PULLUP); // INPUT_PULLUP = Bidirectional
bool i2sRunning = false;

// State machine which follows the clocks of the codec in master mode
PIO masterPio;
uint masterSm, masterOffset;
uint16_t masterInstructions[32];
bool masterWideSlots = false; // Whether the channels are in 32-bit slots rather than 16-bit
pio_program_t masterProgram;
bool masterRunning = false;
float masterSampleRate = 0; // Hz, measured during the last recording

int16_t sineTable[TABLE_SIZE];
int16_t cosineTable[TABLE_SIZE];

int passed = 0;
int failed = 0;

void check(const char *group, const char *name, bool ok, const String &detail = "")
{
    if (ok) passed++;
    else failed++;
    Serial.print(ok ? "[PASS] " : "[FAIL] ");
    Serial.print(group);
    Serial.print(": ");
    Serial.print(name);
    if (detail.length()) {
        Serial.print(" (");
        Serial.print(detail);
        Serial.print(")");
    }
    Serial.println();
}

bool isNear(float a, float b, float tolerance = 0.01)
{
    return fabs(a - b) <= tolerance;
}

// Registers

void testRegisters()
{
    const char *group = "registers";
    TestCodec codec;

    // Reset
    check(group, "begin with hardware reset", codec.begin(RESET_PIN));
    codec.enableLineOutput();
    check(group, "hardware reset restores defaults", codec.reset() && !codec.isLineOutputEnabled());
    check(group, "begin with software reset", codec.begin());
    codec.enableLineOutput();
    check(group, "software reset restores defaults", codec.reset() && !codec.isLineOutputEnabled());
    check(group, "begin after reset", codec.begin(RESET_PIN));

    // Defaults set by begin
    check(group, "DAC volume starts at -63.5 dB", isNear(codec.getDACVolume(), -63.5), String(codec.getDACVolume()));
    check(group, "ADC volume starts at -12 dB", isNear(codec.getADCVolume(), -12.0), String(codec.getADCVolume()));
    check(group, "DAC starts muted", codec.isLeftDACMuted() && codec.isRightDACMuted());
    check(group, "ADC starts muted", codec.isLeftADCMuted() && codec.isRightADCMuted());
    check(group, "audio interface", codec.getAudioInterface() == TLV320AIC3204_AUDIO_INTERFACE_I2S);
    check(group, "PLL powered", (codec.readRegister(0, 0x05) & 0x80) != 0);

    // Volumes
    const float dacVolumes[] = { -63.5, -30.0, -0.5, 0.0, 0.5, 24.0 };
    for (float value : dacVolumes) {
        codec.setLeftDACVolume(value);
        codec.setRightDACVolume(-value / 4);
        check(group, "DAC volume", isNear(codec.getLeftDACVolume(), value) && isNear(codec.getRightDACVolume(), -value / 4, 0.26), String(value));
    }
    check(group, "DAC volume is two's complement", codec.setDACVolume(-0.5) && codec.readRegister(0, 0x41) == 0xFF);

    const float adcVolumes[] = { -12.0, -0.5, 0.0, 20.0 };
    for (float value : adcVolumes) {
        codec.setADCVolume(value);
        check(group, "ADC volume", isNear(codec.getLeftADCVolume(), value) && isNear(codec.getRightADCVolume(), value), String(value));
    }

    const int8_t gains[] = { -6, -1, 0, 29 };
    for (int8_t value : gains) {
        codec.setHeadphoneOutputGain(value);
        codec.setLineOutputGain(value);
        check(group, "output gain",
            codec.getLeftHeadphoneOutputGain() == value && codec.getRightHeadphoneOutputGain() == value
            && codec.getLeftLineOutputGain() == value && codec.getRightLineOutputGain() == value,
            String(value));
    }
    check(group, "output gain keeps mute", codec.isHeadphoneOutputMuted() && codec.isLineOutputMuted());

    const float inputGains[] = { 0.0, 0.5, 6.0, 47.5 };
    for (float value : inputGains) {
        codec.setInputGain(value);
        check(group, "input gain", isNear(codec.getLeftInputGain(), value) && isNear(codec.getRightInputGain(), value), String(value));
    }

    const float passthroughVolumes[] = { 0.0, -0.4, -12.0, -30.1 };
    for (float value : passthroughVolumes) {
        codec.setInputPassthroughVolume(value);
        check(group, "input passthrough volume", isNear(codec.getLeftInputPassthroughVolume(), value) && isNear(codec.getRightInputPassthroughVolume(), value), String(value));
    }
    codec.setInputPassthroughVolume(-40.0);
    check(group, "input passthrough volume mutes", isNear(codec.getInputPassthroughVolume(), TLV320AIC3204_VOLUME_MUTED) && codec.readRegister(1, 0x18) == 40);

    const float input1Volumes[] = { 0.0, -0.5, -30.1, -72.3 };
    for (float value : input1Volumes) {
        codec.setInput1toHeadphoneOutputVolume(value);
        check(group, "input 1 to headphone volume", isNear(codec.getLeftInput1toLeftHeadphoneOutputVolume(), value) && isNear(codec.getRightInput1toRightHeadphoneOutputVolume(), value), String(value));
    }
    codec.setInput1toHeadphoneOutputVolume(-80.0);
    check(group, "input 1 to headphone volume mutes", isNear(codec.getInput1toHeadphoneOutputVolume(), TLV320AIC3204_VOLUME_MUTED) && codec.readRegister(1, 0x16) == 117);

    // Switches
    check(group, "DAC enable", codec.enableLeftDAC() && codec.isLeftDACEnabled() && !codec.isRightDACEnabled());
    check(group, "DAC disable", codec.enableDAC() && codec.disableLeftDAC() && !codec.isLeftDACEnabled() && codec.isRightDACEnabled());
    codec.disableDAC();
    check(group, "DAC mute", codec.disableDACMute() && !codec.isDACMuted() && codec.enableRightDACMute() && codec.isRightDACMuted() && !codec.isLeftDACMuted());
    check(group, "DAC path", codec.setLeftDACPath(TLV320AIC3204_DAC_PATH_MIXED) && codec.setRightDACPath(TLV320AIC3204_DAC_PATH_SWAPPED)
        && codec.getLeftDACPath() == TLV320AIC3204_DAC_PATH_MIXED && codec.getRightDACPath() == TLV320AIC3204_DAC_PATH_SWAPPED);
    codec.setDACPath(TLV320AIC3204_DAC_PATH_NORMAL);
    check(group, "ADC mute", codec.disableADCMute() && !codec.isADCMuted() && codec.enableLeftADCMute() && codec.isLeftADCMuted() && !codec.isRightADCMuted());
    check(group, "loopback", codec.enableDACLoopback() && codec.isDACLoopbackEnabled() && !codec.isADCLoopbackEnabled()
        && codec.disableDACLoopback() && codec.enableADCLoopback() && codec.isADCLoopbackEnabled() && !codec.isDACLoopbackEnabled());
    codec.disableADCLoopback();
    check(group, "processing blocks", codec.setDACProcessingBlock(2) && codec.getDACProcessingBlock() == 2 && codec.setADCProcessingBlock(2) && codec.getADCProcessingBlock() == 2);
    codec.setDACProcessingBlock(1);
    codec.setADCProcessingBlock(1);

    check(group, "headphone routing",
        codec.enableDACtoHeadphoneOutput() && codec.enableLeftInputtoLeftHeadphoneOutput() && codec.enableRightInput1toRightHeadphoneOutput()
        && codec.readRegister(1, 0x0C) == 0x0A && codec.readRegister(1, 0x0D) == 0x0C);
    codec.disableDACtoHeadphoneOutput();
    codec.disableInputtoHeadphoneOutput();
    codec.disableInput1toHeadphoneOutput();
    check(group, "line routing",
        codec.enableLeftDACtoLeftLineOutput() && codec.enableRightInputtoRightLineOutput()
        && codec.readRegister(1, 0x0E) == 0x08 && codec.readRegister(1, 0x0F) == 0x02);
    codec.disableDACtoLineOutput();
    codec.disableInputtoLineOutput();
    check(group, "output power", codec.enableLeftLineOutput() && codec.enableRightInputPassthrough() && codec.readRegister(1, 0x09) == 0x09
        && codec.isLineOutputEnabled() && !codec.isRightLineOutputEnabled() && !codec.isHeadphoneOutputEnabled());
    codec.disableLineOutput();
    codec.disableInputPassthrough();

    check(group, "MICBIAS", codec.setMicBiasMode(TLV320AIC3204_MICBIAS_MODE_2V5) && codec.setMicBiasSource(TLV320AIC3204_SOURCE_LDOIN)
        && codec.getMicBiasMode() == TLV320AIC3204_MICBIAS_MODE_2V5 && codec.getMicBiasSource() == TLV320AIC3204_SOURCE_LDOIN && !codec.isMicBiasEnabled());
    codec.setMicBiasMode(TLV320AIC3204_MICBIAS_MODE_1V25);
    codec.setMicBiasSourceAVDD();

    // Inputs
    check(group, "unbalanced input", codec.connectInput(TLV320AIC3204_INPUT_1, TLV320AIC3204_IMPEDANCE_20K)
        && codec.readRegister(1, 0x34) == 0x80 && codec.readRegister(1, 0x36) == 0x80
        && codec.readRegister(1, 0x37) == 0x80 && codec.readRegister(1, 0x39) == 0x80
        && codec.readRegister(1, 0x3A) == 0x3C);
    check(group, "balanced input", codec.connectLeftInput(TLV320AIC3204_INPUT_2, TLV320AIC3204_IMPEDANCE_40K, true)
        && codec.readRegister(1, 0x34) == 0x30 && codec.readRegister(1, 0x36) == 0x30);
    check(group, "unsupported balanced input", !codec.connectLeftInput(TLV320AIC3204_INPUT_1, TLV320AIC3204_IMPEDANCE_10K, true)
        && !codec.connectRightInput(TLV320AIC3204_INPUT_2, TLV320AIC3204_IMPEDANCE_10K, true));
    check(group, "disconnect input", codec.disconnectInput() && codec.readRegister(1, 0x34) == 0x00 && codec.readRegister(1, 0x3A) == 0xFC);

    // Requests which are not possible
    check(group, "rejects sample rate above 48000", !codec.setSampleRate(96000) && codec.getSampleRate() == 44100);
    check(group, "rejects bit depth of 18", !codec.setBitDepth(18) && codec.getBitDepth() == 16);
    TestCodec slow(8000, 16);
    check(group, "rejects 8000 from a 16-bit BCLK", !slow.begin(RESET_PIN));
}

// Audio

void buildTables(uint32_t sampleRate)
{
    int cycles = (int)((float)TONE_FREQUENCY * TABLE_SIZE / sampleRate + 0.5);
    if (cycles < 1) cycles = 1;
    for (int i = 0; i < TABLE_SIZE; i++) {
        double phase = TWO_PI * cycles * i / TABLE_SIZE;
        sineTable[i] = (int16_t)(sin(phase) * 32767);
        cosineTable[i] = (int16_t)(cos(phase) * 32767);
    }
}

// System clocks (kHz) that divide down to both clocks with an error of 0.1% in the sample rate
uint32_t systemClockFor(uint32_t sampleRate)
{
    return sampleRate % 11025 ? 147600 : 135600;
}

// Whether the main clock stays at exactly MCLK_MULTIPLIER times the sample rate once the I2S
// library has rounded its dividers down
bool clocksAligned(uint32_t systemClock, const ClockTest &test)
{
    uint32_t bitClockDivider = systemClock / (test.sampleRate * test.bitDepth * 2 * 4);
    uint32_t mainClockDivider = systemClock / (test.sampleRate * MCLK_MULTIPLIER * 2);
    return bitClockDivider * test.bitDepth * 2 * 4 == mainClockDivider * MCLK_MULTIPLIER * 2;
}

bool startBus(const ClockTest &test)
{
    if (i2sRunning) i2s.end();
    i2sRunning = false;

    // The I2S library rounds its clock dividers down, so the system clock has to be a multiple of
    // the bit clock and of the main clock or the two drift apart. `I2S::setSysClk()` does not
    // guarantee this for the main clock.
    uint32_t systemClock = systemClockFor(test.sampleRate);
    if (!clocksAligned(systemClock * 1000UL, test)) return false;
    if (!set_sys_clock_khz(systemClock, false)) return false;
    i2s.setBCLK(I2S_BCLK_PIN); // NOTE: LRCLK = BCLK + 1
    i2s.setDOUT(I2S_DIN_PIN);
    i2s.setDIN(I2S_DOUT_PIN);
    i2s.setMCLK(I2S_MCLK_PIN);
    i2s.setMCLKmult(MCLK_MULTIPLIER);
    i2s.setBitsPerSample(test.bitDepth);
    i2s.setFrequency(test.sampleRate);
    if (!i2s.begin()) return false;
    i2sRunning = true;

    buildTables(test.sampleRate);
    delay(50); // The clocks need to be running before the codec is configured
    return true;
}

// Gives the bus to the codec: the bit clock and word clock become inputs and a fixed main clock is
// generated which is unrelated to the sample rate
bool startMasterBus(const ClockTest &test)
{
    if (i2sRunning) i2s.end();
    i2sRunning = false;

    // The codec is about to drive these pins
    gpio_init(I2S_BCLK_PIN);
    gpio_init(I2S_BCLK_PIN + 1);
    gpio_init(I2S_DOUT_PIN);

    // Divide the system clock down to the main clock with PWM
    if (MASTER_SYSTEM_CLOCK % MASTER_MCLK) return false;
    if (!set_sys_clock_hz(MASTER_SYSTEM_CLOCK, false)) return false;
    uint32_t period = MASTER_SYSTEM_CLOCK / MASTER_MCLK;
    uint slice = pwm_gpio_to_slice_num(I2S_MCLK_PIN);
    pwm_config config = pwm_get_default_config();
    pwm_config_set_wrap(&config, period - 1);
    pwm_init(slice, &config, false);
    pwm_set_gpio_level(I2S_MCLK_PIN, period / 2);
    gpio_set_function(I2S_MCLK_PIN, GPIO_FUNC_PWM);
    pwm_set_enabled(slice, true);

    buildTables(test.sampleRate);
    delay(50);
    return true;
}

// Starts exchanging stereo samples on the clocks of the codec, in 16-bit slots or in 32-bit slots.
// The I2S library has no bidirectional slave mode, so this is done by a state machine of its own:
// it waits for the start of a frame, then writes a bit after each falling edge of the bit clock
// and reads one after each rising edge. It never waits for the sketch, which would make it lose
// its place in the frame: silence is played when there is nothing to play and recordings are
// dropped when not collected.
bool startMasterStream(bool wideSlots)
{
    const uint bclk = I2S_BCLK_PIN, lrclk = I2S_BCLK_PIN + 1;
    uint16_t *program = masterInstructions;
    uint n = 0;
    program[n++] = pio_encode_wait_gpio(true, lrclk);
    program[n++] = pio_encode_wait_gpio(false, lrclk);  // Start of the left channel
    program[n++] = pio_encode_wait_gpio(false, bclk);
    program[n++] = pio_encode_wait_gpio(true, bclk);    // The data starts one bit clock later
    program[n++] = pio_encode_set(pio_x, 0);            // Silence
    uint wrapTarget = n;

    // One word is exchanged per frame: both channels in 16-bit slots, or the left channel alone
    // in 32-bit slots, where silence is sent to the right channel and what it returns is ignored.
    program[n++] = pio_encode_pull(false, false);       // Next frame, or silence
    if (wideSlots) {
        program[n++] = pio_encode_set(pio_y, 31);
        uint left = n;
        program[n++] = pio_encode_wait_gpio(false, bclk);
        program[n++] = pio_encode_out(pio_pins, 1);
        program[n++] = pio_encode_wait_gpio(true, bclk);
        program[n++] = pio_encode_in(pio_pins, 1);
        program[n++] = pio_encode_jmp_y_dec(left);
        program[n++] = pio_encode_push(false, false);
    }
    program[n++] = pio_encode_set(pio_y, 30);
    uint loop = n;
    program[n++] = pio_encode_wait_gpio(false, bclk);
    program[n++] = pio_encode_out(pio_pins, 1);
    program[n++] = pio_encode_wait_gpio(true, bclk);
    if (!wideSlots) program[n++] = pio_encode_in(pio_pins, 1);
    program[n++] = pio_encode_jmp_y_dec(loop);

    // The last bit of a frame is sent as the next frame starts
    program[n++] = pio_encode_wait_gpio(false, lrclk);
    program[n++] = pio_encode_wait_gpio(false, bclk);
    program[n++] = pio_encode_out(pio_pins, 1);
    program[n++] = pio_encode_wait_gpio(true, bclk);
    if (!wideSlots) {
        program[n++] = pio_encode_in(pio_pins, 1);
        program[n++] = pio_encode_push(false, false);
    }
    masterWideSlots = wideSlots;

    masterProgram = pio_program_t();
    masterProgram.instructions = masterInstructions;
    masterProgram.length = n;
    masterProgram.origin = -1;
    if (!pio_claim_free_sm_and_add_program(&masterProgram, &masterPio, &masterSm, &masterOffset)) return false;

    pio_sm_config config = pio_get_default_sm_config();
    sm_config_set_wrap(&config, masterOffset + wrapTarget, masterOffset + n - 1);
    sm_config_set_out_pins(&config, I2S_DIN_PIN, 1);
    sm_config_set_in_pins(&config, I2S_DOUT_PIN);
    sm_config_set_out_shift(&config, false, false, 32); // Most significant bit first
    sm_config_set_in_shift(&config, false, false, 32);
    pio_gpio_init(masterPio, I2S_DIN_PIN);
    pio_sm_set_consecutive_pindirs(masterPio, masterSm, I2S_DIN_PIN, 1, true);
    pio_sm_init(masterPio, masterSm, masterOffset, &config);

    pio_sm_set_enabled(masterPio, masterSm, true);
    masterRunning = true;
    return true;
}

void stopMasterStream()
{
    if (masterRunning) {
        pio_sm_set_enabled(masterPio, masterSm, false);
        pio_remove_program_and_unclaim_sm(&masterProgram, masterPio, masterSm, masterOffset);
    }
    masterRunning = false;

    pwm_set_enabled(pwm_gpio_to_slice_num(I2S_MCLK_PIN), false);
    gpio_init(I2S_MCLK_PIN);
    gpio_init(I2S_DIN_PIN);
}

// Writes a sample to both channels and reads the left channel, false if the codec sends no clocks
bool masterExchange(int16_t output, int32_t &input)
{
    uint32_t start = millis();
    while (pio_sm_is_rx_fifo_empty(masterPio, masterSm)) {
        if (millis() - start > 100) return false;
    }

    // Samples are aligned to the start of their slot
    input = (int16_t)(pio_sm_get(masterPio, masterSm) >> 16);
    uint32_t word = (uint32_t)(uint16_t)output << 16;
    if (!masterWideSlots) word |= (uint16_t)output;
    pio_sm_put(masterPio, masterSm, word);
    return true;
}

// Configures the codec with the signal path of the pedal in mono: balanced input 2 to the left ADC
// and the left DAC to the left line output.
bool startCodec(TestCodec &codec, const ClockTest &test)
{
    bool result = true;
    switch (test.source) {
        case TLV320AIC3204_CLOCK_BCLK:
            result &= codec.setClockBCLK();
            break;
        case TLV320AIC3204_CLOCK_MCLK:
            if (test.master) {
                result &= codec.setClockMCLK(MASTER_MCLK);
                result &= codec.enableMasterMode(test.bitDepth > 16 ? 64 : 0);
            } else {
                result &= codec.setClockMCLK(test.sampleRate * MCLK_MULTIPLIER);
            }
            break;
        case TLV320AIC3204_CLOCK_MCLK_DIRECT:
            result &= codec.setClockMCLKDirect(MCLK_MULTIPLIER);
            break;
    }
    result &= codec.begin(RESET_PIN);

    result &= codec.connectLeftInput(TLV320AIC3204_INPUT_2, TLV320AIC3204_IMPEDANCE_40K, true);
    result &= codec.setLeftInputGain(0.0);

    result &= codec.enableLeftDAC();
    result &= codec.enableLeftDACtoLeftLineOutput();
    result &= codec.setLeftDACVolume(DAC_VOLUME);
    result &= codec.disableLeftDACMute();

    result &= codec.setLeftADCVolume(0.0);
    result &= codec.enableLeftADC();
    result &= codec.disableLeftADCMute();

    result &= codec.enableLeftLineOutput();
    result &= codec.setLeftLineOutputGain(0);
    result &= codec.disableLeftLineOutputMute();

    delay(100);
    return result;
}

// Plays the tone and records the left channel
Measurement measure(const ClockTest &test)
{
    uint32_t settle = (test.sampleRate / 2 / TABLE_SIZE + 1) * TABLE_SIZE;
    uint32_t count = (test.sampleRate / TABLE_SIZE) * TABLE_SIZE;
    int32_t gain = (int32_t)(TONE_AMPLITUDE * 32767);

    int64_t sum = 0, sumSquares = 0, sumSine = 0, sumCosine = 0;
    uint32_t started = 0;

    digitalWrite(BYPASS_PIN, HIGH); // Disable true bypass
    for (uint32_t i = 0; i < settle + count; i++) {
        uint32_t index = i % TABLE_SIZE;
        int16_t output = (int16_t)((sineTable[index] * gain) >> 15);
        int32_t input;

        if (i == settle) started = micros();
        if (test.master) {
            if (!masterRunning || !masterExchange(output, input)) {
                // No clocks from the codec
                digitalWrite(BYPASS_PIN, LOW);
                masterSampleRate = 0;
                return { -120.0f, 0.0f };
            }
        } else if (test.bitDepth == 16) {
            int16_t left, right;
            i2s.write16(output, output);
            i2s.read16(&left, &right);
            input = left;
        } else {
            int32_t left, right;
            i2s.write32((int32_t)output << 16, (int32_t)output << 16);
            i2s.read32(&left, &right);
            input = left >> 16;
        }

        if (i < settle) continue;
        sum += input;
        sumSquares += (int64_t)input * input;
        sumSine += (int64_t)input * sineTable[index];
        sumCosine += (int64_t)input * cosineTable[index];
    }
    masterSampleRate = count * 1e6f / (micros() - started);
    digitalWrite(BYPASS_PIN, LOW);

    // The table holds a whole number of cycles, so the tone falls on a single frequency
    double mean = (double)sum / count;
    double inPhase = (double)sumSine / count / 32767;
    double quadrature = (double)sumCosine / count / 32767;
    double amplitude = 2 * sqrt(inPhase * inPhase + quadrature * quadrature);
    double tonePower = amplitude * amplitude / 2;
    double totalPower = (double)sumSquares / count - mean * mean;
    double otherPower = totalPower - tonePower;

    Measurement result;
    result.level = 20 * log10(max(amplitude, 1e-3) / 32768);
    result.thdN = 10 * log10(max(otherPower, 1e-6) / max(tonePower, 1e-6));
    return result;
}

String describe(const Measurement &m)
{
    return String(m.level, 1) + " dBFS, THD+N " + String(m.thdN, 1) + " dB";
}

void testClocking()
{
    const char *group = "clocking";

    for (const ClockTest &test : clockTests) {
        String name = String(test.name);
        if (!startBus(test)) {
            check(group, (name + ": I2S bus").c_str(), false);
            continue;
        }

        TestCodec codec(test.sampleRate, test.bitDepth);
        check(group, (name + ": configure").c_str(), startCodec(codec, test));

        // The DAC and ADC only power up when their clocks are valid
        int dacFlags = codec.readRegister(0, REG_DAC_FLAGS);
        int adcFlags = codec.readRegister(0, REG_ADC_FLAGS);
        check(group, (name + ": DAC powered").c_str(), dacFlags >= 0 && (dacFlags & 0x80), String(dacFlags, HEX));
        check(group, (name + ": ADC powered").c_str(), adcFlags >= 0 && (adcFlags & 0x40), String(adcFlags, HEX));

        // A codec which is not synchronized with the bus drops or repeats samples
        Measurement m = measure(test);
        check(group, (name + ": tone").c_str(), m.level > LEVEL_MIN && m.thdN < THD_N_MAX, describe(m));
    }
}

void testMasterMode()
{
    const char *group = "master";

    for (const ClockTest &test : masterTests) {
        String name = String(test.name);
        if (!startMasterBus(test)) {
            check(group, (name + ": main clock").c_str(), false);
            continue;
        }

        TestCodec codec(test.sampleRate, test.bitDepth);
        check(group, (name + ": configure").c_str(), startCodec(codec, test));
        check(group, (name + ": stream").c_str(), startMasterStream(test.bitDepth > 16));

        int dacFlags = codec.readRegister(0, REG_DAC_FLAGS);
        int adcFlags = codec.readRegister(0, REG_ADC_FLAGS);
        check(group, (name + ": DAC powered").c_str(), dacFlags >= 0 && (dacFlags & 0x80), String(dacFlags, HEX));
        check(group, (name + ": ADC powered").c_str(), adcFlags >= 0 && (adcFlags & 0x40), String(adcFlags, HEX));

        Measurement m = measure(test);
        check(group, (name + ": tone").c_str(), m.level > LEVEL_MIN && m.thdN < THD_N_MAX, describe(m));

        // The word clock of the codec sets the pace of the recording
        check(group, (name + ": sample rate").c_str(), isNear(masterSampleRate, test.sampleRate, test.sampleRate * RATE_TOLERANCE), String(masterSampleRate, 1) + " Hz");

        // Take the clocks back from the codec before anything else drives them
        stopMasterStream();
        check(group, (name + ": release clocks").c_str(), codec.reset() && !codec.isLeftDACEnabled());
    }
}

void checkStep(const char *name, const Measurement &reference, float expected)
{
    Measurement m = measure(levelTest);
    float change = m.level - reference.level;
    check("levels", name, isNear(change, expected, STEP_TOLERANCE), String(change, 1) + " dB, expected " + String(expected, 1) + " dB");
}

void checkMute(const char *name, const Measurement &reference)
{
    Measurement m = measure(levelTest);
    float change = reference.level - m.level;
    check("levels", name, change > MUTE_MIN, "lowered by " + String(change, 1) + " dB");
}

void testLevels()
{
    const char *group = "levels";

    if (!startBus(levelTest)) {
        check(group, "I2S bus", false);
        return;
    }

    TestCodec codec(levelTest.sampleRate, levelTest.bitDepth);
    check(group, "configure", startCodec(codec, levelTest));

    Measurement reference = measure(levelTest);
    check(group, "reference tone", reference.level > LEVEL_MIN && reference.thdN < THD_N_MAX, describe(reference));

    // DAC
    codec.setLeftDACVolume(DAC_VOLUME - 6.0);
    checkStep("DAC volume -6 dB", reference, -6.0);
    codec.setLeftDACVolume(DAC_VOLUME - 18.5);
    checkStep("DAC volume -18.5 dB", reference, -18.5);
    codec.setLeftDACVolume(DAC_VOLUME + 3.0);
    checkStep("DAC volume +3 dB", reference, 3.0);
    codec.setLeftDACVolume(DAC_VOLUME);
    codec.enableLeftDACMute();
    checkMute("DAC mute", reference);
    codec.disableLeftDACMute();
    checkStep("DAC unmute", reference, 0.0);

    // Line output
    codec.setLeftLineOutputGain(-6);
    checkStep("line output gain -6 dB", reference, -6.0);
    codec.setLeftLineOutputGain(0);
    codec.enableLeftLineOutputMute();
    checkMute("line output mute", reference);
    codec.disableLeftLineOutputMute();
    codec.disableLeftDACtoLeftLineOutput();
    checkMute("DAC to line output routing", reference);
    codec.enableLeftDACtoLeftLineOutput();

    // Input
    codec.setLeftDACVolume(DAC_VOLUME - 12.0);
    Measurement quiet = measure(levelTest);
    codec.setLeftInputGain(6.0);
    checkStep("input gain +6 dB", quiet, 6.0);
    codec.setLeftInputGain(0.0);
    codec.setLeftDACVolume(DAC_VOLUME);
    codec.disconnectLeftInput();
    checkMute("input disconnected", reference);
    codec.connectLeftInput(TLV320AIC3204_INPUT_2, TLV320AIC3204_IMPEDANCE_40K, true);

    // ADC
    codec.setLeftADCVolume(-6.0);
    checkStep("ADC volume -6 dB", reference, -6.0);
    codec.setLeftADCVolume(-12.0);
    checkStep("ADC volume -12 dB", reference, -12.0);
    codec.setLeftADCVolume(0.0);
    codec.enableLeftADCMute();
    checkMute("ADC mute", reference);
    codec.disableLeftADCMute();

    // Changing the sample rate keeps the DAC and ADC running
    check(group, "change sample rate", codec.setSampleRate(levelTest.sampleRate) && codec.isLeftDACEnabled() && codec.isLeftADCEnabled());
    checkStep("tone after all changes", reference, 0.0);
}

void runTests()
{
    passed = 0;
    failed = 0;

    Serial.println("HIL-BEGIN");
    testRegisters();
    testClocking();
    testMasterMode();
    testLevels();
    Serial.print("HIL-END passed=");
    Serial.print(passed);
    Serial.print(" failed=");
    Serial.println(failed);
}

void setup()
{
    // Keep the relay in true bypass unless a tone is being measured
    pinMode(BYPASS_PIN, OUTPUT);
    digitalWrite(BYPASS_PIN, LOW);

    Serial.begin(115200);
    while (!Serial);

    Wire.setSDA(I2C_SDA_PIN);
    Wire.setSCL(I2C_SCL_PIN);
    Wire.begin();

    runTests();
}

void loop()
{
    // Run again when anything is received
    if (!Serial.available()) return;
    while (Serial.available()) Serial.read();
    runTests();
}
