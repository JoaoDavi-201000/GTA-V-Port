// Shared C/C++ ordering for session reset receipts.
#pragma once
#include <stdint.h>
#define REX_SESSION_CATEGORY_NAMES "BOOT", "PERFORMANCE", "GRAPHICS", "SHADERS", "RESOURCES", "MEMORY", "SYNC", "ERRORS", "CAPTURE", "HARDWARE", "STREAMING", "AUDIO"
#define REX_SESSION_PRIMARY_BIT (UINT32_C(1) << 0)
#define REX_SESSION_CATEGORY_BIT(i) (UINT32_C(1) << ((i)+1))
#define REX_SESSION_BINARY_BIT (UINT32_C(1) << 13)
#define REX_SESSION_ALL_BITS ((UINT32_C(1)<<14)-1)
