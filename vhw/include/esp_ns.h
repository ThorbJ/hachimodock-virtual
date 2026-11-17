/* ESP-SR 降噪（闭源库）→ 虚拟实现：降噪交给浏览器麦克风自带的处理，这里原样通过。 */
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef void* ns_handle_t;
ns_handle_t ns_create(int frame_ms);
ns_handle_t ns_pro_create(int frame_ms, int mode, int sample_rate);
void ns_destroy(ns_handle_t handle);
void ns_process(ns_handle_t handle, int16_t* input, int16_t* output);
#ifdef __cplusplus
}
#endif
