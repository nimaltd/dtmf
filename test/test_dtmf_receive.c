/**
 * @file        test_dtmf_receive.c
 * @brief       Tests of receiving: which sounds are keys, which are not, and what the calls say.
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
#include <string.h>

#include "fake_hal.h"
#include "unity.h"

/*
 * ****************************************************************************************************
 * Macros
 * ****************************************************************************************************
*/

#define PI                      3.14159265358979323846

/* The shortest a key and the silence after it may be. */
#define ON                      ((double)DTMF_MIN_MS)
#define OFF                     40.0

/* No key at all. */
#define NONE                    16U

/* What is sent comes back in. */
#define BOTH                    (DTMF_OUTPUT != DTMF_OUTPUT_NONE)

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

/* What is on the pin. All of them are parts of the supply. */
static struct
{
    uint32_t key;      /* 0 to 15, or NONE.                               */
    double   low;      /* How far the two tones swing.                    */
    double   high;
    double   low_off;  /* And how far off in frequency they are, in Hz.   */
    double   high_off;
    double   rest;     /* The level it swings around.                     */
    double   noise;    /* The same power as a tone that swings so far.    */
    double   third;    /* 1070 Hz, right between rows and columns.        */
    double   dial;     /* 350 Hz and 440 Hz.                              */
    double   hum;      /* 50 Hz.                                          */
    bool     back;     /* What the output plays, and nothing else.        */

} pin;

static char     heard[64];
static uint32_t heard_len;
static jmp_buf  stopped;
static bool     may_stop;

/*
 * ****************************************************************************************************
 * Private function prototypes
 * ****************************************************************************************************
*/

static double noise(void);
static double source(double seconds);
static void   forget(void);
static void   take(void);
static void   hold(uint32_t key, double ms);
static void   keep(uint32_t key, double ms);
static void   press(uint32_t key);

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
 * @brief Before each test: a telephone of ordinary loudness, and it is quiet.
 */
void setUp(void)
{
    fake_reset();
    fake.source = source;
    may_stop    = false;
    srand(1U);

    (void)memset(&pin, 0, sizeof(pin));
    pin.key  = NONE;
    pin.low  = 0.1;
    pin.high = 0.1;
    pin.rest = 0.5;
    forget();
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
 * @brief White noise with the power of 1.
 */
static double noise(void)
{
    const double one = ((double)rand() + 0.5) / ((double)RAND_MAX + 1.0);
    const double two = ((double)rand() + 0.5) / ((double)RAND_MAX + 1.0);

    return sqrt(-2.0 * log(one)) * cos(2.0 * PI * two);
}

/*****************************************************************************************************/
/**
 * @brief What is on the pin at a time.
 */
static double source(double seconds)
{
    const double turn  = 2.0 * PI * seconds;
    double       level = pin.rest;

    if (pin.back)
    {
        level += (fake.heard_len == 0U) ? 0.0 :
                                          ((double)fake.heard[fake.heard_len - 1U] / 65536.0 / 2.0);
    }
    else if (pin.key != NONE)
    {
        level += pin.low * sin(turn * (rows[pin.key / 4U] + pin.low_off));
        level += pin.high * sin(turn * (columns[pin.key % 4U] + pin.high_off));
    }
    else
    {
        /* Quiet. */
    }
    level += pin.noise * sqrt(0.5) * noise();
    level += pin.third * sin(turn * 1070.0);
    level += pin.dial * (sin(turn * 350.0) + sin(turn * 440.0));
    level += pin.hum * sin(turn * 50.0);

    return fmin(fmax(level, 0.0), 1.0);
}

/*****************************************************************************************************/
/**
 * @brief Forget what was heard.
 */
static void forget(void)
{
    (void)memset(heard, 0, sizeof(heard));
    heard_len = 0U;
}

/*****************************************************************************************************/
/**
 * @brief Take all keys there are.
 */
static void take(void)
{
    char key = 'x';

    while (dtmf_read(&key, 0U) == DTMF_ERR_NONE)
    {
        TEST_ASSERT_TRUE(heard_len < (sizeof(heard) - 1U));
        heard[heard_len] = key;
        heard_len++;
    }
    TEST_ASSERT_EQUAL_CHAR('\0', key);
}

/*****************************************************************************************************/
/**
 * @brief Let a key sound for a time, or silence, with a loop that reads every 5 ms.
 */
static void hold(uint32_t key, double ms)
{
    uint32_t left = (uint32_t)(ms * 1000.0);
    uint32_t step;

    pin.key = key;
    while (left != 0U)
    {
        step = (left < 5000U) ? left : 5000U;
        fake_run(step);
        take();
        left -= step;
    }
}

/*****************************************************************************************************/
/**
 * @brief The same with a loop that reads none of the keys.
 */
static void keep(uint32_t key, double ms)
{
    double at;

    pin.key = key;
    for (at = 0.0; at < ms; at += 5.0)
    {
        fake_run(5000U);
        (void)dtmf_is_pressed('0');
    }
}

/*****************************************************************************************************/
/**
 * @brief A key as short as it may be, and the shortest silence. It begins at another place in the
 *        blocks each time.
 */
static void press(uint32_t key)
{
    static uint32_t place = 0U;

    hold(key, ON);
    hold(NONE, OFF + ((double)(place % 9U) * 0.9));
    place++;
}

/*****************************************************************************************************/
/**
 * @brief Each key is heard, once, at any place in the blocks.
 */
static void test_keys(void)
{
    uint32_t i;

    TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_init());
    hold(NONE, 50.0);
    TEST_ASSERT_EQUAL_STRING("", heard);

    for (i = 0U; i < 48U; i++)
    {
        press(i % 16U);
    }
    TEST_ASSERT_EQUAL_STRING("123A456B789C*0#D123A456B789C*0#D123A456B789C*0#D", heard);
}

