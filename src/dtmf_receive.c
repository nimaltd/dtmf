/**
 * @file        dtmf_receive.c
 * @brief       Listening: finds the two tones of a key in what the ADC or your code hands over.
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
#include <string.h>

#include "dtmf_priv.h"
#include "osal.h"

#if (DTMF_INPUT == DTMF_INPUT_ADC)

/*
 * ****************************************************************************************************
 * Macros
 * ****************************************************************************************************
*/

/* The sound is judged in blocks of 8 ms, and always the last three of them together. */
#define DTMF_BLOCK              64U
#define DTMF_BLOCKS             3U

/* A key counts once it was there so many times in a row. At 40 ms these are 2, which take 4 blocks:
   a tone of 40 ms fills so many wherever it begins. */
#define DTMF_TIMES_ON           ((DTMF_MIN_MS / 8U) - 3U)

/* And it is gone once so many blocks went by without it. A gap of 40 ms empties 4, and a break of
   10 ms in the line touches 3 at the most, so it does not make two keys out of one. */
#define DTMF_BLOCKS_OFF         4U

/* Keys that were heard and not read yet. The index goes round, so it has to be a power of 2. */
#define DTMF_WAITING            16U

/* No sample can be larger than that inside. 64 of them at the worst still fit into the 32 bits of
   the filter below, whatever comes in. */
#define DTMF_LIMIT              2400

/* The weakest tone, as dtmf_power() gives it: 2048 * the amplitude * half a block, divided by 8,
   and squared. */
#define DTMF_MIN_AMPLITUDE      ((2048U * (DTMF_BLOCK / 16U) * DTMF_MIN_LEVEL) / 100U)
#define DTMF_MIN_POWER          (DTMF_MIN_AMPLITUDE * DTMF_MIN_AMPLITUDE)

/* The ADC writes round and round in here. Whole lines of a data cache. */
#define DTMF_RING               (((DTMF_BUFFER_MS * (DTMF_INPUT_RATE / 1000U)) + 15U) & ~15U)

/*
 * ****************************************************************************************************
 * Types
 * ****************************************************************************************************
*/

/*****************************************************************************************************/
/**
 * @brief One of the eight tones, for w = 2 pi * its frequency / 8000.
 */
typedef struct
{
    int16_t cos2;     /**< 4096 * 2 cos(w).                             */
    int16_t sin1;     /**< 4096 * sin(w).                               */
    int16_t turn_cos; /**< 16384 * cos(64 w): how far it turns from one */
    int16_t turn_sin; /**< 16384 * sin(64 w): block to the next.        */

} dtmf_tone_t;

/*****************************************************************************************************/
/**
 * @brief How much of a tone is in a block, and where in its turn it is.
 */
typedef struct
{
    int32_t cosine; /**< Its length is the amplitude, 4 for each step. */
    int32_t sine;   /**< Its angle is the phase at the block's end.    */

} dtmf_vector_t;

/*****************************************************************************************************/
/**
 * @brief What is left of a block once it is measured.
 */
typedef struct
{
    dtmf_vector_t row;    /**< The strongest tone of the rows.       */
    dtmf_vector_t column; /**< And that of the columns.              */
    uint32_t      power;  /**< The power of both.                    */
    uint32_t      energy; /**< And of all there was, twice as large. */

} dtmf_block_t;

/*
 * ****************************************************************************************************
 * Constants
 * ****************************************************************************************************
*/

/* The rows, then the columns. */
static const dtmf_tone_t dtmf_tones[2U * DTMF_LINES] =
{
    { 6995, 2132, -14551,  -7530 }, /*  697 Hz */
    { 6739, 2329,   8779,  13833 }, /*  770 Hz */
    { 6425, 2541,   6601, -14995 }, /*  852 Hz */
    { 6055, 2759, -16131,  -2868 }, /*  941 Hz */
    { 4768, 3331,  -7712, -14455 }, /* 1209 Hz */
    { 4081, 3552,  -6222, -15156 }, /* 1336 Hz */
    { 3271, 3755,   6601, -14995 }, /* 1477 Hz */
    { 2329, 3927,  15077,   6412 }, /* 1633 Hz */
};

