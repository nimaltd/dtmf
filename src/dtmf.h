/**
 * @file        dtmf.h
 * @brief       DTMF, the tones of a telephone's keys: sends them, and hears which key was pressed.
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
 */

#ifndef DTMF_H
#define DTMF_H

/*
 * ****************************************************************************************************
 * Includes
 * ****************************************************************************************************
*/

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "main.h"
#include "dtmf_config.h"
#include "dtmf_version.h"

/*
 * ****************************************************************************************************
 * Configuration checks
 * ****************************************************************************************************
*/

/* What DTMF_OUTPUT and DTMF_INPUT can be. They start at 1, as a misspelt name counts as 0. */
#define DTMF_OUTPUT_PWM         1
#define DTMF_OUTPUT_NONE        2

#define DTMF_INPUT_ADC          1
#define DTMF_INPUT_NONE         2

#ifndef DTMF_OUTPUT
#error "DTMF_OUTPUT is not defined. Add it to dtmf_config.h"
#elif (DTMF_OUTPUT != DTMF_OUTPUT_PWM) && (DTMF_OUTPUT != DTMF_OUTPUT_NONE)
#error "DTMF_OUTPUT must be one of the DTMF_OUTPUT_ values listed in dtmf_config.h"
#elif (DTMF_OUTPUT == DTMF_OUTPUT_PWM)
#ifndef DTMF_TIMER_MHZ
#error "DTMF_TIMER_MHZ is not defined. Add it to dtmf_config.h"
#elif (DTMF_TIMER_MHZ < 4U) || (DTMF_TIMER_MHZ > 1000U)
#error "DTMF_TIMER_MHZ must be 4U to 1000U"
#endif
#endif

#ifndef DTMF_INPUT
#error "DTMF_INPUT is not defined. Add it to dtmf_config.h"
#elif (DTMF_INPUT != DTMF_INPUT_ADC) && (DTMF_INPUT != DTMF_INPUT_NONE)
#error "DTMF_INPUT must be one of the DTMF_INPUT_ values listed in dtmf_config.h"
#elif (DTMF_INPUT == DTMF_INPUT_ADC)
#ifndef DTMF_ADC_TIMER_MHZ
#error "DTMF_ADC_TIMER_MHZ is not defined. Add it to dtmf_config.h"
#elif (DTMF_ADC_TIMER_MHZ < 1U) || (DTMF_ADC_TIMER_MHZ > 500U)
#error "DTMF_ADC_TIMER_MHZ must be 1U to 500U"
#endif
#ifndef DTMF_ADC_BITS
#error "DTMF_ADC_BITS is not defined. Add it to dtmf_config.h"
#elif (DTMF_ADC_BITS < 8U) || (DTMF_ADC_BITS > 16U)
#error "DTMF_ADC_BITS must be 8U to 16U"
#endif
#endif

#ifndef DTMF_ON_MS
#error "DTMF_ON_MS is not defined. Add it to dtmf_config.h"
#elif (DTMF_ON_MS < 40U) || (DTMF_ON_MS > 10000U)
#error "DTMF_ON_MS must be 40U to 10000U"
#endif

#ifndef DTMF_OFF_MS
#error "DTMF_OFF_MS is not defined. Add it to dtmf_config.h"
#elif (DTMF_OFF_MS < 40U) || (DTMF_OFF_MS > 10000U)
#error "DTMF_OFF_MS must be 40U to 10000U"
#endif

#ifndef DTMF_LEVEL
#error "DTMF_LEVEL is not defined. Add it to dtmf_config.h"
#elif (DTMF_LEVEL < 1U) || (DTMF_LEVEL > 100U)
#error "DTMF_LEVEL must be 1U to 100U"
#endif

#ifndef DTMF_MIN_LEVEL
#error "DTMF_MIN_LEVEL is not defined. Add it to dtmf_config.h"
#elif (DTMF_MIN_LEVEL < 1U) || (DTMF_MIN_LEVEL > 50U)
#error "DTMF_MIN_LEVEL must be 1U to 50U"
#endif

