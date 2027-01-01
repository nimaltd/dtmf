/**
 * @file        dtmf_priv.h
 * @brief       What the files of dtmf share. Not for your code.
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

#ifndef DTMF_PRIV_H
#define DTMF_PRIV_H

/*
 * ****************************************************************************************************
 * Includes
 * ****************************************************************************************************
*/

#include "dtmf.h"

#ifdef __cplusplus
extern "C"
{
#endif

/*
 * ****************************************************************************************************
 * Macros
 * ****************************************************************************************************
*/

/* What the DMA counts in: a GPDMA counts bytes, and the others samples. */
#if defined(DMA_LINKEDLIST)
#define DTMF_DMA_COUNT          2U
#else
#define DTMF_DMA_COUNT          1U
#endif

/* A telephone has nothing above 3400 Hz, so 8000 samples a second hold all there is to hear. */
#define DTMF_INPUT_RATE         8000U

/* Four rows with a low tone each, and four columns with a high one. */
#define DTMF_LINES              4U
#define DTMF_KEYS               16U

/*
 * ****************************************************************************************************
 * Constants
 * ****************************************************************************************************
*/

/* The keys, row after row as on a telephone, and then a '\0'. */
extern const char dtmf_keys[DTMF_KEYS + 1U];

/*
 * ****************************************************************************************************
 * Private function prototypes, shared
 * ****************************************************************************************************
*/

#if (DTMF_OUTPUT == DTMF_OUTPUT_PWM)
dtmf_err_t dtmf_output_init(void);
#endif
#if (DTMF_INPUT == DTMF_INPUT_ADC)
dtmf_err_t dtmf_input_init(void);
#endif

#if (DTMF_OUTPUT == DTMF_OUTPUT_PWM) || (DTMF_INPUT == DTMF_INPUT_ADC)
bool       dtmf_dma_ok(const DMA_HandleTypeDef *hdma, uint32_t direction);
uint32_t   dtmf_dma_at(const DMA_HandleTypeDef *hdma, uint32_t size);
void       dtmf_timer_set(TIM_HandleTypeDef *htim, uint32_t period);
#endif

#ifdef __cplusplus
}
#endif

#endif /* DTMF_PRIV_H */
