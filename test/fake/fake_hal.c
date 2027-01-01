/**
 * @file        fake_hal.c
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

/*
 * ****************************************************************************************************
 * Includes
 * ****************************************************************************************************
*/

#include "fake_hal.h"
#include <string.h>

#include "dtmf.h"
#include "osal.h"
#include "unity.h"

/*
 * ****************************************************************************************************
 * Macros
 * ****************************************************************************************************
*/

/* A DMA of the newer families counts bytes, and the others samples. */
#if defined(DMA_LINKEDLIST)
#define FAKE_COUNT              2U
#else
#define FAKE_COUNT              1U
#endif

/* With a data cache, the DMA sees the memory and not what the CPU wrote last. */
#if defined(__DCACHE_PRESENT)
#define FAKE_MEMORY(dma)        ((dma).memory)
#else
#define FAKE_MEMORY(dma)        ((dma).ring)
#endif

/* No buffer of the library is longer than that. */
#define FAKE_RING_MAX           (32U * 500U)

/*
 * ****************************************************************************************************
 * Types
 * ****************************************************************************************************
*/

/*****************************************************************************************************/
/**
 * @brief A DMA that goes round.
 */
typedef struct
{
    DMA_HandleTypeDef *hdma;
    uint16_t          *ring;                  /**< The library's.                                 */
    uint16_t          memory[FAKE_RING_MAX];  /**< With a data cache, what is really in memory.   */
    uint32_t          size;
    uint32_t          at;
    double            step;                   /**< Seconds from one sample to the next.           */
    double            due;                    /**< When the next one is.                          */

} fake_ring_t;

/*
 * ****************************************************************************************************
 * Global variables
 * ****************************************************************************************************
*/

fake_t            fake;
DMA_HandleTypeDef fake_dma_out;
DMA_HandleTypeDef fake_dma_in;
TIM_TypeDef       fake_timer_out;
TIM_TypeDef       fake_timer_in;

/* As in main.c. */
ADC_HandleTypeDef hadc1;
TIM_HandleTypeDef htim2;
TIM_HandleTypeDef htim3;

#if defined(DMA_LINKEDLIST)
static DMA_QListTypeDef fake_lists[2];
static DMA_NodeTypeDef  fake_nodes[2];
#endif
static fake_ring_t      fake_out;
static fake_ring_t      fake_in;
static uint16_t         fake_late;
static int32_t          fake_heard[FAKE_HEARD_MAX];
static double           fake_now;

/*
 * ****************************************************************************************************
 * Private function prototypes
 * ****************************************************************************************************
*/

static void    fake_begin(fake_ring_t *ring, DMA_HandleTypeDef *hdma, const uint32_t *data,
                          uint32_t size);
static double  fake_step(const TIM_TypeDef *timer, double mhz);
static int32_t fake_play(void);
static void    fake_listen(double level);
static void    fake_moved(fake_ring_t *ring);

/*
 * ****************************************************************************************************
 * Public function implementations
 * ****************************************************************************************************
*/

/*****************************************************************************************************/
/**
 * @brief Begin again, with everything set up right.
 */
void fake_reset(void)
{
    (void)memset(&fake, 0, sizeof(fake));
    (void)memset(&fake_out, 0, sizeof(fake_out));
    (void)memset(&fake_in, 0, sizeof(fake_in));
    (void)memset(&fake_timer_out, 0, sizeof(fake_timer_out));
    (void)memset(&fake_timer_in, 0, sizeof(fake_timer_in));
    fake_now      = 0.0;
    fake.heard    = fake_heard;
    fake.pause_us = 1000U;

    hadc1.DMA_Handle = &fake_dma_in;
    htim3.Instance   = &fake_timer_out;
    htim2.Instance   = &fake_timer_in;

    hadc1.Init.ExternalTrigConv   = ADC_SOFTWARE_START + 1U;
    htim3.hdma[TIM_DMA_ID_UPDATE] = &fake_dma_out;

    /* What was there before has to go. */
    fake_timer_out.PSC = 99U;
    fake_timer_in.PSC  = 99U;
    fake_timer_out.CR2 = 0xFFFFFFFFU;
    fake_timer_in.CR2  = 0xFFFFFFFFU;

    fake_dma_setup(&fake_dma_out, 2U, 2U, true, true, DMA_MEMORY_TO_PERIPH);
    fake_dma_setup(&fake_dma_in, 2U, 2U, true, true, DMA_PERIPH_TO_MEMORY);
}

