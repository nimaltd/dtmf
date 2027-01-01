/**
 * @file        dtmf_send.c
 * @brief       Sending: makes the two tones of each key, and keeps the PWM supplied with them.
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

#if (DTMF_OUTPUT == DTMF_OUTPUT_PWM)

/*
 * ****************************************************************************************************
 * Macros
 * ****************************************************************************************************
*/

/* Samples a second, one for each period of the PWM. At 32000 its pulses are above what anyone
   hears, and one resistor with one capacitor takes them away. */
#define DTMF_RATE               32000U
#define DTMF_PERIOD             ((DTMF_TIMER_MHZ * 1000000U) / DTMF_RATE)
#define DTMF_MS(ms)             ((DTMF_RATE / 1000U) * (ms))

/* How far a tone turns from one sample to the next, in parts of 2^32. A timer seldom makes 32000
   exactly: it is worked out from what it does make, so the tone is right at every clock. */
#define DTMF_STEP(hz)           ((uint32_t)((((uint64_t)(hz) << 32U) * DTMF_PERIOD) / \
                                            (DTMF_TIMER_MHZ * 1000000ULL)))

/* A tone comes up and goes down within 2 ms, so there is no click. */
#define DTMF_RAMP               DTMF_MS(2U)
#define DTMF_GAIN               ((32767U * DTMF_LEVEL) / 100U)

/* A column is 2 dB louder than a row, as on a telephone: a line takes more off the high tones. Both
   together are 32768. */
#define DTMF_LOW                14518
#define DTMF_HIGH               18250

/* The DMA plays this round and round, silence most of the time. After the last key all of it has to
   be silence again. */
#define DTMF_RING               DTMF_MS(DTMF_BUFFER_MS)

/* The DMA reads a little ahead, and nothing is written so close to it. The first key begins 1 ms
   ahead, so an interrupt may come in between. */
#define DTMF_AHEAD              8U
#define DTMF_FIRST              DTMF_MS(1U)

/* So many samples of silence come after the last key. */
#define DTMF_END                (DTMF_MS(DTMF_OFF_MS) + DTMF_RING)

/* Time that a job may take longer than its keys do, in ms. */
#define DTMF_SLACK_MS           1000U

#define DTMF_LESS(a, b)         (((a) < (b)) ? (a) : (b))

#define DTMF_DMA                (DTMF_TIMER.hdma[TIM_DMA_ID_UPDATE])

/*
 * ****************************************************************************************************
 * Constants
 * ****************************************************************************************************
*/

/* One turn of a sine in 64 steps. What is between them is a straight line, and 58 dB below the tone
   is all that leaves of an error. */
static const int16_t dtmf_sines[65] =
{
         0,   3212,   6393,   9512,  12539,  15446,  18204,  20787,
     23170,  25329,  27245,  28898,  30273,  31356,  32137,  32609,
     32767,  32609,  32137,  31356,  30273,  28898,  27245,  25329,
     23170,  20787,  18204,  15446,  12539,   9512,   6393,   3212,
         0,  -3212,  -6393,  -9512, -12539, -15446, -18204, -20787,
    -23170, -25329, -27245, -28898, -30273, -31356, -32137, -32609,
    -32767, -32609, -32137, -31356, -30273, -28898, -27245, -25329,
    -23170, -20787, -18204, -15446, -12539,  -9512,  -6393,  -3212,
         0,
};

/* The rows and the columns. */
static const uint32_t dtmf_rows[DTMF_LINES] =
{
    DTMF_STEP(697U), DTMF_STEP(770U), DTMF_STEP(852U), DTMF_STEP(941U),
};
static const uint32_t dtmf_columns[DTMF_LINES] =
{
    DTMF_STEP(1209U), DTMF_STEP(1336U), DTMF_STEP(1477U), DTMF_STEP(1633U),
};

/*
 * ****************************************************************************************************
 * Global variables
 * ****************************************************************************************************
*/