/*
 * ****************************************************************************************************
 * Global variables
 * ****************************************************************************************************
*/

/* CubeMX makes them. */
extern ADC_HandleTypeDef DTMF_ADC;
extern TIM_HandleTypeDef DTMF_ADC_TIMER;

static struct
{
    /* The filter. */
    int32_t       mean;       /**< 256 * the level the signal swings around.        */
    int32_t       in[2][2];   /**< For each half, the last two that went in.        */
    int32_t       out[2][2];  /**< And the last two that came out.                  */

    /* The blocks. */
    int16_t       samples[DTMF_BLOCK];
    uint32_t      filled;     /**< Samples in there.                                */
    dtmf_block_t  blocks[DTMF_BLOCKS]; /**< The last ones, the newest at the end.   */
    uint32_t      heard;      /**< Key of the newest, DTMF_KEYS for none.           */
    uint32_t      count;      /**< Blocks in a row with that key.                   */
    uint32_t      times;      /**< Times in a row that it was surely there.         */
    uint32_t      missing;    /**< Blocks in a row without the key that is held.    */
    uint32_t      held;       /**< The key that is held, DTMF_KEYS for none.        */

    /* What waits for dtmf_read(). */
    char          waiting[DTMF_WAITING];
    uint32_t      put;        /**< Keys written in there so far.                    */
    uint32_t      taken;      /**< Keys taken out of there so far.                  */

    /* The ring. */
    uint32_t      at;         /**< The next sample of it to look at.                */

} dtmf_in;

static __IO __ALIGNED(32) uint16_t dtmf_ring[DTMF_RING];

/*
 * ****************************************************************************************************
 * Private function prototypes
 * ****************************************************************************************************
*/

static void          dtmf_listen(void);
static void          dtmf_sample(int32_t sample);
static int32_t       dtmf_biquad(uint32_t half, int32_t sample, int32_t b1, int32_t a1, int32_t a2);
static void          dtmf_judge(void);
static bool          dtmf_sure(uint32_t row, uint32_t column);
static dtmf_vector_t dtmf_drift(uint32_t tone, dtmf_vector_t before, dtmf_vector_t now);
static uint32_t      dtmf_strongest(uint32_t first, dtmf_vector_t *vector);
static dtmf_vector_t dtmf_measure(const dtmf_tone_t *tone);
static uint32_t      dtmf_power(dtmf_vector_t vector);

/*
 * ****************************************************************************************************
 * Public function implementations
 * ****************************************************************************************************
*/

/*****************************************************************************************************/
/**
 * @brief Wait for a key for up to timeout_ms. With 0, say at once whether there is one.
 *
 * @param[out] key         The key: '0' to '9', '*', '#' or 'A' to 'D'. '\0' without one.
 * @param[in]  timeout_ms  How long to wait for it. HAL_MAX_DELAY waits for ever.
 * @return DTMF_ERR_NONE with a key, or DTMF_ERR_TIMEOUT.
 */
dtmf_err_t dtmf_read(char *key, uint32_t timeout_ms)
{
    dtmf_err_t     err   = DTMF_ERR_TIMEOUT;
    const uint32_t start = HAL_GetTick();
    bool           over;

    assert_param(key != NULL);

    *key = '\0';
    do
    {
        over = (timeout_ms != HAL_MAX_DELAY) && ((HAL_GetTick() - start) >= timeout_ms);

        dtmf_listen();
        if (dtmf_in.taken != dtmf_in.put)
        {
            *key = dtmf_in.waiting[dtmf_in.taken % DTMF_WAITING];
            dtmf_in.taken++;
            err = DTMF_ERR_NONE;
        }
        else if (!over)
        {
#if (DTMF_OUTPUT != DTMF_OUTPUT_NONE)
            /* What dtmf_send_nb() started goes on while this one waits. */
            (void)dtmf_process();
#endif
            osal_pause();
        }
        else
        {
            /* Nothing in all that time. */
        }
    }
    while ((err != DTMF_ERR_NONE) && !over);

    return err;
}

