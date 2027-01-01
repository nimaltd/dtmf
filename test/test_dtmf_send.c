/**
 * @file        test_dtmf_send.c
 * @brief       Tests of sending: what comes out of the pin, and what the calls say.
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
#include <math.h>
#include <setjmp.h>
#include <stdlib.h>

#include "fake_hal.h"
#include "unity.h"

/*
 * ****************************************************************************************************
 * Macros
 * ****************************************************************************************************
*/

#define PI                      3.14159265358979323846

/* Less than that is silence, with the steps of a PWM. */
#define QUIET                   200

/* What the level in the configuration makes of the largest sample. */
#define PEAK                    ((32767.0 * DTMF_LEVEL) / 100.0)

/*
 * ****************************************************************************************************
 * Constants
 * ****************************************************************************************************
*/

static const char   all_keys[]  = "123A456B789C*0#D";
static const double rows[4]     = { 697.0, 770.0, 852.0, 941.0 };
static const double columns[4]  = { 1209.0, 1336.0, 1477.0, 1633.0 };

/*
 * ****************************************************************************************************
 * Global variables
 * ****************************************************************************************************
*/

static jmp_buf  stopped;
static bool     may_stop;

/*
 * ****************************************************************************************************
 * Private function prototypes
 * ****************************************************************************************************
*/

static uint32_t at_ms(double ms);
static uint32_t find(uint32_t from, bool sound);
static double   amplitude(uint32_t from, uint32_t len, double hz, double *phase);
static double   frequency(uint32_t from, uint32_t len, double near);
static uint32_t count_keys(void);

/*
 * ****************************************************************************************************
 * Public function implementations
 * ****************************************************************************************************
*/

/*****************************************************************************************************/
/**
 * @brief What assert_param() stops goes back to the test, as the debugger would stop at the line.
 */
void assert_failed(uint8_t *file, uint32_t line)
{
    (void)file;
    TEST_ASSERT_TRUE_MESSAGE(may_stop, "assert_param() stopped a call that is right");
    longjmp(stopped, (int)line);
}

/*****************************************************************************************************/
/**
 * @brief Before each test.
 */
void setUp(void)
{
    fake_reset();
    may_stop = false;
}

/*****************************************************************************************************/
/**
 * @brief After each test.
 */
void tearDown(void)
{
}

/*
 * ****************************************************************************************************
 * Private function implementations
 * ****************************************************************************************************
*/

/*****************************************************************************************************/
/**
 * @brief Samples of so many ms.
 */
static uint32_t at_ms(double ms)
{
    return (uint32_t)((fake.rate * ms) / 1000.0);
}

/*****************************************************************************************************/
/**
 * @brief Find where sound begins, or where silence does, which is 3 ms of it.
 */
static uint32_t find(uint32_t from, bool sound)
{
    const uint32_t need  = sound ? 1U : at_ms(3.0);
    uint32_t       i     = from;
    uint32_t       found = 0U;

    while ((i < fake.heard_len) && (found < need))
    {
        found = ((abs(fake.heard[i]) > QUIET) == sound) ? (found + 1U) : 0U;
        i++;
    }

    return (found == need) ? (i - need) : fake.heard_len;
}

/*****************************************************************************************************/
/**
 * @brief How much of a frequency is in a piece, and its phase in the middle.
 */
static double amplitude(uint32_t from, uint32_t len, double hz, double *phase)
{
    double   real = 0.0;
    double   imag = 0.0;
    double   sum  = 0.0;
    double   turn;
    double   weight;
    uint32_t i;

    for (i = 0U; i < len; i++)
    {
        /* A window that leaves nothing of what is further away than a few lines. */
        turn   = (2.0 * PI * ((double)i + 0.5)) / (double)len;
        weight = 0.42 - (0.5 * cos(turn)) + (0.08 * cos(2.0 * turn));
        turn   = (2.0 * PI * hz * ((double)i - ((double)len / 2.0))) / fake.rate;
        real  += weight * (double)fake.heard[from + i] * cos(turn);
        imag  -= weight * (double)fake.heard[from + i] * sin(turn);
        sum   += weight;
    }
    if (phase != NULL)
    {
        *phase = atan2(imag, real);
    }

    return (2.0 * sqrt((real * real) + (imag * imag))) / sum;
}

