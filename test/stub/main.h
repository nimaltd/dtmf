/**
 * @file        main.h
 * @brief       Host stub standing in for the CubeMX generated main.h.
 *
 * @author      Nima Askari (NimaLTD)
 * @website     https://nimaltd.com
 * @email       nima.askari@gmail.com
 * @github      https://www.github.com/nimaltd
 *
 * @copyright   (c) 2026 Nima Askari (NimaLTD)
 *              SPDX-License-Identifier: Apache-2.0
 *              See LICENSE.md in the project root for the full license text.
 *
 * @note        This file exists only so the library can be compiled and tested
 *              on a PC. It is not part of the shipped library, and it is never
 *              on the include path of a real STM32 build. It holds as much
 *              of the HAL as dtmf looks at.
 */

#ifndef MAIN_H
#define MAIN_H

/*
 * ****************************************************************************************************
 * Includes
 * ****************************************************************************************************
*/

#include <stdbool.h>
#include <stdint.h>

/*
 * ****************************************************************************************************
 * Macros
 * ****************************************************************************************************
*/

/* As the HAL defines it with USE_FULL_ASSERT set, so the tests see a NULL
   argument stopped. The tests define assert_failed(). */
#define assert_param(expr)  ((expr) ? (void)0U : assert_failed((uint8_t *)__FILE__, __LINE__))

/* From CMSIS. */
#define __IO                volatile
#define __weak              __attribute__((weak))
#define __ALIGNED(x)        __attribute__((aligned(x)))

/* From the HAL. */
#define HAL_MAX_DELAY                   0xFFFFFFFFU
#define ADC_SOFTWARE_START              0U
#define TIM_EVENTSOURCE_UPDATE          1U
#define TIM_CR2_MMS                     0x70U
#define TIM_TRGO_UPDATE                 0x20U
#define TIM_CHANNEL_1                   0U
#define TIM_CHANNEL_2                   4U
#define TIM_CHANNEL_3                   8U
#define TIM_CHANNEL_4                   12U
#define TIM_DMA_ID_UPDATE               0U
#define TIM_DMA_UPDATE                  0x100U
#define TIM_DMABASE_CCR1                0x0DU
#define TIM_DMABURSTLENGTH_1TRANSFER    0U
#define DMA_IT_TC                       0x2U
#define DMA_IT_HT                       0x4U

/* The DMA of the newer families, such as the H5, and that of the others. */
#if defined(DMA_LINKEDLIST)
#define DMA_LINKEDLIST_CIRCULAR         0x81U
#define DMA_CTR1_SDW_LOG2               0x00000003U
#define DMA_CTR1_SINC                   0x00000008U
#define DMA_CTR1_DDW_LOG2               0x00030000U
#define DMA_CTR1_DINC                   0x00080000U
#define DMA_SRC_DATAWIDTH_HALFWORD      0x00000001U
#define DMA_SRC_DATAWIDTH_WORD          0x00000002U
#define DMA_SINC_INCREMENTED            DMA_CTR1_SINC
#define DMA_DINC_INCREMENTED            DMA_CTR1_DINC
#define DMA_DEST_DATAWIDTH_HALFWORD     0x00010000U
#define DMA_DEST_DATAWIDTH_WORD         0x00020000U
#define DMA_CTR2_SWREQ                  0x00000200U
#define DMA_CTR2_DREQ                   0x00000400U
#define DMA_MEMORY_TO_PERIPH            DMA_CTR2_DREQ
#define DMA_MEMORY_TO_MEMORY            DMA_CTR2_SWREQ
#define NODE_CTR1_DEFAULT_OFFSET        0U
#define NODE_CTR2_DEFAULT_OFFSET        1U
#else
#define DMA_NORMAL                      0U
#define DMA_CIRCULAR                    0x20U
#define DMA_MINC_DISABLE                0U
#define DMA_MINC_ENABLE                 0x80U
#define DMA_PDATAALIGN_BYTE             0U
#define DMA_PDATAALIGN_HALFWORD         0x100U
#define DMA_PDATAALIGN_WORD             0x200U
#define DMA_MDATAALIGN_BYTE             0U
#define DMA_MDATAALIGN_HALFWORD         0x400U
#define DMA_MDATAALIGN_WORD             0x800U
#define DMA_MEMORY_TO_PERIPH            0x10U
#define DMA_MEMORY_TO_MEMORY            0x4000U
#endif
#define DMA_PERIPH_TO_MEMORY            0U

