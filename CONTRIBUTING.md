# Contributing

Thanks for wanting to help. Bug reports, fixes and new features are all welcome.
There is no contributor agreement to sign: under section 5 of the Apache Licence
2.0, anything you submit for inclusion is covered by the project's own licence.

## Reporting a bug

Open an issue and include the STM32 you are using, your `dtmf_config.h`, the settings
of the timer, the ADC and of their DMA channels in CubeMX, and the error
value you got back. For keys that are not heard, or heard when there are none, a
recording helps more than anything else: a second of the samples, or a WAV file of the
line. Please do not attach calls or music that are not yours.

## Making a change

1. Add or update a test in `test/` that fails before your change and passes after it.
   The tests have a HAL of their own, with a PWM, an ADC, timers and DMA channels
   that go round by a clock only the tests move. What is sent is measured as
   on a bench: each tone, its strength, what is left besides the two, clicks and
   times. What is listened to is made by formula, with noise, hum, a dial tone and
   tones that are out of tune. If a change cannot be covered by a test, say why in the
   pull request.
2. Run the tests:

   ```bash
   python test/run_tests.py
   ```

   The suite is built once for each output and input, for both kinds of DMA, and for
   the settings that change what it does, listed in `test/CMakeLists.txt`.

3. Match the existing code style. The short version: 4 spaces and no tabs, Allman
   braces, `snake_case`, every file scope name prefixed with `dtmf_`, a Doxygen
   block on every public function, section banners at 103 columns, and comments
   in plain 7-bit ASCII with no em dashes. A `.clang-format` in the project root
   handles the mechanical parts:

   ```bash
   clang-format -i src/*.c src/*.h
   ```

4. Keep the two halves apart. `dtmf_send.c` makes tones and `dtmf_receive.c` finds
   them, and neither knows of the other, so a project can have only one. What both
   need of the DMA and the timers is in `dtmf.c`.
5. The limits in `dtmf_receive.c` are measured, not guessed: on keys made by formula
   and on hours of music. Say what yours does to both before you change one.

## What CI checks

Every pull request runs two jobs, and both must be green:

- the full test suite on Ubuntu, with `-Wall -Wextra -Wpedantic -Werror -Wundef`
- a cross compile for Cortex-M0, M0+, M3, M4, M7 and M33, for every RTOS osal knows,
  for every output and input and both kinds of DMA, with the same settings

Warnings are errors, so a build that warns will not merge.

## Questions

Open an issue, or reach me at nima.askari@gmail.com.
