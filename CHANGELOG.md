# Changelog

The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project follows [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [2.0.0] - 2027-01-01

Written anew. The [README](README.md) lists every old call with its new one, under
"Coming from version 1".

### Added

- **Listening.** `dtmf_read()` tells which key was pressed on the other side, by the
  ADC, and `dtmf_reads()` takes a whole number or PIN.
- `dtmf_send_nb()` and `dtmf_process()`, which do not wait, and `dtmf_stop()`.
- `dtmf_init()` says when a timer, the ADC or a DMA is not set up right.
- FreeRTOS and ThreadX, through osal, which was CMSIS-RTOS v1 only.

### Changed

- **A DMA plays the tones**, and there is no interrupt at all. Version 1 took one for
  every sample, 15625 in a second.
- How loud and how long a key is stands in `dtmf_config.h`.
- Errors are a `dtmf_err_t`. Before, a wrong key was left out without a word.
- The licence is Apache 2.0. It was GPL 3.0.

### Fixed

- **The tones were right at 72 MHz only.** At 48 MHz they were a third too low, and at
  84 MHz a sixth too high. Now they are worked out from the clock in `dtmf_config.h`,
  and are right at every one.
- Each key ended with a click. Now it comes up and goes down within 2 ms.
- Sending switched off the whole interrupt of the timer, for everything else on it too.

### Removed

- `Dtmf_SendChar()`: `dtmf_send("5")` does the same.