/*****************************************************************************************************/
/**
 * @brief Set a DMA up, as CubeMX would: bytes of a step, whether it moves on and goes round, and
 *        its direction.
 */
void fake_dma_setup(DMA_HandleTypeDef *hdma, uint32_t reads, uint32_t writes, bool moves,
                    bool circular, uint32_t direction)
{
#if defined(DMA_LINKEDLIST)
    const uint32_t which = (hdma == &fake_dma_out) ? 0U : 1U;
    const uint32_t moved = (direction == DMA_PERIPH_TO_MEMORY) ? DMA_DINC_INCREMENTED :
                                                                 DMA_SINC_INCREMENTED;

    /* A step of 1, 2 or 4 bytes is 0, 1 or 2 in the register. */
    fake_nodes[which].LinkRegisters[NODE_CTR1_DEFAULT_OFFSET] =
        (reads / 2U) | ((writes / 2U) << 16U) | (moves ? moved : 0U);
    fake_nodes[which].LinkRegisters[NODE_CTR2_DEFAULT_OFFSET] = direction;

    fake_lists[which].Head = &fake_nodes[which];
    hdma->LinkedListQueue  = &fake_lists[which];
    hdma->Mode             = circular ? DMA_LINKEDLIST_CIRCULAR : DMA_LINKEDLIST;
#else
    const bool     out    = (direction != DMA_PERIPH_TO_MEMORY);
    const uint32_t memory = out ? reads : writes;
    const uint32_t other  = out ? writes : reads;

    hdma->Init.Direction           = direction;
    hdma->Init.MemDataAlignment    = (memory / 2U) * DMA_MDATAALIGN_HALFWORD;
    hdma->Init.PeriphDataAlignment = (other / 2U) * DMA_PDATAALIGN_HALFWORD;
    hdma->Init.MemInc              = moves ? DMA_MINC_ENABLE : DMA_MINC_DISABLE;
    hdma->Init.Mode                = circular ? DMA_CIRCULAR : DMA_NORMAL;
#endif
    hdma->interrupts = 0U;
    hdma->left       = 0U;
}

#if defined(DMA_LINKEDLIST)
/*****************************************************************************************************/
/**
 * @brief Take the node out of the list of a DMA, or the whole list away.
 */
void fake_dma_unlink(DMA_HandleTypeDef *hdma, bool whole)
{
    hdma->LinkedListQueue->Head = NULL;
    if (whole)
    {
        hdma->LinkedListQueue = NULL;
    }
}
#endif

/*****************************************************************************************************/
/**
 * @brief Let time pass, the output play and the input listen.
 */
void fake_run(uint32_t us)
{
    const double until = fake_now + ((double)us / 1000000.0);
    bool         out   = fake.plays && !fake.dead && (fake_out.due <= until);
    bool         in    = fake.listens && (fake_in.due <= until);

    while (out || in)
    {
        /* What comes first is first. */
        if (out && (!in || (fake_out.due <= fake_in.due)))
        {
            fake_now = fake_out.due;
            TEST_ASSERT_TRUE(fake.heard_len < FAKE_HEARD_MAX);
            fake_heard[fake.heard_len] = fake_play();
            fake.heard_len++;
            fake_moved(&fake_out);
        }
        else
        {
            fake_now = fake_in.due;
            fake_listen(fake.source(fake_now));
            fake.taken++;
            fake_moved(&fake_in);
        }

        out = fake.plays && !fake.dead && (fake_out.due <= until);
        in  = fake.listens && (fake_in.due <= until);
    }

    fake_now = until;
}

/*****************************************************************************************************/
/**
 * @brief The time since fake_reset(), in seconds.
 */
double fake_seconds(void)
{
    return fake_now;
}

/*****************************************************************************************************/
/**
 * @brief The tick.
 */