/* CubeMX makes it. */
extern TIM_HandleTypeDef DTMF_TIMER;

static struct
{
    const char *keys;     /**< What is left to send.                                      */
    uint32_t   low;       /**< Where the two tones are in their turn.                     */
    uint32_t   high;
    uint32_t   low_step;  /**< And how far they go with each sample.                      */
    uint32_t   high_step;
    uint32_t   sounded;   /**< Samples of this key that are made.                         */
    uint32_t   sounds;    /**< Samples of it that are to come.                            */
    uint32_t   quiet;     /**< Samples of silence that are to come after it.              */
    dtmf_err_t state;     /**< DTMF_ERR_BUSY while keys are sent, and then how it ended.  */
    dtmf_err_t result;    /**< What dtmf_process() says.                                  */
    bool       stopped;   /**< dtmf_stop() was called.                                    */
    bool       ready;     /**< dtmf_init() was, and all is set up right.                  */
    uint32_t   start;     /**< The tick at the start.                                     */
    uint32_t   limit;     /**< And how many ms it may take.                               */
    uint32_t   next;      /**< The place in the ring to write to.                         */
    uint32_t   filled;    /**< The tick when it was filled.                               */

} dtmf_out;

static __ALIGNED(32) uint16_t dtmf_ring[DTMF_RING];

/*
 * ****************************************************************************************************
 * Private function prototypes
 * ****************************************************************************************************
*/

static dtmf_err_t dtmf_start(const char *keys);
static dtmf_err_t dtmf_go_on(void);
static int32_t    dtmf_make(void);
static void       dtmf_next_key(void);
static int32_t    dtmf_sine(uint32_t turn);
static uint32_t   dtmf_index(char key);
static bool       dtmf_play(void);
static void       dtmf_fill(void);
static void       dtmf_hush(void);
static void       dtmf_flush(void);
static uint16_t   dtmf_level(int32_t sample);

/*
 * ****************************************************************************************************
 * Public function implementations
 * ****************************************************************************************************
*/

/*****************************************************************************************************/
/**
 * @brief Send keys, "0123456789*#ABCD", and return once they are out. 10 keys take 2 seconds.
 *
 * @param[in] keys  The keys, up to a '\0'. "abcd" are "ABCD".
 * @return DTMF_ERR_NONE once all are out. DTMF_ERR_KEY with something else in the text, and then
 *         nothing is sent. Or DTMF_ERR_BUSY, DTMF_ERR_LATE or DTMF_ERR_OUTPUT.
 */
dtmf_err_t dtmf_send(const char *keys)
{
    dtmf_err_t err = dtmf_start(keys);

    if (err == DTMF_ERR_NONE)
    {
        do
        {
            osal_pause();
            err = dtmf_go_on();
        }
        while (err == DTMF_ERR_BUSY);
    }

    return err;
}

/*****************************************************************************************************/
/**
 * @brief Start sending keys and return at once. They have to stay where they are until all are out.
 *
 * @param[in] keys  The keys, up to a '\0'. "abcd" are "ABCD".
 * @return DTMF_ERR_NONE when it is started, and dtmf_process() tells how it goes. DTMF_ERR_KEY with
 *         something else in the text, and then nothing is sent. Or DTMF_ERR_BUSY or
 *         DTMF_ERR_OUTPUT.
 */
dtmf_err_t dtmf_send_nb(const char *keys)
{
    dtmf_err_t err = dtmf_start(keys);

    /* One that is refused leaves the word on the last one alone. */
    if (err == DTMF_ERR_NONE)
    {
        dtmf_out.result = DTMF_ERR_BUSY;
    }

    return err;
}

/*****************************************************************************************************/
/**
 * @brief Go on with what dtmf_send_nb() started: DTMF_ERR_BUSY until all keys are out. Call it on
 *        every pass of the loop.
 *
 * @return DTMF_ERR_BUSY, and then how it ended, until the next one is started: DTMF_ERR_NONE,
 *         DTMF_ERR_STOPPED, DTMF_ERR_LATE or DTMF_ERR_OUTPUT.
 */
