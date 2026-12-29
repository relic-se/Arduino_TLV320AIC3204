# TLV320AIC3204 Arduino Library

![TLV320AIC3204 Audio Codec Module - Top Down View](extras/tlv320aic3204-module.jpg)

[TLV320AIC3204 Audio Codec Module](https://www.tindie.com/products/41679/)

I2C control of the TLV320AIC3204 Stereo Audio Codec by Texas Instruments within Arduino.

Interested in using CircuitPython instead? [Check out the CircuitPython variant of this library.](https://github.com/relic-se/CircuitPython_TLV320AIC3204)

## Usage

```cpp
#include <Wire.h>
#include <TLV320AIC3204.h>

TLV320AIC3204 codec(44100, 16); // sample rate and bit depth of the I2S bus

void setup()
{
    Wire.begin();

    if (!codec.begin()) // or codec.begin(RESET_PIN) to use a hardware reset
    {
        while (1); // The device did not respond
    }

    // Play the I2S bus out of the line output
    codec.setDACVolume(0.0); // dB
    codec.enableDAC();
    codec.disableDACMute();
    codec.enableDACtoLineOutput();
    codec.enableLineOutput();
    codec.disableLineOutputMute();

    // Record input 1 to the I2S bus
    codec.connectInput(TLV320AIC3204_INPUT_1, TLV320AIC3204_IMPEDANCE_20K);
    codec.setInputGain(6.0); // dB
    codec.setADCVolume(0.0); // dB
    codec.enableADC();
    codec.disableADCMute();
}
```

Every setting has a call for both channels (`setDACVolume`), calls for the left and right channels (`setLeftDACVolume`, `setRightDACVolume`) and matching calls to read it back (`getDACVolume`, `isDACEnabled`). Calls which change the device return `false` if the device did not respond or the request is not possible. See [TLV320AIC3204.h](src/TLV320AIC3204.h) for the full list.

### Clocking

By default the codec is a slave on the I2S bus and generates its internal clocks from one of three sources. Select the source before calling `begin`, or change it at any time afterwards.

| Call | Clock source | Sample rates |
| --- | --- | --- |
| `setClockBCLK()` (default) | I2S bit clock multiplied by the PLL. No extra wiring needed. | 16 kHz to 48 kHz at 16-bit, 8 kHz to 48 kHz at 32-bit |
| `setClockMCLK(frequency)` | Main clock (12 MHz by default) multiplied by the PLL. | 8 kHz to 48 kHz at 12 MHz, other frequencies vary |
| `setClockMCLKDirect(multiplier)` | Main clock at a multiple of the sample rate (typically 256) without the PLL, for the lowest jitter. | 8 kHz to 48 kHz depending on the multiplier |

The bit clock is assumed to run at 2 x bit depth clocks per frame. If the microcontroller uses a different frame length (for example 32-bit slots for 16-bit samples), pass the number of bit clocks per frame: `codec.setClockBCLK(64)`.

A main clock must be generated from the same source as the I2S bus, otherwise samples are dropped or repeated.

#### Master mode

The codec can generate the bit clock and word clock of the I2S bus itself, with the microcontroller as the slave:

```cpp
codec.setClockMCLK(12000000); // or setClockMCLKDirect()
codec.enableMasterMode();
codec.begin();
```

The sample rate then only depends on the main clock, which no longer needs to be related to it. With a 12 MHz or 15 MHz main clock the PLL produces exactly 44.1 kHz and 48 kHz, which a microcontroller often can not divide down from its own clock.

The bit clock runs at 2 x bit depth clocks per frame unless another number is passed to `enableMasterMode`. Not every number can be divided down from the clocks of the codec, in which case the call returns false. 64 clocks per frame is always possible and suits samples of any bit depth in 32-bit slots, for example `codec.enableMasterMode(64)` with 24-bit samples.

The I2S bus of the microcontroller must be configured as a slave, with its bit clock and word clock pins as inputs, before master mode is enabled. `setClockBCLK()` is not available in master mode.

See `Example_06_Master_Mode`. On a Raspberry Pi Pico this needs a version of the arduino-pico core with bidirectional slave mode in its I2S library ([arduino-pico#3721](https://github.com/earlephilhower/arduino-pico/pull/3721)).

## Testing

The tests in **/extras/test** run on a computer against a simulated device:

```
cd extras/test
g++ -std=c++11 -Wall -Wextra -Imock -I../../src test.cpp ../../src/TLV320AIC3204.cpp -o test
./test
```

The sketch in **/extras/test/HIL** tests the library on real hardware, a [μChameleon](https://github.com/relic-se/uChameleon_Hardware) with its output jack patched to its input jack. Upload it and open the serial monitor: every setting is read back from the codec, a tone is played and recorded with each clock source, and the change in level of each volume control is measured. The run ends with a line starting with `HIL-END` which reports the number of failed checks.

## Repository Contents

- **/examples** - Example sketches for the library (.ino). Run these from the Arduino IDE. 
- **/extras** - Additional documentation for the user. These files are ignored by the IDE. 
- **/extras/test** - Tests of the library which run on a computer against a simulated device. 
- **/src** - Source files for the library (.cpp, .h).
- **keywords.txt** - Keywords from this library that will be highlighted in the Arduino IDE. 
- **library.properties** - General library properties for the Arduino package manager. 

## Documentation

* **[Installing an Arduino Library Guide](https://learn.sparkfun.com/tutorials/installing-an-arduino-library)** - Basic information on how to install an Arduino library.
* **[Product Repository](https://oshwlab.com/dcdalrymple/tlv320aic3204-module)** - Main repository (including hardware files) for the Stereo Audio Codec Module - TLV320AIC3204.

## Products that use this Library

* [TLV320AIC3204 Line-Level Audio Codec Module](https://www.tindie.com/products/41679/)
