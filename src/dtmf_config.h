/**
 * @file        dtmf_config.h
 * @brief       Settings of dtmf: what sends the tones, what hears them, and how long a key is.
 *
 * @author      Nima Askari (NimaLTD)
 * @website     https://nimaltd.com
 * @email       nima.askari@gmail.com
 * @github      https://www.github.com/nimaltd
 * @linkedin    https://www.linkedin.com/in/nimaltd
 * @youtube     https://www.youtube.com/@nimaltd
 * @instagram   https://instagram.com/github.nimaltd
 *
 * @copyright   (c) 2026 Nima Askari (NimaLTD)
 *              SPDX-License-Identifier: Apache-2.0
 *              See LICENSE.md in the project root for the full license text.
 *
 * @note        Your settings go between the USER CODE markers. The installer
 *              replaces the rest of this file on every update and keeps what
 *              is between them, so a setting you changed is never lost.
 */

#ifndef DTMF_CONFIG_H
#define DTMF_CONFIG_H

/* USER CODE BEGIN DTMF_CONFIGURATION */

/* ---- Sending -------------------------------------------------------------------------------- */

/* One of the two. Only the code for that one is compiled:

       DTMF_OUTPUT_PWM   a PWM channel of a timer, with a resistor and a capacitor on its pin
       DTMF_OUTPUT_NONE  nothing, for a project that only listens */
#define DTMF_OUTPUT             DTMF_OUTPUT_PWM

/* The timer, its channel, and its clock in MHz. Not a timer of 32 bits, and nothing else may use
   it. */
#define DTMF_TIMER              htim3
#define DTMF_PWM_CHANNEL        TIM_CHANNEL_1
#define DTMF_TIMER_MHZ          72U

/* How long a key sounds, and how quiet it is after each, in ms. 40U or more, which is the least a
   telephone exchange has to hear. 100U is heard everywhere. */
#define DTMF_ON_MS              100U
#define DTMF_OFF_MS             100U

/* How loud, in percent of all the pin can do: 1U to 100U. */
#define DTMF_LEVEL              80U

/* ---- Listening ------------------------------------------------------------------------------ */

/* One of the two, and again only the code for that one is compiled:

       DTMF_INPUT_ADC   the sound comes in on a pin of the ADC
       DTMF_INPUT_NONE  nothing, for a project that only sends */
#define DTMF_INPUT              DTMF_INPUT_NONE

/* The ADC, the bits of its resolution, the timer that triggers it, and the clock of that timer in
   MHz. Not the timer that sends. */
#define DTMF_ADC                hadc1
#define DTMF_ADC_BITS           12U
#define DTMF_ADC_TIMER          htim2
#define DTMF_ADC_TIMER_MHZ      72U

/* The weakest tone that counts, in percent of the loudest the ADC can take: 1U to 50U. At 1U, a
   3.3 V ADC hears a tone that moves 20 mV up and 20 mV down. Raise it when something that is not
   meant for you is heard. */
#define DTMF_MIN_LEVEL          1U

/* How long a key has to sound to count, in ms: 40U to 1000U. 40U hears everything a telephone
   exchange has to hear. Music and voices are taken for a key less often with more, at 80U about 30
   times less. People hold a key for 100 ms and longer, and most devices do too. */
#define DTMF_MIN_MS             40U

/* ---- Both ----------------------------------------------------------------------------------- */

/* How long your loop may stay away from dtmf_process() and dtmf_read(), in ms: 10U to 500U. Each ms
   takes 64 bytes of memory for sending, and 16 for listening. */
#define DTMF_BUFFER_MS          20U

/* USER CODE END DTMF_CONFIGURATION */

#endif /* DTMF_CONFIG_H */
