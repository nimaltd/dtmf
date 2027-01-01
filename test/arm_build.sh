#!/bin/sh
# Compiles every source once with arm-none-eabi-gcc, for the settings given in the
# environment. CI calls it for each core, RTOS, output and input.
#
#   CPU=cortex-m4 RTOS=NONE OUTPUT=PWM INPUT=ADC sh test/arm_build.sh
#
# osal is taken from OSAL, by default the folder osal at the top of this repository,
# where CI puts it.
set -e

root=$(cd "$(dirname "$0")/.." && pwd)
osal=$(cd "${OSAL:-$root/osal}" && pwd)

out=$(mktemp -d)
trap 'cd "$root" && rm -rf "$out"' EXIT

cd "$out"
# shellcheck disable=SC2086 # MORE is a list of defines.
arm-none-eabi-gcc -c "$root"/src/*.c \
    -mthumb -mcpu="${CPU:-cortex-m4}" -std=c11 "${OPT:--O2}" \
    -Wall -Wextra -Wpedantic -Werror -Wundef -Wformat -Wformat-security \
    -I"$root/test/stub" -I"$osal/src" -I"$osal/test/stub" \
    -DOSAL_CONFIG_H -DOSAL_RTOS=OSAL_RTOS_"${RTOS:-NONE}" \
    -DDTMF_CONFIG_H -DDTMF_OUTPUT=DTMF_OUTPUT_"${OUTPUT:-PWM}" \
    -DDTMF_INPUT=DTMF_INPUT_"${INPUT:-ADC}" \
    -DDTMF_PWM_CHANNEL=TIM_CHANNEL_1 \
    -DDTMF_TIMER=htim3 -DDTMF_TIMER_MHZ=170U -DDTMF_ON_MS=100U -DDTMF_OFF_MS=100U \
    -DDTMF_LEVEL=80U -DDTMF_ADC=hadc1 -DDTMF_ADC_BITS=12U -DDTMF_ADC_TIMER=htim2 \
    -DDTMF_ADC_TIMER_MHZ=170U -DDTMF_MIN_LEVEL=1U -DDTMF_MIN_MS=40U \
    -DDTMF_BUFFER_MS=20U $MORE

if [ -n "$SIZE" ]; then
    arm-none-eabi-size -t ./*.o
fi