/*****************************************************************************************************/
/**
 * @brief Take count keys as a string, or fewer up to an end key. Each has timeout_ms.
 *
 * @param[out] keys        The keys in their order, and a '\0' after the last. Room for count + 1.
 * @param[in]  count       How many keys to take.
 * @param[in]  end         The key that ends it before that, "#" for example, and is not kept.
 *                         Any of them when there are more, and NULL for none.
 * @param[in]  timeout_ms  How long to wait for each key. HAL_MAX_DELAY waits for ever.
 * @return DTMF_ERR_NONE with count keys or an end key, or DTMF_ERR_TIMEOUT. The keys that came
 *         before that are there all the same.
 */
dtmf_err_t dtmf_reads(char *keys, uint32_t count, const char *end, uint32_t timeout_ms)
{
    dtmf_err_t err   = DTMF_ERR_NONE;
    uint32_t   taken = 0U;
    bool       ended = false;

    assert_param(keys != NULL);

    while ((err == DTMF_ERR_NONE) && (taken < count) && !ended)
    {
        err = dtmf_read(&keys[taken], timeout_ms);
        if (err == DTMF_ERR_NONE)
        {
            ended  = (end != NULL) && (strchr(end, keys[taken]) != NULL);
            taken += ended ? 0U : 1U;
        }
    }

    keys[taken] = '\0';

    return err;
}

/*****************************************************************************************************/
/**
 * @brief Whether a key is still held.
 *
 * @param[in] key  One that dtmf_read() gave.
 * @return true while it sounds, and for about 40 ms after.
 */
bool dtmf_is_pressed(char key)
{
    dtmf_listen();

    return (dtmf_in.held != DTMF_KEYS) && (dtmf_keys[dtmf_in.held] == key);
}

/*
 * ****************************************************************************************************
 * Private function implementations, shared
 * ****************************************************************************************************
*/

/*****************************************************************************************************/
/**
 * @brief Begin to listen.
 *
 * @return DTMF_ERR_NONE, or DTMF_ERR_INPUT when the ADC, its timer or its DMA are not set up right.
 */
dtmf_err_t dtmf_input_init(void)
{
    dtmf_err_t err = DTMF_ERR_NONE;

    (void)memset(&dtmf_in, 0, sizeof(dtmf_in));
    dtmf_in.held = DTMF_KEYS;

    /* Started by software it would run as fast as it can. */
    if (!dtmf_dma_ok(DTMF_ADC.DMA_Handle, DMA_PERIPH_TO_MEMORY) ||
        (DTMF_ADC_TIMER.Instance == NULL) || (DTMF_ADC.Init.ExternalTrigConv == ADC_SOFTWARE_START))
    {
        err = DTMF_ERR_INPUT;
    }
    else
    {
        MODIFY_REG(DTMF_ADC_TIMER.Instance->CR2, TIM_CR2_MMS, TIM_TRGO_UPDATE);
        dtmf_timer_set(&DTMF_ADC_TIMER, (DTMF_ADC_TIMER_MHZ * 1000000U) / DTMF_INPUT_RATE);

        if ((HAL_ADC_Start_DMA(&DTMF_ADC, (uint32_t *)(uintptr_t)dtmf_ring, DTMF_RING) != HAL_OK) ||
            (HAL_TIM_Base_Start(&DTMF_ADC_TIMER) != HAL_OK))
        {
            err = DTMF_ERR_INPUT;
        }

        /* The HAL turned the DMA's interrupts on, two for each round. The place it writes to is
           enough here. */
        __HAL_DMA_DISABLE_IT(DTMF_ADC.DMA_Handle, DMA_IT_HT | DMA_IT_TC);
    }

    return err;
}