/*****************************************************************************************************/
/**
 * @brief The exact frequency of a tone, from how far it turns between two pieces.
 */
static double frequency(uint32_t from, uint32_t len, double near)
{
    const uint32_t step = len / 10U;
    double         first;
    double         second;
    double         off;

    (void)amplitude(from, len - step, near, &first);
    (void)amplitude(from + step, len - step, near, &second);

    off = second - first - ((2.0 * PI * near * (double)step) / fake.rate);
    off = remainder(off, 2.0 * PI);

    return near + ((off * fake.rate) / (2.0 * PI * (double)step));
}

/*****************************************************************************************************/
/**
 * @brief How many keys were heard so far.
 */
static uint32_t count_keys(void)
{
    uint32_t count = 0U;
    uint32_t at    = find(0U, true);

    while (at < fake.heard_len)
    {
        count++;
        at = find(find(at, false), true);
    }

    return count;
}

/*****************************************************************************************************/
/**
 * @brief Each key has its two tones, in tune and as loud as they have to be, and nothing else.
 */
static void test_tones(void)
{
    uint32_t key;
    uint32_t from;
    uint32_t to;
    uint32_t len;
    uint32_t i;
    double   low_hz;
    double   high_hz;
    double   low_phase;
    double   high_phase;
    double   row;
    double   column;
    double   rest;
    double   one;
    double   at;
    char     text[2] = { '\0', '\0' };

    for (key = 0U; key < 16U; key++)
    {
        fake_reset();
        text[0] = all_keys[key];
        TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_init());
        TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_send(text));
        TEST_ASSERT_EQUAL_UINT32(1U, count_keys());

        /* Without the ends, where it comes up and goes down. */
        from = find(0U, true) + at_ms(4.0);
        to   = find(from, false) - at_ms(4.0);
        len  = to - from;

        low_hz  = frequency(from, len, rows[key / 4U]);
        high_hz = frequency(from, len, columns[key % 4U]);
        TEST_ASSERT_DOUBLE_WITHIN(0.2, rows[key / 4U], low_hz);
        TEST_ASSERT_DOUBLE_WITHIN(0.2, columns[key % 4U], high_hz);

        /* The column is 2 dB louder, and both together are as loud as the configuration says. */
        row    = amplitude(from, len, low_hz, &low_phase);
        column = amplitude(from, len, high_hz, &high_phase);
        TEST_ASSERT_DOUBLE_WITHIN(0.2, 2.0, 20.0 * log10(column / row));
        TEST_ASSERT_DOUBLE_WITHIN(PEAK * 0.02, PEAK, row + column);

        /* Without them, all the rest together is 40 dB below. */
        rest = 0.0;
        for (i = 0U; i < len; i++)
        {
            at    = ((double)i - ((double)len / 2.0)) / fake.rate;
            one   = (double)fake.heard[from + i];
            one  -= row * cos((2.0 * PI * low_hz * at) + low_phase);
            one  -= column * cos((2.0 * PI * high_hz * at) + high_phase);
            rest += one * one;
        }
        rest /= (double)len;
        TEST_ASSERT_TRUE(rest < (((row * row) + (column * column)) / 2.0 / 10000.0));
    }
}

/*****************************************************************************************************/
/**
 * @brief Each key sounds as long as it should, and it is quiet after it as long as it should be.
 */
