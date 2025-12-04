/*
 * Copyright (c) 2025, LISTENAI
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file test_lisa_audio.c
 * @brief LISA Audio 驱动功能测试
 */

#include "unity.h"
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "FreeRTOS.h"
#include "task.h"

#include "lisa_audio.h"
#include "lisa_device.h"

#define AUDIO_DEVICE_NAME        "audio0"

#define SAMPLE_RATE              LISA_AUDIO_RATE_16K
#define SAMPLE_CHANNEL           LISA_AUDIO_CH_LEFT
#define SAMPLE_BITS              LISA_AUDIO_BIT_16

#define RECORD_BUFFER_COUNT      8
#define RECORD_BUFFER_SAMPLES    256

#define PLAY_BUFFER_COUNT        8
#define PLAY_BUFFER_SAMPLES      256
#define PLAY_TEST_SAMPLES        (PLAY_BUFFER_SAMPLES * 4)

static lisa_device_t *g_audio_dev = NULL;
static volatile uint32_t g_record_events = 0;
static volatile uint32_t g_echo_events = 0;
static int16_t g_play_buffer[PLAY_TEST_SAMPLES];

static void audio_test_callback(const lisa_audio_event_t *event, void *user_data)
{
    (void)user_data;

    if (event && event->record_buffer) {
        g_record_events += event->record_samples;
    }
    if (event && event->echo_buffer) {
        g_echo_events += event->echo_samples;
    }
}

static lisa_audio_record_config_t make_record_config(int analog_gain, int digital_gain,
                                                     uint8_t buffer_count, uint16_t buffer_samples)
{
    lisa_audio_record_config_t cfg = {
        .format = {
            .sample_rate = SAMPLE_RATE,
            .channels = SAMPLE_CHANNEL,
            .sample_bits = SAMPLE_BITS,
        },
        .gain = {
            .analog_gain = analog_gain,
            .digital_gain = digital_gain,
        },
        .buffer_count = buffer_count,
        .buffer_samples = buffer_samples,
    };
    return cfg;
}

static lisa_audio_play_config_t make_play_config(int analog_gain, int digital_gain,
                                                uint8_t buffer_count, uint16_t buffer_samples)
{
    lisa_audio_play_config_t cfg = {
        .format = {
            .sample_rate = SAMPLE_RATE,
            .channels = SAMPLE_CHANNEL,
            .sample_bits = SAMPLE_BITS,
        },
        .gain = {
            .analog_gain = analog_gain,
            .digital_gain = digital_gain,
        },
        .buffer_count = buffer_count,
        .buffer_samples = buffer_samples,
    };
    return cfg;
}

static void fill_play_buffer(void)
{
    for (uint32_t i = 0; i < PLAY_TEST_SAMPLES; i++) {
        g_play_buffer[i] = (int16_t)(i * 97 % 32767);
    }
}

static int audio_configure_record(void)
{
    lisa_audio_record_config_t config = make_record_config(16, 0, RECORD_BUFFER_COUNT, RECORD_BUFFER_SAMPLES);
    config.enable_hpf = true;
    config.differential_input = true;
    return lisa_audio_record_config(g_audio_dev, &config);
}

static int audio_configure_play(void)
{
    lisa_audio_play_config_t config = make_play_config(0, -12, PLAY_BUFFER_COUNT, PLAY_BUFFER_SAMPLES);
    return lisa_audio_play_config(g_audio_dev, &config);
}

void setUp(void)
{
    g_record_events = 0;
    g_echo_events = 0;
    memset(g_play_buffer, 0, sizeof(g_play_buffer));
}

void tearDown(void)
{
}

void test_audio_get_device(void)
{
    g_audio_dev = lisa_device_get(AUDIO_DEVICE_NAME);
    TEST_ASSERT_NOT_NULL_MESSAGE(g_audio_dev, "Failed to get audio device");
}

void test_audio_register_callback(void)
{
    TEST_ASSERT_NOT_NULL(g_audio_dev);
    int ret = lisa_audio_register_callback(g_audio_dev, audio_test_callback, NULL);
    TEST_ASSERT_EQUAL_INT_MESSAGE(LISA_DEVICE_OK, ret, "register callback failed");
}

void test_audio_record_config_start_stop(void)
{
    TEST_ASSERT_NOT_NULL(g_audio_dev);
    TEST_ASSERT_EQUAL_INT(LISA_DEVICE_OK, audio_configure_record());

    TEST_ASSERT_EQUAL_INT(LISA_DEVICE_OK, lisa_audio_record_start(g_audio_dev));
    vTaskDelay(pdMS_TO_TICKS(100));
    TEST_ASSERT_EQUAL_INT(LISA_DEVICE_OK, lisa_audio_record_stop(g_audio_dev));

    TEST_ASSERT_TRUE_MESSAGE(g_record_events > 0, "record callback not triggered");
}