/*****************************************************************************************************/
/**
 * @brief What is too short is no key.
 */
static void test_short(void)
{
    uint32_t i;

    TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_init());
    for (i = 0U; i < 48U; i++)
    {
        hold(i % 16U, ON - 17.0);
        hold(NONE, 50.0 + ((double)i / 4.0));
    }
    TEST_ASSERT_EQUAL_STRING("", heard);
}

/*****************************************************************************************************/
/**
 * @brief A key may be 1.5 % and 2 Hz off, and with 3.5 % it is none.
 */
static void test_frequency(void)
{
    uint32_t i;
    double   way;

    TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_init());
    for (i = 0U; i < 32U; i++)
    {
        way          = (i < 16U) ? 1.0 : -1.0;
        pin.low_off  = way * ((rows[(i % 16U) / 4U] * 0.015) + 2.0);
        pin.high_off = way * ((columns[i % 4U] * 0.015) + 2.0);
        press(i % 16U);
    }
    TEST_ASSERT_EQUAL_STRING("123A456B789C*0#D123A456B789C*0#D", heard);

    /* Both of them off, then the row alone, then the column. */
    forget();
    for (i = 0U; i < 96U; i++)
    {
        way          = (i < 48U) ? 0.035 : -0.035;
        pin.low_off  = (((i / 16U) % 3U) == 2U) ? 0.0 : (rows[(i % 16U) / 4U] * way);
        pin.high_off = (((i / 16U) % 3U) == 1U) ? 0.0 : (columns[i % 4U] * way);
        press(i % 16U);
    }
    TEST_ASSERT_EQUAL_STRING("", heard);
}

/*****************************************************************************************************/
/**
 * @brief One tone may be 6 dB louder than the other, and not 12.
 */