static void test_times(void)
{
    uint32_t on;
    uint32_t off = 0U;
    uint32_t i;

    /* It begins within 2 ms, wherever the DMA is. */
    TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_init());
    fake_run(7300U);
    TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_send("159D"));
    TEST_ASSERT_EQUAL_UINT32(4U, count_keys());
    TEST_ASSERT_TRUE(find(0U, true) > at_ms(7.3));
    TEST_ASSERT_TRUE(find(0U, true) < at_ms(9.3));

    for (i = 0U; i < 4U; i++)
    {
        on = find(off, true);
        if (i != 0U)
        {
            TEST_ASSERT_UINT32_WITHIN(at_ms(1.0), at_ms(DTMF_OFF_MS), on - off);
        }
        off = find(on, false);
        TEST_ASSERT_UINT32_WITHIN(at_ms(1.0), at_ms(DTMF_ON_MS), off - on);
    }

    /* The call waits for the silence after the last one, so the next can follow at once. */
    TEST_ASSERT_TRUE((fake.heard_len - off) >= (at_ms(DTMF_OFF_MS) - at_ms(2.0)));
    TEST_ASSERT_TRUE((fake.heard_len - off) <= at_ms(DTMF_OFF_MS + DTMF_BUFFER_MS + 4U));
    TEST_ASSERT_TRUE(fake.pauses > 100U);

    /* And then it stays quiet. */
    off = fake.heard_len;
    fake_run(500000U);
    TEST_ASSERT_EQUAL_UINT32(fake.heard_len, find(off, true));
}

/*****************************************************************************************************/
/**
 * @brief No click: a key comes up and goes down softly.
 */
static void test_soft(void)
{
    uint32_t from;
    uint32_t to;
    uint32_t i;
    int32_t  loudest = 0;

    TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_init());
    TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_send("DD"));
    from = find(find(find(0U, true), false), true);
    to   = find(from, false);

    /* The most that two tones can go from one sample to the next, and the steps of the output. */
    for (i = 1U; i < fake.heard_len; i++)
    {
        TEST_ASSERT_TRUE(abs(fake.heard[i] - fake.heard[i - 1U]) <=
                         (int32_t)((PEAK * 2.0 * PI * 1400.0 / fake.rate) + 100.0));
    }

    /* After half a ms it is at a quarter, and no louder than that half a ms before the end. */
    for (i = 0U; i < at_ms(0.4); i++)
    {
        TEST_ASSERT_TRUE(abs(fake.heard[from + i]) < (int32_t)(PEAK * 0.3));
        TEST_ASSERT_TRUE(abs(fake.heard[to - 1U - i]) < (int32_t)(PEAK * 0.3));
    }
    for (i = from; i < to; i++)
    {
        loudest = (abs(fake.heard[i]) > loudest) ? abs(fake.heard[i]) : loudest;
    }
    TEST_ASSERT_TRUE((double)loudest > (PEAK * 0.9));
    TEST_ASSERT_TRUE((double)loudest < (PEAK + 200.0));
}

/*****************************************************************************************************/
/**
 * @brief dtmf_send_nb() returns at once, and dtmf_process() tells how it goes.
 */
static void test_nb(void)
{
    uint32_t ms = 0U;

    TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_init());
    TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_process());
    TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_send_nb("12"));
    TEST_ASSERT_EQUAL_UINT32(0U, fake.pauses);

    while (dtmf_process() == DTMF_ERR_BUSY)
    {
        /* Another one is refused, and nothing of it is heard. */
        if (ms == 50U)
        {
            TEST_ASSERT_EQUAL(DTMF_ERR_BUSY, dtmf_send_nb("3"));
            TEST_ASSERT_EQUAL(DTMF_ERR_BUSY, dtmf_send("4"));
            TEST_ASSERT_EQUAL(DTMF_ERR_BUSY, dtmf_process());
        }
        fake_run(5000U);
        ms += 5U;
    }
    TEST_ASSERT_UINT32_WITHIN(DTMF_BUFFER_MS + 10U, 2U * (DTMF_ON_MS + DTMF_OFF_MS), ms);
    TEST_ASSERT_EQUAL_UINT32(2U, count_keys());
    TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_process());
    TEST_ASSERT_EQUAL_UINT32(0U, fake.pauses);
}

/*****************************************************************************************************/
/**
 * @brief The next one can be sent right after, whether someone asked for the last one or not.
 */
