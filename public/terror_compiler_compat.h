#pragma once
#if defined(TERROR) && defined(__cplusplus) && defined(_MSC_VER) && _MSC_VER >= 1930
#include <cctype>
#pragma push_macro("fopen")
#undef fopen
#include <cstdio>
#pragma pop_macro("fopen")
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <limits>
#include <type_traits>
#include <memory>
#endif