uint32_t HAL_GetTick(void)
{
    /* It goes past the end of its 32 bits in the first test that takes a second. */
    return 0xFFFFFC18U + (uint32_t)((fake_now * 1000.0) + 0.000001);
}

/*****************************************************************************************************/
/**
 * @brief Let some time pass.
 */
void osal_pause(void)
{
    fake.pauses++;
    fake_run(fake.pause_us);
}

/*****************************************************************************************************/
/**
 * @brief Let the ADC run, with the length in samples. It waits for its timer.
 */
HAL_StatusTypeDef HAL_ADC_Start_DMA(ADC_HandleTypeDef *hadc, uint32_t *data, uint32_t length)
{
    TEST_ASSERT_EQUAL_PTR(&hadc1, hadc);
    fake_begin(&fake_in, &fake_dma_in, data, length);

    return fake.deaf ? HAL_ERROR : HAL_OK;
}

/*****************************************************************************************************/
/**
 * @brief The timer takes its new period.
 */
HAL_StatusTypeDef HAL_TIM_GenerateEvent(TIM_HandleTypeDef *htim, uint32_t source)
{
    TEST_ASSERT_TRUE((htim == &htim2) || (htim == &htim3));
    TEST_ASSERT_EQUAL_UINT32(TIM_EVENTSOURCE_UPDATE, source);
    TEST_ASSERT_TRUE(htim->Instance->ARR <= 65535U);

    return HAL_OK;
}

/*****************************************************************************************************/
/**
 * @brief The timer that triggers the ADC starts.
 */
HAL_StatusTypeDef HAL_TIM_Base_Start(TIM_HandleTypeDef *htim)
{
    TEST_ASSERT_EQUAL_PTR(&htim2, htim);
    TEST_ASSERT_EQUAL_HEX32(TIM_TRGO_UPDATE, htim->Instance->CR2 & TIM_CR2_MMS);
    TEST_ASSERT_EQUAL_HEX32(0xFFFFFFFFU & ~TIM_CR2_MMS, htim->Instance->CR2 & ~TIM_CR2_MMS);

    fake_in.step = fake_step(&fake_timer_in, (double)DTMF_ADC_TIMER_MHZ);
    fake_in.due  = fake_now + fake_in.step;
    fake.listens = !fake.no_timer;

    return fake.no_timer ? HAL_ERROR : HAL_OK;
}

/*****************************************************************************************************/
/**
 * @brief A PWM pin goes on.
 */
HAL_StatusTypeDef HAL_TIM_PWM_Start(TIM_HandleTypeDef *htim, uint32_t channel)
{
    TEST_ASSERT_EQUAL_PTR(&htim3, htim);
    fake.pin = channel + 1U;

    return HAL_OK;
}

/*****************************************************************************************************/
/**
 * @brief Let the DMA write a pulse in each period, with the length as the DMA counts it.
 */
HAL_StatusTypeDef HAL_TIM_DMABurst_MultiWriteStart(TIM_HandleTypeDef *htim, uint32_t base,
                                                   uint32_t source, const uint32_t *data,
                                                   uint32_t burst, uint32_t length)
{
    TEST_ASSERT_EQUAL_PTR(&htim3, htim);
    TEST_ASSERT_EQUAL_UINT32(DTMF_PWM_CHANNEL + 1U, fake.pin);
    TEST_ASSERT_EQUAL_UINT32(TIM_DMABASE_CCR1 + (DTMF_PWM_CHANNEL / 4U), base);
    TEST_ASSERT_EQUAL_UINT32(TIM_DMA_UPDATE, source);
    TEST_ASSERT_EQUAL_UINT32(TIM_DMABURSTLENGTH_1TRANSFER, burst);
    TEST_ASSERT_EQUAL_UINT32(0U, length % FAKE_COUNT);

    fake_begin(&fake_out, &fake_dma_out, data, length / FAKE_COUNT);
    fake_out.step = fake_step(&fake_timer_out, (double)DTMF_TIMER_MHZ);
    fake_out.due  = fake_now + fake_out.step;
    fake.rate     = 1.0 / fake_out.step;
    fake.plays    = !fake.refuses;

    return fake.refuses ? HAL_ERROR : HAL_OK;
}

/*****************************************************************************************************/
/**
 * @brief What the CPU wrote goes to the memory.
 */