static void test_one_after_the_other(void)
{
    uint32_t takes = 0U;
    uint32_t i;

    TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_init());
    TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_send("1"));
    TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_send_nb("2"));
    while (dtmf_process() == DTMF_ERR_BUSY)
    {
        fake_run(1000U);
        takes++;
    }

    /* The same again, without the last question. */
    TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_send_nb("2"));
    for (i = 0U; i < takes; i++)
    {
        TEST_ASSERT_EQUAL(DTMF_ERR_BUSY, dtmf_process());
        fake_run(1000U);
    }
    TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_send("3"));
    TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_process());
    TEST_ASSERT_EQUAL_UINT32(4U, count_keys());
}

/*****************************************************************************************************/
/**
 * @brief Only keys are sent. With anything else in the text, nothing is.
 */
static void test_keys(void)
{
    uint32_t from;

    TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_init());
    TEST_ASSERT_EQUAL(DTMF_ERR_KEY, dtmf_send("12x"));
    TEST_ASSERT_EQUAL(DTMF_ERR_KEY, dtmf_send("1 2"));
    TEST_ASSERT_EQUAL(DTMF_ERR_KEY, dtmf_send("e"));
    TEST_ASSERT_EQUAL(DTMF_ERR_KEY, dtmf_send("`"));
    TEST_ASSERT_EQUAL(DTMF_ERR_KEY, dtmf_send_nb("E"));
    TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_process());
    fake_run(300000U);
    TEST_ASSERT_EQUAL_UINT32(0U, count_keys());

    /* Nothing to send is no error. */
    TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_send(""));
    TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_send_nb(""));
    while (dtmf_process() == DTMF_ERR_BUSY)
    {
        fake_run(1000U);
    }
    TEST_ASSERT_EQUAL_UINT32(0U, count_keys());

    /* Small letters are the large ones. */
    from = fake.heard_len;
    TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_send("c"));
    from = find(from, true) + at_ms(4.0);
    TEST_ASSERT_DOUBLE_WITHIN(0.3, 852.0, frequency(from, at_ms(DTMF_ON_MS - 10U), 852.0));
    TEST_ASSERT_DOUBLE_WITHIN(0.3, 1633.0, frequency(from, at_ms(DTMF_ON_MS - 10U), 1633.0));
}

/*****************************************************************************************************/
/**
 * @brief dtmf_stop() ends it softly, wherever it is.
 */
static void test_stop(void)
{
    static const uint32_t after[] = { 1U, DTMF_ON_MS / 2U, DTMF_ON_MS + (DTMF_OFF_MS / 2U) };
    uint32_t              i;
    uint32_t              k;
    uint32_t              begin;
    uint32_t              end;
    uint32_t              at;

    for (i = 0U; i < 3U; i++)
    {
        fake_reset();
        TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_init());

        /* With nothing to stop, it returns at once. */
        TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_stop());
        TEST_ASSERT_EQUAL_UINT32(0U, fake.pauses);

        TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_send_nb("DDDD"));
        for (k = 0U; k < after[i]; k++)
        {
            fake_run(1000U);
            TEST_ASSERT_EQUAL(DTMF_ERR_BUSY, dtmf_process());
        }
        begin = fake.heard_len;
        TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_stop());
        TEST_ASSERT_EQUAL(DTMF_ERR_STOPPED, dtmf_process());
        TEST_ASSERT_EQUAL(DTMF_ERR_STOPPED, dtmf_process());
        TEST_ASSERT_TRUE(count_keys() <= (1U + (DTMF_BUFFER_MS / DTMF_OFF_MS)));

        /* What was made before still comes out, and 2 ms in which it goes down. */
        at = find(0U, true);
        do
        {
            end = find(at, false);
            at  = find(end, true);
        }
        while (at < fake.heard_len);
        TEST_ASSERT_TRUE(end <= (begin + at_ms(DTMF_BUFFER_MS + 3U)));
        for (k = 1U; k < (at_ms(0.4)); k++)
        {
            TEST_ASSERT_TRUE(abs(fake.heard[end - k]) < (int32_t)(PEAK * 0.3));
        }

        /* It stays quiet, and the next one is as ever. */
        begin = fake.heard_len;
        fake_run(300000U);
        TEST_ASSERT_EQUAL_UINT32(fake.heard_len, find(begin, true));
        begin = fake.heard_len;
        TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_send("1"));
        begin = find(begin, true);
        TEST_ASSERT_UINT32_WITHIN(at_ms(1.0), at_ms(DTMF_ON_MS), find(begin, false) - begin);
        TEST_ASSERT_EQUAL(DTMF_ERR_STOPPED, dtmf_process());
    }
}

