# The host tests, a CMake project of their own: python test/run_tests.py builds
# and runs them. The CMakeLists.txt at the top of the repository is the one for
# your application, and has nothing of the tests.
cmake_minimum_required(VERSION 3.16)
project(dtmf_tests LANGUAGES C)
enable_testing()

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

# Unity is vendored in test/unity. It is third party code, so it is built as its
# own target and is deliberately left out of this project's -Werror.
add_library(unity STATIC unity/unity.c)
target_include_directories(unity PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/unity)
target_compile_definitions(unity PUBLIC UNITY_INCLUDE_DOUBLE)

# One build of the library and one test file, with the settings given. The stub
# main.h stands in for your project's, fake/ has a PWM, an ADC and their
# DMA, and the osal the real one's place. dtmf reaches the RTOS only through
# osal_pause(), so there is no build per RTOS: those are osal's tests to run.
function(dtmf_suite name file)
    add_executable(${name} ${file}.c fake/fake_hal.c
        ${CMAKE_CURRENT_SOURCE_DIR}/../src/dtmf.c
        ${CMAKE_CURRENT_SOURCE_DIR}/../src/dtmf_send.c
        ${CMAKE_CURRENT_SOURCE_DIR}/../src/dtmf_receive.c)
    target_include_directories(${name} PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/../src
        ${CMAKE_CURRENT_SOURCE_DIR}/stub
        ${CMAKE_CURRENT_SOURCE_DIR}/fake)
    target_compile_definitions(${name} PRIVATE ${ARGN})
    target_compile_features(${name} PRIVATE c_std_11)
    target_link_libraries(${name} PRIVATE unity)
    if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
        # The arithmetic of the filters is in 32 bits. One that did not fit stops the test.
        target_compile_options(${name} PRIVATE
            -Wall -Wextra -Wpedantic -Werror -Wundef -Wformat -Wformat-security
            -fsanitize=undefined -fsanitize-undefined-trap-on-error)
        target_link_libraries(${name} PRIVATE m)
    endif()
    add_test(NAME ${name} COMMAND ${name})
endfunction()

# DTMF_CONFIG_H is the guard of dtmf_config.h, so that file is skipped, and all of
# it is given here. What a suite gives for itself comes first.
function(dtmf_settings result)
    set(settings DTMF_CONFIG_H ${ARGN})
    foreach(setting
            DTMF_OUTPUT=DTMF_OUTPUT_NONE DTMF_INPUT=DTMF_INPUT_NONE
            DTMF_PWM_CHANNEL=TIM_CHANNEL_1
            DTMF_TIMER=htim3 DTMF_TIMER_MHZ=72U DTMF_ON_MS=100U DTMF_OFF_MS=100U DTMF_LEVEL=80U
            DTMF_ADC=hadc1 DTMF_ADC_BITS=12U DTMF_ADC_TIMER=htim2 DTMF_ADC_TIMER_MHZ=72U
            DTMF_MIN_LEVEL=1U DTMF_MIN_MS=40U DTMF_BUFFER_MS=20U)
        string(REGEX REPLACE "=.*" "" key ${setting})
        if(NOT ";${settings}" MATCHES ";${key}=")
            list(APPEND settings ${setting})
        endif()
    endforeach()
    set(${result} ${settings} PARENT_SCOPE)
endfunction()

# The two kinds of DMA the HAL has: one that counts samples, and the GPDMA of the
# H5, U5 and H7RS, a linked list that counts bytes.
set(GPDMA DMA_LINKEDLIST=0x80U)
set(DCACHE __DCACHE_PRESENT=1U)

# Sending. The first is the configuration as it ships.
dtmf_suite(send_shipped test_dtmf_send)
foreach(suite
        "send_170mhz DTMF_OUTPUT=DTMF_OUTPUT_PWM DTMF_TIMER_MHZ=170U DTMF_PWM_CHANNEL=TIM_CHANNEL_3 DTMF_LEVEL=100U"
        "send_8mhz DTMF_OUTPUT=DTMF_OUTPUT_PWM DTMF_TIMER_MHZ=8U DTMF_LEVEL=100U DTMF_BUFFER_MS=50U"
        "send_gpdma ${GPDMA} DTMF_OUTPUT=DTMF_OUTPUT_PWM DTMF_TIMER_MHZ=250U"
        "send_gpdma_cache ${GPDMA} ${DCACHE} DTMF_OUTPUT=DTMF_OUTPUT_PWM DTMF_TIMER_MHZ=64U DTMF_LEVEL=20U"
        "send_cache ${DCACHE} DTMF_OUTPUT=DTMF_OUTPUT_PWM DTMF_TIMER_MHZ=275U DTMF_ON_MS=40U DTMF_OFF_MS=40U DTMF_BUFFER_MS=11U"
        "send_long_buffer DTMF_OUTPUT=DTMF_OUTPUT_PWM DTMF_TIMER_MHZ=84U DTMF_ON_MS=50U DTMF_OFF_MS=50U DTMF_BUFFER_MS=100U")
    separate_arguments(suite)
    list(POP_FRONT suite name)
    dtmf_settings(settings ${suite})
    dtmf_suite(${name} test_dtmf_send ${settings})
endforeach()

# Receiving, and both at once: what it sends comes back in.
foreach(suite
        "receive_adc DTMF_INPUT=DTMF_INPUT_ADC"
        "receive_adc_gpdma ${GPDMA} DTMF_INPUT=DTMF_INPUT_ADC DTMF_ADC_TIMER_MHZ=250U DTMF_BUFFER_MS=11U"
        "receive_adc_cache ${DCACHE} DTMF_INPUT=DTMF_INPUT_ADC DTMF_ADC_BITS=16U DTMF_BUFFER_MS=99U"
        "receive_adc_8_bit DTMF_INPUT=DTMF_INPUT_ADC DTMF_ADC_BITS=8U DTMF_MIN_LEVEL=5U"
        "receive_80_ms DTMF_INPUT=DTMF_INPUT_ADC DTMF_MIN_MS=80U DTMF_BUFFER_MS=50U"
        "both_adc DTMF_OUTPUT=DTMF_OUTPUT_PWM DTMF_INPUT=DTMF_INPUT_ADC DTMF_ON_MS=50U DTMF_OFF_MS=50U"
        "both_adc_gpdma ${GPDMA} ${DCACHE} DTMF_OUTPUT=DTMF_OUTPUT_PWM DTMF_INPUT=DTMF_INPUT_ADC DTMF_ON_MS=40U DTMF_OFF_MS=40U")
    separate_arguments(suite)
    list(POP_FRONT suite name)
    dtmf_settings(settings ${suite})
    dtmf_suite(${name} test_dtmf_receive ${settings})
endforeach()