/*
 * ****************************************************************************************************
 * Private function implementations
 * ****************************************************************************************************
*/

/*****************************************************************************************************/
/**
 * @brief Listen to what the ADC has written since the last time.
 */
static void dtmf_listen(void)
{
    /* When the loop was away for longer than a round, this is the last one. What came before it is
       lost, and a key in there with it. */
    const uint32_t end = dtmf_dma_at(DTMF_ADC.DMA_Handle, DTMF_RING);

#if defined(__DCACHE_PRESENT) && (__DCACHE_PRESENT == 1U)
    SCB_InvalidateDCache_by_Addr((uint32_t *)(uintptr_t)dtmf_ring, (int32_t)sizeof(dtmf_ring));
#endif

    /* The DMA counts a sample a few clocks before it is in the memory, so the newest one waits for
       the next time. */
    while (((end + DTMF_RING - dtmf_in.at) % DTMF_RING) > 1U)
    {
        dtmf_sample((int32_t)((uint32_t)dtmf_ring[dtmf_in.at] << (16U - DTMF_ADC_BITS)) - 32768);
        dtmf_in.at = (dtmf_in.at + 1U) % DTMF_RING;
    }
}

/*****************************************************************************************************/
/**
 * @brief Filter one sample, and judge the block once it is full.
 *
 * @param[in] sample  16 bits, with a sign.
 */
static void dtmf_sample(int32_t sample)
{
    /* The level the pin rests at is never exactly the middle. Follow it, and take it off. */
    int32_t value = sample - (dtmf_in.mean / 256);

    dtmf_in.mean += value;

    /* The dial tone, 350 to 450 Hz, and the hum of the mains may be as loud as the key. This takes
       32 dB off them and leaves the lowest tone, 697 Hz, as it is. */
    value = dtmf_biquad(0U, value / 2, -7702, -6663, 3535);
    value = dtmf_biquad(1U, value, -8087, -4527, 1604);

    /* 12 bits are enough, and leave room for the sums to come. It makes the same use of the rest
       that the filter is 1.82 times louder than what goes in. */
    value = (value * 281) / 4096;
    value = (value > DTMF_LIMIT) ? DTMF_LIMIT : value;
    value = (value < -DTMF_LIMIT) ? -DTMF_LIMIT : value;

    dtmf_in.samples[dtmf_in.filled] = (int16_t)value;
    dtmf_in.filled++;
    if (dtmf_in.filled == DTMF_BLOCK)
    {
        dtmf_judge();
        dtmf_in.filled = 0U;
    }
}

/*****************************************************************************************************/
/**
 * @brief One half of the filter: y = x + b1 x1 + x2 - a1 y1 - a2 y2, the numbers times 4096.
 *
 * @param[in] half    0 or 1.
 * @param[in] sample  What goes in.
 * @param[in] b1      Puts a frequency out.
 * @param[in] a1      These two hold the ones right above it up.
 * @param[in] a2      The same.
 * @return What comes out.
 */
static int32_t dtmf_biquad(uint32_t half, int32_t sample, int32_t b1, int32_t a1, int32_t a2)
{
    int32_t *in  = dtmf_in.in[half];
    int32_t *out = dtmf_in.out[half];
    int32_t result;

    result = (((sample + in[1]) * 4096) + (in[0] * b1) - (out[0] * a1) - (out[1] * a2)) / 4096;

    in[1]  = in[0];
    in[0]  = sample;
    out[1] = out[0];
    out[0] = result;

    return result;
}

/*****************************************************************************************************/
/**
 * @brief Say which key is in the block, and what that means together with the ones before.
 */