/*****************************************************************************************************/
/**
 * @brief A long text goes out to its end. The old library went round for ever at 256.
 */
static void test_long(void)
{
    char     text[41];
    uint32_t i;

    /* As many as there is room for. The count has 32 bits all the way. */
    for (i = 0U; i < 40U; i++)
    {
        text[i] = all_keys[i % 16U];
    }
    text[40] = '\0';

    TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_init());
    TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_send(text));
    TEST_ASSERT_EQUAL_UINT32(40U, count_keys());
}

/*****************************************************************************************************/
/**
 * @brief When nothing takes the samples, the call returns all the same.
 */
static void test_dead(void)
{
    fake.dead = true;
    TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_init());
    TEST_ASSERT_EQUAL(DTMF_ERR_OUTPUT, dtmf_send("123"));
    TEST_ASSERT_DOUBLE_WITHIN(0.1, 1.0 + (0.003 * (double)(DTMF_ON_MS + DTMF_OFF_MS)),
                              fake_seconds());

    /* dtmf_process() tells of its own job only, and one that was refused is none. */
    TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_process());
    TEST_ASSERT_EQUAL(DTMF_ERR_KEY, dtmf_send_nb("x"));
    TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_process());

    TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_send_nb("1"));
    TEST_ASSERT_EQUAL(DTMF_ERR_OUTPUT, dtmf_stop());
    TEST_ASSERT_EQUAL(DTMF_ERR_OUTPUT, dtmf_process());
}

/*****************************************************************************************************/
/**
 * @brief No text at all is stopped by assert_param().
 */
static void test_assert(void)
{
    may_stop = true;
    TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_init());

    if (setjmp(stopped) == 0)
    {
        (void)dtmf_send(NULL);
        TEST_FAIL();
    }
    if (setjmp(stopped) == 0)
    {
        (void)dtmf_send_nb(NULL);
        TEST_FAIL();
    }
}

/*****************************************************************************************************/
/**
 * @brief A loop that stays away for too long is told, and the tone does not go on for ever.
 */
static void test_late(void)
{
    uint32_t at;

    TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_init());
    TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_send_nb("11"));

    /* As long as it may stay away, and the key is whole. */
    for (at = 0U; at < DTMF_ON_MS; at += DTMF_BUFFER_MS - 2U)
    {
        fake_run((DTMF_BUFFER_MS - 2U) * 1000U);
        TEST_ASSERT_EQUAL(DTMF_ERR_BUSY, dtmf_process());
    }
    TEST_ASSERT_EQUAL_UINT32(1U, count_keys());
    at = find(0U, true);
    TEST_ASSERT_UINT32_WITHIN(at_ms(1.0), at_ms(DTMF_ON_MS), find(at, false) - at);
    at += at_ms(4.0);
    TEST_ASSERT_DOUBLE_WITHIN(0.3, 697.0, frequency(at, at_ms(DTMF_ON_MS - 10U), 697.0));

    /* A ms more in the middle of a key is too long. */
    TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_stop());
    TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_send_nb("11"));
    fake_run(5000U);
    TEST_ASSERT_EQUAL(DTMF_ERR_BUSY, dtmf_process());
    fake_run((DTMF_BUFFER_MS - 1U) * 1000U);
    TEST_ASSERT_EQUAL(DTMF_ERR_LATE, dtmf_process());
    TEST_ASSERT_EQUAL(DTMF_ERR_LATE, dtmf_process());
    at = fake.heard_len;
    fake_run(500000U);
    TEST_ASSERT_EQUAL_UINT32(fake.heard_len, find(at, true));

    /* The next one is as ever. */
    TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_send("1"));
}

