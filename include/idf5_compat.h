#pragma once

#ifdef __cplusplus
#if __has_include(<esp_idf_version.h>)
#include <esp_idf_version.h>
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 3, 0)
#ifndef dac_ll_power_on
#define dac_ll_power_on(ch) dac_ll_pad_power_on(ch)
#endif
#ifndef dac_ll_power_down
#define dac_ll_power_down(ch) dac_ll_pad_power_down(ch)
#endif
#ifndef dac_ll_rtc_sync_by_adc
#define dac_ll_rtc_sync_by_adc(en) dac_ll_sync_by_adc(en)
#endif
#ifndef dac_ll_digi_enable_dma
#define dac_ll_digi_enable_dma(en) ((void)(en))
#endif
#endif
#endif
#endif
