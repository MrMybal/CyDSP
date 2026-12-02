#pragma once
// Private instrumentation only. The application owns the session and collection.
// Ordinary builds do not need CyInsightLib headers or a tracing runtime.
#if defined(CYDSP_ENABLE_INSIGHT) && CYDSP_ENABLE_INSIGHT
#include <CyInsightLib/Macros.hpp>
#if !CYINSIGHTLIB_ENABLED
#error "CYDSP_ENABLE_INSIGHT requires an enabled CyInsightLib package"
#endif
#define CYDSP_INSIGHT_SCOPE(name) CYI_SCOPE(name)
#else
#define CYDSP_INSIGHT_SCOPE(name) ((void)0)
#endif
