/*
 * esp_h264 软件解码器（闭源预编译库）→ 开源 h264bsd（BSD-3-Clause），保持同步调用方式。
 *
 * 上游 pet_p4_renderer.c 的用法：把整段 Annex-B 流交给 esp_h264_dec_process，按返回的 input.consume 前进，
 * output.out_size > 0 时拿到一帧 I420（640×480，宽高都是 16 的倍数，无裁剪）。
 * h264bsdDecode 每次处理一个 NAL 单元并给出读掉的字节数；遇到参数集切换会返回 0 字节、要求用同一位置再调一次，
 * 这里在内部重试，保证每次返回时 consume > 0（上游把 consume == 0 视为解码失败）。
 */
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "esp_h264_dec_sw.h"
#include "h264bsd_decoder.h"

struct esp_h264_dec_t {
  storage_t* storage;
  bool open;
  uint32_t pic_id;
};

esp_h264_err_t esp_h264_dec_sw_new(const esp_h264_dec_cfg_sw_t* cfg, esp_h264_dec_handle_t* out) {
  if (!cfg || !out) return ESP_H264_ERR_ARG;
  if (cfg->pic_type != ESP_H264_RAW_FMT_I420) return ESP_H264_ERR_UNSUPPORTED;
  struct esp_h264_dec_t* d = calloc(1, sizeof *d);
  if (!d) return ESP_H264_ERR_MEM;
  *out = d;
  return ESP_H264_ERR_OK;
}

esp_h264_err_t esp_h264_dec_open(esp_h264_dec_handle_t d) {
  if (!d) return ESP_H264_ERR_ARG;
  if (d->open) return ESP_H264_ERR_OK;
  d->storage = h264bsdAlloc();
  if (!d->storage) return ESP_H264_ERR_MEM;
  /* 不重排输出：解完一帧立即可取（上游流是 baseline，无 B 帧） */
  if (h264bsdInit(d->storage, 1) != H264BSD_RDY) {
    h264bsdFree(d->storage);
    d->storage = NULL;
    return ESP_H264_ERR_FAIL;
  }
  d->open = true;
  return ESP_H264_ERR_OK;
}

esp_h264_err_t esp_h264_dec_process(esp_h264_dec_handle_t d, esp_h264_dec_in_frame_t* in, esp_h264_dec_out_frame_t* out) {
  if (!d || !d->open || !in || !out || !in->raw_data.buffer || !in->raw_data.len) return ESP_H264_ERR_ARG;
  out->outbuf = NULL;
  out->out_size = 0;
  out->frame_type = ESP_H264_FRAME_TYPE_INVALID;
  in->consume = 0;
  for (int attempt = 0; attempt < 4; attempt++) {
    u32 read = 0;
    u32 rc = h264bsdDecode(d->storage, in->raw_data.buffer, in->raw_data.len, d->pic_id, &read);
    in->consume = read;
    if (rc == H264BSD_ERROR || rc == H264BSD_PARAM_SET_ERROR || rc == H264BSD_MEMALLOC_ERROR) return ESP_H264_ERR_FAIL;
    if (rc == H264BSD_PIC_RDY) {
      u32 pic_id = 0, idr = 0, err_mbs = 0;
      u8* pic = h264bsdNextOutputPicture(d->storage, &pic_id, &idr, &err_mbs);
      if (pic) {
        const u32 w = h264bsdPicWidth(d->storage) * 16, h = h264bsdPicHeight(d->storage) * 16;
        out->outbuf = pic;
        out->out_size = w * h * 3 / 2;
        out->frame_type = idr ? ESP_H264_FRAME_TYPE_IDR : ESP_H264_FRAME_TYPE_P;
        out->pts = out->dts = in->pts;
      }
      d->pic_id++;
    }
    if (read > 0) return ESP_H264_ERR_OK;
    /* HDRS_RDY / 隐藏错误后：同一位置再解一次 */
  }
  return ESP_H264_ERR_FAIL;
}

esp_h264_err_t esp_h264_dec_close(esp_h264_dec_handle_t d) {
  if (!d) return ESP_H264_ERR_ARG;
  if (d->storage) {
    h264bsdShutdown(d->storage);
    h264bsdFree(d->storage);
    d->storage = NULL;
  }
  d->open = false;
  return ESP_H264_ERR_OK;
}

esp_h264_err_t esp_h264_dec_del(esp_h264_dec_handle_t d) {
  if (!d) return ESP_H264_ERR_ARG;
  esp_h264_dec_close(d);
  free(d);
  return ESP_H264_ERR_OK;
}