static void test_twist(void)
{
    uint32_t i;

    TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_init());
    for (i = 0U; i < 32U; i++)
    {
        pin.low  = (i < 16U) ? 0.1 : 0.05;
        pin.high = (i < 16U) ? 0.05 : 0.1;
        press(i % 16U);
    }
    TEST_ASSERT_EQUAL_STRING("123A456B789C*0#D123A456B789C*0#D", heard);

    forget();
    for (i = 0U; i < 32U; i++)
    {
        pin.low  = (i < 16U) ? 0.2 : 0.05;
        pin.high = (i < 16U) ? 0.05 : 0.2;
        press(i % 16U);
    }
    TEST_ASSERT_EQUAL_STRING("", heard);
}

/*****************************************************************************************************/
/**
 * @brief From the weakest the configuration asks for up to what goes past the supply.
 */
static void test_level(void)
{
    const double weakest = ((double)DTMF_MIN_LEVEL / 100.0) * 0.5;
    uint32_t     i;

    TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_init());
    for (i = 0U; i < 16U; i++)
    {
        pin.low  = weakest * 1.2;
        pin.high = weakest * 1.2;
        press(i);
    }
    TEST_ASSERT_EQUAL_STRING(all_keys, heard);

    /* Each tone has to be as loud as that. */
    forget();
    for (i = 0U; i < 32U; i++)
    {
        pin.low  = weakest * ((i < 16U) ? 0.8 : 1.5);
        pin.high = weakest * ((i < 16U) ? 1.5 : 0.8);
        press(i % 16U);
    }
    TEST_ASSERT_EQUAL_STRING("", heard);

    for (i = 0U; i < 32U; i++)
    {
        pin.low  = (i < 16U) ? 0.25 : 0.33;
        pin.high = pin.low;
        press(i % 16U);
    }
    TEST_ASSERT_EQUAL_STRING("123A456B789C*0#D123A456B789C*0#D", heard);
}

/*****************************************************************************************************/
/**
 * @brief One tone alone is no key, and noise is none, however loud.
 */
static void test_no_key(void)
{
    uint32_t i;

    TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_init());
    for (i = 0U; i < 32U; i++)
    {
        pin.low  = (i < 16U) ? 0.2 : 0.0;
        pin.high = (i < 16U) ? 0.0 : 0.2;
        press(i % 16U);
    }
    TEST_ASSERT_EQUAL_STRING("", heard);

    pin.noise = 0.2;
    hold(NONE, 5000.0);
    pin.noise = 2.0;
    hold(NONE, 2000.0);
    TEST_ASSERT_EQUAL_STRING("", heard);
}

/*****************************************************************************************************/
/**
 * @brief Two tones that are not alone are a voice or music.
 */
static void test_chord(void)
{
    uint32_t i;

    /* A third one with 15 % of the power. */
    TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_init());
    pin.third = 0.06;
    for (i = 0U; i < 16U; i++)
    {
        press(i);
    }
    TEST_ASSERT_EQUAL_STRING("", heard);

    /* With 4 % it is a telephone that is not as good as it could be. */
    pin.third = 0.03;
    for (i = 0U; i < 16U; i++)
    {
        press(i);
    }
    TEST_ASSERT_EQUAL_STRING(all_keys, heard);
}

/*****************************************************************************************************/
/**
 * @brief Keys are heard over noise, the dial tone and the hum of the mains.
 */
static void test_noise(void)
{
    uint32_t i;

    TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_init());

    /* 15 dB below one tone. */
    pin.noise = 0.1 * 0.178;
    for (i = 0U; i < 48U; i++)
    {
        press(i % 16U);
    }
    TEST_ASSERT_EQUAL_STRING("123A456B789C*0#D123A456B789C*0#D123A456B789C*0#D", heard);

    /* As loud as the key. */
    forget();
    pin.noise = 0.0;
    pin.dial  = 0.1;
    for (i = 0U; i < 16U; i++)
    {
        press(i);
    }
    TEST_ASSERT_EQUAL_STRING(all_keys, heard);

    /* Twice as loud. */
    forget();
    pin.dial = 0.0;
    pin.hum  = 0.2;
    for (i = 0U; i < 16U; i++)
    {
        press(i);
    }
    TEST_ASSERT_EQUAL_STRING(all_keys, heard);
}