void SCB_CleanDCache_by_Addr(uint32_t *address, int32_t size)
{
    TEST_ASSERT_EQUAL_PTR(fake_out.ring != NULL ? (void *)fake_out.ring : (void *)address, address);
    TEST_ASSERT_EQUAL_UINT32(0U, (uint32_t)((uintptr_t)address % 32U));
    TEST_ASSERT_EQUAL_INT32(0, size % 32);
    (void)memcpy(fake_out.memory, address, (size_t)size);
}

/*****************************************************************************************************/
/**
 * @brief What the DMA wrote is what the CPU reads.
 */
void SCB_InvalidateDCache_by_Addr(uint32_t *address, int32_t size)
{
    TEST_ASSERT_EQUAL_PTR(fake_in.ring, address);
    TEST_ASSERT_EQUAL_UINT32(0U, (uint32_t)((uintptr_t)address % 32U));
    TEST_ASSERT_EQUAL_INT32((int32_t)(fake_in.size * sizeof(uint16_t)), size);
    TEST_ASSERT_EQUAL_INT32(0, size % 32);
    (void)memcpy(address, fake_in.memory, (size_t)size);
}

/*
 * ****************************************************************************************************
 * Private function implementations
 * ****************************************************************************************************
*/

/*****************************************************************************************************/
/**
 * @brief Take a buffer to go round in. The HAL turns the interrupts on.
 *
 * @param[out]    ring   The DMA that goes round.
 * @param[in,out] hdma   Its handle.
 * @param[in]     data   The buffer.
 * @param[in]     size   Samples of it.
 */
static void fake_begin(fake_ring_t *ring, DMA_HandleTypeDef *hdma, const uint32_t *data,
                       uint32_t size)
{
    /* That also keeps a GPDMA within the 65535 bytes that it can count. */
    TEST_ASSERT_TRUE(size <= FAKE_RING_MAX);

    ring->hdma       = hdma;
    ring->ring       = (uint16_t *)(uintptr_t)data;
    ring->size       = size;
    ring->at         = 0U;
    hdma->left       = size * FAKE_COUNT;
    hdma->interrupts = DMA_IT_HT | DMA_IT_TC | 0x80U;
}

/*****************************************************************************************************/
/**
 * @brief Seconds from one round of a timer to the next.
 *
 * @param[in] timer  The timer.
 * @param[in] mhz    Its clock.
 * @return The time.
 */
static double fake_step(const TIM_TypeDef *timer, double mhz)
{
    return ((double)(timer->PSC + 1U) * (double)(timer->ARR + 1U)) / (mhz * 1000000.0);
}

/*****************************************************************************************************/
/**
 * @brief The next sample of the output.
 *
 * @return -32768 to 32767.
 */
static int32_t fake_play(void)
{
    const uint32_t pulse = FAKE_MEMORY(fake_out)[fake_out.at];

    /* A pulse longer than the period never ends. */
    TEST_ASSERT_TRUE(pulse <= fake_timer_out.ARR);

    return (int32_t)((pulse * 65536U) / (fake_timer_out.ARR + 1U)) - 32768;
}

/*****************************************************************************************************/
/**
 * @brief Take a sample from the pin.
 *
 * @param[in] level  0 to 1 of the supply.
 */
static void fake_listen(double level)
{
    /* The DMA counts a sample before it is in the memory. As long as it can be here: until the next
       one comes. */
    const uint32_t before = (fake_in.at + fake_in.size - 1U) % fake_in.size;

    FAKE_MEMORY(fake_in)[before] = fake_late;
    fake_late = (uint16_t)(level * (double)((1UL << DTMF_ADC_BITS) - 1UL));
}

/*****************************************************************************************************/
/**
 * @brief Go on to the next sample. The counter never shows 0, it starts again at once.
 *
 * @param[in,out] ring  The DMA that goes round.
 */
static void fake_moved(fake_ring_t *ring)
{
    ring->due += ring->step;
    if (ring->hdma != NULL)
    {
        ring->at         = (ring->at + 1U) % ring->size;
        ring->hdma->left = (ring->size - ring->at) * FAKE_COUNT;
    }
}