dtmf_err_t dtmf_process(void)
{
    if (dtmf_out.result == DTMF_ERR_BUSY)
    {
        dtmf_out.result = dtmf_go_on();
    }

    return dtmf_out.result;
}

/*****************************************************************************************************/
/**
 * @brief End the sending, in the middle of a key as well, and return once it is quiet.
 *
 * @return DTMF_ERR_NONE, also when nothing was sent, or DTMF_ERR_LATE or DTMF_ERR_OUTPUT.
 */
dtmf_err_t dtmf_stop(void)
{
    dtmf_err_t err;

    if (dtmf_out.state == DTMF_ERR_BUSY)
    {
        /* The key goes down from where it is, as at its own end. */
        dtmf_out.keys    = "";
        dtmf_out.sounds  = DTMF_LESS(dtmf_out.sounds, DTMF_RAMP);
        dtmf_out.quiet   = DTMF_END;
        dtmf_out.stopped = true;
    }

    err = dtmf_go_on();
    while (err == DTMF_ERR_BUSY)
    {
        osal_pause();
        err = dtmf_go_on();
    }

    return (err == DTMF_ERR_STOPPED) ? DTMF_ERR_NONE : err;
}

/*
 * ****************************************************************************************************
 * Private function implementations, shared
 * ****************************************************************************************************
*/

/*****************************************************************************************************/
/**
 * @brief Let the PWM run, with silence. It never stops again, so there is no click between keys.
 *
 * @return DTMF_ERR_NONE, or DTMF_ERR_OUTPUT when the timer or its DMA are not set up right.
 */
dtmf_err_t dtmf_output_init(void)
{
    (void)memset(&dtmf_out, 0, sizeof(dtmf_out));

    dtmf_out.ready = dtmf_play();

    return dtmf_out.ready ? DTMF_ERR_NONE : DTMF_ERR_OUTPUT;
}

/*
 * ****************************************************************************************************
 * Private function implementations
 * ****************************************************************************************************
*/

/*****************************************************************************************************/
/**
 * @brief Begin with a text of keys.
 *
 * @param[in] keys  The keys, up to a '\0'.
 * @return DTMF_ERR_NONE when it is started. If not, DTMF_ERR_BUSY, DTMF_ERR_KEY or
 *         DTMF_ERR_OUTPUT.
 */
static dtmf_err_t dtmf_start(const char *keys)
{
    dtmf_err_t err   = DTMF_ERR_NONE;
    uint32_t   count = 0U;

    assert_param(keys != NULL);

    /* The last one may be out, and nobody has asked since. */
    (void)dtmf_process();

    while ((keys[count] != '\0') && (dtmf_index(keys[count]) != DTMF_KEYS))
    {
        count++;
    }

    if (!dtmf_out.ready)
    {
        err = DTMF_ERR_OUTPUT;
    }
    else if (dtmf_out.state == DTMF_ERR_BUSY)
    {
        err = DTMF_ERR_BUSY;
    }
    else if (keys[count] != '\0')
    {
        err = DTMF_ERR_KEY;
    }
    else
    {
        dtmf_out.keys    = keys;
        dtmf_out.sounds  = 0U;
        dtmf_out.quiet   = 0U;
        dtmf_out.stopped = false;
        dtmf_out.start   = HAL_GetTick();
        dtmf_out.limit   = (count * (DTMF_ON_MS + DTMF_OFF_MS)) + DTMF_SLACK_MS;
        dtmf_out.filled  = dtmf_out.start;
        dtmf_out.next    = (dtmf_dma_at(DTMF_DMA, DTMF_RING) + DTMF_FIRST) % DTMF_RING;
        dtmf_out.state   = DTMF_ERR_BUSY;

        (void)dtmf_go_on();
    }

    return err;
}

