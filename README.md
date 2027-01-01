# ☎️ dtmf

[![CI](https://github.com/nimaltd/dtmf/actions/workflows/ci.yml/badge.svg)](https://github.com/nimaltd/dtmf/actions/workflows/ci.yml)
[![Stars](https://img.shields.io/github/stars/nimaltd/dtmf?style=social)](https://github.com/nimaltd/dtmf)
[![License](https://img.shields.io/badge/license-Apache--2.0-blue)](LICENSE.md)

The tones of a telephone keypad for STM32, written in C for the HAL. It sends them, and it tells which key was pressed on the other side.

Each key is two tones at once, one for its row and one for its column, so anything that carries sound carries keys: a telephone line, a radio, a GSM call or a loudspeaker. Sending takes one PWM pin with a resistor and a capacitor. Listening takes one pin of the ADC.

---

## ✨ What you get

- All 16 keys: `0` to `9`, `*`, `#` and `A` to `D`
- **Sending:** `dtmf_send("0123")`, from any PWM pin. The tones are worked out from the clock of your timer, so they are right at every clock from 4 MHz on
- Each key comes up and goes down softly, without a click. How long it sounds, how long it is quiet after it, and how loud it is stand in `dtmf_config.h`
- **Listening:** `dtmf_read()` tells which key it was, and `dtmf_reads()` takes a whole number or a PIN
- Keys of 40 ms, as weak as 20 mV on a 3.3 V ADC, through noise, hum and a dial tone. It is hard to fool with a voice or music, see [what was tried](#what-was-tried)
- Both at the same time, or only the one you need. What you switch off takes no memory
- A DMA does the work. There is no interrupt at all, and no need for a fast loop: coming by every 15 ms is enough
- Every call waits until it is done, and has a way that does not wait as well
- Bare metal, FreeRTOS or ThreadX
- Unit tested on every commit, and measured on a board

### What it needs

| | Flash | RAM | On the chip |
|---|---|---|---|
| Sending | 1.3 KB | 1.3 KB | A timer with a PWM pin, and a DMA channel |
| Listening | 1.9 KB | 0.6 KB | An ADC, a timer that triggers it, and a DMA channel |
| Both | 3.1 KB | 2 KB | All of these |

That is a Cortex-M0 with `-Os`, without the HAL, and with `DTMF_BUFFER_MS` at 20. The stack stays below 450 bytes.

The CPU, on a NUCLEO-H503RB, a Cortex-M33 at 250 MHz, with a loop that comes by every 5 ms:

| | `-O2` | `-Os` |
|---|---|---|
| While keys are sent | 0.8 % (1.9 MHz) | 1.0 % (2.4 MHz) |
| Listening, all the time | 0.7 % (1.7 MHz) | 1.0 % (2.4 MHz) |

When no key is sent, sending takes nothing. A Cortex-M0 needs several times as many clocks for the same. That was not measured.

### What was tried

**On the NUCLEO-H503RB**, with the chip listening to itself and nothing connected to it:

| | Result |
|---|---|
| 20 times all 16 keys, 40 ms each with 40 ms in between, the least there is | 320 of 320 right, none wrong. Once by the ADC on a pin with the tones on it, and once from the pulses of the PWM pin, measured inside the chip |
| Frequency of all eight tones | Within 0.001 % of what it should be, by the clock of the chip. A telephone exchange takes 1.5 % |
| All that is in the pulses of the PWM besides the two tones | 68 dB below them, without the PWM's own 32 kHz |
| How long a key of 100 ms sounds | 99.5 to 99.9 ms, from 1.3 ms after the call on |

**On a PC**, with keys made by formula, 800 for each line:

| What was sent | Heard |
|---|---|
| 40 ms and longer, 40 ms in between | All |
| 36 ms | All |
| Up to 26 ms | None |
| Both tones 1.5 % off, and 2 Hz on top of it | All |
| Both tones 2.5 % off, and more | None |
| One tone 6 dB louder than the other | All |
| 10 dB louder | 6 to 14 % |
| White noise only 12 dB below the key | 99.9 % |
| A dial tone louder than the key | All |
| The same key twice, with 30 ms in between | Two keys, always |
| One key with a break of 20 ms in it | One key, always |

No key was ever taken for another one.

**With music:** in 17.5 hours of songs it heard 324 keys that were none, 19 in an hour. With `DTMF_MIN_MS` at 80 it was 9 in all.

Not tried yet: a real telephone line, a sender made by someone else, and an RTOS on a board. If you do, I would like to hear how it went.

---

## 📁 Layout

| Path | What is in it |
|---|---|
| `src/dtmf.h` | All you call |
| `src/dtmf_config.h` | Your settings |
| `src/dtmf_send.c` | Makes the tones, and keeps the PWM supplied with them |
| `src/dtmf_receive.c` | Finds them |
| `src/dtmf.c` | What both need |
| `test/` | The tests, which run on a PC. Not needed in your project |

---

## ⚙️ Installing it

[libNIMA](https://github.com/nimaltd/libNIMA) copies the library into your project, `dtmf_config.h` included, and adds it to your CMake, STM32CubeIDE, Keil, IAR or Makefile project for you. Your project file is backed up first.

Get it once per machine from [its releases page](https://github.com/nimaltd/libNIMA/releases/latest): the installer for Windows, macOS or Linux, which puts the `libnima` command on your PATH as well.

Then, from the root of your STM32 project:

```bash
libnima nimaltd/dtmf
```

dtmf waits through [osal](https://github.com/nimaltd/osal), so libNIMA puts that in first, and asks for its folder like any library. If it is in your project already, it is kept, and nothing is asked.

### From a downloaded zip

Downloaded this repository with **Code**, **Download ZIP**? Give libNIMA the zip in place of `nimaltd/dtmf`, with no need to unpack it:

```bash
libnima D:/Downloads/dtmf-main.zip
```

Only the files the library needs are copied into your project, and the zip is left alone. An unpacked folder works the same way. On a machine with no internet, give it osal's as well, so it does not try to fetch it: `libnima D:/Downloads/dtmf-main.zip D:/Downloads/osal-main.zip`. [libNIMA's README](https://github.com/nimaltd/libNIMA#using-it) has every option, and how to install on a machine with no internet at all.

### Updating, and pinning a version

Run the same command again. Every file is replaced, and your settings in `dtmf_config.h` are kept: whatever is between `USER CODE BEGIN DTMF_CONFIGURATION` and `USER CODE END DTMF_CONFIGURATION`. Anything you changed outside those lines is saved to a `.bak` file first. osal is updated only when dtmf needs a newer one, and your setting in `osal_config.h` is kept.

By default you get the newest code on `main`. To hold a project on one version, add `--ref` with a commit:

```bash
libnima nimaltd/dtmf --ref 32874da
```

### Or copy the files in by hand

1. Copy the four headers in `src` into your project's `Core/Inc`
2. Copy the three `.c` files in `src` into your project's `Core/Src`
3. Copy every header in the `src` folder of [osal](https://github.com/nimaltd/osal) into `Core/Inc`

### Or add the whole repository to a CMake build

If you keep this repository as a submodule rather than installing it:

```cmake
add_subdirectory(osal)     # dtmf needs it, and links it for you
add_subdirectory(dtmf)
target_link_libraries(${CMAKE_PROJECT_NAME} nimaltd::dtmf)
```

`target_link_libraries` has no `PRIVATE` on purpose. CubeMX links your application without one, and CMake refuses to mix the two forms on one target. Your settings are in `dtmf/src/dtmf_config.h`, and the RTOS setting in `osal/src/osal_config.h`, beside `osal.h`.

The target is INTERFACE, the same kind `libnima` writes: the sources compile as part of your own target, so they find `main.h` and the HAL with your include paths and defines.

---

## 📤 Sending

### 1. Wire it

```
PWM pin ---[ 1 kOhm ]---+---||--- to the amplifier, the radio or the line interface
                        |   10 uF
                     47 nF
                        |
                       GND
```

The resistor and the 47 nF take away the pulses and leave the tones. The 10 uF, with its plus at the pin, keep the DC back.

At `DTMF_LEVEL` 80 the tones move the pin 2.6 V from top to bottom with a 3.3 V supply. That is a lot for the microphone input of a radio or a GSM module, which wants some 10 mV: put a divider behind it, 100 kOhm and 1 kOhm for example. The pin cannot drive a loudspeaker, and a telephone line needs its own interface with a transformer. Never connect a pin to the line itself.

### 2. Set it up in CubeMX

| Where | Setting |
|---|---|
| The timer, any but the ones with 32 bits (TIM2 and TIM5 on most families) | Clock Source: Internal Clock. Your channel: PWM Generation CHx |
| Its DMA | Request TIMx_UP, Memory to Peripheral, **Circular**, the address of the memory incremented, Half Word on both sides |

Leave prescaler and period as they are, the library sets them. No interrupt is needed, neither the timer's nor the DMA's. Where CubeMX turns the one of the DMA on by itself, it does no harm.

On a family with a GPDMA, such as the H5 or U5, choose a channel in Standard Request Mode. CubeMX begins with settings that do not fit, so change these:

- **Circular Mode**: Enable. CubeMX makes the linked list for it
- **Direction**: Memory to Peripheral
- **Source Address Increment After Transfer**: Enabled. The one of the destination stays Disabled
- **Data Width** of the source and of the destination: both start at Byte, and have to be Half Word

`dtmf_init()` looks at all of them, and returns `DTMF_ERR_OUTPUT` when one is wrong.

### 3. Fill in `dtmf_config.h`

```c
#define DTMF_OUTPUT             DTMF_OUTPUT_PWM
#define DTMF_TIMER              htim3
#define DTMF_PWM_CHANNEL        TIM_CHANNEL_1
#define DTMF_TIMER_MHZ          72U
```

`DTMF_TIMER_MHZ` is the clock of the timer, in the Clock Configuration tab of CubeMX: "APB1 timer clocks" or "APB2 timer clocks", whichever your timer is on. **If it is wrong, every tone is wrong**, and by as much.

### 4. Send

```c
#include "dtmf.h"

/* USER CODE BEGIN 2 */
if (dtmf_init() != DTMF_ERR_NONE)
{
    Error_Handler();
}

(void)dtmf_send("0123456789");
/* USER CODE END 2 */
```

`dtmf_send()` returns once the last key is out and the time after it is over. With 100 ms of sound and 100 ms of quiet, these 10 keys take 2 seconds. Small letters are taken as well, and anything that is not a key, such as a space or a `-`, returns `DTMF_ERR_KEY` with nothing sent.

### Without waiting

`dtmf_send_nb()` starts it and returns at once. From then on, call `dtmf_process()` on every pass of your loop. It says `DTMF_ERR_BUSY` until all keys are out:

```c
(void)dtmf_send_nb("0123456789");

while (1)
{
    if (dtmf_process() != DTMF_ERR_BUSY)
    {
        /* Done, or not sending. */
    }

    /* The rest of your program. */
}
```

Two things to know:

- **Come by often enough.** `dtmf_process()` makes the next tones, and there are `DTMF_BUFFER_MS` of them ahead, 20 ms. When your loop stays away for longer, the sending ends with `DTMF_ERR_LATE`, and never with a tone that is wrong. If your loop has something that takes 50 ms, set `DTMF_BUFFER_MS` to 60
- **The text has to stay where it is** until all keys are out. A text in quotes does. An array inside of a function that returns does not

`dtmf_stop()` ends it before that, in the middle of a key too, and returns once it is quiet.

---

## 📥 Listening

### 1. Wire it

```
                        3.3 V
                          |
                      [ 10 kOhm ]
                          |
signal ---||---[ 1 kOhm ]-+------+--- ADC pin
         1 uF             |      |
                      [ 10 kOhm ] 47 nF
                          |      |
                         GND    GND
```

The two 10 kOhm hold the pin in the middle of the supply, so that the signal can go both ways. The 1 kOhm with the 47 nF keep out what is above the tones: the ADC takes 8000 samples a second, and anything above 4 kHz would be heard as something else.

Each tone should move the pin by 20 mV up and down or more, and both together must not go beyond 0 and 3.3 V. Some 100 mV to 1 V is a good place to be. A microphone needs an amplifier before this.

### 2. Set it up in CubeMX

| Where | Setting |
|---|---|
| The ADC | One channel, 12 bits, with the sampling time as long as your source needs. Continuous Conversion Mode: Disabled. DMA Continuous Requests: Enabled, where there is such a line |
| | External Trigger Conversion Source: Timer x Trigger Out event, on the rising edge |
| Its DMA | Peripheral to Memory, **Circular**, the address of the memory incremented, Half Word on both sides |
| That timer, not the one that sends | Clock Source: Internal Clock |

Leave the prescaler, the period and the Trigger Event Selection of the timer as they are, the library sets them. No interrupt is needed here either.

With a GPDMA it is as above for sending, only the other way round: Direction Peripheral to Memory, and the **Destination** Address Increment Enabled.

Where the ADC has a calibration, call `HAL_ADCEx_Calibration_Start()` once before `dtmf_init()`, as for any use of it.

### 3. Fill in `dtmf_config.h`

```c
#define DTMF_INPUT              DTMF_INPUT_ADC
#define DTMF_ADC                hadc1
#define DTMF_ADC_BITS           12U
#define DTMF_ADC_TIMER          htim2
#define DTMF_ADC_TIMER_MHZ      72U
```

If you only listen, set `DTMF_OUTPUT` to `DTMF_OUTPUT_NONE`.

### 4. Read

```c
char key;

while (1)
{
    if (dtmf_read(&key, 0U) == DTMF_ERR_NONE)
    {
        printf("%c\n", key);
    }

    /* The rest of your program. */
}
```

The second argument is how long to wait for a key, in ms:

| Time | What it does |
|---|---|
| `0U` | Looks once and returns. Call it on every pass of your loop |
| `5000U` | Waits up to 5 seconds, and then returns `DTMF_ERR_TIMEOUT` |
| `HAL_MAX_DELAY` | Waits for ever |

A key is told once, as soon as it has sounded for some 40 ms, however long it is held. `dtmf_is_pressed(key)` says whether it still sounds.

**Come by at least every `DTMF_BUFFER_MS`, 20 ms.** `dtmf_read()` does the listening, and what came in more than that ago is gone. 16 keys can wait for you to take them.

### A number, or a PIN

`dtmf_reads()` takes as many keys as you say, and makes a string of them:

```c
char pin[5];    /* One more than the keys, for the '\0'. */

if (dtmf_reads(pin, 4U, NULL, 5000U) == DTMF_ERR_NONE)
{
    /* pin is "1234" when 1, 2, 3 and 4 were pressed. */
}
else
{
    /* DTMF_ERR_TIMEOUT: no key for 5 seconds. pin has those that came before. */
}
```

The third argument is a key that ends it earlier, or `NULL` for none. It is a string, so with `"*#"` either of the two ends it. This takes a number of up to 8 digits:

```c
char text[9];

if (dtmf_reads(text, 8U, "#", 5000U) == DTMF_ERR_NONE)
{
    /* 2, 5, 0 and # make text "250": atoi(text) is the number. */
}
```

The end key is not in the string. The time is for each key, not for all of them, so whoever types slowly still gets to the end.

### Fewer false keys

With voices or music on the line, something that is not a key sounds like one now and then. Two settings help:

- `DTMF_MIN_MS` 80: a key has to sound for 80 ms to count. People press longer than that, and so do most devices. This alone is 30 times better
- `DTMF_MIN_LEVEL` 5 or more: weaker tones do not count

Do what matters only after more than one key, `#1#` for example, and not after a single one.

---

## 🔁 Both at once

Sending and listening do not know of each other, so a project can do both at the same time. While `dtmf_read()` waits, it also goes on with what `dtmf_send_nb()` started. `dtmf_send()` does not read, so what comes in during that time is lost: use `dtmf_send_nb()` when it matters.

On one wire for both directions, such as a telephone line, you hear the keys you send as well. Read them and throw them away.

---

## 🎛️ Settings

All in `dtmf_config.h`. There is one sender and one receiver in a project, so there is no handle to carry around.

| Setting | Default | What it does |
|---|---|---|
| `DTMF_OUTPUT` | `DTMF_OUTPUT_PWM` | Or `DTMF_OUTPUT_NONE`, for a project that only listens |
| `DTMF_TIMER`, `DTMF_PWM_CHANNEL` | `htim3`, `TIM_CHANNEL_1` | The timer that sends, as CubeMX names it, and its channel |
| `DTMF_TIMER_MHZ` | `72U` | The clock of that timer, 4 to 1000 |
| `DTMF_ON_MS`, `DTMF_OFF_MS` | `100U`, `100U` | How long a key sounds, and how long it is quiet after it. 40 or more. 100 is heard everywhere |
| `DTMF_LEVEL` | `80U` | How loud, in percent of all the pin can do |
| `DTMF_INPUT` | `DTMF_INPUT_NONE` | `DTMF_INPUT_ADC` to listen |
| `DTMF_ADC`, `DTMF_ADC_BITS` | `hadc1`, `12U` | The ADC, and the bits of its resolution |
| `DTMF_ADC_TIMER`, `DTMF_ADC_TIMER_MHZ` | `htim2`, `72U` | The timer that triggers it, and its clock |
| `DTMF_MIN_LEVEL` | `1U` | The weakest tone that counts, in percent of the loudest the input can take |
| `DTMF_MIN_MS` | `40U` | How long a key has to sound to count |
| `DTMF_BUFFER_MS` | `20U` | How long your loop may stay away, 10 to 500. Each ms takes 64 bytes for sending, and 16 for listening |

A setting that is missing or cannot work stops the build, with a message that names it.

---

## 🧵 With an RTOS

Set `OSAL_RTOS` in `osal_config.h`. While `dtmf_send()` or `dtmf_read()` waits it sleeps, and other threads run.

All calls come from one thread. Its priority has to be above those that calculate for longer than `DTMF_BUFFER_MS`.

---

## 🧰 API

| Call | What it does |
|---|---|
| `dtmf_init()` | Start what `dtmf_config.h` names. Once, after CubeMX has set everything up |
| `dtmf_send(keys)` | Send keys. Returns once they are out |
| `dtmf_send_nb(keys)` | The same, and returns at once |
| `dtmf_process()` | Go on with what `dtmf_send_nb()` started, and say how it stands |
| `dtmf_stop()` | End the sending. Returns once it is quiet |
| `dtmf_read(&key, timeout_ms)` | Wait for a key |
| `dtmf_reads(keys, count, end, timeout_ms)` | Take several, as a string |
| `dtmf_is_pressed(key)` | Whether a key still sounds |

| Error | Meaning |
|---|---|
| `DTMF_ERR_NONE` | Done, or with `_nb`: started |
| `DTMF_ERR_BUSY` | Keys are being sent |
| `DTMF_ERR_STOPPED` | `dtmf_stop()` ended the sending |
| `DTMF_ERR_KEY` | There is something in the text that is not a key. Nothing was sent |
| `DTMF_ERR_TIMEOUT` | No key was heard in the time there was for it |
| `DTMF_ERR_LATE` | Your loop stayed away for longer than `DTMF_BUFFER_MS`, and the sending was ended |
| `DTMF_ERR_OUTPUT` | The timer that sends or its DMA are not set up right, or stand still |
| `DTMF_ERR_INPUT` | The ADC, its timer or its DMA are not set up right |

A `NULL` argument is a mistake in the code that calls. It is caught by `assert_param()`, so switch on Enable Full Assert in CubeMX while you develop.

---

## 🧪 Running the tests

They run on a PC, with CMake, a C compiler and Python 3:

```bash
python test/run_tests.py
```

What is sent is measured as on a bench: each tone, how loud it is, what else is there, clicks and times. What is listened to is made by formula, too short, out of tune, too weak, with noise, hum and a dial tone. Both go through a made up timer, ADC and DMA that are as strict as the real ones.

---

## ⬆️ Coming from version 1

Version 1 is kept as the release [v1.0.0](https://github.com/nimaltd/dtmf/releases/tag/v1.0.0), for a project that stays on it.

| Was | Is now |
|---|---|
| `dtmf.h`, `dtmf.c`, `dtmfConfig.h` at the top | `src/dtmf.h`, three `.c` files and `src/dtmf_config.h` |
| Prescaler 17 and period 255 in CubeMX, for 72 MHz only | `DTMF_TIMER_MHZ`, and nothing in CubeMX |
| The update interrupt of the timer, with `Dtmf_CallBack()` in it | A DMA channel in circular mode, and no interrupt. Take the call out |
| `_DTMF_TIMER`, `_DTMF_OUTPUT_PWM`, `_DTMF_OUTPUT_PWM_CHANNEL`, `_DTMF_IRQ` | `DTMF_TIMER` and `DTMF_PWM_CHANNEL` |
| `_DTMF_USE_FREERTOS` | `OSAL_RTOS` in `osal_config.h` |
| `Dtmf_Init()` | `dtmf_init()`. It returns an error, so look at it |
| `Dtmf_Send("12", space, sending)` | `dtmf_send("12")`, with the two times as `DTMF_OFF_MS` and `DTMF_ON_MS` |
| `Dtmf_SendChar('1', sending)` | `dtmf_send("1")` |
| GPL 3.0 | Apache 2.0 |

The [changelog](CHANGELOG.md) lists what is fixed.

---

## 🛠️ Troubleshooting

**`dtmf_init()` returns `DTMF_ERR_OUTPUT`.** The timer has no DMA channel for its update, or one that is not set up as in [the table](#2-set-it-up-in-cubemx): not Circular, the wrong direction, another data width, or an address that is not incremented. Call it after `MX_DMA_Init()` and the `MX_TIMx_Init()` of the timer. Or the timer has 32 bits.

**`DTMF_ERR_OUTPUT` a second after the keys should be out.** The DMA stands still. On an H7, the DMA1 and DMA2 do not reach the memory at 0x20000000 (DTCM): let the linker script put `.bss` in RAM_D1.

**It sends, and the other side does not understand.** Nearly always `DTMF_TIMER_MHZ`. The clock of a timer is often twice the one of its bus. To check it, hold one key with `DTMF_ON_MS` at 10000: the PWM on the pin has to be at 32 kHz. If it is, the signal is too loud for the input it goes to, and is cut off there: lower `DTMF_LEVEL`, or put a divider in between.

**`DTMF_ERR_LATE`.** Something in your loop takes longer than `DTMF_BUFFER_MS`. Raise it.

**`dtmf_init()` returns `DTMF_ERR_INPUT`.** The same as above for the ADC. Or the ADC is triggered by software and not by a timer.

**No key is heard.** Look at the pin: it has to rest at half the supply, and move by 20 mV or more with each tone. Then check `DTMF_ADC_TIMER_MHZ`, and that the timer there is the one that triggers the ADC in CubeMX. Where CubeMX has DMA Continuous Requests, they have to be on: without them the ADC stops after the first 20 ms.

**Some keys are missing.** Your loop does not come by every `DTMF_BUFFER_MS`. Or the other side sends for less than 40 ms: that is too short for every receiver.

**A key is heard with none pressed.** See [fewer false keys](#fewer-false-keys).

---

## 🤝 Contributing

Bug reports and pull requests are welcome. See [CONTRIBUTING.md](CONTRIBUTING.md) for the style rules and how to run the tests. Nothing to sign, just open a pull request.

---

## 💖 Support

I write these libraries in my own time and give them away, because good tools should be easy to get. If this one saved you an afternoon, there are two things that genuinely help:

**⭐ Star the repo.** It costs you one click, it helps other engineers find the library, and it is the main reason I keep going.

**☕ [Buy me a coffee on Ko-fi](https://ko-fi.com/nimaltd).** Any amount is a real motivation to keep writing, documenting and maintaining this work.

[![GitHub](https://img.shields.io/badge/GitHub-Follow-black?style=for-the-badge&logo=github)](https://github.com/NimaLTD)
[![YouTube](https://img.shields.io/badge/YouTube-Subscribe-red?style=for-the-badge&logo=youtube)](https://youtube.com/@nimaltd)
[![Instagram](https://img.shields.io/badge/Instagram-Follow-purple?style=for-the-badge&logo=instagram)](https://instagram.com/github.nimaltd)
[![LinkedIn](https://img.shields.io/badge/LinkedIn-Connect-blue?style=for-the-badge&logo=linkedin)](https://linkedin.com/in/nimaltd)
[![Email](https://img.shields.io/badge/Email-Contact-red?style=for-the-badge&logo=gmail)](mailto:nima.askari@gmail.com)
[![Ko-fi](https://img.shields.io/badge/Ko--fi-Support-orange?style=for-the-badge&logo=ko-fi)](https://ko-fi.com/nimaltd)

---

## 📜 License

Apache License 2.0. See [LICENSE.md](LICENSE.md).

You are free to use this in commercial and closed source products. What the license asks in return is that you keep the copyright notice and pass along the [NOTICE](NOTICE) file, so the credit travels with the code.

The test folder vendors [Unity](https://github.com/ThrowTheSwitch/Unity) under its own MIT license, kept in [test/unity/LICENSE.txt](test/unity/LICENSE.txt). It is only used for testing and is not part of what you flash to a device.
