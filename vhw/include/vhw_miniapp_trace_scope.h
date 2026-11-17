/*
 * 只给 pet_p4_miniapp.c 强制包含（build.mjs 的 perFile）。
 *
 * 上游 pet_p4_miniapp.c 有几处 goto 越过 PET_WIDGET_TRACE_SCOPE 声明的计时变量（带 __attribute__((cleanup))）：
 * GCC 接受，clang 判为错误。这里先包含上游的 pet_p4_widget_trace.h（#pragma once，之后上游再包含时不再展开），
 * 再把这一个宏换成不带 cleanup 的版本：去掉的只是诊断计时的"结束"记录。
 *
 * 不能用 -Dcleanup(f)=unused 去掉整个文件的全部 cleanup：那样连 storage_scope_finish（释放存储通道）、
 * component_parent_leave 等真正的收尾也没了：组件中心里用摇杆移动一次光标（会写一次存储）后存储通道一直被占，
 * 之后 SW1 / 点屏幕都打不开组件（测试 tests/input.test.mjs 覆盖）。
 */
#pragma once
#include "pet_p4_widget_trace.h"

#undef PET_WIDGET_TRACE_SCOPE
#define PET_WIDGET_TRACE_SCOPE(name, stage) \
  pet_widget_trace_scope_t name __attribute__((unused)) = pet_widget_trace_scope_begin(stage)