void test_audio_play_config_start_stop(void)
{
    TEST_ASSERT_NOT_NULL(g_audio_dev);
    TEST_ASSERT_EQUAL_INT(LISA_DEVICE_OK, audio_configure_play());

    fill_play_buffer();

    TEST_ASSERT_EQUAL_INT(LISA_DEVICE_OK, lisa_audio_play_start(g_audio_dev));
    TEST_ASSERT_GREATER_OR_EQUAL_INT(0, lisa_audio_play_write(g_audio_dev, g_play_buffer, PLAY_TEST_SAMPLES));
    TEST_ASSERT_EQUAL_INT(LISA_DEVICE_OK, lisa_audio_play_flush(g_audio_dev));
    TEST_ASSERT_EQUAL_INT(LISA_DEVICE_OK, lisa_audio_play_stop(g_audio_dev));
}

void test_audio_record_reconfig(void)
{
    TEST_ASSERT_NOT_NULL(g_audio_dev);

    lisa_audio_record_config_t cfg = make_record_config(10, -2, RECORD_BUFFER_COUNT, RECORD_BUFFER_SAMPLES);
    TEST_ASSERT_EQUAL_INT(LISA_DEVICE_OK, lisa_audio_record_config(g_audio_dev, &cfg));

    cfg.gain.analog_gain = 20;
    cfg.buffer_count = RECORD_BUFFER_COUNT - 2;
    cfg.buffer_samples = RECORD_BUFFER_SAMPLES / 2;
    TEST_ASSERT_EQUAL_INT(LISA_DEVICE_OK, lisa_audio_record_config(g_audio_dev, &cfg));
}

void test_audio_play_reconfig(void)
{
    TEST_ASSERT_NOT_NULL(g_audio_dev);

    lisa_audio_play_config_t cfg = make_play_config(0, -6, PLAY_BUFFER_COUNT, PLAY_BUFFER_SAMPLES);
    TEST_ASSERT_EQUAL_INT(LISA_DEVICE_OK, lisa_audio_play_config(g_audio_dev, &cfg));

    cfg.gain.digital_gain = -18;
    cfg.buffer_count = PLAY_BUFFER_COUNT + 2;
    cfg.buffer_samples = PLAY_BUFFER_SAMPLES * 2;
    TEST_ASSERT_EQUAL_INT(LISA_DEVICE_OK, lisa_audio_play_config(g_audio_dev, &cfg));
}

void test_audio_phase_compensation(void)
{
    TEST_ASSERT_NOT_NULL(g_audio_dev);

    lisa_audio_phase_compensation_t set_comp = {
        .record_skip_samples = 4,
        .echo_skip_samples = 2,
    };
    lisa_audio_phase_compensation_t get_comp = {0};

    TEST_ASSERT_EQUAL_INT(LISA_DEVICE_OK, lisa_audio_set_phase_compensation(g_audio_dev, &set_comp));
    TEST_ASSERT_EQUAL_INT(LISA_DEVICE_OK, lisa_audio_get_phase_compensation(g_audio_dev, &get_comp));

    TEST_ASSERT_EQUAL_UINT16(set_comp.record_skip_samples, get_comp.record_skip_samples);
    TEST_ASSERT_EQUAL_UINT16(set_comp.echo_skip_samples, get_comp.echo_skip_samples);
}

void test_audio_invalid_parameters(void)
{
    TEST_ASSERT_EQUAL_INT(LISA_DEVICE_ERR_INVALID, lisa_audio_record_config(g_audio_dev, NULL));
    TEST_ASSERT_EQUAL_INT(LISA_DEVICE_ERR_INVALID, lisa_audio_play_config(g_audio_dev, NULL));
    TEST_ASSERT_EQUAL_INT(LISA_DEVICE_ERR_INVALID, lisa_audio_set_phase_compensation(g_audio_dev, NULL));
}

void test_audio_unregister_callback(void)
{
    TEST_ASSERT_NOT_NULL(g_audio_dev);
    int ret = lisa_audio_unregister_callback(g_audio_dev, audio_test_callback);
    TEST_ASSERT_EQUAL_INT_MESSAGE(LISA_DEVICE_OK, ret, "unregister callback failed");
}

int main(void)
{
    UnityBegin("test/driver/lisa_audio/test_lisa_audio.c");

    RUN_TEST(test_audio_get_device, __LINE__);
    RUN_TEST(test_audio_register_callback, __LINE__);
    RUN_TEST(test_audio_record_config_start_stop, __LINE__);
    RUN_TEST(test_audio_record_reconfig, __LINE__);
    RUN_TEST(test_audio_play_config_start_stop, __LINE__);
    RUN_TEST(test_audio_play_reconfig, __LINE__);
    RUN_TEST(test_audio_phase_compensation, __LINE__);
    RUN_TEST(test_audio_invalid_parameters, __LINE__);
    RUN_TEST(test_audio_unregister_callback, __LINE__);

    return UnityEnd();
}