/*****************************************************************************************************/
/**
 * @brief Fill up what was played since the last time.
 *
 * @return DTMF_ERR_BUSY while keys are sent, and then how it ended.
 */
static dtmf_err_t dtmf_go_on(void)
{
    const uint32_t now = HAL_GetTick();

    if (dtmf_out.state == DTMF_ERR_BUSY)
    {
        /* Nothing takes the samples: the timer or the DMA stands still. */
        if ((now - dtmf_out.start) >= dtmf_out.limit)
        {
            dtmf_out.state = DTMF_ERR_OUTPUT;
        }
        /* The DMA has gone all the way round, and played a part of the key for a second time. */
        else if ((now - dtmf_out.filled) >= (DTMF_BUFFER_MS - 1U))
        {
            dtmf_out.state = DTMF_ERR_LATE;
        }
        else
        {
            dtmf_fill();
            dtmf_out.filled = now;
        }

        if ((dtmf_out.state == DTMF_ERR_OUTPUT) || (dtmf_out.state == DTMF_ERR_LATE))
        {
            dtmf_hush();
        }
    }

    return dtmf_out.state;
}

/*****************************************************************************************************/
/**
 * @brief Make the next sample, silence when nothing is sent.
 *
 * @return 16 bits, with a sign.
 */
static int32_t dtmf_make(void)
{
    int32_t  sample = 0;
    uint32_t gain;

    if ((dtmf_out.state == DTMF_ERR_BUSY) && (dtmf_out.sounds == 0U) && (dtmf_out.quiet == 0U))
    {
        dtmf_next_key();
    }

    if (dtmf_out.state != DTMF_ERR_BUSY)
    {
        /* Silence. */
    }
    else if (dtmf_out.sounds != 0U)
    {
        /* Up from the beginning, and down to the end. */
        gain   = DTMF_LESS(DTMF_RAMP, DTMF_LESS(dtmf_out.sounded, dtmf_out.sounds));
        gain   = (gain * DTMF_GAIN) / DTMF_RAMP;
        sample = ((dtmf_sine(dtmf_out.low) * DTMF_LOW) + (dtmf_sine(dtmf_out.high) * DTMF_HIGH)) /
                 32768;
        sample = (sample * (int32_t)gain) / 32768;

        dtmf_out.low  += dtmf_out.low_step;
        dtmf_out.high += dtmf_out.high_step;
        dtmf_out.sounded++;
        dtmf_out.sounds--;
    }
    else
    {
        dtmf_out.quiet--;
    }

    return sample;
}

/*****************************************************************************************************/
/**
 * @brief Begin with the next key, or end when there is none.
 */
static void dtmf_next_key(void)
{
    uint32_t key;

    if (*dtmf_out.keys == '\0')
    {
        dtmf_out.state = dtmf_out.stopped ? DTMF_ERR_STOPPED : DTMF_ERR_NONE;
    }
    else
    {
        key                = dtmf_index(*dtmf_out.keys);
        dtmf_out.low       = 0U;
        dtmf_out.high      = 0U;
        dtmf_out.low_step  = dtmf_rows[key / DTMF_LINES];
        dtmf_out.high_step = dtmf_columns[key % DTMF_LINES];
        dtmf_out.sounded   = 0U;
        dtmf_out.sounds    = DTMF_MS(DTMF_ON_MS);
        dtmf_out.keys++;
        dtmf_out.quiet     = (*dtmf_out.keys == '\0') ? DTMF_END : DTMF_MS(DTMF_OFF_MS);
    }
}

/*****************************************************************************************************/
/**
 * @brief The sine.
 *
 * @param[in] turn  Where in the turn, 2^32 for all of it.
 * @return -32767 to 32767.
 */
static int32_t dtmf_sine(uint32_t turn)
{
    const uint32_t step  = turn >> 26U;
    const int32_t  part  = (int32_t)((turn >> 11U) & 0x7FFFU);
    const int32_t  value = dtmf_sines[step];

    return value + (((dtmf_sines[step + 1U] - value) * part) / 32768);
}