/*****************************************************************************************************/
/**
 * @brief The pin may rest anywhere.
 */
static void test_rest(void)
{
    static const double rests[] = { 0.25, 0.4, 0.6, 0.75 };
    uint32_t            i;

    TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_init());
    for (i = 0U; i < 4U; i++)
    {
        /* Also with a weak key. */
        pin.rest = rests[i];
        pin.low  = ((double)DTMF_MIN_LEVEL / 100.0) * 0.65;
        pin.high = pin.low;
        hold(NONE, 300.0);
        press(5U * i);
    }
    TEST_ASSERT_EQUAL_STRING("159D", heard);
}

/*****************************************************************************************************/
/**
 * @brief A short break in the line does not make two keys of one, and a gap between two does.
 */
static void test_gap(void)
{
    uint32_t i;

    TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_init());
    for (i = 0U; i < 16U; i++)
    {
        hold(i, ON);
        hold(NONE, 10.0);
        hold(i, ON + 20.0 + ((double)i / 2.0));
        hold(NONE, OFF);
    }
    TEST_ASSERT_EQUAL_STRING(all_keys, heard);

    forget();
    for (i = 0U; i < 16U; i++)
    {
        hold(5U, ON);
        hold(NONE, 34.0 + ((double)i / 2.0));
    }
    TEST_ASSERT_EQUAL_STRING("5555555555555555", heard);

    /* One right after the other, with no gap at all. */
    forget();
    hold(0U, 60.0 + ON);
    hold(1U, 60.0 + ON);
    hold(2U, 60.0 + ON);
    TEST_ASSERT_EQUAL_STRING("123", heard);
}

/*****************************************************************************************************/
/**
 * @brief A key that is held is one key, and dtmf_is_pressed() tells how long.
 */
static void test_hold(void)
{
    uint32_t ms;

    TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_init());
    TEST_ASSERT_FALSE(dtmf_is_pressed('8'));
    TEST_ASSERT_FALSE(dtmf_is_pressed('\0'));

    hold(9U, ON + 10.0);
    for (ms = 0U; ms < 1000U; ms += 10U)
    {
        TEST_ASSERT_TRUE(dtmf_is_pressed('8'));
        TEST_ASSERT_FALSE(dtmf_is_pressed('7'));
        hold(9U, 10.0);
    }
    TEST_ASSERT_EQUAL_STRING("8", heard);

    pin.key = NONE;
    ms      = 0U;
    while (dtmf_is_pressed('8'))
    {
        fake_run(1000U);
        ms++;
    }
    TEST_ASSERT_TRUE(ms >= 24U);
    TEST_ASSERT_TRUE(ms <= 42U);
    take();
    TEST_ASSERT_EQUAL_STRING("8", heard);
}

/*****************************************************************************************************/
/**
 * @brief Keys wait until they are read, 16 of them, and the first ones stay.
 */
static void test_waiting(void)
{
    uint32_t i;

    TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_init());
    for (i = 0U; i < 20U; i++)
    {
        keep(i % 10U, ON);
        keep(NONE, OFF);
    }
    take();
    TEST_ASSERT_EQUAL_STRING("123A456B78123A45", heard);

    press(15U);
    TEST_ASSERT_EQUAL_STRING("123A456B78123A45D", heard);

    /* dtmf_init() begins anew. */
    keep(0U, ON);
    pin.key = NONE;
    TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_init());
    forget();
    hold(NONE, 50.0);
    TEST_ASSERT_EQUAL_STRING("", heard);
}

/*****************************************************************************************************/
/**
 * @brief dtmf_read() waits as long as it is told to, and not after a key.
 */
