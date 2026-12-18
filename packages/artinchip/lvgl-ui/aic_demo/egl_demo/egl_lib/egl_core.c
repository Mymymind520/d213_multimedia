//============================================================================
// EmberGL-C
//
// C port of EmberGL (original C++ version: Copyright (c) 2022, Jarkko Lempiainen)
// All rights reserved.
//============================================================================

#include "egl_core.h"
//----------------------------------------------------------------------------

//============================================================================
// error handling
//============================================================================
void egl_abort(void)
{
    EGL_DEBUG_LOG("\r\nEGL: abort\r\n");
#if defined(EGL_COMPILER_MSVC)
    __debugbreak();
    exit(-1);
#elif defined(EGL_COMPILER_GCC)
    // trap => HardFault on Cortex-M, SIGILL on the host. Both are easy to catch
    // with a debugger, which is what you want when an assert fires.
    __builtin_trap();
#else
    exit(-1);
#endif
}
//----

void egl_assert_fail(const char* expr_, const char* file_, int line_)
{
#if EGL_BUILDOP_ASSERT_LOC == 1
    EGL_DEBUG_LOGF("\r\nassert failed: %s (%s:%i)\r\n", expr_, file_, line_);
#else
    EGL_DEBUG_LOGF("\r\nassert failed: %s\r\n", expr_);
    (void)file_;
    (void)line_;
#endif
    egl_abort();
}
//----

void egl_error_fail(const char* msg_, const char* file_, int line_)
{
#if EGL_BUILDOP_ASSERT_LOC == 1
    EGL_DEBUG_LOGF("\r\nerror: %s (%s:%i)\r\n", msg_, file_, line_);
#else
    EGL_DEBUG_LOGF("\r\nerror: %s\r\n", msg_);
    (void)file_;
    (void)line_;
#endif
    egl_abort();
}
//----

void egl_warn_emit(const char* msg_, const char* file_, int line_)
{
#if EGL_BUILDOP_ASSERT_LOC == 1
    EGL_DEBUG_LOGF("\r\nwarning: %s (%s:%i)\r\n", msg_, file_, line_);
#else
    EGL_DEBUG_LOGF("\r\nwarning: %s\r\n", msg_);
    (void)file_;
    (void)line_;
#endif
}
//----------------------------------------------------------------------------

//============================================================================
// bcd16_version_str
//============================================================================
egl_version_str egl_bcd16_version_str(uint16_t version_)
{
    egl_version_str s;
    size_t l;
    EGL_SPRINTF(s.str, sizeof(s.str), "%i.", version_ >> 12);
    version_ = (uint16_t)(version_ << 4);
    l        = strlen(s.str);
    do {
        EGL_SPRINTF(s.str + l, sizeof(s.str) - l, "%x", version_ >> 12);
        ++l;
        version_ = (uint16_t)(version_ << 4);
    } while (version_);
    s.str[l] = 0;
    return s;
}
//----------------------------------------------------------------------------
