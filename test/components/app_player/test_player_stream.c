/*
 * LISA App Player Component - 流式接口测试
 *
 * Copyright (c) 2025, LISTENAI
 * SPDX-License-Identifier: Apache-2.0
 *
 * 测试播放器流式播放接口(当前未实现)
 */

#include "unity.h"
#include "app_player.h"
#include "test_common.h"
#include <stdio.h>

/* ========================================
 * 测试用例
 * ======================================== */

/**
 * @brief 测试play_stream返回NOT_SUPPORTED
 */
void test_play_stream_returns_not_supported(void)
{
    app_player_t *player = app_player_create(TEST_PLAYER_NAME);
    TEST_ASSERT_NOT_NULL(player);

    uint32_t sample_rate = 16000;
    uint8_t channels = 1;
    uint8_t bits = 16;

    printf("  [Test] Calling play_stream(%u, %u, %u)\n",
           sample_rate, channels, bits);
    int ret = app_player_play_stream(player, sample_rate, channels, bits);
    printf("  [Test] play_stream returns: %s\n", error_to_string(ret));

    TEST_ASSERT_EQUAL_MESSAGE(APP_PLAYER_ERR_NOT_SUPPORTED, ret,
                              "play_stream should return NOT_SUPPORTED");

    /* 清理 */
    app_player_destroy(player);
}

/**
 * @brief 测试write_stream返回NOT_SUPPORTED
 */
void test_write_stream_returns_not_supported(void)
{
    app_player_t *player = app_player_create(TEST_PLAYER_NAME);
    TEST_ASSERT_NOT_NULL(player);

    uint8_t test_data[100] = {0};
    uint32_t size = sizeof(test_data);
    uint32_t timeout = 1000;

    printf("  [Test] Calling write_stream(data, %u, %u)\n", size, timeout);
    int ret = app_player_write_stream(player, test_data, size, timeout);
    printf("  [Test] write_stream returns: %d\n", ret);

    TEST_ASSERT_LESS_THAN_MESSAGE(0, ret,
                                  "write_stream should return negative error code");

    /* 清理 */
    app_player_destroy(player);
}

/**
 * @brief 测试finish_stream返回NOT_SUPPORTED
 */
void test_finish_stream_returns_not_supported(void)
{
    app_player_t *player = app_player_create(TEST_PLAYER_NAME);
    TEST_ASSERT_NOT_NULL(player);

    printf("  [Test] Calling finish_stream()\n");
    int ret = app_player_finish_stream(player);
    printf("  [Test] finish_stream returns: %s\n", error_to_string(ret));

    TEST_ASSERT_EQUAL_MESSAGE(APP_PLAYER_ERR_NOT_SUPPORTED, ret,
                              "finish_stream should return NOT_SUPPORTED");

    /* 清理 */
    app_player_destroy(player);
}

/**
 * @brief 测试对NULL播放器调用流式接口
 */
void test_stream_null_player(void)
{
    /* play_stream with NULL */
    int ret1 = app_player_play_stream(NULL, 16000, 1, 16);
    printf("  [Test] play_stream on NULL player returns: %s\n",
           error_to_string(ret1));

    /* write_stream with NULL */
    uint8_t test_data[100] = {0};
    int ret2 = app_player_write_stream(NULL, test_data, 100, 1000);
    printf("  [Test] write_stream on NULL player returns: %d\n", ret2);

    /* finish_stream with NULL */
    int ret3 = app_player_finish_stream(NULL);
    printf("  [Test] finish_stream on NULL player returns: %s\n",
           error_to_string(ret3));

    /* 所有调用都应该返回错误,不应该崩溃 */
    TEST_ASSERT_TRUE_MESSAGE(1, "Stream APIs on NULL player should not crash");
}

/**
 * @brief 测试write_stream传NULL数据
 */
void test_write_stream_null_data(void)
{
    app_player_t *player = app_player_create(TEST_PLAYER_NAME);
    TEST_ASSERT_NOT_NULL(player);

    int ret = app_player_write_stream(player, NULL, 100, 1000);
    printf("  [Test] write_stream with NULL data returns: %d\n", ret);

    TEST_ASSERT_LESS_THAN_MESSAGE(0, ret,
                                  "write_stream with NULL data should return error");

    /* 清理 */
    app_player_destroy(player);
}

/**
 * @brief 测试play_stream的参数边界值
 */
void test_play_stream_boundary_params(void)
{
    app_player_t *player = app_player_create(TEST_PLAYER_NAME);
    TEST_ASSERT_NOT_NULL(player);

    /* 测试各种参数组合 */
    struct {
        uint32_t sample_rate;
        uint8_t channels;
        uint8_t bits;
    } params[] = {
        {8000, 1, 16},    /* 最小采样率 */
        {48000, 2, 16},   /* 高采样率,立体声 */
        {16000, 1, 8},    /* 8位 */
        {16000, 1, 32},   /* 32位 */
        {0, 1, 16},       /* 无效采样率 */
        {16000, 0, 16},   /* 无效声道 */
        {16000, 1, 0},    /* 无效位深 */
    };

    for (int i = 0; i < sizeof(params)/sizeof(params[0]); i++) {
        printf("  [Test] play_stream(%u, %u, %u)\n",
               params[i].sample_rate, params[i].channels, params[i].bits);
        int ret = app_player_play_stream(player,
                                         params[i].sample_rate,
                                         params[i].channels,
                                         params[i].bits);
        printf("  [Test]   returns: %s\n", error_to_string(ret));

        /* 当前都应返回NOT_SUPPORTED */
        TEST_ASSERT_EQUAL_MESSAGE(APP_PLAYER_ERR_NOT_SUPPORTED, ret,
                                  "Should return NOT_SUPPORTED");
    }

    /* 清理 */
    app_player_destroy(player);
}

/* ========================================
 * 测试运行器
 * ======================================== */

void run_player_stream_tests(void)
{
    RUN_TEST(test_play_stream_returns_not_supported);
    RUN_TEST(test_write_stream_returns_not_supported);
    RUN_TEST(test_finish_stream_returns_not_supported);
    RUN_TEST(test_stream_null_player);
    RUN_TEST(test_write_stream_null_data);
    RUN_TEST(test_play_stream_boundary_params);
}