static void test_read(void)
{
    char   key = 'x';
    double at;

    TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_init());

    TEST_ASSERT_EQUAL(DTMF_ERR_TIMEOUT, dtmf_read(&key, 0U));
    TEST_ASSERT_EQUAL_CHAR('\0', key);
    TEST_ASSERT_EQUAL_UINT32(0U, fake.pauses);

    at = fake_seconds();
    TEST_ASSERT_EQUAL(DTMF_ERR_TIMEOUT, dtmf_read(&key, 100U));
    TEST_ASSERT_DOUBLE_WITHIN(0.0015, at + 0.1, fake_seconds());
    TEST_ASSERT_TRUE(fake.pauses >= 99U);

    /* The key is there before it is over. */
    pin.key = 4U;
    at      = fake_seconds();
    TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_read(&key, HAL_MAX_DELAY));
    TEST_ASSERT_EQUAL_CHAR('4', key);
    TEST_ASSERT_DOUBLE_WITHIN(0.009, at + ((ON - 4.0) / 1000.0), fake_seconds());

    TEST_ASSERT_EQUAL(DTMF_ERR_TIMEOUT, dtmf_read(&key, 50U));
    TEST_ASSERT_EQUAL_CHAR('\0', key);

    /* One that comes in the last moment counts as well. */
    hold(NONE, 50.0);
    hold(8U, ON - 9.0);
    TEST_ASSERT_EQUAL_STRING("", heard);
    fake.pause_us = 10000U;
    TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_read(&key, 10U));
    TEST_ASSERT_EQUAL_CHAR('7', key);
}

/*****************************************************************************************************/
/**
 * @brief dtmf_reads() takes so many keys, or up to an end key.
 */
static void test_reads(void)
{
    char     keys[8];
    uint32_t i;

    /* All of them wait to be read. */
    TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_init());
    for (i = 0U; i < 12U; i++)
    {
        keep(i, ON);
        keep(NONE, OFF);
    }

    TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_reads(keys, 3U, NULL, 0U));
    TEST_ASSERT_EQUAL_STRING("123", keys);

    /* Up to the end key, which is not kept, and is any of them. */
    TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_reads(keys, 7U, "#B", 0U));
    TEST_ASSERT_EQUAL_STRING("A456", keys);

    /* The end key comes too late, and waits for the next call. */
    TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_reads(keys, 2U, "9", 0U));
    TEST_ASSERT_EQUAL_STRING("78", keys);
    TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_reads(keys, 2U, "9", 0U));
    TEST_ASSERT_EQUAL_STRING("", keys);

    /* Fewer than asked for are there all the same. */
    TEST_ASSERT_EQUAL(DTMF_ERR_TIMEOUT, dtmf_reads(keys, 7U, "", 100U));
    TEST_ASSERT_EQUAL_STRING("C", keys);

    TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_reads(keys, 0U, NULL, HAL_MAX_DELAY));
    TEST_ASSERT_EQUAL_STRING("", keys);
}

/*****************************************************************************************************/
/**
 * @brief A missing pointer is stopped by assert_param().
 */
static void test_assert(void)
{
    may_stop = true;
    TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_init());

    if (setjmp(stopped) == 0)
    {
        (void)dtmf_read(NULL, 0U);
        TEST_FAIL();
    }
    if (setjmp(stopped) == 0)
    {
        (void)dtmf_reads(NULL, 1U, NULL, 0U);
        TEST_FAIL();
    }
}

/*****************************************************************************************************/
/**
 * @brief A loop that stays away loses what came meanwhile, and hears the next key again.
 */
static void test_away(void)
{
    TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_init());
    press(0U);

    /* As long as it may be away. */
    pin.key = 1U;
    fake_run((DTMF_BUFFER_MS - 1U) * 1000U);
    take();
    fake_run((DTMF_BUFFER_MS - 1U) * 1000U);
    take();
    hold(1U, 60.0);
    hold(NONE, OFF);
    TEST_ASSERT_EQUAL_STRING("12", heard);

    pin.key = 2U;
    fake_run(1000000U);
    pin.key = NONE;
    fake_run(1000000U);
    take();
    press(4U);
    TEST_ASSERT_EQUAL_STRING("124", heard);
}

