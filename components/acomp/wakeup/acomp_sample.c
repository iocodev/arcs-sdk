#include "acomp.h"
#include "wakeup/acomp_wakeup.h"

#define TAG "acomp_wakeup_sample"
#include "lisa_log.h"

void wakeup_event_handler(uint32_t event, void *event_data, uint32_t event_data_len, void *priv)
{

    if (event & WAKEUP_CB_EVENT_ENGINE_RLT) {
        LISA_LOGI(TAG, "wakeup result:%d,%s", event_data_len, (char *)event_data);
    } else if (event & WAKEUP_CB_EVENT_STREAM_UPDATE) {
        LISA_LOGI(TAG, "wakeup stream update data:%d, len:%d", *(uint32_t*)event_data, event_data_len);
    } else if (event & WAKEUP_CB_EVENT_ENGINE_TIMEOUT) {
        LISA_LOGI(TAG, "wakeup timeout");
    } else {
        LISA_LOGW(TAG, "unknown wakeup event:0X%X", event);
    }
}

void test_acomp(void)
{
    uint32_t count = 0;
    int ret = 0;
    acomp_init();
    acomp_wakeup_init();
    acomp_wakeup_add_callback(WAKEUP_CB_EVENT_ENGINE_RLT | WAKEUP_CB_EVENT_STREAM_UPDATE | WAKEUP_CB_EVENT_ENGINE_TIMEOUT,
                           wakeup_event_handler, NULL);
    do {
        ret = acomp_wakeup_prepare();
        LISA_LOGI(TAG, "acomp_wakeup_prepare ret:%d", ret);
        ret = acomp_wakeup_start();
        LISA_LOGI(TAG, "acomp_wakeup_start ret:%d", ret);
        vTaskDelay(1000);
        LISA_LOGI(TAG, "goto stop");
        ret = acomp_wakeup_stop();
        LISA_LOGI(TAG, "acomp_wakeup_stop ret:%d", ret);
        ret = acomp_wakeup_cleanup();
        LISA_LOGI(TAG, "acomp_wakeup_cleanup ret:%d", ret);
        LISA_LOGI(TAG, "\n\n==========test_acomp run count:%d==========\n\n", count++);
        vTaskDelay(3000);

    } while (0);
}