/*****************************************************************************************************/
/**
 * @brief Which key it is.
 *
 * @param[in] key  A character.
 * @return 0 to 15, as in dtmf_keys, or DTMF_KEYS when it is none.
 */
static uint32_t dtmf_index(char key)
{
    const char upper = ((key >= 'a') && (key <= 'd')) ? (char)(key - 'a' + 'A') : key;
    uint32_t   index = 0U;

    while ((index < DTMF_KEYS) && (dtmf_keys[index] != upper))
    {
        index++;
    }

    return index;
}

/*****************************************************************************************************/
/**
 * @brief Let the PWM run, and the DMA go round in the ring.
 *
 * @return true when it runs. false when the timer or its DMA are not set up right.
 */
static bool dtmf_play(void)
{
    bool ok = false;

    /* A timer of 32 bits would take two samples at once. */
    if (dtmf_dma_ok(DTMF_DMA, DMA_MEMORY_TO_PERIPH) && (DTMF_TIMER.Instance != NULL) &&
        !IS_TIM_32B_COUNTER_INSTANCE(DTMF_TIMER.Instance))
    {
        dtmf_hush();
        dtmf_timer_set(&DTMF_TIMER, DTMF_PERIOD);

        /* Each period takes the next sample from the DMA at its beginning, so nothing depends
           on how long the pulse is. */
        ok = (HAL_TIM_PWM_Start(&DTMF_TIMER, DTMF_PWM_CHANNEL) == HAL_OK) &&
             (HAL_TIM_DMABurst_MultiWriteStart(&DTMF_TIMER,
                                               TIM_DMABASE_CCR1 + (DTMF_PWM_CHANNEL / 4U),
                                               TIM_DMA_UPDATE, (uint32_t *)(uintptr_t)dtmf_ring,
                                               TIM_DMABURSTLENGTH_1TRANSFER,
                                               DTMF_RING * DTMF_DMA_COUNT) == HAL_OK);

        /* The HAL turned the DMA's interrupts on, two for each round. The place it reads from is
           enough here. */
        __HAL_DMA_DISABLE_IT(DTMF_DMA, DMA_IT_HT | DMA_IT_TC);
    }

    return ok;
}

/*****************************************************************************************************/
/**
 * @brief Write new samples to where the old ones were played.
 */
static void dtmf_fill(void)
{
    const uint32_t at   = dtmf_dma_at(DTMF_DMA, DTMF_RING);
    uint32_t       room = (DTMF_RING - DTMF_AHEAD) -
                          ((dtmf_out.next + DTMF_RING - at) % DTMF_RING);

    while (room != 0U)
    {
        dtmf_ring[dtmf_out.next] = dtmf_level(dtmf_make());
        dtmf_out.next            = (dtmf_out.next + 1U) % DTMF_RING;
        room--;
    }

    dtmf_flush();
}

/*****************************************************************************************************/
/**
 * @brief Fill all of it with silence.
 */
static void dtmf_hush(void)
{
    uint32_t i;

    for (i = 0U; i < DTMF_RING; i++)
    {
        dtmf_ring[i] = dtmf_level(0);
    }

    dtmf_flush();
}

/*****************************************************************************************************/
/**
 * @brief Let the DMA see what was written.
 */
static void dtmf_flush(void)
{
#if defined(__DCACHE_PRESENT) && (__DCACHE_PRESENT == 1U)
    SCB_CleanDCache_by_Addr((uint32_t *)(uintptr_t)dtmf_ring, (int32_t)sizeof(dtmf_ring));
#endif
}

/*****************************************************************************************************/
/**
 * @brief A sample as the PWM takes it.
 *
 * @param[in] sample  16 bits, with a sign.
 * @return The length of the pulse, in clocks of the timer.
 */
static uint16_t dtmf_level(int32_t sample)
{
    return (uint16_t)(((uint32_t)(sample + 32768) * DTMF_PERIOD) >> 16U);
}

#endif