static void dtmf_judge(void)
{
    dtmf_block_t *block = &dtmf_in.blocks[DTMF_BLOCKS - 1U];
    uint32_t     row;
    uint32_t     column;
    uint32_t     key;
    uint32_t     row_power;
    uint32_t     column_power;
    uint32_t     i;

    for (i = 1U; i < DTMF_BLOCKS; i++)
    {
        dtmf_in.blocks[i - 1U] = dtmf_in.blocks[i];
    }

    block->energy = 0U;
    for (i = 0U; i < DTMF_BLOCK; i++)
    {
        block->energy += (uint32_t)((int32_t)dtmf_in.samples[i] * dtmf_in.samples[i]);
    }

    row          = dtmf_strongest(0U, &block->row);
    column       = dtmf_strongest(DTMF_LINES, &block->column);
    key          = (row * DTMF_LINES) + (column - DTMF_LINES);
    row_power    = dtmf_power(block->row);
    column_power = dtmf_power(block->column);
    block->power = row_power + column_power;

    /* Both tones have to be loud enough, neither more than 10 dB louder than the other, and
       together 70 % of all there is. A block that a key only begins or ends in may still pass. */
    if ((row_power < DTMF_MIN_POWER) || (column_power < DTMF_MIN_POWER) ||
        ((row_power / 10U) > column_power) || ((column_power / 10U) > row_power) ||
        (block->power < (7U * (block->energy / 20U))))
    {
        key = DTMF_KEYS;
    }

    dtmf_in.count   = (key == DTMF_KEYS) ? 0U :
                          ((key == dtmf_in.heard) ? (dtmf_in.count + 1U) : 1U);
    dtmf_in.heard   = key;
    dtmf_in.times   = ((dtmf_in.count >= DTMF_BLOCKS) && dtmf_sure(row, column)) ?
                          (dtmf_in.times + 1U) : 0U;
    dtmf_in.missing = (key == dtmf_in.held) ? 0U : (dtmf_in.missing + 1U);

    if (dtmf_in.missing >= DTMF_BLOCKS_OFF)
    {
        dtmf_in.held = DTMF_KEYS;
    }
    if ((dtmf_in.times >= DTMF_TIMES_ON) && (key != dtmf_in.held))
    {
        dtmf_in.held    = key;
        dtmf_in.missing = 0U;

        /* With nobody to read them, the first ones stay. */
        if ((dtmf_in.put - dtmf_in.taken) < DTMF_WAITING)
        {
            dtmf_in.waiting[dtmf_in.put % DTMF_WAITING] = dtmf_keys[key];
            dtmf_in.put++;
        }
    }
}

/*****************************************************************************************************/
/**
 * @brief Whether the last three blocks are one key, and not a voice or music that came close to it.
 *
 * @param[in] row     The tone that is in all of them, 0 to 3.
 * @param[in] column  And the other one, 4 to 7.
 * @return true when both tones are in tune, and there is next to nothing besides them.
 */
static bool dtmf_sure(uint32_t row, uint32_t column)
{
    dtmf_vector_t row_drift    = { 0, 0 };
    dtmf_vector_t column_drift = { 0, 0 };
    dtmf_vector_t one;
    int32_t       power        = 0;
    uint32_t      energy       = 0U;
    int32_t       lost;
    uint32_t      i;

    for (i = 0U; i < DTMF_BLOCKS; i++)
    {
        power  += (int32_t)dtmf_in.blocks[i].power;
        energy += dtmf_in.blocks[i].energy;
    }
    for (i = 1U; i < DTMF_BLOCKS; i++)
    {
        one                  = dtmf_drift(row, dtmf_in.blocks[i - 1U].row, dtmf_in.blocks[i].row);
        row_drift.cosine    += one.cosine;
        row_drift.sine      += one.sine;
        one                  = dtmf_drift(column, dtmf_in.blocks[i - 1U].column,
                                          dtmf_in.blocks[i].column);
        column_drift.cosine += one.cosine;
        column_drift.sine   += one.sine;
    }

    /* A tone that is off in frequency measures weaker than it is, by 13 % at the edge of what
       counts. How much follows from the drift: 3/16 of the power times 1 - its cosine. There are
       three blocks of power and two steps of drift in here. */
    lost = (3 * (power / 16)) - (9 * ((row_drift.cosine + column_drift.cosine) / 32));

    /* A telephone may be 1.5 % and 2 Hz off: 16 Hz in the rows and 26 Hz in the columns. From 3.5 %
       on, which is 24 and 42 Hz, it is something else. From one block to the next, that is a drift
       of 46 and 76 degrees at the most, and of 70 and 122 at the least. The lines between them are
       at 55 and 84 degrees here, the tangents of them 29/20 and 10. */
    return ((row_drift.sine / 29) < (row_drift.cosine / 20)) &&
           ((row_drift.sine / -29) < (row_drift.cosine / 20)) &&
           ((column_drift.sine / 10) < column_drift.cosine) &&
           ((column_drift.sine / -10) < column_drift.cosine) &&
           ((uint32_t)(power + lost) >= (9U * (energy / 20U)));
}