#define MODIFY_REG(reg, clear, set)             ((reg) = (((reg) & ~(clear)) | (set)))
#define __HAL_TIM_SET_PRESCALER(htim, value)    ((htim)->Instance->PSC = (value))
#define __HAL_TIM_SET_AUTORELOAD(htim, value)   ((htim)->Instance->ARR = (value))
#define __HAL_DMA_GET_COUNTER(hdma)             ((hdma)->left)
#define __HAL_DMA_DISABLE_IT(hdma, its)         ((hdma)->interrupts &= ~(its))

/* The real one compares the address with those of the chip's timers. */
#define IS_TIM_32B_COUNTER_INSTANCE(timer)      ((timer)->is_wide)

/*
 * ****************************************************************************************************
 * Types
 * ****************************************************************************************************
*/

/* As much of the HAL's own as dtmf looks at. */
typedef enum { HAL_OK = 0, HAL_ERROR = 1, HAL_BUSY = 2, HAL_TIMEOUT = 3, } HAL_StatusTypeDef;
#if defined(DMA_LINKEDLIST)
typedef struct { uint32_t LinkRegisters[8]; } DMA_NodeTypeDef;
typedef struct { DMA_NodeTypeDef *Head; } DMA_QListTypeDef;
#else
typedef struct
{
    uint32_t Direction;
    uint32_t MemInc;
    uint32_t PeriphDataAlignment;
    uint32_t MemDataAlignment;
    uint32_t Mode;

} DMA_InitTypeDef;
#endif
typedef struct
{
#if defined(DMA_LINKEDLIST)
    uint32_t         Mode;
    DMA_QListTypeDef *LinkedListQueue;
#else
    DMA_InitTypeDef  Init;
#endif
    uint32_t         left;        /* What the counter in the hardware says. */
    uint32_t         interrupts;  /* The ones that are on.                  */

} DMA_HandleTypeDef;
typedef struct { uint32_t ExternalTrigConv; } ADC_InitTypeDef;
typedef struct { ADC_InitTypeDef Init; DMA_HandleTypeDef *DMA_Handle; } ADC_HandleTypeDef;
typedef struct { uint32_t CR2; uint32_t PSC; uint32_t ARR; bool is_wide; } TIM_TypeDef;
typedef struct { TIM_TypeDef *Instance; DMA_HandleTypeDef *hdma[7]; } TIM_HandleTypeDef;

/*
 * ****************************************************************************************************
 * Public function prototypes
 * ****************************************************************************************************
*/

/*****************************************************************************************************/
/**
 * @brief Where a failed assert_param lands. The tests define it.
 */
void assert_failed(uint8_t *file, uint32_t line);

/*****************************************************************************************************/
/**
 * @brief What osal takes from CMSIS and the HAL, for arm_build.sh. The tests have an osal of their
 *        own, in fake/.
 */
uint32_t __get_IPSR(void);
uint32_t __get_PRIMASK(void);
void     __set_PRIMASK(uint32_t priMask);
void     __disable_irq(void);
void     HAL_Delay(uint32_t Delay);

/*****************************************************************************************************/
/**
 * @brief The HAL, as fake_hal.c has it.
 */
uint32_t          HAL_GetTick(void);
HAL_StatusTypeDef HAL_ADC_Start_DMA(ADC_HandleTypeDef *hadc, uint32_t *data, uint32_t length);
HAL_StatusTypeDef HAL_TIM_GenerateEvent(TIM_HandleTypeDef *htim, uint32_t source);
HAL_StatusTypeDef HAL_TIM_Base_Start(TIM_HandleTypeDef *htim);
HAL_StatusTypeDef HAL_TIM_PWM_Start(TIM_HandleTypeDef *htim, uint32_t channel);
HAL_StatusTypeDef HAL_TIM_DMABurst_MultiWriteStart(TIM_HandleTypeDef *htim, uint32_t base,
                                                   uint32_t source, const uint32_t *data,
                                                   uint32_t burst, uint32_t length);

/*****************************************************************************************************/
/**
 * @brief The data cache of CMSIS, as fake_hal.c has it, for a build with __DCACHE_PRESENT.
 */
void SCB_CleanDCache_by_Addr(uint32_t *address, int32_t size);
void SCB_InvalidateDCache_by_Addr(uint32_t *address, int32_t size);

#endif /* MAIN_H */
