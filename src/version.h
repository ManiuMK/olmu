#pragma once
// Jedyne miejsce z numerem wersji: korzysta z niego overlay, zasoby exe, instalator i skrypt wydania.
#define LMU_VERSION "2.6.0"
#define LMU_VERSION_NUM 2,6,0,0
#define LMU_WIDE2(x) L##x
#define LMU_WIDE(x) LMU_WIDE2(x)
#define LMU_WVERSION LMU_WIDE(LMU_VERSION)
