/**
 * @file        dtmf.c
 * @brief       DTMF, the tones of a telephone's keys: the start, and what the two halves share.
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

/*
 * ****************************************************************************************************
 * Includes
 * ****************************************************************************************************
*/

#include "dtmf.h"
#include "dtmf_priv.h"

/*
 * ****************************************************************************************************
 * Constants
 * ****************************************************************************************************
*/

const char dtmf_keys[DTMF_KEYS + 1U] = "123A456B789C*0#D";

/*
 * ****************************************************************************************************
 * Public function implementations
 * ****************************************************************************************************
*/

/*****************************************************************************************************/
/**
 * @brief Start what dtmf_config.h names. Call it once, after CubeMX has set everything up.
 *
 * @return DTMF_ERR_NONE, or DTMF_ERR_OUTPUT or DTMF_ERR_INPUT when that one is not set up right.
 */
dtmf_err_t dtmf_init(void)
{
    dtmf_err_t err = DTMF_ERR_NONE;

#if (DTMF_OUTPUT == DTMF_OUTPUT_PWM)
    err = dtmf_output_init();
#endif

#if (DTMF_INPUT == DTMF_INPUT_ADC)
    if (err == DTMF_ERR_NONE)
    {
        err = dtmf_input_init();
    }
#endif

    return err;
}

/*
 * ****************************************************************************************************
 * Private function implementations, shared
 * ****************************************************************************************************
*/

#if (DTMF_OUTPUT == DTMF_OUTPUT_PWM) || (DTMF_INPUT == DTMF_INPUT_ADC)

/*****************************************************************************************************/
/**
 * @brief Whether the DMA goes round by itself, 16 bits at a time, in the right direction.
 *
 * @param[in] hdma       The DMA, NULL when CubeMX linked none.
 * @param[in] direction  DMA_MEMORY_TO_PERIPH or DMA_PERIPH_TO_MEMORY.
 * @return true when it can be used.
 */
bool dtmf_dma_ok(const DMA_HandleTypeDef *hdma, uint32_t direction)
{
    bool ok = false;

    if (hdma != NULL)
    {
#if defined(DMA_LINKEDLIST)
        /* A GPDMA goes round as a linked list, and its setup is in the list. CubeMX starts with
           bytes, which would keep half of each sample, and an address that stands still. */
        const uint32_t moves = (direction == DMA_MEMORY_TO_PERIPH) ? DMA_SINC_INCREMENTED :
                                                                     DMA_DINC_INCREMENTED;

        ok = (hdma->Mode == DMA_LINKEDLIST_CIRCULAR) && (hdma->LinkedListQueue != NULL) &&
             (hdma->LinkedListQueue->Head != NULL) &&
             ((hdma->LinkedListQueue->Head->LinkRegisters[NODE_CTR1_DEFAULT_OFFSET] &
               (DMA_CTR1_SDW_LOG2 | DMA_CTR1_DDW_LOG2 | DMA_CTR1_SINC | DMA_CTR1_DINC)) ==
              (DMA_SRC_DATAWIDTH_HALFWORD | DMA_DEST_DATAWIDTH_HALFWORD | moves)) &&
             ((hdma->LinkedListQueue->Head->LinkRegisters[NODE_CTR2_DEFAULT_OFFSET] &
               (DMA_CTR2_DREQ | DMA_CTR2_SWREQ)) == direction);
#else
        /* Both widths: with its FIFO off, the DMA of an F2, F4, F7 or H7 writes as wide as it
           reads, and a word would go past the end of the buffer. */
        ok = (hdma->Init.Mode == DMA_CIRCULAR) && (hdma->Init.Direction == direction) &&
             (hdma->Init.MemInc == DMA_MINC_ENABLE) &&
             (hdma->Init.PeriphDataAlignment == DMA_PDATAALIGN_HALFWORD) &&
             (hdma->Init.MemDataAlignment == DMA_MDATAALIGN_HALFWORD);
#endif
    }

    return ok;
}

/*****************************************************************************************************/
/**
 * @brief Say which sample of a buffer the DMA moves next.
 *
 * @param[in] hdma  The DMA.
 * @param[in] size  Samples of the buffer it goes round in.
 * @return 0 to size - 1.
 */
uint32_t dtmf_dma_at(const DMA_HandleTypeDef *hdma, uint32_t size)
{
    return (size - (__HAL_DMA_GET_COUNTER(hdma) / DTMF_DMA_COUNT)) % size;
}

/*****************************************************************************************************/
/**
 * @brief Set how often a timer goes round, and let it take that at once.
 *
 * @param[in] htim    The timer.
 * @param[in] period  Its clocks from one sample to the next, up to 65536.
 */
void dtmf_timer_set(TIM_HandleTypeDef *htim, uint32_t period)
{
    __HAL_TIM_SET_PRESCALER(htim, 0U);
    __HAL_TIM_SET_AUTORELOAD(htim, period - 1U);
    (void)HAL_TIM_GenerateEvent(htim, TIM_EVENTSOURCE_UPDATE);
}

#endif