#ifndef DTMF_MIN_MS
#error "DTMF_MIN_MS is not defined. Add it to dtmf_config.h"
#elif (DTMF_MIN_MS < 40U) || (DTMF_MIN_MS > 1000U)
#error "DTMF_MIN_MS must be 40U to 1000U"
#endif

#ifndef DTMF_BUFFER_MS
#error "DTMF_BUFFER_MS is not defined. Add it to dtmf_config.h"
#elif (DTMF_BUFFER_MS < 10U) || (DTMF_BUFFER_MS > 500U)
#error "DTMF_BUFFER_MS must be 10U to 500U"
#endif

#ifdef __cplusplus
extern "C"
{
#endif

/*
 * ****************************************************************************************************
 * Types
 * ****************************************************************************************************
*/

/*****************************************************************************************************/
/**
 * @brief Error values returned by every function.
 */
typedef enum
{
    DTMF_ERR_NONE    = 0, /**< Done, or with _nb: started.                                        */
    DTMF_ERR_BUSY    = 1, /**< Keys are being sent.                                               */
    DTMF_ERR_STOPPED = 2, /**< dtmf_stop() ended the sending.                                     */
    DTMF_ERR_KEY     = 3, /**< There is something in the text that is not a key.                  */
    DTMF_ERR_TIMEOUT = 4, /**< No key was heard in the time there was for it.                     */
    DTMF_ERR_LATE    = 5, /**< Your loop stayed away for longer than DTMF_BUFFER_MS, and a tone
                               was spoilt.                                                        */
    DTMF_ERR_OUTPUT  = 6, /**< The timer that sends or its DMA are not set up right, or stand
                               still.                                                             */
    DTMF_ERR_INPUT   = 7, /**< The ADC, its timer or its DMA are not set up right.                */

} dtmf_err_t;

/*
 * ****************************************************************************************************
 * Public function prototypes
 * ****************************************************************************************************
*/

/*****************************************************************************************************/
/**
 * @brief Start what dtmf_config.h names. Call it once, after CubeMX has set everything up.
 */
dtmf_err_t dtmf_init(void);

#if (DTMF_OUTPUT == DTMF_OUTPUT_PWM)
/*****************************************************************************************************/
/**
 * @brief Send keys, "0123456789*#ABCD", and return once they are out. 10 keys take 2 seconds.
 */
dtmf_err_t dtmf_send(const char *keys);

/*****************************************************************************************************/
/**
 * @brief Start sending keys and return at once. They have to stay where they are until all are out.
 */
dtmf_err_t dtmf_send_nb(const char *keys);

/*****************************************************************************************************/
/**
 * @brief Go on with what dtmf_send_nb() started: DTMF_ERR_BUSY until all keys are out. Call it on
 *        every pass of the loop.
 */
dtmf_err_t dtmf_process(void);

/*****************************************************************************************************/
/**
 * @brief End the sending, in the middle of a key as well, and return once it is quiet.
 */
dtmf_err_t dtmf_stop(void);
#endif

#if (DTMF_INPUT != DTMF_INPUT_NONE)
/*****************************************************************************************************/
/**
 * @brief Wait for a key for up to timeout_ms. With 0, say at once whether there is one.
 */
dtmf_err_t dtmf_read(char *key, uint32_t timeout_ms);

/*****************************************************************************************************/
/**
 * @brief Take count keys as a string, or fewer up to an end key. Each has timeout_ms.
 */
dtmf_err_t dtmf_reads(char *keys, uint32_t count, const char *end, uint32_t timeout_ms);

/*****************************************************************************************************/
/**
 * @brief Whether a key is still held.
 */
bool dtmf_is_pressed(char key);
#endif

#ifdef __cplusplus
}
#endif

#endif /* DTMF_H */
