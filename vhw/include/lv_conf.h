/* LVGL 9.4.0 配置：固件用 BSP_CONFIG_NO_GRAPHIC_LIB=1（不跑 LVGL 界面），只用它的字体模块（lv_font / lv_font_fmt_txt）和 TJPGD。
 * 与上游 sdkconfig.defaults 一致的项：CONFIG_LV_USE_TJPGD=y；其余用 LVGL 默认值。 */
#ifndef LV_CONF_H
#define LV_CONF_H
#define LV_COLOR_DEPTH 16
#define LV_USE_OS LV_OS_NONE
#define LV_USE_STDLIB_MALLOC LV_STDLIB_CLIB
#define LV_USE_STDLIB_STRING LV_STDLIB_CLIB
#define LV_USE_STDLIB_SPRINTF LV_STDLIB_CLIB
#define LV_USE_TJPGD 1
#define LV_USE_LOG 0
#define LV_USE_ASSERT_NULL 0
#define LV_USE_ASSERT_MALLOC 0
#define LV_FONT_MONTSERRAT_14 0
#define LV_FONT_DEFAULT NULL
#define LV_BUILD_EXAMPLES 0
#define LV_BUILD_DEMOS 0
#endif