/*****************************************************************************************************/
/**
 * @brief The DMA goes round without an interrupt, and nothing else is in the way.
 */
static void test_setup(void)
{
    /* Nothing is sent before dtmf_init(). */
    TEST_ASSERT_EQUAL(DTMF_ERR_OUTPUT, (fake.refuses = true, dtmf_init()));
    TEST_ASSERT_EQUAL(DTMF_ERR_OUTPUT, dtmf_send("1"));
    TEST_ASSERT_EQUAL(DTMF_ERR_OUTPUT, dtmf_send_nb("1"));
    TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_process());
    TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_stop());

    fake_reset();
    TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_init());
    TEST_ASSERT_EQUAL_HEX32(0x80U, fake_dma_out.interrupts);
    TEST_ASSERT_DOUBLE_WITHIN(32000.0 * 0.001, 32000.0, fake.rate);

    /* The pin rests in the middle from the beginning. */
    fake_run(100000U);
    TEST_ASSERT_TRUE(fake.heard_len > 3000U);
    TEST_ASSERT_EQUAL_UINT32(fake.heard_len, find(0U, true));
}

/*****************************************************************************************************/
/**
 * @brief A DMA that is set up in another way is refused.
 */
static void test_dma(void)
{
    uint32_t i;

    for (i = 0U; i < 8U; i++)
    {
        fake_reset();
        fake_dma_setup(&fake_dma_out, (i == 1U) ? 1U : ((i == 2U) ? 4U : 2U),
                       (i == 3U) ? 1U : ((i == 4U) ? 4U : 2U), i != 5U, i != 6U,
                       (i == 7U) ? DMA_MEMORY_TO_MEMORY : DMA_MEMORY_TO_PERIPH);
        TEST_ASSERT_EQUAL((i == 0U) ? DTMF_ERR_NONE : DTMF_ERR_OUTPUT, dtmf_init());
        TEST_ASSERT_EQUAL(i == 0U, fake.plays);
    }

    fake_reset();
    htim3.hdma[TIM_DMA_ID_UPDATE] = NULL;
    TEST_ASSERT_EQUAL(DTMF_ERR_OUTPUT, dtmf_init());

    fake_reset();
    htim3.Instance = NULL;
    TEST_ASSERT_EQUAL(DTMF_ERR_OUTPUT, dtmf_init());

#if defined(DMA_LINKEDLIST)
    fake_reset();
    fake_dma_unlink(&fake_dma_out, false);
    TEST_ASSERT_EQUAL(DTMF_ERR_OUTPUT, dtmf_init());
    fake_reset();
    fake_dma_unlink(&fake_dma_out, true);
    TEST_ASSERT_EQUAL(DTMF_ERR_OUTPUT, dtmf_init());
#endif

    /* A timer of 32 bits would take two samples at once. */
    fake_reset();
    fake_timer_out.is_wide = true;
    TEST_ASSERT_EQUAL(DTMF_ERR_OUTPUT, dtmf_init());
}

/*
 * ****************************************************************************************************
 * The tests
 * ****************************************************************************************************
*/

/*****************************************************************************************************/
/**
 * @brief Run them all.
 */
int main(void)
{
    UNITY_BEGIN();
    /* The first, while nothing was played yet. */
    RUN_TEST(test_setup);
    RUN_TEST(test_tones);
    RUN_TEST(test_times);
    RUN_TEST(test_soft);
    RUN_TEST(test_nb);
    RUN_TEST(test_one_after_the_other);
    RUN_TEST(test_keys);
    RUN_TEST(test_stop);
    RUN_TEST(test_long);
    RUN_TEST(test_dead);
    RUN_TEST(test_assert);
    RUN_TEST(test_late);
    RUN_TEST(test_dma);
    return UNITY_END();
}