/*****************************************************************************************************/
/**
 * @brief How far a tone is from where it has to be, one block after the other.
 *
 * @param[in] tone    Which one, 0 to 7.
 * @param[in] before  It in the first block.
 * @param[in] now     It in the second.
 * @return The cosine and the sine of the angle between the two, times the power.
 */
static dtmf_vector_t dtmf_drift(uint32_t tone, dtmf_vector_t before, dtmf_vector_t now)
{
    const int32_t turn_cos = dtmf_tones[tone].turn_cos;
    const int32_t turn_sin = dtmf_tones[tone].turn_sin;
    dtmf_vector_t due;
    dtmf_vector_t drift;

    /* In the 8 ms it turned a few times, and then so much. */
    due.cosine   = ((before.cosine * turn_cos) - (before.sine * turn_sin)) / 16384;
    due.sine     = ((before.sine * turn_cos) + (before.cosine * turn_sin)) / 16384;

    drift.cosine = (now.cosine * due.cosine) + (now.sine * due.sine);
    drift.sine   = (now.sine * due.cosine) - (now.cosine * due.sine);

    return drift;
}

/*****************************************************************************************************/
/**
 * @brief Find the strongest of four tones.
 *
 * @param[in]  first   The first of them, 0 for the rows and 4 for the columns.
 * @param[out] vector  What there is of it.
 * @return Which one it is, 0 to 7.
 */
static uint32_t dtmf_strongest(uint32_t first, dtmf_vector_t *vector)
{
    uint32_t      best = first;
    dtmf_vector_t one;
    uint32_t      i;

    *vector = dtmf_measure(&dtmf_tones[first]);
    for (i = first + 1U; i < (first + DTMF_LINES); i++)
    {
        one = dtmf_measure(&dtmf_tones[i]);
        if (dtmf_power(one) > dtmf_power(*vector))
        {
            best    = i;
            *vector = one;
        }
    }

    return best;
}

/*****************************************************************************************************/
/**
 * @brief Measure one tone in the block, with Goertzel's filter.
 *
 * @param[in] tone  The tone.
 * @return How much of it there is, and its phase.
 */
static dtmf_vector_t dtmf_measure(const dtmf_tone_t *tone)
{
    dtmf_vector_t vector;
    int32_t       last   = 0;
    int32_t       before = 0;
    int32_t       next;
    uint32_t      i;

    for (i = 0U; i < DTMF_BLOCK; i++)
    {
        next   = dtmf_in.samples[i] + ((last * tone->cos2) / 4096) - before;
        before = last;
        last   = next;
    }

    vector.cosine = (last - ((before * tone->cos2) / 8192)) / 8;
    vector.sine   = ((before * tone->sin1) / 4096) / 8;

    return vector;
}

/*****************************************************************************************************/
/**
 * @brief The power of a tone.
 *
 * @param[in] vector  From dtmf_measure().
 * @return Half of the energy it has in the block.
 */
static uint32_t dtmf_power(dtmf_vector_t vector)
{
    return (uint32_t)((vector.cosine * vector.cosine) + (vector.sine * vector.sine));
}

#endif
