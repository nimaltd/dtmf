/**
 * @file        fake_hal.h
 * @brief       A PWM, an ADC, their timers and their DMA, on a clock that only the tests move.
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

#ifndef FAKE_HAL_H
#define FAKE_HAL_H

/*
 * ****************************************************************************************************
 * Includes
 * ****************************************************************************************************
*/

#include "main.h"

/*
 * ****************************************************************************************************
 * Macros
 * ****************************************************************************************************
*/

/* Room for 14 seconds at 32 kHz. */
#define FAKE_HEARD_MAX          (32000U * 14U)

/*
 * ****************************************************************************************************
 * Types
 * ****************************************************************************************************
*/

/*****************************************************************************************************/
/**
 * @brief What the tests set, and what they look at.
 */
typedef struct
{
    /* The output. */
    int32_t  *heard;      /**< All samples it has played, -32768 to 32767.                     */
    uint32_t heard_len;   /**< How many.                                                       */
    double   rate;        /**< Samples a second.                                               */
    uint32_t pin;         /**< The channel that is on, and 1. 0 for none.                      */
    bool     plays;       /**< The DMA goes round.                                             */
    bool     refuses;     /**< The HAL returns an error.                                       */
    bool     dead;        /**< It starts, and then the DMA stands still.                       */

    /* The input. */
    double   (*source)(double seconds);    /**< What is on the pin, 0 to 1 of the supply.      */
    bool     listens;     /**< The DMA goes round.                                             */
    bool     deaf;        /**< The HAL returns an error to the ADC.                            */
    bool     no_timer;    /**< And this to its timer.                                          */
    uint32_t taken;       /**< Samples it has taken.                                           */

    /* The clock. */
    uint32_t pause_us;    /**< What osal_pause() takes.                                        */
    uint32_t pauses;      /**< Times it was called.                                            */

} fake_t;

/*
 * ****************************************************************************************************
 * Global variables
 * ****************************************************************************************************
*/

extern fake_t            fake;
extern DMA_HandleTypeDef fake_dma_out;
extern DMA_HandleTypeDef fake_dma_in;
extern TIM_TypeDef       fake_timer_out;
extern TIM_TypeDef       fake_timer_in;

/* As CubeMX has them in main.c. Its main.h does not name them. */
extern ADC_HandleTypeDef hadc1;
extern TIM_HandleTypeDef htim2;
extern TIM_HandleTypeDef htim3;

/*
 * ****************************************************************************************************
 * Public function prototypes
 * ****************************************************************************************************
*/

/*****************************************************************************************************/
/**
 * @brief Begin again, with everything set up right.
 */
void fake_reset(void);

/*****************************************************************************************************/
/**
 * @brief Set a DMA up, as CubeMX would: bytes of a step, whether it moves on and goes round, and
 *        its direction.
 */
void fake_dma_setup(DMA_HandleTypeDef *hdma, uint32_t reads, uint32_t writes, bool moves,
                    bool circular, uint32_t direction);

#if defined(DMA_LINKEDLIST)
/*****************************************************************************************************/
/**
 * @brief Take the node out of the list of a DMA, or the whole list away.
 */
void fake_dma_unlink(DMA_HandleTypeDef *hdma, bool whole);
#endif

/*****************************************************************************************************/
/**
 * @brief Let time pass, the output play and the input listen.
 */
void fake_run(uint32_t us);

/*****************************************************************************************************/
/**
 * @brief The time since fake_reset(), in seconds.
 */
double fake_seconds(void);

#endif /* FAKE_HAL_H */
