




#ifndef LUMINA_COMPAT_WCHAR_H
#define LUMINA_COMPAT_WCHAR_H

#include <stddef.h>

#ifndef __WCHAR_TYPE__
#define __WCHAR_TYPE__ int
#endif

typedef __WCHAR_TYPE__ wchar_t;

#ifndef WCHAR_MIN
#define WCHAR_MIN (-2147483647 - 1)
#endif
#ifndef WCHAR_MAX
#define WCHAR_MAX 2147483647
#endif

#endif