/*****************************************************************************************************/
/**
 * @brief The ADC runs at 8000 a second, and its DMA goes round without an interrupt.
 */
static void test_setup(void)
{
    uint32_t i;

    TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_init());
    fake_run(1000000U);
    TEST_ASSERT_UINT32_WITHIN(8U, 8000U, fake.taken);
    TEST_ASSERT_EQUAL_HEX32(0x80U, fake_dma_in.interrupts);

    fake_reset();
    fake.deaf = true;
    TEST_ASSERT_EQUAL(DTMF_ERR_INPUT, dtmf_init());

    fake_reset();
    fake.no_timer = true;
    TEST_ASSERT_EQUAL(DTMF_ERR_INPUT, dtmf_init());

    /* Started by software it would run as fast as it can. */
    fake_reset();
    hadc1.Init.ExternalTrigConv = ADC_SOFTWARE_START;
    TEST_ASSERT_EQUAL(DTMF_ERR_INPUT, dtmf_init());
    TEST_ASSERT_FALSE(fake.listens);

    fake_reset();
    htim2.Instance = NULL;
    TEST_ASSERT_EQUAL(DTMF_ERR_INPUT, dtmf_init());

    fake_reset();
    hadc1.DMA_Handle = NULL;
    TEST_ASSERT_EQUAL(DTMF_ERR_INPUT, dtmf_init());

    for (i = 0U; i < 8U; i++)
    {
        fake_reset();
        fake_dma_setup(&fake_dma_in, (i == 1U) ? 1U : ((i == 2U) ? 4U : 2U),
                       (i == 3U) ? 1U : ((i == 4U) ? 4U : 2U), i != 5U, i != 6U,
                       (i == 7U) ? DMA_MEMORY_TO_PERIPH : DMA_PERIPH_TO_MEMORY);
        TEST_ASSERT_EQUAL((i == 0U) ? DTMF_ERR_NONE : DTMF_ERR_INPUT, dtmf_init());
        TEST_ASSERT_EQUAL(i == 0U, fake.listens);
    }
}

#if BOTH

/*****************************************************************************************************/
/**
 * @brief What one of these sends, another one hears, and the sending goes on while it is read.
 */
static void test_both(void)
{
    char keys[17];

    pin.back = true;
    TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_init());
    TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_send_nb("0123456789*#ABCD"));
    TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_reads(keys, 16U, NULL, 500U));
    TEST_ASSERT_EQUAL_STRING("0123456789*#ABCD", keys);
    TEST_ASSERT_EQUAL(DTMF_ERR_BUSY, dtmf_process());
    TEST_ASSERT_EQUAL(DTMF_ERR_TIMEOUT, dtmf_read(keys, 2U * (DTMF_ON_MS + DTMF_OFF_MS)));
    TEST_ASSERT_EQUAL(DTMF_ERR_NONE, dtmf_process());

    /* An output that is not set up right is told, whatever the input does. */
    fake_reset();
    fake.refuses = true;
    TEST_ASSERT_EQUAL(DTMF_ERR_OUTPUT, dtmf_init());
}

#endif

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
    RUN_TEST(test_keys);
    RUN_TEST(test_short);
    RUN_TEST(test_frequency);
    RUN_TEST(test_twist);
    RUN_TEST(test_level);
    RUN_TEST(test_no_key);
    RUN_TEST(test_chord);
    RUN_TEST(test_noise);
    RUN_TEST(test_rest);
    RUN_TEST(test_gap);
    RUN_TEST(test_hold);
    RUN_TEST(test_waiting);
    RUN_TEST(test_read);
    RUN_TEST(test_reads);
    RUN_TEST(test_assert);
    RUN_TEST(test_away);
    RUN_TEST(test_setup);
#if BOTH
    RUN_TEST(test_both);
#endif
    return UNITY_END();
}
